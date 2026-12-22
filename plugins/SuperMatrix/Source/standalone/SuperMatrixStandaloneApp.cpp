// Super Matrix - standalone application (replaces JUCE's StandaloneFilterApp).
//
// Same window, settings file and Options menu as the stock JUCE standalone, plus:
//
//   * ASIO first. On first launch (no saved audio setup) it opens the first
//     *hardware* ASIO driver that opens, on outputs 1-2, at the driver's own
//     buffer size (the lowest latency the interface is set to). Virtual and
//     generic drivers (ASIO4ALL, FlexASIO, ASIO Link, DAW drivers) are skipped.
//     When no hardware driver opens it stays on Windows Audio. Options >
//     Audio/MIDI Settings switches at any time; its "Control Panel" button
//     opens the driver's own panel.
//   * MIDI keyboards play straight away: on first launch every MIDI input is
//     enabled (the stock app starts with none, so a synth stays silent).
//   * A device that fails to open (ASIO driver held by a DAW, interface
//     unplugged) is reported and the settings open, instead of silence.
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class SuperMatrixStandaloneApp final : public juce::JUCEApplication
{
public:
    SuperMatrixStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = juce::CharPointer_UTF8 (JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override           { return "Super Matrix"; }
    const juce::String getApplicationVersion() override        { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override                 { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        auto* settings = appProperties.getUserSettings();
        const bool firstRun = ! settings->containsKey ("audioSetup");

        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
            return;

        auto holder = std::make_unique<juce::StandalonePluginHolder> (settings, false, juce::String{}, nullptr,
                                                                      juce::Array<juce::StandalonePluginHolder::PluginInOuts>{}, false);
        mainWindow = std::make_unique<juce::StandaloneFilterWindow> (getApplicationName() + " " + getApplicationVersion(),
                                                                     juce::Colour (0xff0d0f12), std::move (holder));
        mainWindow->setVisible (true);

        auto& dm = mainWindow->getPluginHolder()->deviceManager;
        if (firstRun)
        {
            preferAsio (dm);
            for (const auto& in : juce::MidiInput::getAvailableDevices())
                dm.setMidiInputDeviceEnabled (in.identifier, true);
        }

        if (dm.getCurrentAudioDevice() == nullptr)
            juce::MessageManager::callAsync ([this]
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Super Matrix: no audio device",
                    "The audio device could not be opened. If you use ASIO, close other programs that hold the driver "
                    "(a DAW, another standalone), then choose your interface in Options > Audio/MIDI Settings.");
                if (mainWindow != nullptr)
                    mainWindow->getPluginHolder()->showAudioSettingsDialog();
            });
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr)
            mainWindow->getPluginHolder()->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    // Software ASIO drivers: wrappers and routers, never the user's interface.
    static bool isVirtualAsioDriver (const juce::String& name)
    {
        static const char* virtualNames[] = { "asio4all", "flexasio", "asio link", "generic low latency", "fl studio",
                                              "jriver", "voicemeeter", "virtual", "asio2wasapi", "bc connector",
                                              "realtek", "steinberg built-in", "reaper", "magix", "cakewalk" };
        const auto n = name.toLowerCase();
        for (auto* v : virtualNames)
            if (n.contains (v)) return true;
        return false;
    }

    static void preferAsio (juce::AudioDeviceManager& dm)
    {
       #if JUCE_WINDOWS && JUCE_ASIO
        for (auto* type : dm.getAvailableDeviceTypes())
        {
            if (type->getTypeName() != "ASIO")
                continue;
            type->scanForDevices();
            const auto drivers = type->getDeviceNames();
            if (drivers.isEmpty())
                return;

            const auto previousType = dm.getCurrentAudioDeviceType();
            dm.setCurrentAudioDeviceType ("ASIO", true);
            auto setup = dm.getAudioDeviceSetup();
            for (const auto& name : drivers)   // first hardware driver that actually opens
            {
                if (isVirtualAsioDriver (name))
                    continue;
                setup.inputDeviceName = setup.outputDeviceName = name;
                setup.bufferSize = 0;          // driver's own (preferred) buffer size
                setup.useDefaultInputChannels = setup.useDefaultOutputChannels = false;
                setup.inputChannels.clear();   // a synth needs no inputs
                setup.outputChannels.clear(); setup.outputChannels.setRange (0, 2, true);
                if (dm.setAudioDeviceSetup (setup, true).isEmpty() && dm.getCurrentAudioDevice() != nullptr)
                    return;
            }
            dm.setCurrentAudioDeviceType (previousType, true);   // no hardware ASIO driver opened: back to Windows Audio
            return;
        }
       #else
        juce::ignoreUnused (dm);
       #endif
    }

    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
};
} // namespace

juce::JUCEApplicationBase* juce_CreateApplication() { return new SuperMatrixStandaloneApp(); }

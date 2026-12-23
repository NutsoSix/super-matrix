#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <array>

#include "SmxParams.h"
#include "SmxEngine.h"
#include "SmxLibrary.h"
#include "SmxSysex.h"
#include "SmxRefSys.h"
#include "midi2/NoteDetail.h"
#include "midi2/NoteExpression.h"

class SuperMatrixProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster,
                             private juce::AsyncUpdater
{
public:
    SuperMatrixProcessor();
    ~SuperMatrixProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SuperMatrix"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool supportsMPE() const override { return true; }
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return vst3Extension.get(); }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPatch; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // ---- librarian (message thread) ---------------------------------------
    int numBanks() const                          { return (int) banks.size(); }
    const smx::Bank& bank (int i) const           { return banks[(size_t) juce::jlimit (0, (int) banks.size() - 1, i)]; }
    int getCurrentBank() const                    { return currentBank; }
    int getCurrentPatchIndex() const              { return currentPatch; }
    juce::String getPatchName() const             { return patchName; }
    juce::String getPatchOrigin() const           { return patchOrigin; }
    bool isEdited() const                         { return edited; }
    void markEdited()                             { if (! edited) { edited = true; sendChangeMessage(); } }

    void selectPatch (int bankIndex, int patchIndex);
    void stepPatch (int delta);
    void stepBank (int delta);
    void initPatch();
    void storePatch (int patchIndex, const juce::String& newName);   // into a writable bank
    void renameCurrent (const juce::String& newName);
    juce::String importFile (const juce::File& f);                   // returns a status line
    bool saveBank (int bankIndex, const juce::File& f);
    void deleteBank (int bankIndex);
    smx::Patch capturePatch() const;
    void applyPatch (const smx::Patch& p);

    juce::AudioProcessorValueTreeState apvts;
    smx::Engine engine;
    juce::MidiKeyboardState keyboardState;
    std::atomic<int> midiActivity { 0 };
    // What the host really sends, for the display: velocity finer than 128 steps, per-note data.
    std::atomic<bool> fineVelocitySeen { false }, perNoteSeen { false };

private:
    void handleMidi (const juce::MidiMessage& m);
    void handleAsyncUpdate() override;
    int writableBankFor (int bankIndex);

    std::array<std::atomic<float>*, smx::pi::NumParams> raw {};

    // REF SYS (0.3.0): the output on a reference hi-fi system in a room. Host parameters after the patch
    // table, so patches, banks and SysEx never touch them (global, like a monitoring choice).
    smx::ReferenceSystem refSys;
    std::vector<float> refDryL, refDryR;
    bool refWasOn = false;
    std::atomic<float>* refOn = nullptr, * refRoom = nullptr, * refStage = nullptr, * refWall = nullptr, * refMix = nullptr;
    void processReferenceSystem (float* l, float* r, int n) noexcept;
    std::array<float, smx::pi::NumParams> P {};

    std::vector<smx::Bank> banks;
    static constexpr int kProgramsPerBank = 100;
    int currentBank = 0, currentPatch = 0;
    juce::String patchName { "INIT" }, patchOrigin { "SUPER" };
    bool edited = false;
    std::atomic<int> pendingProgram { -1 };

    bool sustainDown = false;
    std::array<juce::uint32, 128> sustainedNotes {};      // bit = MPE channel, bit 0 = any
    void releaseSustained (const float* p);

    // Note detail (0.4.0): fine velocity always, per-note pitch / pressure / timbre with PER-NOTE on.
    notedetail::Reader detail;
    std::atomic<float>* perNote = nullptr;
    std::unique_ptr<juce::VST3ClientExtensions> vst3Extension;
    struct Member { float bend = 0.0f, pressure = 0.0f, timbre = -1.0f; int rpnMsb = 127, rpnLsb = 127; };
    std::array<Member, 17> member {};                      // MPE channels 2..16
    float memberBendRange = 48.0f;
    void handleExpression (const notedetail::Expression&);
    bool handleMember (const juce::MidiMessage&);
    std::array<float, 128> polyPressure {};
    float channelPressure = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperMatrixProcessor)
};

#include "PluginEditor.h"
#include "NativePopups.h"   // file windows stay above the DAW

using namespace smx;
using namespace smx::ui;

namespace
{
// ---------------------------------------------------------------------------
//  LFO wave preview
// ---------------------------------------------------------------------------
class LfoGraph : public juce::Component
{
public:
    LfoGraph (juce::AudioProcessorValueTreeState& s, const juce::String& waveId, const juce::String& ampId, juce::Colour c)
        : wave (s.getRawParameterValue (waveId)), amp (s.getRawParameterValue (ampId)), colour (c)
    {
        setInterceptsMouseClicks (false, false);
    }

    void refresh()
    {
        const int w = wave ? juce::roundToInt (wave->load()) : 0;
        const float a = amp ? amp->load() : 63.0f;
        if (w != lastWave || a != lastAmp) { lastWave = w; lastAmp = a; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (col::vfdDim);
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 2.0f, r.getRight() - 2.0f);
        r = r.reduced (4.0f, 4.0f);

        const float A = juce::jlimit (0.05f, 1.0f, lastAmp / 63.0f);
        juce::Path p;
        juce::Random rnd (7);
        float held = 0.0f;
        const int N = 96;
        for (int i = 0; i <= N; ++i)
        {
            const float t = (float) i / (float) N * 2.0f;
            const float ph = t - std::floor (t);
            float v = 0.0f;
            switch (lastWave)
            {
                case 0: v = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph; break;
                case 1: v = 2.0f * ph - 1.0f; break;
                case 2: v = 1.0f - 2.0f * ph; break;
                case 3: v = ph < 0.5f ? 1.0f : -1.0f; break;
                case 5: v = rnd.nextFloat() * 2.0f - 1.0f; break;
                default: if (i % (N / 6) == 0) held = rnd.nextFloat() * 2.0f - 1.0f; v = held; break;
            }
            const auto pt = juce::Point<float> (r.getX() + r.getWidth() * (float) i / (float) N, r.getCentreY() - v * A * r.getHeight() * 0.5f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (colour.withAlpha (0.25f));
        g.strokePath (p, juce::PathStrokeType (3.0f));
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.3f));
    }

private:
    std::atomic<float>* wave = nullptr;
    std::atomic<float>* amp = nullptr;
    juce::Colour colour;
    int lastWave = -1;
    float lastAmp = -1.0f;
};

// ---------------------------------------------------------------------------
//  Panel push button (keypad / librarian)
// ---------------------------------------------------------------------------
class PanelButton : public juce::Button
{
public:
    PanelButton (const juce::String& t, juce::Colour accent = col::master, bool rubber = false)
        : juce::Button (t), colour (accent), isRubber (rubber) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto top = isRubber ? juce::Colour (0xff3b4048) : juce::Colour (0xff2c3139);
        const auto bot = isRubber ? juce::Colour (0xff22262b) : juce::Colour (0xff181b20);
        juce::ColourGradient grad (down ? bot : top, r.getX(), r.getY(), down ? top : bot, r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, isRubber ? 4.0f : 3.0f);
        g.setColour (over ? colour.withAlpha (0.9f) : juce::Colour (0xff434a55));
        g.drawRoundedRectangle (r, isRubber ? 4.0f : 3.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 3.0f, r.getRight() - 3.0f);
        g.setColour (over ? col::silk : col::silk.withAlpha (0.85f));
        g.setFont (font (isRubber ? 13.0f : 10.0f, true));
        g.drawFittedText (getButtonText(), r.toNearestInt().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    }

private:
    juce::Colour colour;
    bool isRubber;
};
} // namespace

// ===========================================================================
//  VFD display
// ===========================================================================
class SmxDisplay : public juce::Component
{
public:
    explicit SmxDisplay (SuperMatrixProcessor& p) : proc (p) {}

    juce::String readName, readValue, status, typed;
    int statusTicks = 0, typedTicks = 0, midiLed = 0;
    juce::uint32 voiceMask = 0;
    std::array<float, 140> scopeLine {};

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        // bezel
        g.setColour (juce::Colour (0xff050607));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xff3a404a));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        auto glass = r.reduced (6.0f);
        juce::ColourGradient gg (juce::Colour (0xff04130f), glass.getX(), glass.getY(), juce::Colour (0xff020807), glass.getX(), glass.getBottom(), false);
        g.setGradientFill (gg);
        g.fillRoundedRectangle (glass, 4.0f);

        // faint VFD grid
        g.setColour (col::vfd.withAlpha (0.025f));
        for (float x = glass.getX(); x < glass.getRight(); x += 3.0f)
            g.drawVerticalLine ((int) x, glass.getY(), glass.getBottom());

        const auto on = col::vfd, off = col::vfdDim.withAlpha (0.55f);
        const int bankNo = proc.getCurrentBank();
        const int patchNo = proc.getCurrentPatchIndex();

        // bank / patch digits
        g.setColour (col::vfd.withAlpha (0.55f));
        g.setFont (mono (9.5f));
        g.drawText ("BANK", juce::Rectangle<int> (18, 10, 50, 10), juce::Justification::centredLeft);
        g.drawText ("PATCH", juce::Rectangle<int> (82, 10, 60, 10), juce::Justification::centredLeft);

        int d0 = (bankNo / 10) % 10, d1 = bankNo % 10, d2 = (patchNo / 10) % 10, d3 = patchNo % 10;
        if (typed.isNotEmpty() && (typedTicks / 8) % 2 == 0)
        {
            d2 = typed.length() > 0 ? typed[0] - '0' : -1;
            d3 = typed.length() > 1 ? typed[1] - '0' : -1;
        }
        drawSevenSeg (g, { 18.0f, 24.0f, 24.0f, 42.0f }, d0, on, off);
        drawSevenSeg (g, { 44.0f, 24.0f, 24.0f, 42.0f }, d1, on, off);
        drawSevenSeg (g, { 82.0f, 24.0f, 24.0f, 42.0f }, d2, on, off);
        drawSevenSeg (g, { 108.0f, 24.0f, 24.0f, 42.0f }, d3, on, off);
        g.setColour (on);
        g.fillEllipse (73.0f, 60.0f, 4.0f, 4.0f);

        // patch name
        const auto nameArea = juce::Rectangle<int> (150, 12, 280, 32);
        const auto name = proc.getPatchName().toUpperCase() + (proc.isEdited() ? " *" : "");
        g.setFont (mono (25.0f));
        g.setColour (on.withAlpha (0.18f));
        g.drawText (name, nameArea.translated (0, 1), juce::Justification::centredLeft, false);
        g.setColour (on);
        g.drawText (name, nameArea, juce::Justification::centredLeft, false);

        // bank name + origin chip
        g.setFont (mono (11.0f, false));
        g.setColour (on.withAlpha (0.65f));
        g.drawText (proc.bank (bankNo).name, juce::Rectangle<int> (150, 46, 180, 14), juce::Justification::centredLeft, true);
        const auto origin = proc.getPatchOrigin();
        const auto chipCol = origin.startsWith ("XP") ? col::vcf : (origin.startsWith ("MATRIX") ? col::dco : col::vfd);
        auto chip = juce::Rectangle<float> (338.0f, 46.0f, 92.0f, 14.0f);
        g.setColour (chipCol.withAlpha (0.18f));
        g.fillRoundedRectangle (chip, 2.0f);
        g.setColour (chipCol);
        g.drawRoundedRectangle (chip, 2.0f, 1.0f);
        g.setFont (mono (10.0f));
        g.drawText (origin, chip.toNearestInt(), juce::Justification::centred, false);

        // readout / status line
        g.setColour (col::vfdDim);
        g.drawHorizontalLine (68, 14.0f, 432.0f);
        juce::String l1, l2;
        if (readName.isNotEmpty())        { l1 = readName.toUpperCase(); l2 = readValue.toUpperCase(); }
        else if (statusTicks > 0)         { l1 = status.toUpperCase(); }
        else                              { l1 = "SUPER MATRIX  32-VOICE"; l2 = juce::String (proc.engine.activeCount()) + " VOICES"; }
        g.setFont (mono (15.0f));
        g.setColour (on);
        g.drawFittedText (l1, juce::Rectangle<int> (16, 72, 300, 20), juce::Justification::centredLeft, 1, 0.8f);
        g.setColour (juce::Colour (0xffffd27a));
        g.drawText (l2, juce::Rectangle<int> (300, 72, 132, 20), juce::Justification::centredRight, true);

        g.setFont (mono (9.5f, false));
        g.setColour (on.withAlpha (0.45f));
        g.drawText ("DROP .SYX / .MID  -  CLICK SELECTOR = NEXT, RIGHT-CLICK = LIST", juce::Rectangle<int> (16, 94, 420, 12),
                    juce::Justification::centredLeft, true);

        // scope
        auto sc = juce::Rectangle<float> (440.0f, 12.0f, 128.0f, 68.0f);
        g.setColour (col::vfdDim.withAlpha (0.5f));
        g.drawRoundedRectangle (sc, 2.0f, 1.0f);
        g.drawHorizontalLine ((int) sc.getCentreY(), sc.getX(), sc.getRight());
        juce::Path pth;
        for (size_t i = 0; i < scopeLine.size(); ++i)
        {
            const float x = sc.getX() + sc.getWidth() * (float) i / (float) (scopeLine.size() - 1);
            const float y = sc.getCentreY() - juce::jlimit (-1.0f, 1.0f, scopeLine[i] * 1.6f) * sc.getHeight() * 0.46f;
            if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
        }
        g.setColour (on.withAlpha (0.25f));
        g.strokePath (pth, juce::PathStrokeType (3.0f));
        g.setColour (on);
        g.strokePath (pth, juce::PathStrokeType (1.2f));

        // voice LEDs (2 x 16) + MIDI
        for (int i = 0; i < kMaxVoices; ++i)
        {
            auto led = juce::Rectangle<float> (440.0f + (float) (i % 16) * 8.0f, 86.0f + (float) (i / 16) * 8.0f, 6.0f, 5.0f);
            const bool lit = (voiceMask >> i) & 1;
            g.setColour (lit ? juce::Colour (0xffffb347) : juce::Colour (0xff2a1d0e));
            g.fillRect (led);
        }
        g.setColour (midiLed > 0 ? juce::Colour (0xffff4040) : juce::Colour (0xff3a1010));
        g.fillEllipse (556.0f, 101.0f, 7.0f, 7.0f);
        g.setColour (on.withAlpha (0.5f));
        g.setFont (mono (8.0f, false));
        g.drawText ("MIDI", juce::Rectangle<int> (530, 100, 24, 9), juce::Justification::centredRight);
        // what the host sends: velocity in 128 steps or finer, and whether per-note data arrives
        g.drawText (juce::String (proc.fineVelocitySeen.load() ? "VEL FINE" : "VEL 7-BIT") + (proc.perNoteSeen.load() ? "  PER-NOTE" : ""),
                    juce::Rectangle<int> (440, 101, 92, 9), juce::Justification::centredLeft);
    }

private:
    SuperMatrixProcessor& proc;
};

// ===========================================================================
//  Librarian
// ===========================================================================
class SmxLibrarian : public juce::Component, private juce::ListBoxModel
{
public:
    explicit SmxLibrarian (SuperMatrixProcessor& p) : proc (p)
    {
        addAndMakeVisible (list);
        list.setModel (this);
        list.setRowHeight (19);
        list.setColour (juce::ListBox::backgroundColourId, col::vfdBg);
        list.setColour (juce::ListBox::outlineColourId, col::panelEdge);
        list.setOutlineThickness (1);

        for (auto* b : { &prevBank, &nextBank, &loadBtn, &saveBtn, &storeBtn, &renameBtn, &initBtn, &removeBtn })
            addAndMakeVisible (b);

        prevBank.onClick = [this] { proc.stepBank (-1); };
        nextBank.onClick = [this] { proc.stepBank (+1); };
        initBtn.onClick = [this] { proc.initPatch(); };
        removeBtn.onClick = [this]
        {
            if (proc.bank (proc.getCurrentBank()).kind == "IMPORT") proc.deleteBank (proc.getCurrentBank());
            else status ("FACTORY AND USER BANKS CANNOT BE REMOVED");
        };
        loadBtn.onClick = [this] { load(); };
        saveBtn.onClick = [this] { save(); };
        storeBtn.onClick = [this] { askName ("STORE PATCH", "Name for slot " + juce::String (proc.getCurrentPatchIndex()).paddedLeft ('0', 2)
                                                 + (proc.bank (proc.getCurrentBank()).kind == "FACTORY" ? " of the USER bank" : ""),
                                             [this] (juce::String n) { proc.storePatch (proc.getCurrentPatchIndex(), n); status ("STORED"); }); };
        renameBtn.onClick = [this] { askName ("RENAME", "New patch name", [this] (juce::String n) { proc.renameCurrent (n); }); };
    }

    void refresh()
    {
        list.updateContent();
        list.selectRow (proc.getCurrentPatchIndex(), true, true);
        list.repaint();
        repaint();
    }

    std::function<void (const juce::String&)> onStatus;

    void paint (juce::Graphics& g) override
    {
        const auto& b = proc.bank (proc.getCurrentBank());
        auto r = juce::Rectangle<int> (36, 26, getWidth() - 72, 24);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r.toFloat(), 3.0f, 1.0f);
        g.setColour (col::vfd);
        g.setFont (mono (13.0f));
        g.drawFittedText (b.name, r.reduced (4, 0), juce::Justification::centred, 1, 0.7f);

        g.setColour (col::silkDim);
        g.setFont (font (9.5f, true));
        g.drawText (juce::String (proc.getCurrentBank() + 1) + " / " + juce::String (proc.numBanks()) + "   " + b.kind + "   "
                        + juce::String ((int) b.patches.size()) + " PATCHES",
                    juce::Rectangle<int> (8, 54, getWidth() - 16, 14), juce::Justification::centred);

        g.setColour (col::silkDim.withAlpha (0.75f));
        g.setFont (font (9.0f, false));
        g.drawFittedText ("Loads Matrix-6 / 6R / 1000 and Matrix-12 / Xpander single patches and banks (.syx, .mid). "
                          "Patches convert to the Super Matrix engine on load.",
                          juce::Rectangle<int> (8, getHeight() - 42, getWidth() - 16, 36), juce::Justification::centredTop, 3);
    }

    void resized() override
    {
        prevBank.setBounds (6, 26, 28, 24);
        nextBank.setBounds (getWidth() - 34, 26, 28, 24);
        const int bottom = getHeight() - 46;
        const int bh = 26, gap = 4;
        const int bw = (getWidth() - 12 - gap) / 2;
        int y = bottom - 3 * bh - 2 * gap;
        list.setBounds (6, 72, getWidth() - 12, y - 78);
        loadBtn.setBounds (6, y, bw, bh);            saveBtn.setBounds (6 + bw + gap, y, bw, bh);   y += bh + gap;
        storeBtn.setBounds (6, y, bw, bh);           renameBtn.setBounds (6 + bw + gap, y, bw, bh); y += bh + gap;
        initBtn.setBounds (6, y, bw, bh);            removeBtn.setBounds (6 + bw + gap, y, bw, bh);
    }

    void load()
    {
        if (chooser != nullptr && chooser->bringToFront()) return;
        chooser = std::make_unique<nativepopups::OwnedFileChooser> ("Load Oberheim SysEx / MIDI / Super Matrix bank",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                       "*.syx;*.mid;*.midi;*.smxbank");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& fc)
                              {
                                  for (const auto& f : fc.getResults())
                                      status (proc.importFile (f));
                              });
    }

    void save()
    {
        const auto& b = proc.bank (proc.getCurrentBank());
        if (chooser != nullptr && chooser->bringToFront()) return;
        chooser = std::make_unique<nativepopups::OwnedFileChooser> ("Save bank",
                                                       juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                           .getChildFile (juce::File::createLegalFileName (b.name) + ".smxbank"),
                                                       "*.smxbank");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f == juce::File()) return;
                                  if (! f.hasFileExtension ("smxbank")) f = f.withFileExtension ("smxbank");
                                  status (proc.saveBank (proc.getCurrentBank(), f) ? "BANK SAVED" : "SAVE FAILED");
                              });
    }

private:
    void status (const juce::String& s) { if (onStatus) onStatus (s); }

    void askName (const juce::String& title, const juce::String& msg, std::function<void (juce::String)> done)
    {
        auto* w = new juce::AlertWindow (title, msg, juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.getPatchName(), "Name");
        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
        {
            if (r == 1) done (w->getTextEditorContents ("name"));
        }), true);
    }

    int getNumRows() override { return (int) proc.bank (proc.getCurrentBank()).patches.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        const auto& b = proc.bank (proc.getCurrentBank());
        if (row < 0 || row >= (int) b.patches.size()) return;
        const auto& p = b.patches[(size_t) row];
        if (selected)
        {
            g.setColour (col::vfd.withAlpha (0.16f));
            g.fillRect (0, 0, w, h);
            g.setColour (col::vfd);
            g.fillRect (0, 0, 3, h);
        }
        g.setFont (mono (12.5f, selected));
        g.setColour (selected ? col::vfd : col::vfd.withAlpha (0.45f));
        g.drawText (juce::String (row).paddedLeft ('0', 2), 8, 0, 24, h, juce::Justification::centredLeft);
        g.setColour (selected ? col::vfd : col::silk.withAlpha (0.85f));
        g.drawText (p.name, 34, 0, w - 80, h, juce::Justification::centredLeft, true);

        const auto tag = p.origin.startsWith ("XP") ? juce::String ("XP") : (p.origin.startsWith ("MATRIX") ? juce::String ("M6") : juce::String ("SM"));
        const auto tc = tag == "XP" ? col::vcf : (tag == "M6" ? col::dco : col::vca);
        g.setColour (tc.withAlpha (0.8f));
        g.setFont (mono (9.5f));
        g.drawText (tag, w - 30, 0, 24, h, juce::Justification::centred);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        proc.selectPatch (proc.getCurrentBank(), row);
    }

    SuperMatrixProcessor& proc;
    juce::ListBox list;
    PanelButton prevBank { "<" }, nextBank { ">" };
    PanelButton loadBtn { "LOAD SYX / MID", col::vfd }, saveBtn { "SAVE BANK", col::vfd },
                storeBtn { "STORE", col::vcf }, renameBtn { "RENAME" }, initBtn { "INIT PATCH" }, removeBtn { "REMOVE BANK" };
    std::unique_ptr<nativepopups::OwnedFileChooser> chooser;
};

// ===========================================================================
//  The whole instrument at its design size
// ===========================================================================
class SmxContent : public juce::Component
{
public:
    struct SectionInfo { juce::Rectangle<int> r; juce::String title; juce::Colour accent; };

    SmxContent (SuperMatrixProcessor& p, SuperMatrixEditor& ed)
        : proc (p), editor (ed), display (p), librarian (p),
          keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        auto& s = p.apvts;
        setSize (SuperMatrixEditor::kW, SuperMatrixEditor::kH);

        // ------------------------------------------------------------- rack
        addAndMakeVisible (display);
        display.setBounds (350, 16, 580, 118);
        buildKeypad();

        {
            const int y = 12, cw = 52;
            int x = 1166;
            knob ("master", "MASTER", col::master, x, y, cw, 70, true); x += cw + 2;
            knob ("univoices", "UNISON", col::master, x, y, cw, 70);   x += cw;
            knob ("unidetune", "U-DETUNE", col::master, x, y, cw, 70); x += cw;
            knob ("octave", "OCTAVE", col::master, x, y, cw, 70);      x += cw;
            knob ("bendrange", "BEND", col::master, x, y, cw, 70);     x += cw;
            knob ("analog", "ANALOG", col::master, x, y, cw, 70);      x += cw;
            knob ("drive", "CEM DRIVE", col::vcf, x, y, cw, 70);       x += cw;
            knob ("spread", "SPREAD", col::master, x, y, cw, 70);
            selector ("poly", col::master, 1170, 88, 96, 34, "VOICES");
            selector ("kbmode", col::master, 1272, 88, 124, 34, "KEY MODE");
            led ("pernote", "PER-NOTE", col::master, 1404, 90, 88, 28);
        }

        // -------------------------------------------------------- row 1
        const int r1 = 160, h1 = 160;
        for (int o = 0; o < 2; ++o)
        {
            const int x0 = o == 0 ? 10 : 332;
            const juce::String v = "v" + juce::String (o + 1);
            section ({ x0, r1, 318, h1 }, o == 0 ? "DCO 1" : "DCO 2", col::dco);
            int x = x0 + 6;
            knob (v + "freq", "FREQ", col::dco, x, r1 + 24, 60, 72);   x += 60;
            knob (v + "detune", "DETUNE", col::dco, x, r1 + 24, 60, 72); x += 60;
            knob (v + "shape", "SAW > TRI", col::dco, x, r1 + 24, 60, 72); x += 60;
            knob (v + "pw", "PULSE W", col::dco, x, r1 + 24, 60, 72);  x += 60;
            knob (v + "vol", "VOLUME", col::dco, x, r1 + 24, 60, 72);
            const char* ids1[] = { "wave", "pulse", "noise", "click" };
            const char* lb1[]  = { "WAVE", "PULSE", "NOISE", "CLICK" };
            const char* ids2[] = { "kbd", "lag", "bend", "vib" };
            const char* lb2[]  = { "KEYBD", "LAG", "LEVER 1", "VIBRATO" };
            for (int i = 0; i < 4; ++i)
            {
                led (v + ids1[i], lb1[i], col::dco, x0 + 8 + i * 76, r1 + 102, 72, 22);
                led (v + ids2[i], lb2[i], col::dco, x0 + 8 + i * 76, r1 + 128, 72, 22);
            }
        }

        // sync / FM
        {
            const int x0 = 654;
            section ({ x0, r1, 162, h1 }, "SYNC  FM", col::vca);
            radio ("sync", col::vca, 2, x0 + 6, r1 + 24, 150, 38);
            selector ("syncdir", col::vca, x0 + 6, r1 + 66, 150, 20);
            knob ("fmamt", "FM AMT", col::vca, x0 + 2, r1 + 88, 60, 70);
            radio ("fmroute", col::vca, 1, x0 + 64, r1 + 92, 92, 60);
        }

        // VCF
        {
            const int x0 = 820;
            section ({ x0, r1, 358, h1 }, "VCF  CEM3396 / XPANDER 15-MODE", col::vcf);
            knob ("cutoff", "FREQUENCY", col::vcf, x0 + 4, r1 + 22, 78, 92, true);
            knob ("res", "RESONANCE", col::vcf, x0 + 82, r1 + 30, 62, 76);
            radio ("fmode", col::vcf, 5, x0 + 148, r1 + 26, 204, 78);
            const char* ids[] = { "fkbd", "flag", "fbend", "fvib" };
            const char* lb[]  = { "KEYBD", "LAG", "LEVER 1", "VIBRATO" };
            for (int i = 0; i < 4; ++i)
                led (ids[i], lb[i], col::vcf, x0 + 8 + i * 87, r1 + 128, 83, 22);
        }

        // VCA / LAG
        {
            const int x0 = 1182;
            section ({ x0, r1, 176, h1 }, "VCA  LAG", col::vca);
            knob ("vca1", "VCA 1", col::vca, x0 + 2, r1 + 24, 57, 72);
            knob ("vca2", "VCA 2", col::vca, x0 + 59, r1 + 24, 57, 72);
            knob ("lagrate", "LAG RATE", col::vca, x0 + 116, r1 + 24, 57, 72);
            selector ("lagmode", col::vca, x0 + 6, r1 + 102, 164, 22);
            led ("legato", "LEGATO", col::vca, x0 + 6, r1 + 128, 80, 22);
        }

        // -------------------------------------------------------- row 2: envelopes
        const int r2 = 324, h2 = 146;
        for (int e = 0; e < pi::numEnvs; ++e)
        {
            const int x0 = 10 + juce::roundToInt ((float) e * 270.5f);
            const juce::String id = "e" + juce::String (e + 1);
            const char* names[] = { "ENV 1  VCF", "ENV 2  VCA", "ENV 3", "ENV 4  XP", "ENV 5  XP" };
            section ({ x0, r2, 266, h2 }, names[e], col::env);
            auto* graph = new EnvGraph (s, e, col::env);
            own (graph); graph->setBounds (x0 + 150, r2 + 3, 110, 15);
            envGraphs.push_back (graph);
            const char* f[] = { "dly", "atk", "dcy", "sus", "rel", "amp" };
            const char* l[] = { "DELAY", "ATTACK", "DECAY", "SUSTAIN", "RELEASE", "AMP" };
            for (int k = 0; k < 6; ++k)
                knob (id + f[k], l[k], col::env, x0 + 3 + k * 43, r2 + 22, 43, 66);
            int x = x0 + 5;
            selector (id + "trig", col::env, x, r2 + 104, 54, 20, "TRIG");      x += 56;
            led (id + "reset", "RESET", col::env, x, r2 + 115, 44, 20);           x += 46;
            selector (id + "mode", col::env, x, r2 + 104, 60, 20, "MODE");      x += 62;
            selector (id + "lfotrig", col::env, x, r2 + 104, 50, 20, "SOURCE"); x += 52;
            led (id + "gated", "GATE", col::env, x, r2 + 115, 44, 20);
        }

        // -------------------------------------------------------- row 3: LFOs + vibrato
        const int r3 = 474, h3 = 132;
        for (int l = 0; l < pi::numLfos; ++l)
        {
            const int x0 = 10 + juce::roundToInt ((float) l * 232.8f);
            const juce::String id = "l" + juce::String (l + 1);
            section ({ x0, r3, 228, h3 }, "LFO " + juce::String (l + 1) + (l >= 2 ? "  XP" : ""), col::lfo);
            knob (id + "spd", "SPEED", col::lfo, x0 + 3, r3 + 22, 48, 66);
            knob (id + "amp", "AMP", col::lfo, x0 + 51, r3 + 22, 48, 66);
            knob (id + "retrig", "RETRIG", col::lfo, x0 + 99, r3 + 22, 48, 66);
            auto* g = new LfoGraph (s, id + "wave", id + "amp", col::lfo);
            own (g); g->setBounds (x0 + 6, r3 + 94, 140, 32);
            lfoGraphs.push_back (g);
            selector (id + "wave", col::lfo, x0 + 152, r3 + 22, 70, 20);
            selector (id + "trig", col::lfo, x0 + 152, r3 + 46, 70, 20);
            selector (id + "src", col::lfo, x0 + 152, r3 + 70, 70, 20);
            led (id + "lag", "LAG", col::lfo, x0 + 152, r3 + 98, 70, 22);
        }
        {
            const int x0 = 1174;
            section ({ x0, r3, 184, h3 }, "VIBRATO", col::lfo);
            knob ("vibspd", "SPEED", col::lfo, x0 + 4, r3 + 22, 58, 66);
            knob ("vibamp", "AMOUNT", col::lfo, x0 + 62, r3 + 22, 58, 66);
            knob ("vibwheel", "MOD WHL", col::lfo, x0 + 120, r3 + 22, 58, 66);
            selector ("vibwave", col::lfo, x0 + 8, r3 + 100, 168, 22);
        }

        // -------------------------------------------------------- row 4
        const int r4 = 610, h4 = 366;
        // ramps
        section ({ 10, r4, 310, 128 }, "RAMPS", col::ramp);
        for (int k = 0; k < pi::numRamps; ++k)
        {
            const int x0 = 14 + k * 76;
            const juce::String id = "r" + juce::String (k + 1);
            knob (id + "rate", "RAMP " + juce::String (k + 1), col::ramp, x0 + 6, r4 + 22, 64, 70);
            selector (id + "trig", col::ramp, x0, r4 + 98, 74, 22);
        }
        // tracking generators
        section ({ 10, r4 + 132, 310, h4 - 132 }, "TRACKING GENERATORS", col::ramp);
        for (int k = 0; k < pi::numTracks; ++k)
        {
            const int y0 = r4 + 156 + k * 70;
            const juce::String id = "t" + juce::String (k + 1);
            selector (id + "src", col::ramp, 16, y0 + 12, 84, 22, "TRACK " + juce::String (k + 1) + " IN");
            auto* tc = new TrackCurve (s, k, col::ramp);
            own (tc); tc->setBounds (106, y0, 208, 64);
        }

        // fixed modulation paths
        section ({ 324, r4, 252, h4 }, "MATRIX-6 FIXED MODS", col::fixed);
        {
            const char* ids[] = { "fx_l1d1", "fx_l2pw1", "fx_l1d2", "fx_l2pw2", "fx_e1vcf", "fx_prvcf",
                                  "fx_velvca1", "fx_e2vca2", "fx_vele1", "fx_vele2", "fx_vele3", "fx_r1l1",
                                  "fx_r2l2", "fx_vellag", "fx_e3fm", "fx_prfm", "fx_prl1", "fx_kbl2" };
            const char* lb[] = { "L1>DCO1", "L2>PW1", "L1>DCO2", "L2>PW2", "E1>VCF", "PR>VCF",
                                 "VEL>VCA1", "E2>VCA2", "VEL>E1", "VEL>E2", "VEL>E3", "R1>L1",
                                 "R2>L2", "VEL>LAG", "E3>FM", "PR>FM", "PR>L1SPD", "KB>L2SPD" };
            for (int i = 0; i < 18; ++i)
                knob (ids[i], lb[i], col::fixed, 330 + (i % 3) * 80, r4 + 26 + (i / 3) * 56, 80, 56);
        }

        // modulation matrix
        section ({ 580, r4, 778, h4 }, "MODULATION MATRIX  20 PATHS", col::matrix);
        for (int m = 0; m < pi::numMods; ++m)
        {
            const int colX = 586 + (m / 10) * 386;
            const int y = r4 + 42 + (m % 10) * 32;
            const juce::String id = "m" + juce::String (m + 1);
            selector (id + "src", col::matrix, colX + 24, y, 112, 24);
            auto* bar = new AmountBar (s, id + "amt", col::matrix);
            own (bar); bar->setBounds (colX + 140, y, 120, 24);
            selector (id + "dst", col::matrix, colX + 264, y, 112, 24);
            rowLabels.push_back ({ colX, y, m + 1 });
        }

        // -------------------------------------------------------- librarian + keyboard
        // REF SYS (0.3.0): the output on a reference hi-fi system in a room; global, not part of a patch
        section ({ 1368, 160, 262, 118 }, "REF SYS  REFERENCE SYSTEM", col::master);
        led ("refon", "ON", col::master, 1374, 182, 46, 24);
        {
            int x = 1374, y = 206;
            const int cw = 62;
            knob ("refroom", "ROOM", col::master, x, y, cw, 70);  x += cw;
            knob ("refstage", "STAGE", col::master, x, y, cw, 70); x += cw;
            knob ("refwall", "WALL", col::master, x, y, cw, 70);   x += cw;
            knob ("refmix", "MIX", col::master, x, y, cw, 70);
        }
        section ({ 1368, 286, 262, 764 }, "LIBRARIAN", col::vfd);
        addAndMakeVisible (librarian);
        librarian.setBounds (1368, 304, 262, 744);
        librarian.onStatus = [this] (const juce::String& m) { editor.setStatus (m); };

        addAndMakeVisible (keyboard);
        keyboard.setBounds (10, 984, 1348, 66);
        keyboard.setKeyWidth (19.0f);
        keyboard.setLowestVisibleKey (24);
        keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe9e6df));
        keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff15171a));
        keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6a6760));
        keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::vfd.withAlpha (0.55f));
        keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::vfd.withAlpha (0.18f));
        keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));

        renderBackground();
    }

    void paint (juce::Graphics& g) override
    {
        g.drawImageAt (background, 0, 0);

        // matrix row numbers + headers (cheap, drawn live)
        g.setFont (mono (12.0f));
        for (const auto& rl : rowLabels)
        {
            g.setColour (col::matrix.withAlpha (0.8f));
            g.drawText (juce::String (rl.n).paddedLeft ('0', 2), rl.x, rl.y, 22, 24, juce::Justification::centred);
        }
    }

    void refreshGraphs()
    {
        for (auto* e : envGraphs) e->refresh();
        for (auto* l : lfoGraphs) l->refresh();
    }

    void typeDigit (int d)
    {
        display.typed << juce::String (d);
        display.typedTicks = 0;
        if (display.typed.length() >= 2)
        {
            const int n = display.typed.getIntValue();
            display.typed.clear();
            proc.selectPatch (proc.getCurrentBank(), n);
        }
        display.repaint();
    }

    SmxDisplay& getDisplay() { return display; }
    SmxLibrarian& getLibrarian() { return librarian; }

private:
    struct RowLabel { int x, y, n; };

    template <typename C> C* own (C* c) { owned.add (c); addAndMakeVisible (c); return c; }

    void section (juce::Rectangle<int> r, const juce::String& t, juce::Colour c) { sections.push_back ({ r, t, c }); }

    void knob (const juce::String& id, const juce::String& label, juce::Colour c, int x, int y, int w, int h, bool big = false)
    {
        own (new Knob (proc.apvts, id, label, c, big))->setBounds (x, y, w, h);
    }

    void led (const juce::String& id, const juce::String& label, juce::Colour c, int x, int y, int w, int h)
    {
        own (new LedButton (proc.apvts, id, label, c))->setBounds (x, y, w, h);
    }

    void selector (const juce::String& id, juce::Colour c, int x, int y, int w, int h, const juce::String& caption = {})
    {
        own (new Selector (proc.apvts, id, c, caption))->setBounds (x, caption.isNotEmpty() ? y - 0 : y, w, caption.isNotEmpty() ? h + 11 : h);
    }

    void radio (const juce::String& id, juce::Colour c, int cols, int x, int y, int w, int h)
    {
        own (new RadioGrid (proc.apvts, id, c, cols))->setBounds (x, y, w, h);
    }

    void buildKeypad()
    {
        const int x0 = 944, y0 = 18, bw = 40, bh = 28, gap = 2;
        for (int d = 0; d < 10; ++d)
        {
            auto* b = own (new PanelButton (juce::String (d), col::vfd, true));
            b->setBounds (x0 + (d % 5) * (bw + gap), y0 + (d / 5) * (bh + 4), bw, bh);
            b->onClick = [this, d] { typeDigit (d); };
        }
        const int y2 = y0 + 2 * (bh + 4) + 2;
        auto* bankB = own (new PanelButton ("BANK", col::vfd, true));
        bankB->setBounds (x0, y2, bw, bh);
        bankB->onClick = [this] { proc.stepBank (+1); };
        auto* prev = own (new PanelButton ("<", col::vfd, true));
        prev->setBounds (x0 + 1 * (bw + gap), y2, bw, bh);
        prev->onClick = [this] { proc.stepPatch (-1); };
        auto* next = own (new PanelButton (">", col::vfd, true));
        next->setBounds (x0 + 2 * (bw + gap), y2, bw, bh);
        next->onClick = [this] { proc.stepPatch (+1); };
        auto* store = own (new PanelButton ("STORE", col::vcf, true));
        store->setBounds (x0 + 3 * (bw + gap), y2, bw, bh);
        store->onClick = [this] { proc.storePatch (proc.getCurrentPatchIndex(), {}); editor.setStatus ("STORED TO " + proc.bank (proc.getCurrentBank()).name); };
        auto* load = own (new PanelButton ("LOAD", col::vfd, true));
        load->setBounds (x0 + 4 * (bw + gap), y2, bw, bh);
        load->onClick = [this] { librarian.load(); };
    }

    // Static faceplate art rendered once.
    void renderBackground()
    {
        background = juce::Image (juce::Image::ARGB, getWidth(), getHeight(), true);
        juce::Graphics g (background);
        const int W = getWidth(), H = getHeight();

        // chassis
        g.fillAll (col::bg);
        juce::Random rnd (42);
        for (int y = 150; y < H; y += 2)
        {
            g.setColour (juce::Colours::white.withAlpha (0.006f + rnd.nextFloat() * 0.01f));
            g.drawHorizontalLine (y, 0.0f, (float) W);
        }

        // ---- rack strip
        juce::ColourGradient rack (juce::Colour (0xff23272d), 0.0f, 0.0f, juce::Colour (0xff121417), 0.0f, 150.0f, false);
        g.setGradientFill (rack);
        g.fillRect (0, 0, W, 150);
        for (int y = 2; y < 148; y += 1)
        {
            g.setColour (juce::Colours::white.withAlpha (0.008f + rnd.nextFloat() * 0.018f));
            g.drawHorizontalLine (y, 30.0f, (float) W - 30.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawHorizontalLine (1, 0.0f, (float) W);
        g.setColour (juce::Colours::black);
        g.fillRect (0, 148, W, 4);

        // rack ears + screws
        for (int side = 0; side < 2; ++side)
        {
            const int ex = side == 0 ? 0 : W - 30;
            juce::ColourGradient ear (juce::Colour (0xff2b3037), (float) ex, 0.0f, juce::Colour (0xff15181b), (float) ex + 30.0f, 0.0f, false);
            g.setGradientFill (ear);
            g.fillRect (ex, 0, 30, 150);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawVerticalLine (side == 0 ? 30 : W - 31, 0.0f, 150.0f);
            for (int sy : { 26, 124 })
            {
                const float cx = (float) ex + 15.0f, cy = (float) sy;
                g.setColour (juce::Colours::black.withAlpha (0.7f));
                g.fillRoundedRectangle (cx - 6.0f, cy - 9.0f, 12.0f, 18.0f, 6.0f);
                juce::ColourGradient sc (juce::Colour (0xffb9c0c8), cx - 4.0f, cy - 4.0f, juce::Colour (0xff4a5058), cx + 4.0f, cy + 4.0f, false);
                g.setGradientFill (sc);
                g.fillEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
                g.setColour (juce::Colour (0xff2a2e33));
                g.drawLine (cx - 3.5f, cy, cx + 3.5f, cy, 1.6f);
                g.drawLine (cx, cy - 3.5f, cx, cy + 3.5f, 1.6f);
            }
        }

        // logo
        {
            const juce::Colour stripes[] = { col::env, col::vca, col::dco, col::vcf };
            for (int i = 0; i < 4; ++i)
            {
                g.setColour (stripes[i]);
                g.fillRect (44, 34 + i * 7, 150 - i * 22, 3);
            }
            // SUPER (bold) + MATRIX, squeezed together if needed so both fit the 300 px before the display
            auto superF = font (40.0f, true).withHorizontalScale (1.12f);
            auto matrixF = font (40.0f, false).withHorizontalScale (1.12f).withExtraKerningFactor (0.08f);
            const float w1 = juce::GlyphArrangement::getStringWidth (superF, "SUPER");
            const float w2 = juce::GlyphArrangement::getStringWidth (matrixF, "MATRIX");
            const float squeeze = juce::jmin (1.0f, 296.0f / (w1 + 4.0f + w2));
            superF = superF.withHorizontalScale (1.12f * squeeze);
            matrixF = matrixF.withHorizontalScale (1.12f * squeeze);
            const int superW = (int) std::ceil (w1 * squeeze) + 4;
            g.setColour (col::silk);
            g.setFont (superF);
            g.drawText ("SUPER", 44, 56, superW, 40, juce::Justification::centredLeft, false);
            g.setColour (col::silk.withAlpha (0.92f));
            g.setFont (matrixF);
            g.drawText ("MATRIX", 44 + superW, 56, 300 - superW + 2, 40, juce::Justification::centredLeft, false);
            g.setColour (col::silkDim);
            g.setFont (font (9.5f, true).withExtraKerningFactor (0.12f));
            g.drawText ("MATRIX-6  1000  12  XPANDER  -  32 VOICE", 44, 100, 300, 14, juce::Justification::centredLeft);
            g.drawText ("PROGRAMMABLE ANALOG SYNTHESIZER", 44, 114, 300, 14, juce::Justification::centredLeft);
        }

        // keypad + globals captions
        g.setColour (col::silkDim);
        g.setFont (font (9.0f, true).withExtraKerningFactor (0.1f));
        g.drawText ("PATCH SELECT", 944, 4, 208, 12, juce::Justification::centred);
        g.setColour (col::panelEdge);
        g.drawVerticalLine (938, 14.0f, 136.0f);
        g.drawVerticalLine (1158, 14.0f, 136.0f);

        // ---- section panels
        for (const auto& s : sections)
        {
            const auto r = s.r.toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 5.0f);
            juce::ColourGradient pg (juce::Colour (0xff1e2227), r.getX(), r.getY(), juce::Colour (0xff15171b), r.getX(), r.getBottom(), false);
            g.setGradientFill (pg);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (col::panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);

            auto band = r.withHeight (19.0f).reduced (1.0f, 1.0f);
            g.setColour (s.accent.withAlpha (0.10f));
            g.fillRoundedRectangle (band, 4.0f);
            g.setColour (s.accent);
            g.fillRect (r.getX() + 8.0f, r.getY() + 6.0f, 3.0f, 8.0f);
            g.setColour (s.accent.withAlpha (0.55f));
            g.drawHorizontalLine ((int) r.getY() + 19, r.getX() + 6.0f, r.getRight() - 6.0f);
            g.setColour (col::silk);
            g.setFont (font (10.5f, true).withExtraKerningFactor (0.12f));
            g.drawText (s.title, (int) r.getX() + 16, (int) r.getY() + 2, (int) r.getWidth() - 20, 16, juce::Justification::centredLeft);
        }

        // matrix headers
        g.setColour (col::silkDim);
        g.setFont (font (9.0f, true).withExtraKerningFactor (0.1f));
        for (int c = 0; c < 2; ++c)
        {
            const int x = 586 + c * 386;
            g.drawText ("SOURCE", x + 24, 610 + 24, 112, 12, juce::Justification::centred);
            g.drawText ("AMOUNT", x + 140, 610 + 24, 120, 12, juce::Justification::centred);
            g.drawText ("DESTINATION", x + 264, 610 + 24, 112, 12, juce::Justification::centred);
        }
        g.setColour (col::matrix.withAlpha (0.25f));
        g.drawVerticalLine (580 + 389, 640.0f, 966.0f);

    }

    SuperMatrixProcessor& proc;
    SuperMatrixEditor& editor;
    SmxDisplay display;
    SmxLibrarian librarian;
    juce::MidiKeyboardComponent keyboard;
    juce::OwnedArray<juce::Component> owned;
    std::vector<SectionInfo> sections;
    std::vector<RowLabel> rowLabels;
    std::vector<EnvGraph*> envGraphs;
    std::vector<LfoGraph*> lfoGraphs;
    juce::Image background;
};

// ===========================================================================
//  Editor
// ===========================================================================
SuperMatrixEditor::SuperMatrixEditor (SuperMatrixProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<SmxContent> (p, *this);
    addAndMakeVisible (*content);

    constrainer.setFixedAspectRatio ((double) kW / (double) kH);
    constrainer.setSizeLimits (kW / 2, kH / 2, kW * 2, kH * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (juce::roundToInt (kW * 0.82), juce::roundToInt (kH * 0.82));

    proc.addChangeListener (this);
    content->getLibrarian().refresh();
    setWantsKeyboardFocus (false);
    startTimerHz (30);
}

SuperMatrixEditor::~SuperMatrixEditor()
{
    stopTimer();
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void SuperMatrixEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
}

void SuperMatrixEditor::resized()
{
    const float scale = (float) getWidth() / (float) kW;
    content->setTransform (juce::AffineTransform::scale (scale));
    content->setBounds (0, 0, kW, kH);
}

void SuperMatrixEditor::showReadout (const juce::String& name, const juce::String& value)
{
    auto& d = content->getDisplay();
    d.readName = name;
    d.readValue = value;
    d.repaint();
}

void SuperMatrixEditor::clearReadout()
{
    auto& d = content->getDisplay();
    d.readName.clear();
    d.readValue.clear();
    d.repaint();
}

void SuperMatrixEditor::userEdited()
{
    proc.markEdited();
}

void SuperMatrixEditor::setStatus (const juce::String& s)
{
    auto& d = content->getDisplay();
    d.status = s;
    d.statusTicks = 120;
    d.readName.clear();
    d.repaint();
}

bool SuperMatrixEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const auto e = juce::File (f).getFileExtension().toLowerCase();
        if (e == ".syx" || e == ".mid" || e == ".midi" || e == ".smxbank") return true;
    }
    return false;
}

void SuperMatrixEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        setStatus (proc.importFile (juce::File (f)));
}

void SuperMatrixEditor::timerCallback()
{
    auto& d = content->getDisplay();

    // scope: find a rising zero crossing for a stable trace
    const int pos = proc.engine.scopePos.load();
    const auto& buf = proc.engine.scope;
    int start = (pos - 600 + kScopeSize) % kScopeSize;
    for (int i = 0; i < 300; ++i)
    {
        const int a = (start + i) % kScopeSize, b = (a + 1) % kScopeSize;
        if (buf[(size_t) a] <= 0.0f && buf[(size_t) b] > 0.0f) { start = b; break; }
    }
    for (size_t i = 0; i < d.scopeLine.size(); ++i)
        d.scopeLine[i] = buf[(size_t) ((start + (int) i * 2) % kScopeSize)];

    d.voiceMask = proc.engine.activeMask.load();
    const int act = proc.midiActivity.load();
    if (act > 0) proc.midiActivity.store (act - 1);
    d.midiLed = act;
    if (d.statusTicks > 0) --d.statusTicks;
    if (d.typed.isNotEmpty() && ++d.typedTicks > 90) d.typed.clear();
    d.repaint();

    content->refreshGraphs();
}

void SuperMatrixEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    content->getLibrarian().refresh();
    content->getDisplay().repaint();
}

#pragma once

// ============================================================================
//  Super Matrix - panel widgets
//  Knurled knobs with value arcs, LED buttons, VFD selectors, radio grids,
//  bipolar mod-amount bars, envelope / tracking graphs, 7-segment digits.
// ============================================================================

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../SmxParams.h"

namespace smx::ui
{
// ---------------------------------------------------------------------------
//  Palette
// ---------------------------------------------------------------------------
namespace col
{
const juce::Colour bg        { 0xff0d0f12 };
const juce::Colour plate     { 0xff1a1d22 };
const juce::Colour plateHi   { 0xff252a31 };
const juce::Colour panel     { 0xff17191d };
const juce::Colour panelEdge { 0xff2e343d };
const juce::Colour silk      { 0xffdfe4ea };
const juce::Colour silkDim   { 0xff8a94a1 };
const juce::Colour vfdBg     { 0xff030c0b };
const juce::Colour vfd       { 0xff42ffd2 };
const juce::Colour vfdDim    { 0xff0f3b33 };

const juce::Colour dco    { 0xfff2a33a };
const juce::Colour vcf    { 0xffff4f52 };
const juce::Colour vca    { 0xff2fd1bd };
const juce::Colour env    { 0xff4a95ff };
const juce::Colour lfo    { 0xff6ade5c };
const juce::Colour ramp   { 0xffb57bff };
const juce::Colour fixed  { 0xffeccb4a };
const juce::Colour matrix { 0xffff57ad };
const juce::Colour master { 0xffcfd7e0 };
}

inline juce::Font font (float size, bool bold = false)
{
    auto f = juce::Font (juce::FontOptions (size));
    return bold ? f.boldened() : f;
}

inline juce::Font mono (float size, bool bold = true)
{
    auto f = juce::Font (juce::FontOptions ("Consolas", size, bold ? juce::Font::bold : juce::Font::plain));
    return f;
}

// Implemented by the editor: the VFD shows whatever the mouse is touching.
struct Host
{
    virtual ~Host() = default;
    virtual void showReadout (const juce::String& name, const juce::String& value) = 0;
    virtual void clearReadout() = 0;
    virtual void userEdited() = 0;
};

inline Host* findHost (juce::Component* c) { return c ? c->findParentComponentOfClass<Host>() : nullptr; }

// ---------------------------------------------------------------------------
//  Look and feel: knobs, bars, popup menus
// ---------------------------------------------------------------------------
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff111418));
        setColour (juce::PopupMenu::textColourId, col::silk);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff24404a));
        setColour (juce::PopupMenu::highlightedTextColourId, col::vfd);
        setColour (juce::ListBox::backgroundColourId, col::vfdBg);
        setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff2d4b47));
        setColour (juce::TextEditor::backgroundColourId, col::vfdBg);
        setColour (juce::TextEditor::textColourId, col::vfd);
        setColour (juce::TextEditor::outlineColourId, col::panelEdge);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff15181c));
        setColour (juce::AlertWindow::textColourId, col::silk);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2f37));
        setColour (juce::TextButton::textColourOffId, col::silk);
    }

    juce::Font getPopupMenuFont() override { return mono (14.0f, false); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float a0, float a1, juce::Slider& s) override
    {
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float size = (float) juce::jmin (w, h);
        const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
        const float rOuter = size * 0.5f - 1.0f;
        const float rArc = rOuter - 1.5f;
        const float rKnob = rOuter * 0.70f;
        const float ang = a0 + pos * (a1 - a0);

        // scale ticks
        g.setColour (col::silkDim.withAlpha (0.35f));
        for (int i = 0; i <= 10; ++i)
        {
            const float t = a0 + (a1 - a0) * (float) i / 10.0f;
            const auto p1 = c.getPointOnCircumference (rOuter, t);
            const auto p2 = c.getPointOnCircumference (rOuter - (i % 5 == 0 ? 3.5f : 2.0f), t);
            g.drawLine ({ p1, p2 }, 1.0f);
        }

        // track + value arc
        juce::Path track;
        track.addCentredArc (c.x, c.y, rArc - 3.0f, rArc - 3.0f, 0.0f, a0, a1, true);
        g.setColour (juce::Colour (0xff0a0b0d));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float from = bipolar ? (a0 + a1) * 0.5f : a0;
        if (std::abs (ang - from) > 0.01f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, rArc - 3.0f, rArc - 3.0f, 0.0f, juce::jmin (from, ang), juce::jmax (from, ang), true);
            g.setColour (accent.withAlpha (0.25f));
            g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent);
            g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // knob body: skirt, knurled cap, highlight
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (c.x - rKnob + 1.0f, c.y - rKnob + 2.5f, rKnob * 2.0f, rKnob * 2.0f);

        juce::ColourGradient body (juce::Colour (0xff4a515b), c.x - rKnob * 0.6f, c.y - rKnob,
                                   juce::Colour (0xff101317), c.x + rKnob * 0.5f, c.y + rKnob, true);
        g.setGradientFill (body);
        g.fillEllipse (c.x - rKnob, c.y - rKnob, rKnob * 2.0f, rKnob * 2.0f);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        const int knurls = 28;
        for (int i = 0; i < knurls; ++i)
        {
            const float t = juce::MathConstants<float>::twoPi * (float) i / (float) knurls;
            g.drawLine ({ c.getPointOnCircumference (rKnob - 0.5f, t), c.getPointOnCircumference (rKnob * 0.82f, t) }, 1.0f);
        }

        const float rCap = rKnob * 0.74f;
        juce::ColourGradient cap (juce::Colour (0xff3b4149), c.x, c.y - rCap,
                                  juce::Colour (0xff181b20), c.x, c.y + rCap, false);
        g.setGradientFill (cap);
        g.fillEllipse (c.x - rCap, c.y - rCap, rCap * 2.0f, rCap * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawEllipse (c.x - rCap, c.y - rCap, rCap * 2.0f, rCap * 2.0f, 1.0f);

        // pointer
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.drawLine ({ c.getPointOnCircumference (rCap * 0.25f, ang), c.getPointOnCircumference (rKnob - 1.0f, ang) }, 2.0f);
        g.setColour (accent.withAlpha (0.9f));
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (c.getPointOnCircumference (rKnob + 2.5f, ang)));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto accent = s.findColour (juce::Slider::trackColourId);
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f, 3.0f);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 2.0f, 1.0f);

        const float mid = r.getCentreX();
        const float px = juce::jlimit (r.getX(), r.getRight(), pos);
        auto fill = juce::Rectangle<float> (juce::jmin (mid, px), r.getY() + 2.0f, std::abs (px - mid), r.getHeight() - 4.0f);
        g.setColour (accent.withAlpha (0.85f));
        g.fillRect (fill);
        g.setColour (col::silkDim.withAlpha (0.5f));
        g.drawVerticalLine ((int) mid, r.getY() + 1.0f, r.getBottom() - 1.0f);

        const int v = juce::roundToInt (s.getValue());
        g.setColour (v == 0 ? col::silkDim : col::silk);
        g.setFont (mono (12.0f));
        g.drawText ((v > 0 ? "+" : "") + juce::String (v), r.toNearestInt(), juce::Justification::centred);
    }
};

// ---------------------------------------------------------------------------
//  Knob: rotary + silkscreen label + live value
// ---------------------------------------------------------------------------
// REF SYS and PER-NOTE are not part of a patch: turning them does not mark the patch edited.
inline bool isGlobalParam (const juce::AudioProcessorParameter* p)
{
    auto* wid = dynamic_cast<const juce::AudioProcessorParameterWithID*> (p);
    return wid != nullptr && (wid->paramID.startsWith ("ref") || wid->paramID == "pernote");
}

class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label,
          juce::Colour accent, bool big = false)
        : param (s.getParameter (id)), text (label), isBig (big)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setMouseDragSensitivity (big ? 260 : 200);
        slider.setVelocityBasedMode (false);
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            slider.getProperties().set ("bipolar", rp->getNormalisableRange().start < 0.0f);
        slider.addListener (this);
        slider.addMouseListener (this, false);
        addAndMakeVisible (slider);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
        slider.setDoubleClickReturnValue (true, defaultOf (s, id));
    }

    ~Knob() override { slider.removeListener (this); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::silk);
        g.setFont (font (isBig ? 11.5f : 10.0f, true));
        g.drawText (text, getLocalBounds().removeFromTop (13), juce::Justification::centred, false);

        g.setColour (hovered ? col::vfd : col::silkDim);
        g.setFont (mono (isBig ? 11.5f : 10.5f, false));
        auto v = param ? param->getCurrentValueAsText() : juce::String();
        const int sp = v.indexOf ("  ");
        if (sp > 0) v = v.substring (sp + 2);          // the knob shows the physical unit; the VFD shows both
        g.drawText (v, getLocalBounds().removeFromBottom (13), juce::Justification::centred, false);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        r.removeFromTop (13);
        r.removeFromBottom (13);
        slider.setBounds (r);
    }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; readout(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hovered = false; repaint(); if (auto* h = findHost (this)) h->clearReadout(); }

    juce::Slider slider;

private:
    static double defaultOf (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (s.getParameter (id)))
            return (double) p->convertFrom0to1 (p->getDefaultValue());
        return 0.0;
    }

    void readout()
    {
        if (auto* h = findHost (this); h && param)
            h->showReadout (param->getName (40), param->getCurrentValueAsText());
    }

    void sliderValueChanged (juce::Slider*) override { repaint(); if (hovered || slider.isMouseButtonDown()) readout(); }
    void sliderDragStarted (juce::Slider*) override  { if (auto* h = findHost (this); h && ! isGlobalParam (param)) h->userEdited(); }

    juce::AudioProcessorParameter* param = nullptr;
    juce::String text;
    bool isBig = false, hovered = false;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

// ---------------------------------------------------------------------------
//  LED push button for bool parameters
// ---------------------------------------------------------------------------
class LedButton : public juce::Button
{
public:
    LedButton (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label, juce::Colour accent)
        : juce::Button (label), colour (accent), param (s.getParameter (id))
    {
        setClickingTogglesState (true);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
        onClick = [this] { if (auto* h = findHost (this)) { if (! isGlobalParam (param)) h->userEdited(); readout(); } };
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        juce::ColourGradient grad (juce::Colour (0xff2d323a), r.getX(), r.getY(), juce::Colour (0xff1a1d22), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (down ? colour : (over ? col::silkDim : juce::Colour (0xff3a414b)));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        const bool on = getToggleState();
        auto led = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ r.getX() + 8.0f, r.getCentreY() });
        if (on)
        {
            g.setColour (colour.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (on ? colour : juce::Colour (0xff3a2f2f).interpolatedWith (colour, 0.12f));
        g.fillEllipse (led);

        g.setColour (on ? col::silk : col::silkDim);
        g.setFont (font (9.5f, true));
        g.drawText (getButtonText(), r.withTrimmedLeft (14.0f).toNearestInt(), juce::Justification::centred, false);
    }

    void mouseEnter (const juce::MouseEvent& e) override { juce::Button::mouseEnter (e); readout(); }
    void mouseExit (const juce::MouseEvent& e) override  { juce::Button::mouseExit (e); if (auto* h = findHost (this)) h->clearReadout(); }

private:
    void readout()
    {
        if (auto* h = findHost (this); h && param)
            h->showReadout (param->getName (40), getToggleState() ? "ON" : "OFF");
    }

    juce::Colour colour;
    juce::AudioProcessorParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
};

// ---------------------------------------------------------------------------
//  Choice parameter base (ParameterAttachment)
// ---------------------------------------------------------------------------
class ChoiceControl : public juce::Component
{
public:
    ChoiceControl (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::Colour accent)
        : colour (accent)
    {
        choice = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id));
        jassert (choice != nullptr);
        if (choice)
        {
            names = choice->choices;
            attach = std::make_unique<juce::ParameterAttachment> (*choice, [this] (float v)
            {
                index = juce::roundToInt (v);
                repaint();
                onIndexChanged();
            });
            attach->sendInitialUpdate();
        }
    }

    int getIndex() const { return index; }

    void setIndex (int i)
    {
        i = (i % names.size() + names.size()) % names.size();
        if (attach) attach->setValueAsCompleteGesture ((float) i);
        if (auto* h = findHost (this)) { h->userEdited(); readout(); }
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; readout(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); if (auto* h = findHost (this)) h->clearReadout(); }

protected:
    virtual void onIndexChanged() {}

    void readout()
    {
        if (auto* h = findHost (this); h && choice)
            h->showReadout (choice->getName (40), names[index]);
    }

    void showMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < names.size(); ++i)
            m.addItem (i + 1, names[i], true, i == index);
        juce::Component::SafePointer<ChoiceControl> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                         [safe] (int r) { if (safe && r > 0) safe->setIndex (r - 1); });
    }

    juce::Colour colour;
    juce::AudioParameterChoice* choice = nullptr;
    juce::StringArray names;
    int index = 0;
    bool hover = false;
    std::unique_ptr<juce::ParameterAttachment> attach;
};

// VFD selector: click = next, right-click / ctrl-click = full list, wheel = step
class Selector : public ChoiceControl
{
public:
    Selector (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::Colour accent, juce::String caption = {})
        : ChoiceControl (s, id, accent), label (std::move (caption)) {}

    std::function<juce::String (int)> textFor;   // optional custom text

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (label.isNotEmpty())
        {
            g.setColour (col::silkDim);
            g.setFont (font (9.0f, true));
            g.drawText (label, r.removeFromTop (11.0f).toNearestInt(), juce::Justification::centredLeft, false);
        }
        r = r.reduced (0.5f);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r, 2.5f);
        g.setColour (hover ? colour.withAlpha (0.8f) : col::panelEdge);
        g.drawRoundedRectangle (r, 2.5f, 1.0f);

        const bool off = index == 0 && (names[0] == "OFF");
        const auto t = textFor ? textFor (index) : names[index];
        g.setColour (off ? col::vfdDim.brighter (0.4f) : colour.interpolatedWith (col::vfd, 0.35f));
        g.setFont (mono (juce::jlimit (10.0f, 13.0f, r.getHeight() * 0.62f)));
        g.drawFittedText (t, r.reduced (9.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);

        g.setColour (col::silkDim.withAlpha (hover ? 0.9f : 0.4f));
        auto tri = [&g] (float x, float y, bool right)
        {
            juce::Path p;
            if (right) p.addTriangle (x, y - 3.0f, x, y + 3.0f, x + 4.0f, y);
            else       p.addTriangle (x + 4.0f, y - 3.0f, x + 4.0f, y + 3.0f, x, y);
            g.fillPath (p);
        };
        tri (r.getX() + 3.0f, r.getCentreY(), false);
        tri (r.getRight() - 7.0f, r.getCentreY(), true);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() || e.mods.isCtrlDown()) { showMenu(); return; }
        setIndex (e.x < getWidth() / 3 ? index - 1 : index + 1);
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (std::abs (w.deltaY) > 0.0f) setIndex (index + (w.deltaY < 0 ? 1 : -1));
    }

private:
    juce::String label;
};

// Grid of radio cells, e.g. the 15 Xpander filter modes, all visible at once
class RadioGrid : public ChoiceControl
{
public:
    RadioGrid (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::Colour accent, int columns,
               juce::StringArray shortNames = {})
        : ChoiceControl (s, id, accent), cols (columns), labels (shortNames.isEmpty() ? names : shortNames) {}

    void paint (juce::Graphics& g) override
    {
        const int n = names.size();
        const int rows = (n + cols - 1) / cols;
        const float cw = (float) getWidth() / (float) cols, ch = (float) getHeight() / (float) rows;
        for (int i = 0; i < n; ++i)
        {
            auto cell = juce::Rectangle<float> ((float) (i % cols) * cw, (float) (i / cols) * ch, cw, ch).reduced (1.5f);
            const bool on = i == index;
            if (on)
            {
                g.setColour (colour.withAlpha (0.22f));
                g.fillRoundedRectangle (cell.expanded (1.0f), 3.0f);
                g.setColour (colour.withAlpha (0.85f));
                g.fillRoundedRectangle (cell, 2.5f);
            }
            else
            {
                g.setColour (juce::Colour (0xff22262c));
                g.fillRoundedRectangle (cell, 2.5f);
                g.setColour (juce::Colour (0xff353b44));
                g.drawRoundedRectangle (cell, 2.5f, 1.0f);
            }
            g.setColour (on ? juce::Colours::black : col::silkDim);
            g.setFont (font (juce::jlimit (8.0f, 10.5f, ch * 0.5f), true));
            g.drawFittedText (labels[i], cell.toNearestInt(), juce::Justification::centred, 1, 0.6f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = names.size();
        const int rows = (n + cols - 1) / cols;
        const int c = juce::jlimit (0, cols - 1, e.x * cols / juce::jmax (1, getWidth()));
        const int r = juce::jlimit (0, rows - 1, e.y * rows / juce::jmax (1, getHeight()));
        const int i = r * cols + c;
        if (i < n) setIndex (i);
    }

private:
    int cols;
    juce::StringArray labels;
};

// ---------------------------------------------------------------------------
//  Bipolar amount bar (matrix slots)
// ---------------------------------------------------------------------------
class AmountBar : public juce::Slider
{
public:
    AmountBar (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::Colour accent)
        : param (s.getParameter (id))
    {
        setSliderStyle (juce::Slider::LinearBar);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setColour (juce::Slider::trackColourId, accent);
        setMouseDragSensitivity (160);
        setDoubleClickReturnValue (true, 0.0);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, *this);
        onDragStart = [this] { if (auto* h = findHost (this)) h->userEdited(); };
        onValueChange = [this] { if (isMouseOverOrDragging()) readout(); };
    }

    void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); readout(); }
    void mouseExit (const juce::MouseEvent& e) override  { juce::Slider::mouseExit (e); if (auto* h = findHost (this)) h->clearReadout(); }

private:
    void readout()
    {
        if (auto* h = findHost (this); h && param)
            h->showReadout (param->getName (40), param->getCurrentValueAsText());
    }

    juce::AudioProcessorParameter* param = nullptr;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

// ---------------------------------------------------------------------------
//  Tracking generator: 5 draggable points
// ---------------------------------------------------------------------------
class TrackCurve : public juce::Component
{
public:
    TrackCurve (juce::AudioProcessorValueTreeState& s, int trackIndex, juce::Colour accent) : colour (accent)
    {
        for (int k = 0; k < 5; ++k)
        {
            const auto id = "t" + juce::String (trackIndex + 1) + "p" + juce::String (k + 1);
            if (auto* p = s.getParameter (id))
            {
                params[k] = p;
                attach[k] = std::make_unique<juce::ParameterAttachment> (*p, [this, k] (float v) { pts[k] = v; repaint(); });
                attach[k]->sendInitialUpdate();
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);

        g.setColour (col::vfdDim);
        for (int i = 1; i < 4; ++i)
            g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / 4.0f), r.getY() + 2.0f, r.getBottom() - 2.0f);
        g.drawLine (r.getX(), r.getBottom() - 3.0f, r.getRight(), r.getY() + 3.0f, 1.0f);   // linear reference

        juce::Path p;
        for (int k = 0; k < 5; ++k)
        {
            const auto pt = pointPos (k, r);
            if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (colour.withAlpha (0.3f));
        g.strokePath (p, juce::PathStrokeType (4.0f));
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f));
        for (int k = 0; k < 5; ++k)
        {
            g.setColour (k == dragging ? col::silk : colour);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (pointPos (k, r)));
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        dragging = juce::jlimit (0, 4, juce::roundToInt ((e.position.x - r.getX()) / r.getWidth() * 4.0f));
        if (attach[dragging]) attach[dragging]->beginGesture();
        if (auto* h = findHost (this)) h->userEdited();
        mouseDrag (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging < 0 || ! attach[dragging]) return;
        auto r = getLocalBounds().toFloat().reduced (5.0f);
        const float v = juce::jlimit (0.0f, 63.0f, std::round ((r.getBottom() - e.position.y) / r.getHeight() * 63.0f));
        attach[dragging]->setValueAsPartOfGesture (v);
        if (auto* h = findHost (this))
            h->showReadout ("TRACK POINT " + juce::String (dragging + 1), juce::String ((int) v));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0 && attach[dragging]) attach[dragging]->endGesture();
        dragging = -1;
        repaint();
    }

private:
    juce::Point<float> pointPos (int k, juce::Rectangle<float> r) const
    {
        r = r.reduced (5.0f);
        return { r.getX() + r.getWidth() * (float) k / 4.0f, r.getBottom() - r.getHeight() * pts[k] / 63.0f };
    }

    juce::Colour colour;
    juce::AudioProcessorParameter* params[5] {};
    std::unique_ptr<juce::ParameterAttachment> attach[5];
    float pts[5] {};
    int dragging = -1;
};

// ---------------------------------------------------------------------------
//  Envelope shape preview (DADSR)
// ---------------------------------------------------------------------------
class EnvGraph : public juce::Component
{
public:
    EnvGraph (juce::AudioProcessorValueTreeState& s, int envIndex, juce::Colour accent) : colour (accent)
    {
        const juce::String p = "e" + juce::String (envIndex + 1);
        for (auto* id : { "dly", "atk", "dcy", "sus", "rel", "amp" })
            vals.push_back (s.getRawParameterValue (p + id));
        last.resize (vals.size(), -1.0f);
        setInterceptsMouseClicks (false, false);
    }

    void refresh()
    {
        bool changed = false;
        for (size_t i = 0; i < vals.size(); ++i)
            if (vals[i] && vals[i]->load() != last[i]) { last[i] = vals[i]->load(); changed = true; }
        if (changed) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (col::vfdBg);
        g.fillRoundedRectangle (r, 2.0f);
        r = r.reduced (3.0f, 3.0f);

        auto seg = [] (float u) { return std::log (1.0f + envSeconds (u) * 40.0f); };
        const float d = last[0] < 0.5f ? 0.0f : seg (last[0]), a = seg (last[1]), dc = seg (last[2]), rl = seg (last[4]);
        const float hold = 0.6f;
        const float total = juce::jmax (0.001f, d + a + dc + hold + rl);
        const float sx = r.getWidth() / total;
        const float amp = juce::jlimit (0.0f, 1.0f, last[5] / 63.0f), sus = juce::jlimit (0.0f, 1.0f, last[3] / 63.0f);
        auto Y = [&r, amp] (float v) { return r.getBottom() - r.getHeight() * v * amp; };

        juce::Path p;
        float x = r.getX();
        p.startNewSubPath (x, Y (0)); x += d * sx; p.lineTo (x, Y (0));
        x += a * sx; p.lineTo (x, Y (1));
        x += dc * sx; p.lineTo (x, Y (sus));
        x += hold * sx; p.lineTo (x, Y (sus));
        x += rl * sx; p.lineTo (x, Y (0));

        juce::Path fill (p);
        fill.lineTo (r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setColour (colour.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.4f));
    }

private:
    juce::Colour colour;
    std::vector<std::atomic<float>*> vals;
    std::vector<float> last;
};

// ---------------------------------------------------------------------------
//  7-segment digit
// ---------------------------------------------------------------------------
inline void drawSevenSeg (juce::Graphics& g, juce::Rectangle<float> r, int digit, juce::Colour on, juce::Colour off)
{
    static const juce::uint8 map[] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };
    const juce::uint8 bits = digit >= 0 && digit <= 9 ? map[digit] : 0x40;
    const float w = r.getWidth(), h = r.getHeight(), t = w * 0.16f, sk = w * 0.12f;
    auto P = [&] (float fx, float fy) { return juce::Point<float> (r.getX() + fx * w + (1.0f - fy) * sk, r.getY() + fy * h); };

    auto segH = [&] (float fy)
    {
        juce::Path p;
        const float y = fy, ty = t / h * 0.5f;
        p.startNewSubPath (P (0.10f, y)); p.lineTo (P (0.18f, y - ty)); p.lineTo (P (0.82f, y - ty));
        p.lineTo (P (0.90f, y)); p.lineTo (P (0.82f, y + ty)); p.lineTo (P (0.18f, y + ty)); p.closeSubPath();
        return p;
    };
    auto segV = [&] (float fx, float y0, float y1)
    {
        juce::Path p;
        const float tx = t / w * 0.5f;
        p.startNewSubPath (P (fx, y0)); p.lineTo (P (fx + tx, y0 + 0.04f)); p.lineTo (P (fx + tx, y1 - 0.04f));
        p.lineTo (P (fx, y1)); p.lineTo (P (fx - tx, y1 - 0.04f)); p.lineTo (P (fx - tx, y0 + 0.04f)); p.closeSubPath();
        return p;
    };

    const juce::Path segs[7] = { segH (0.06f), segV (0.88f, 0.08f, 0.48f), segV (0.88f, 0.52f, 0.92f), segH (0.94f),
                                 segV (0.12f, 0.52f, 0.92f), segV (0.12f, 0.08f, 0.48f), segH (0.50f) };
    for (int i = 0; i < 7; ++i)
    {
        const bool lit = (bits >> i) & 1;
        if (lit)
        {
            g.setColour (on.withAlpha (0.25f));
            g.strokePath (segs[i], juce::PathStrokeType (3.0f));
        }
        g.setColour (lit ? on : off);
        g.fillPath (segs[i]);
    }
}
} // namespace smx::ui

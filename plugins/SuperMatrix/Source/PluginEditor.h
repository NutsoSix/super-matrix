#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "ui/SmxWidgets.h"

class SmxContent;

class SuperMatrixEditor : public juce::AudioProcessorEditor,
                          public smx::ui::Host,
                          public juce::FileDragAndDropTarget,
                          private juce::Timer,
                          private juce::ChangeListener
{
public:
    static constexpr int kW = 1640, kH = 1060;

    explicit SuperMatrixEditor (SuperMatrixProcessor&);
    ~SuperMatrixEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // ui::Host
    void showReadout (const juce::String& name, const juce::String& value) override;
    void clearReadout() override;
    void userEdited() override;

    // drag & drop
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

    void setStatus (const juce::String& s);
    SuperMatrixProcessor& getProcessor() { return proc; }

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    SuperMatrixProcessor& proc;
    smx::ui::LookAndFeel lnf;
    std::unique_ptr<SmxContent> content;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperMatrixEditor)
};

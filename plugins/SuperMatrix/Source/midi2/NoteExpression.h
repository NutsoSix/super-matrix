#pragma once
// Tells a VST3 host which per-note expressions the synth plays: tuning, pressure, timbre.
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>

namespace notedetail
{
std::unique_ptr<juce::VST3ClientExtensions> createNoteExpressionExtension();
}

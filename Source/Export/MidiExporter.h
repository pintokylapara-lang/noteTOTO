#pragma once
#include "../Core/Types.h"
#include <JuceHeader.h>

namespace nt
{
class MidiExporter
{
public:
    bool exportMultichannelMidi(const juce::File& file,
                                const AnalysisResult& result,
                                double bpm = 120.0,
                                bool allTracks = true) const;
};
}

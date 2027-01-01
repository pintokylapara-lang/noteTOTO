#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>

namespace nt
{
class CQTProcessor
{
public:
    void prepare(double sampleRate);
    std::array<float, 84> analyzeSemitoneBins(const float* samples, size_t numFrames) const;
    double estimateBPM(const float* samples, size_t numFrames) const;
    double estimateSpectralBrightness(const float* samples, size_t numFrames) const;
    double estimateStereoWidth(const float* left, const float* right, size_t numFrames) const;

private:
    double fs = 48000.0;
};
}

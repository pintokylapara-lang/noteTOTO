#include "CQTProcessor.h"
#include <cmath>
#include <algorithm>
#include <numeric>

namespace nt
{
void CQTProcessor::prepare(double sampleRate)
{
    fs = sampleRate;
}

std::array<float, 84> CQTProcessor::analyzeSemitoneBins(const float* samples, size_t numFrames) const
{
    std::array<float, 84> bins {};
    if (samples == nullptr || numFrames < 256)
        return bins;

    juce::dsp::FFT fft(11);
    std::vector<float> frame(static_cast<size_t>(1 << 11), 0.0f);
    const size_t fftSize = frame.size();
    std::copy_n(samples + (numFrames > fftSize ? numFrames - fftSize : 0),
                std::min(numFrames, fftSize), frame.data());

    juce::dsp::WindowingFunction<float> window(static_cast<int>(fftSize),
                                                juce::dsp::WindowingFunction<float>::hann);
    window.multiplyWithWindowingTable(frame.data(), static_cast<int>(fftSize));
    fft.performRealOnlyForwardTransform(frame.data(), true);

    constexpr double referenceMidi = 36.0;
    for (int bin = 0; bin < 84; ++bin)
    {
        const double midi = referenceMidi + bin;
        const double freq = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
        const double hzPerBin = fs / static_cast<double>(fftSize);
        const int k = juce::roundToInt(freq / hzPerBin);
        if (k > 0 && k < static_cast<int>(fftSize / 2))
        {
            const float re = frame[2 * k];
            const float im = frame[2 * k + 1];
            bins[static_cast<size_t>(bin)] = std::sqrt(re * re + im * im);
        }
    }

    float maxValue = *std::max_element(bins.begin(), bins.end());
    if (maxValue > 1.0e-6f)
        for (auto& value : bins)
            value /= maxValue;
    return bins;
}

double CQTProcessor::estimateBPM(const float* samples, size_t numFrames) const
{
    if (numFrames < static_cast<size_t>(fs * 2.0))
        return 120.0;

    double previous = 0.0;
    std::vector<float> flux;
    constexpr int hop = 512;
    for (size_t i = hop; i < numFrames; i += hop)
    {
        double energy = 0.0;
        for (size_t j = i - hop; j < i; ++j)
            energy += static_cast<double>(samples[j]) * samples[j];
        const double rms = std::sqrt(energy / hop);
        flux.push_back(static_cast<float>(std::max(0.0, rms - previous)));
        previous = rms;
    }

    double bestTempo = 120.0;
    double bestScore = -1.0;
    for (double tempo = 70.0; tempo <= 180.0; tempo += 0.5)
    {
        const double intervalSeconds = 60.0 / tempo;
        const int intervalFrames = juce::roundToInt(intervalSeconds * fs / hop);
        if (intervalFrames < 2)
            continue;

        double score = 0.0;
        for (size_t i = static_cast<size_t>(intervalFrames); i < flux.size(); ++i)
            score += static_cast<double>(flux[i]) * flux[i - intervalFrames];

        if (score > bestScore)
        {
            bestScore = score;
            bestTempo = tempo;
        }
    }
    return juce::jlimit(70.0, 180.0, bestTempo);
}

double CQTProcessor::estimateSpectralBrightness(const float* samples, size_t numFrames) const
{
    const auto bins = analyzeSemitoneBins(samples, numFrames);
    double weighted = 0.0, total = 0.0;
    for (size_t i = 0; i < bins.size(); ++i)
    {
        weighted += bins[i] * static_cast<double>(i);
        total += bins[i];
    }
    return total > 0.0 ? std::clamp(weighted / total / bins.size(), 0.0, 1.0) : 0.5;
}

double CQTProcessor::estimateStereoWidth(const float* left, const float* right, size_t numFrames) const
{
    if (left == nullptr || right == nullptr || numFrames == 0)
        return 0.5;

    double midEnergy = 0.0, sideEnergy = 0.0;
    for (size_t i = 0; i < numFrames; ++i)
    {
        const double mid = 0.5 * (left[i] + right[i]);
        const double side = 0.5 * (left[i] - right[i]);
        midEnergy += mid * mid;
        sideEnergy += side * side;
    }
    const double denominator = midEnergy + sideEnergy;
    return denominator > 1.0e-12 ? std::clamp(sideEnergy / denominator, 0.0, 1.0) : 0.5;
}
}

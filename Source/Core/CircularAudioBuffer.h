#pragma once
#include <atomic>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace nt
{
class CircularAudioBuffer
{
public:
    CircularAudioBuffer() = default;

    void prepare(int channels, size_t capacityFrames)
    {
        channelCount.store(channels, std::memory_order_relaxed);
        data.assign(static_cast<size_t>(std::max(1, channels)) * capacityFrames, 0.0f);
        capacity.store(capacityFrames, std::memory_order_relaxed);
        writeIndex.store(0, std::memory_order_relaxed);
        captureGeneration.fetch_add(1, std::memory_order_relaxed);
    }

    void push(const float* const* channelData, int numChannels, int numFrames)
    {
        const auto cap = capacity.load(std::memory_order_relaxed);
        const auto channels = std::min(numChannels, channelCount.load(std::memory_order_relaxed));
        if (cap == 0 || channels <= 0 || numFrames <= 0)
            return;

        const size_t oldWrite = writeIndex.load(std::memory_order_relaxed);
        for (int f = 0; f < numFrames; ++f)
        {
            for (int c = 0; c < channels; ++c)
            {
                const size_t pos = (oldWrite + static_cast<size_t>(f)) % cap;
                data[static_cast<size_t>(c) * cap + pos] = channelData[c][f];
            }
        }
        writeIndex.store((oldWrite + static_cast<size_t>(numFrames)) % cap,
                         std::memory_order_release);
    }

    size_t copyLatest(std::vector<float>& mono, size_t frameCount) const
    {
        const auto cap = capacity.load(std::memory_order_acquire);
        const int channels = channelCount.load(std::memory_order_relaxed);
        if (cap == 0 || channels <= 0)
            return 0;

        const size_t count = std::min(frameCount, cap);
        mono.assign(count, 0.0f);
        const size_t w = writeIndex.load(std::memory_order_acquire);
        const size_t start = (w + cap - count) % cap;

        for (size_t i = 0; i < count; ++i)
        {
            const size_t pos = (start + i) % cap;
            float sum = 0.0f;
            for (int c = 0; c < channels; ++c)
                sum += data[static_cast<size_t>(c) * cap + pos];
            mono[i] = sum / static_cast<float>(channels);
        }
        return count;
    }

private:
    std::vector<float> data;
    std::atomic<int> channelCount { 0 };
    std::atomic<size_t> capacity { 0 };
    std::atomic<size_t> writeIndex { 0 };
    std::atomic<uint64_t> captureGeneration { 0 };
};
}

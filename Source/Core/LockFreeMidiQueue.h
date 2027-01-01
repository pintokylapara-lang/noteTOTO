#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

namespace nt
{
template <size_t Capacity = 4096>
class LockFreeMidiQueue
{
public:
    bool push(const juce::MidiMessage& message)
    {
        const size_t current = write.load(std::memory_order_relaxed);
        const size_t next = (current + 1) % Capacity;
        if (next == read.load(std::memory_order_acquire))
            return false;

        data[current] = message;
        write.store(next, std::memory_order_release);
        return true;
    }

    bool pop(juce::MidiMessage& message)
    {
        const size_t current = read.load(std::memory_order_relaxed);
        if (current == write.load(std::memory_order_acquire))
            return false;

        message = data[current];
        read.store((current + 1) % Capacity, std::memory_order_release);
        return true;
    }

    void clear()
    {
        read.store(0, std::memory_order_relaxed);
        write.store(0, std::memory_order_relaxed);
    }

private:
    std::array<juce::MidiMessage, Capacity> data;
    std::atomic<size_t> read { 0 };
    std::atomic<size_t> write { 0 };
};
}

#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>

namespace nt
{
constexpr int kMaxTracks = 10;
constexpr int kMidiPitchMin = 36;
constexpr int kMidiPitchMax = 120;

struct MicroPitchPoint
{
    double timeSeconds = 0.0;
    double cents = 0.0;
};

struct Note
{
    int64_t id = 0;
    int pitch = 60;
    int velocity = 100;
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    float confidence = 0.0f;
    float formantShiftSemitones = 0.0f;
    float vibratoDepthCents = 0.0f;
    float timingOffsetSeconds = 0.0f;
    std::vector<MicroPitchPoint> microPitch;
};

struct TrackFeatures
{
    float brightness = 0.5f;
    float stereoWidth = 0.5f;
    float transient = 0.5f;
    float saturation = 0.5f;
};

struct MidiTrack
{
    int trackId = 1;
    int midiChannel = 0;
    juce::String name = "Unclassified";
    juce::Colour color = juce::Colours::orange;
    bool active = true;
    bool solo = false;
    bool mute = false;
    float confidence = 0.0f;
    TrackFeatures features;
    std::vector<Note> notes;
};

struct AnalysisResult
{
    uint64_t captureId = 0;
    double sampleRate = 48000.0;
    double durationSeconds = 0.0;
    double bpm = 120.0;
    juce::String key = "A";
    juce::String scale = "Minor";
    float cpuUsage = 0.0f;
    std::array<MidiTrack, kMaxTracks> tracks;
};
}

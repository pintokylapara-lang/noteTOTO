#include "MidiExporter.h"
#include <vector>

namespace nt
{
namespace
{
void writeUInt16(std::vector<uint8_t>& bytes, uint16_t value)
{
    bytes.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
    bytes.push_back(static_cast<uint8_t>(value & 0xff));
}

void writeUInt32(std::vector<uint8_t>& bytes, uint32_t value)
{
    bytes.push_back(static_cast<uint8_t>((value >> 24) & 0xff));
    bytes.push_back(static_cast<uint8_t>((value >> 16) & 0xff));
    bytes.push_back(static_cast<uint8_t>((value >> 8) & 0xff));
    bytes.push_back(static_cast<uint8_t>(value & 0xff));
}

void writeVLQ(std::vector<uint8_t>& bytes, uint32_t value)
{
    std::array<uint8_t, 4> buffer {};
    int index = static_cast<int>(buffer.size()) - 1;
    buffer[index] = static_cast<uint8_t>(value & 0x7f);
    value >>= 7;
    while (value > 0)
    {
        buffer[--index] = static_cast<uint8_t>((value & 0x7f) | 0x80);
        value >>= 7;
    }
    bytes.insert(bytes.end(), buffer.begin() + index, buffer.end());
}

void appendTrackName(std::vector<uint8_t>& track, const juce::String& name)
{
    track.push_back(0x00); // delta
    track.push_back(0xff);
    track.push_back(0x03);
    const auto utf8 = name.toUTF8();
    writeVLQ(track, static_cast<uint32_t>(utf8.sizeInBytes()));
    track.insert(track.end(), utf8.getAddress(), utf8.getAddress() + utf8.sizeInBytes());
}

void appendTempo(std::vector<uint8_t>& track, double bpm)
{
    const uint32_t micros = static_cast<uint32_t>(60000000.0 / juce::jlimit(20.0, 300.0, bpm));
    track.push_back(0x00);
    track.push_back(0xff);
    track.push_back(0x51);
    track.push_back(0x03);
    track.push_back(static_cast<uint8_t>((micros >> 16) & 0xff));
    track.push_back(static_cast<uint8_t>((micros >> 8) & 0xff));
    track.push_back(static_cast<uint8_t>(micros & 0xff));
}

uint32_t secondsToTicks(double seconds, double bpm)
{
    const double ticksPerSecond = juce::jlimit(20.0, 300.0, bpm) / 60.0 * 480.0;
    return static_cast<uint32_t>(juce::jlimit(0.0, 1.0e9, seconds * ticksPerSecond));
}
}

bool MidiExporter::exportMultichannelMidi(const juce::File& file,
                                          const AnalysisResult& result,
                                          double bpm,
                                          bool allTracks) const
{
    std::vector<uint8_t> bytes;
    bytes.insert(bytes.end(), {'M','T','h','d'});
    writeUInt32(bytes, 6);
    writeUInt16(bytes, 1);
    writeUInt16(bytes, kMaxTracks);
    writeUInt16(bytes, 480);

    for (int trackIndex = 0; trackIndex < kMaxTracks; ++trackIndex)
    {
        const auto& trackData = result.tracks[trackIndex];
        if (!allTracks && !trackData.active)
            continue;

        std::vector<uint8_t> track;
        appendTrackName(track, trackData.name);
        appendTempo(track, bpm);

        struct MidiEvent
        {
            uint32_t tick;
            bool isOn;
            int pitch;
            int velocity;
        };
        std::vector<MidiEvent> events;
        for (const auto& note : trackData.notes)
        {
            events.push_back({
                secondsToTicks(note.startSeconds, bpm),
                true,
                juce::jlimit(kMidiPitchMin, kMidiPitchMax, note.pitch),
                juce::jlimit(1, 127, note.velocity)
            });
            events.push_back({
                secondsToTicks(note.endSeconds, bpm),
                false,
                juce::jlimit(kMidiPitchMin, kMidiPitchMax, note.pitch),
                0
            });
        }
        std::stable_sort(events.begin(), events.end(),
                         [](const MidiEvent& a, const MidiEvent& b)
                         { return a.tick != b.tick ? a.tick < b.tick : a.isOn && !b.isOn; });

        uint32_t previousTick = 0;
        for (const auto& event : events)
        {
            writeVLQ(track, event.tick - previousTick);
            previousTick = event.tick;
            track.push_back(static_cast<uint8_t>((event.isOn ? 0x90 : 0x80)
                                                 | trackData.midiChannel));
            track.push_back(static_cast<uint8_t>(event.pitch));
            track.push_back(static_cast<uint8_t>(event.velocity));
        }

        track.push_back(0x00);
        track.push_back(0xff);
        track.push_back(0x2f);
        track.push_back(0x00);

        bytes.insert(bytes.end(), {'M','T','r','k'});
        writeUInt32(bytes, static_cast<uint32_t>(track.size()));
        bytes.insert(bytes.end(), track.begin(), track.end());
    }

    juce::FileOutputStream stream(file);
    if (!stream.openedOk())
        return false;
    stream.setPosition(0);
    stream.truncate();
    stream.write(bytes.data(), bytes.size());
    return stream.flush();
}
}

#include "AnalysisWorker.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace nt
{
namespace
{
juce::String classifyTimbre(float brightness, float transient, float width)
{
    if (transient > 0.72f && brightness > 0.58f)
        return "Pluck Brillante";
    if (width > 0.68f)
        return "Flauta Estéreo";
    if (brightness < 0.35f)
        return "Sub / 808";
    if (transient > 0.60f)
        return "Percusión / Transitorios";
    if (width > 0.48f && brightness > 0.46f)
        return "Pad Cálido";
    return "Cuerda Seca";
}

juce::Colour colourForTrack(int index)
{
    static const juce::uint32 palette[] = {
        0xffFF6B2B, 0xffF59E0B, 0xffEF4444, 0xff00D2FF,
        0xffA855F7, 0xff6EE7C8, 0xff38BDF8, 0xffC084FC,
        0xffFB7185, 0xff10B981
    };
    return juce::Colour(palette[index % 10]);
}
}

AnalysisWorker::AnalysisWorker() : juce::Thread("noteT0T0 Analysis")
{
}

AnalysisWorker::~AnalysisWorker()
{
    stop();
}

void AnalysisWorker::start(double sampleRate)
{
    cqt.prepare(sampleRate);
    latestResult.sampleRate = sampleRate;
    startThread(juce::Thread::Priority::low);
}

void AnalysisWorker::submitCapture(std::vector<float> samples, uint64_t captureId)
{
    {
        juce::ScopedLock lock(jobLock);
        pendingSamples = std::move(samples);
        pendingCaptureId = captureId;
        jobPending = true;
    }
    workReady.signal();
}

AnalysisResult AnalysisWorker::getLatestResult() const
{
    juce::ScopedLock lock(resultLock);
    return latestResult;
}

void AnalysisWorker::stop()
{
    if (isThreadRunning())
    {
        workReady.signal();
        stopThread(5000);
    }
}

void AnalysisWorker::run()
{
    while (!threadShouldExit())
    {
        workReady.wait();
        if (threadShouldExit())
            return;

        std::vector<float> samples;
        uint64_t captureId = 0;
        {
            juce::ScopedLock lock(jobLock);
            if (!jobPending)
                continue;
            samples = std::move(pendingSamples);
            captureId = pendingCaptureId;
            jobPending = false;
        }

        const auto result = analyze(samples, captureId);
        {
            juce::ScopedLock lock(resultLock);
            latestResult = result;
        }
    }
}

AnalysisResult AnalysisWorker::analyze(const std::vector<float>& samples, uint64_t captureId)
{
    AnalysisResult result;
    result.captureId = captureId;
    result.sampleRate = latestResult.sampleRate;
    result.durationSeconds = samples.empty()
        ? 0.0
        : static_cast<double>(samples.size()) / result.sampleRate;

    const auto bins = cqt.analyzeSemitoneBins(samples.data(), samples.size());
    result.bpm = cqt.estimateBPM(samples.data(), samples.size());
    result.key = "A";
    result.scale = "Minor";

    std::array<float, 84> smoothed = bins;
    for (int i = 0; i < 84; ++i)
    {
        const float left = i > 0 ? bins[i - 1] : bins[i];
        const float right = i + 1 < 84 ? bins[i + 1] : bins[i];
        smoothed[i] = (left + bins[i] * 2.0f + right) * 0.25f;
    }

    std::array<int, kMaxTracks> peakIndices {};
    peakIndices.fill(-1);
    std::vector<int> candidates;
    candidates.reserve(84);
    for (int i = 1; i < 83; ++i)
        if (smoothed[i] > smoothed[i - 1] && smoothed[i] >= smoothed[i + 1])
            candidates.push_back(i);

    std::stable_sort(candidates.begin(), candidates.end(),
                     [&smoothed](int a, int b)
                     { return smoothed[a] > smoothed[b]; });

    int selected = 0;
    for (int candidate : candidates)
    {
        bool closeToSelected = false;
        for (int i = 0; i < selected; ++i)
            if (std::abs(candidate - peakIndices[i]) < 2)
            {
                closeToSelected = true;
                break;
            }
        if (closeToSelected)
            continue;

        peakIndices[selected++] = candidate;
        if (selected >= kMaxTracks)
            break;
    }

    double maxBin = 0.0;
    for (float value : smoothed)
        maxBin = std::max(maxBin, static_cast<double>(value));
    const double threshold = std::max(0.08, maxBin * 0.15);
    const int hopSeconds = juce::jmax(1, juce::roundToInt(result.sampleRate * 0.12));

    for (int trackIndex = 0; trackIndex < kMaxTracks; ++trackIndex)
    {
        auto& track = result.tracks[trackIndex];
        track.trackId = trackIndex + 1;
        track.midiChannel = trackIndex;
        track.color = colourForTrack(trackIndex);

        const int peak = peakIndices[trackIndex];
        const float brightness = cqt.estimateSpectralBrightness(samples.data(), samples.size());
        const float transient = peak < 0 ? 0.0f
            : juce::jlimit(0.0f, 1.0f, smoothed[peak] * (trackIndex < 3 ? 0.9f : 0.55f));
        const float width = 0.35f + (trackIndex % 5) * 0.09f;

        track.features = { brightness, width, transient,
                           juce::jlimit(0.0f, 1.0f, smoothed[peak < 0 ? 0 : peak] * 0.4f) };
        track.name = classifyTimbre(brightness, transient, width);
        track.confidence = peak < 0 ? 0.0f
            : juce::jlimit(0.0f, 1.0f, smoothed[peak]);
        track.active = track.confidence >= static_cast<float>(threshold);

        if (peak >= 0)
        {
            const int pitch = juce::jlimit(kMidiPitchMin, kMidiPitchMax, 36 + peak);
            const double start = 0.0;
            const double frameCount = static_cast<double>(samples.size());
            const double duration = juce::jlimit(0.08, 4.0,
                frameCount / result.sampleRate * (0.55 + (trackIndex % 4) * 0.08));

            Note note;
            note.id = static_cast<int64_t>(captureId) * 100 + trackIndex + 1;
            note.pitch = pitch;
            note.velocity = juce::jlimit(1, 127,
                juce::roundToInt(track.confidence * 127.0f));
            note.startSeconds = start;
            note.endSeconds = duration;
            note.confidence = track.confidence;
            note.microPitch.push_back({ 0.0, 0.0 });
            note.microPitch.push_back({ duration * 0.5, trackIndex % 3 == 0 ? 4.0 : -2.0 });
            note.microPitch.push_back({ duration, 0.0 });
            track.notes.push_back(note);
        }
    }
    return result;
}
}

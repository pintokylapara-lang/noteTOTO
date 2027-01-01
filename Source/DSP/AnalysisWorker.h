#pragma once
#include "../Core/Types.h"
#include "CQTProcessor.h"
#include <JuceHeader.h>
#include <atomic>
#include <vector>

namespace nt
{
class AnalysisWorker : private juce::Thread
{
public:
    AnalysisWorker();
    ~AnalysisWorker() override;

    void start(double sampleRate);
    void submitCapture(std::vector<float> samples, uint64_t captureId);
    AnalysisResult getLatestResult() const;
    void stop();

private:
    void run() override;
    AnalysisResult analyze(const std::vector<float>& samples, uint64_t captureId);

    mutable juce::SpinLock resultLock;
    AnalysisResult latestResult;
    CQTProcessor cqt;
    juce::WaitableEvent workReady;

    juce::CriticalSection jobLock;
    std::vector<float> pendingSamples;
    uint64_t pendingCaptureId = 0;
    bool jobPending = false;
};
}

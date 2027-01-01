#pragma once
#include <JuceHeader.h>
#include "Core/Types.h"
#include "Core/CircularAudioBuffer.h"
#include "Core/LockFreeMidiQueue.h"
#include "DSP/AnalysisWorker.h"
#include "Export/MidiExporter.h"

class NoteT0T0AudioProcessor : public juce::AudioProcessor
{
public:
    NoteT0T0AudioProcessor();
    ~NoteT0T0AudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "noteT0T0"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    nt::AnalysisResult getLatestAnalysis() const;
    bool exportMidi(const juce::File& file);
    void resetCapture();
    void toggleRecording();
    bool isRecording() const noexcept { return recording.load(std::memory_order_acquire); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    static void pushParameterChanged(void* context, juce::AudioProcessorParameter*, float);
    juce::AudioProcessorValueTreeState apvts;
    nt::CircularAudioBuffer captureBuffer;
    nt::AnalysisWorker analysisWorker;
    nt::MidiExporter midiExporter;
    nt::LockFreeMidiQueue<8192> realtimeMidi;

    std::atomic<bool> recording { false };
    std::atomic<bool> previewPlaying { false };
    std::atomic<uint64_t> captureId { 1 };
    double sampleRate = 48000.0;
    double previewFramesRemaining = 0.0;
    double previewPhase = 0.0;
    uint64_t analysisFramesElapsed = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteT0T0AudioProcessor)
};

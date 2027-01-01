#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String gainSuffix(float value, int)
{
    return juce::String(value, 1) + " dB";
}
}

NoteT0T0AudioProcessor::NoteT0T0AudioProcessor()
    : apvts(*this, nullptr, "noteT0T0", createParameterLayout())
{
}

NoteT0T0AudioProcessor::~NoteT0T0AudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout
NoteT0T0AudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        "GAIN", "GAIN", juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 4.0f,
        juce::String(), juce::AudioParameterFloatAttributes().withStringFromValueFunction(gainSuffix)));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        "RANGE", "RANGE", juce::NormalisableRange<float>(10.0f, 100.0f, 1.0f), 68.0f,
        juce::String(), juce::AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float v, int) { return juce::String(juce::roundToInt(v)) + "%"; })));
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>(
        "SPEED", "SPEED", juce::StringArray{"0.5x", "1x", "2x"}, 1));
    parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
        "quickGRAB", "quickGRAB", juce::NormalisableRange<float>(1.0f, 100.0f, 1.0f), 72.0f,
        juce::String(), juce::AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float v, int) { return juce::String(juce::roundToInt(v)) + "%"; })));
    parameters.push_back(std::make_unique<juce::AudioParameterBool>("RECORD", "RECORD", false));
    parameters.push_back(std::make_unique<juce::AudioParameterBool>("Preview", "Preview", false));
    return { parameters.begin(), parameters.end() };
}

void NoteT0T0AudioProcessor::prepareToPlay(double newSampleRate, int)
{
    sampleRate = newSampleRate;
    captureBuffer.prepare(getTotalNumInputChannels(), static_cast<size_t>(newSampleRate * 30.0));
    analysisWorker.start(newSampleRate);
    previewPhase = 0.0;
}

void NoteT0T0AudioProcessor::releaseResources()
{
    analysisWorker.stop();
}

bool NoteT0T0AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
        return false;
    return true;
}

void NoteT0T0AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int numChannels = juce::jmin(buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    midiMessages.clear();

    const float gainDb = apvts.getRawParameterValue("GAIN")->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(gainDb));

    if (recording.load(std::memory_order_acquire))
    {
        const float* channels[2] = {
            numChannels > 0 ? buffer.getReadPointer(0) : nullptr,
            numChannels > 1 ? buffer.getReadPointer(1) : buffer.getReadPointer(0)
        };
        captureBuffer.push(channels, numChannels > 1 ? 2 : 1, numSamples);
        analysisFramesElapsed += static_cast<uint64_t>(numSamples);

        if (analysisFramesElapsed >= static_cast<uint64_t>(sampleRate))
        {
            analysisFramesElapsed = 0;
            std::vector<float> latest;
            captureBuffer.copyLatest(latest, static_cast<size_t>(sampleRate * 8.0));
            analysisWorker.submitCapture(std::move(latest), captureId.load());
        }
    }

    const bool previewRequested =
        apvts.getRawParameterValue("Preview")->load() > 0.5f;
    if (previewRequested && !previewPlaying.load(std::memory_order_acquire))
    {
        previewPlaying.store(true, std::memory_order_release);
        previewFramesRemaining = sampleRate * 1.2;
    }

    juce::MidiMessage message;
    while (realtimeMidi.pop(message))
        midiMessages.addEvent(message, 0);

    if (previewPlaying.load(std::memory_order_acquire))
    {
        if (previewFramesRemaining <= 0.0)
            previewFramesRemaining = sampleRate * 1.2;

        const float speed = 0.5f;
        const float gain = juce::Decibels::decibelsToGain(-18.0f);
        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            for (int sample = 0; sample < numSamples; ++sample)
            {
                previewPhase += (2.0 * juce::MathConstants<double>::pi * 220.0) / sampleRate;
                const float synth = std::sin(previewPhase) * gain;
                data[sample] = juce::jlimit(-1.0f, 1.0f, data[sample] + synth);
            }
        }
        previewFramesRemaining -= numSamples;
        if (previewFramesRemaining <= 0.0)
            previewPlaying.store(false, std::memory_order_release);
    }
}

juce::AudioProcessorEditor* NoteT0T0AudioProcessor::createEditor()
{
    return new NoteT0T0AudioProcessorEditor(*this);
}

void NoteT0T0AudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void NoteT0T0AudioProcessor::setStateInformation(const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

nt::AnalysisResult NoteT0T0AudioProcessor::getLatestAnalysis() const
{
    return analysisWorker.getLatestResult();
}

bool NoteT0T0AudioProcessor::exportMidi(const juce::File& file)
{
    return midiExporter.exportMultichannelMidi(file, getLatestAnalysis(),
                                               getLatestAnalysis().bpm, true);
}

void NoteT0T0AudioProcessor::resetCapture()
{
    recording.store(false, std::memory_order_release);
    captureBuffer.prepare(getTotalNumInputChannels(),
                          static_cast<size_t>(sampleRate * 30.0));
    realtimeMidi.clear();
}

void NoteT0T0AudioProcessor::toggleRecording()
{
    const bool next = !recording.load(std::memory_order_acquire);
    recording.store(next, std::memory_order_release);
    apvts.getParameter("RECORD")->setValueNotifyingHost(next ? 1.0f : 0.0f);

    if (!next)
    {
        std::vector<float> latest;
        captureBuffer.copyLatest(latest, static_cast<size_t>(sampleRate * 30.0));
        captureId.fetch_add(1, std::memory_order_relaxed);
        analysisWorker.submitCapture(std::move(latest), captureId.load());
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NoteT0T0AudioProcessor();
}

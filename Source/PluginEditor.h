#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class SpectrogramComponent : public juce::Component, private juce::Timer
{
public:
    explicit SpectrogramComponent(NoteT0T0AudioProcessor& processor);
    ~SpectrogramComponent() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& event) override;

private:
    void timerCallback() override;
    NoteT0T0AudioProcessor& processor;
    juce::Point<float> hoverPoint;
};

class MidiBlobEditor : public juce::Component, private juce::Timer
{
public:
    explicit MidiBlobEditor(NoteT0T0AudioProcessor& processor);
    ~MidiBlobEditor() override;
    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;

private:
    void timerCallback() override;
    NoteT0T0AudioProcessor& processor;
    int selectedTrack = -1;
    int selectedNote = -1;
};

class NoteT0T0AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit NoteT0T0AudioProcessorEditor(NoteT0T0AudioProcessor&);
    ~NoteT0T0AudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void switchView(bool studio);
    void setSizeMode(const juce::String& mode);
    void exportMidi();

    NoteT0T0AudioProcessor& processor;
    SpectrogramComponent spectrogram;
    MidiBlobEditor blobEditor;

    juce::TextButton tabGrabber { "GRABBER" };
    juce::TextButton tabStudio { "EDIT STUDIO" };
    juce::TextButton sidebarTheme { "LIGHT/DARK" };
    juce::TextButton sizeSmall { "S" };
    juce::TextButton sizeMedium { "M" };
    juce::TextButton sizeFull { u8"\u26F6" };
    juce::TextButton recordButton { "RECORD" };
    juce::TextButton resetButton { "Reset" };
    juce::TextButton previewButton { "Preview" };
    juce::TextButton dragMidiButton { "Drag Midi" };
    juce::TextButton speedMinus { "-" };
    juce::TextButton speedPlus { "+" };

    juce::Slider gainSlider;
    juce::Slider rangeSlider;
    juce::Slider quickGrabSlider;
    juce::ComboBox speedChoice;
    juce::Label bpmLabel;
    juce::Label keyLabel;
    juce::Label cpuLabel;
    juce::Label statusLabel;
    juce::Label speedLabel;

    juce::OwnedArray<juce::TextButton> layerButtons;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> rangeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> quickGrabAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> speedAttachment;

    juce::Colour accent { 0xffFF6B2B };
    bool studioVisible = false;
    bool lightSidebar = false;
};

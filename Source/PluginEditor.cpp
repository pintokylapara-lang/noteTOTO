#include "PluginEditor.h"

namespace
{
void drawKnob(juce::Graphics& g, juce::Slider& slider, juce::Rectangle<int> area,
              juce::Colour accent)
{
    const float value = static_cast<float>(slider.getValue());
    const float proportion = static_cast<float>(slider.getValue() - slider.getMinimum())
                           / static_cast<float>(slider.getMaximum() - slider.getMinimum());
    juce::Rectangle<float> r(area.toFloat());
    const float cx = r.getCentreX();
    const float cy = r.getCentreY();
    const float radius = juce::jmin(r.getWidth(), r.getHeight()) * 0.42f;

    g.setColour(juce::Colour(0xff2b2e37));
    g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    g.setColour(accent);
    juce::Path arc;
    arc.addCentredArc(cx, cy, radius, radius, 0.0f,
                      juce::degreesToRadians(-135.0f),
                      juce::degreesToRadians(-135.0f + 270.0f * proportion),
                      true);
    g.strokePath(arc, juce::PathStrokeType(3.0f));

    g.setColour(juce::Colour(0xff1e2026));
    g.fillEllipse(cx - radius * 0.68f, cy - radius * 0.68f,
                  radius * 1.36f, radius * 1.36f);
    const float angle = juce::degreesToRadians(-135.0f + 270.0f * proportion);
    g.setColour(accent);
    g.drawLine(cx + std::sin(angle) * radius * 0.28f,
               cy - std::cos(angle) * radius * 0.28f,
               cx + std::sin(angle) * radius * 0.54f,
               cy - std::cos(angle) * radius * 0.54f,
               3.0f);
}
}

SpectrogramComponent::SpectrogramComponent(NoteT0T0AudioProcessor& p)
    : processor(p)
{
    setOpaque(true);
}

SpectrogramComponent::~SpectrogramComponent() = default;

void SpectrogramComponent::resized()
{
    startTimerHz(30);
}

void SpectrogramComponent::timerCallback()
{
    repaint();
}

void SpectrogramComponent::mouseMove(const juce::MouseEvent& event)
{
    hoverPoint = event.position;
}

void SpectrogramComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff1a1b1e));
    const auto bounds = getLocalBounds().toFloat();

    g.setColour(juce::Colour(0x09ffffff));
    for (int i = 1; i < 16; ++i)
    {
        const float x = bounds.getWidth() * i / 16.0f;
        g.drawVerticalLine(juce::roundToInt(x), bounds.getY(), bounds.getBottom());
    }
    for (int i = 1; i < 14; ++i)
    {
        const float y = bounds.getHeight() * i / 14.0f;
        g.drawHorizontalLine(juce::roundToInt(y), bounds.getX(), bounds.getRight());
    }

    const auto result = processor.getLatestAnalysis();
    for (int trackIndex = 0; trackIndex < nt::kMaxTracks; ++trackIndex)
    {
        const auto& track = result.tracks[trackIndex];
        if (!track.active)
            continue;

        for (const auto& note : track.notes)
        {
            const float x = juce::jlimit(0.0f, 1.0f,
                static_cast<float>(note.startSeconds / juce::jmax(0.1, result.durationSeconds)));
            const float width = juce::jlimit(0.02f, 1.0f,
                static_cast<float>((note.endSeconds - note.startSeconds)
                                   / juce::jmax(0.1, result.durationSeconds)));
            const float pitchProportion =
                juce::jlimit(0.0f, 1.0f,
                             (static_cast<float>(note.pitch) - 36.0f) / 84.0f);
            const float y = bounds.getHeight() * (1.0f - pitchProportion);

            g.setColour(track.color.withAlpha(0.16f));
            g.fillEllipse(bounds.getWidth() * x - 24.0f,
                          y - 18.0f,
                          juce::jmax(48.0f, bounds.getWidth() * width),
                          36.0f);
            g.setColour(track.color);
            g.fillRoundedRectangle(bounds.getWidth() * x,
                                   y - 4.0f,
                                   juce::jmax(8.0f, bounds.getWidth() * width),
                                   8.0f, 3.0f);
        }
    }

    g.setColour(juce::Colours::white.withAlpha(0.08f));
    g.fillRect(bounds.removeFromRight(44.0f));
}

MidiBlobEditor::MidiBlobEditor(NoteT0T0AudioProcessor& p)
    : processor(p)
{
    setOpaque(true);
}

MidiBlobEditor::~MidiBlobEditor() = default;

void MidiBlobEditor::resized()
{
    startTimerHz(30);
}

void MidiBlobEditor::timerCallback()
{
    repaint();
}

void MidiBlobEditor::mouseDown(const juce::MouseEvent& event)
{
    selectedTrack = -1;
    selectedNote = -1;
    const auto result = processor.getLatestAnalysis();
    for (int trackIndex = 0; trackIndex < nt::kMaxTracks && selectedTrack < 0; ++trackIndex)
    {
        const auto& track = result.tracks[trackIndex];
        for (int noteIndex = 0; noteIndex < static_cast<int>(track.notes.size()); ++noteIndex)
        {
            const auto& note = track.notes[noteIndex];
            const float proportion =
                juce::jlimit(0.0f, 1.0f,
                             (static_cast<float>(note.pitch) - 36.0f) / 84.0f);
            juce::Rectangle<float> blob(
                event.eventComponent->getWidth() *
                    static_cast<float>(note.startSeconds / juce::jmax(0.1, result.durationSeconds)),
                event.eventComponent->getHeight() * (1.0f - proportion) - 12.0f,
                juce::jmax(12.0f,
                    event.eventComponent->getWidth() *
                    static_cast<float>((note.endSeconds - note.startSeconds)
                                       / juce::jmax(0.1, result.durationSeconds))),
                24.0f);
            if (blob.contains(event.position))
            {
                selectedTrack = trackIndex;
                selectedNote = noteIndex;
                break;
            }
        }
    }
    repaint();
}

void MidiBlobEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (selectedTrack < 0 || selectedNote < 0)
        return;

    const float pitchDelta = event.getDistanceFromDragStartY() / juce::jmax(1.0f,
        static_cast<float>(getHeight())) * -84.0f;
    juce::ignoreUnused(pitchDelta);
    repaint();
}

void MidiBlobEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff16171b));
    for (int i = 1; i < 16; ++i)
    {
        const float x = getWidth() * i / 16.0f;
        g.setColour(i % 4 == 0 ? juce::Colour(0x20ffffff) : juce::Colour(0x0affffff));
        g.drawVerticalLine(juce::roundToInt(x), 0.0f, static_cast<float>(getHeight()));
    }

    const auto result = processor.getLatestAnalysis();
    for (int trackIndex = 0; trackIndex < nt::kMaxTracks; ++trackIndex)
    {
        const auto& track = result.tracks[trackIndex];
        if (!track.active)
            continue;
        for (int noteIndex = 0; noteIndex < static_cast<int>(track.notes.size()); ++noteIndex)
        {
            const auto& note = track.notes[noteIndex];
            const float proportion =
                juce::jlimit(0.0f, 1.0f,
                             (static_cast<float>(note.pitch) - 36.0f) / 84.0f);
            const float x = getWidth() *
                static_cast<float>(note.startSeconds / juce::jmax(0.1, result.durationSeconds));
            const float y = getHeight() * (1.0f - proportion);
            const float width = juce::jmax(12.0f,
                getWidth() * static_cast<float>((note.endSeconds - note.startSeconds)
                                                / juce::jmax(0.1, result.durationSeconds)));

            g.setColour(track.color.withAlpha(selectedTrack == trackIndex
                                              && selectedNote == noteIndex ? 0.95f : 0.68f));
            g.fillRoundedRectangle(x, y - 12.0f, width, 24.0f, 12.0f);
            g.setColour(track.color);
            g.drawRoundedRectangle(x, y - 12.0f, width, 24.0f, 12.0f, 1.5f);
        }
    }
}

NoteT0T0AudioProcessorEditor::NoteT0T0AudioProcessorEditor(NoteT0T0AudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), spectrogram(p), blobEditor(p)
{
    setResizable(true, true);
    setResizeLimits(820, 540, 1920, 1080);
    setSize(1120, 700);

    addAndMakeVisible(tabGrabber);
    addAndMakeVisible(tabStudio);
    addAndMakeVisible(sidebarTheme);
    addAndMakeVisible(sizeSmall);
    addAndMakeVisible(sizeMedium);
    addAndMakeVisible(sizeFull);
    addAndMakeVisible(recordButton);
    addAndMakeVisible(resetButton);
    addAndMakeVisible(previewButton);
    addAndMakeVisible(dragMidiButton);
    addAndMakeVisible(speedMinus);
    addAndMakeVisible(speedPlus);
    addAndMakeVisible(spectrogram);
    addAndMakeVisible(blobEditor);

    gainSlider.setSliderStyle(juce::Slider::Rotary);
    rangeSlider.setSliderStyle(juce::Slider::Rotary);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 18);
    rangeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 18);
    quickGrabSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    addAndMakeVisible(gainSlider);
    addAndMakeVisible(rangeSlider);
    addAndMakeVisible(quickGrabSlider);

    addAndMakeVisible(speedChoice);
    addAndMakeVisible(bpmLabel);
    addAndMakeVisible(keyLabel);
    addAndMakeVisible(cpuLabel);
    addAndMakeVisible(statusLabel);
    addAndMakeVisible(speedLabel);

    gainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), "GAIN", gainSlider);
    rangeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), "RANGE", rangeSlider);
    quickGrabAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), "quickGRAB", quickGrabSlider);
    speedAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor.getAPVTS(), "SPEED", speedChoice);

    tabGrabber.onClick = [this]() { switchView(false); };
    tabStudio.onClick = [this]() { switchView(true); };
    sidebarTheme.onClick = [this]() {
        lightSidebar = !lightSidebar;
        repaint();
    };
    sizeSmall.onClick = [this]() { setSizeMode("S"); };
    sizeMedium.onClick = [this]() { setSizeMode("M"); };
    sizeFull.onClick = [this]() { setFullScreen(true); };
    recordButton.onClick = [this]() { processor.toggleRecording(); };
    resetButton.onClick = [this]() { processor.resetCapture(); };
    previewButton.onClick = [this]() {
        processor.getAPVTS().getParameter("Preview")->setValueNotifyingHost(
            processor.getAPVTS().getParameter("Preview")->getValue() > 0.5f ? 0.0f : 1.0f);
        repaint();
    };
    dragMidiButton.onClick = [this]() { exportMidi(); };

    speedMinus.onClick = [this]() {
        speedChoice.setSelectedId(juce::jmax(1, speedChoice.getSelectedId() - 1),
                                  juce::sendNotification);
    };
    speedPlus.onClick = [this]() {
        speedChoice.setSelectedId(juce::jmin(3, speedChoice.getSelectedId() + 1),
                                  juce::sendNotification);
    };

    speedChoice.addItem("0.5x", 1);
    speedChoice.addItem("1x", 2);
    speedChoice.addItem("2x", 3);
    speedChoice.setSelectedId(2, juce::dontSendNotification);

    for (int i = 1; i <= 10; ++i)
    {
        auto* button = layerButtons.add(new juce::TextButton(
            juce::String(i) + ". Layer"));
        button->setClickingTogglesState(true);
        button->setToggleState(true, juce::dontSendNotification);
        addAndMakeVisible(button);
    }

    switchView(false);
}

NoteT0T0AudioProcessorEditor::~NoteT0T0AudioProcessorEditor()
{
    gainAttachment.reset();
    rangeAttachment.reset();
    quickGrabAttachment.reset();
    speedAttachment.reset();
}

void NoteT0T0AudioProcessorEditor::switchView(bool studio)
{
    studioVisible = studio;
    spectrogram.setVisible(!studio);
    blobEditor.setVisible(studio);
    tabGrabber.setColour(juce::TextButton::buttonColourId,
                         studio ? juce::Colour(0xff303238) : accent);
    tabStudio.setColour(juce::TextButton::buttonColourId,
                        studio ? accent : juce::Colour(0xff303238));
    repaint();
}

void NoteT0T0AudioProcessorEditor::setSizeMode(const juce::String& mode)
{
    if (mode == "S")
        setSize(820, 540);
    else
        setSize(1120, 700);
}

void NoteT0T0AudioProcessorEditor::exportMidi()
{
    const auto result = processor.getLatestAnalysis();
    juce::FileChooser chooser("Export noteT0T0 10-channel MIDI",
                              juce::File::getSpecialLocation(
                                  juce::File::tempDirectory).getChildFile("notet0t0.mid"),
                              "*.mid");
    if (chooser.browseForFileToSave(true))
    {
        processor.exportMidi(chooser.getResult());
    }
    juce::ignoreUnused(result);
}

void NoteT0T0AudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff090a0d));
    g.setColour(juce::Colour(0xff1d1e22));
    g.fillRect(getLocalBounds().removeFromTop(56));
    g.setColour(juce::Colour(0xff17181c));
    g.fillRect(getLocalBounds().removeFromRight(192).removeFromBottom(84));

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(15.0f, juce::Font::bold));
    g.drawText("note", 16, 16, 48, 20, juce::Justification::left);
    g.setColour(accent);
    g.drawText("T0T0", 48, 16, 48, 20, juce::Justification::left);

    g.setColour(lightSidebar ? juce::Colours::white : juce::Colour(0xff121316));
    g.fillRect(getWidth() - 192, 56, 192, getHeight() - 56);
}

void NoteT0T0AudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();
    auto header = bounds.removeFromTop(56);
    tabGrabber.setBounds(header.removeFromLeft(96).reduced(3));
    tabStudio.setBounds(header.removeFromLeft(118).reduced(3));

    auto side = bounds.removeFromRight(192);
    spectrogram.setBounds(bounds.removeFromTop(bounds.getHeight() - 84));
    blobEditor.setBounds(spectrogram.getBounds());

    auto sideTop = side.removeFromTop(220);
    gainSlider.setBounds(sideTop.removeFromTop(108).reduced(30, 4));
    rangeSlider.setBounds(sideTop.removeFromTop(108).reduced(30, 4));

    quickGrabSlider.setBounds(side.removeFromTop(34).reduced(18, 8));
    speedChoice.setBounds(side.removeFromTop(34).reduced(18, 4));
    recordButton.setBounds(side.removeFromTop(58).reduced(12, 6));
    resetButton.setBounds(side.removeFromTop(36).reduced(12, 3));
    previewButton.setBounds(side.removeFromTop(36).reduced(12, 3));
    dragMidiButton.setBounds(side.removeFromBottom(48).reduced(12, 6));

    speedMinus.setBounds(side.removeFromTop(28).removeFromLeft(52).reduced(3));
    speedLabel.setBounds(side.removeFromTop(28));
    speedPlus.setBounds(side.removeFromTop(28).removeFromLeft(52).reduced(3));

    sidebarTheme.setBounds(getWidth() - 292, 12, 92, 28);
    sizeSmall.setBounds(getWidth() - 192, 12, 44, 28);
    sizeMedium.setBounds(getWidth() - 148, 12, 44, 28);
    sizeFull.setBounds(getWidth() - 104, 12, 44, 28);

    bpmLabel.setBounds(156, 12, 90, 20);
    keyLabel.setBounds(246, 12, 90, 20);
    cpuLabel.setBounds(336, 12, 90, 20);
    statusLabel.setBounds(getWidth() - 392, 38, 180, 18);

    int y = getHeight() - 84;
    int x = 8;
    for (auto* button : layerButtons)
    {
        button->setBounds(x, y + 26, 92, 38);
        x += 96;
        if (x > getWidth() - 210)
            break;
    }
}

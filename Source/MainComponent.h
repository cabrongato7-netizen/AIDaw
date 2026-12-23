#pragma once
#include "DawSession.h"

class MainComponent final : public juce::Component
{
public:
    MainComponent()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &playButton, &stopButton, &undoButton,
                                                                 &redoButton, &exportButton, &bpmSlider })
            addAndMakeVisible (c);

        playButton.onClick   = [this] { session.play(); };
        stopButton.onClick   = [this] { session.stop(); };
        undoButton.onClick   = [this] { session.undo(); refresh(); };
        redoButton.onClick   = [this] { session.redo(); refresh(); };
        exportButton.onClick = [this] { chooseExportFile(); };

        bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
        bpmSlider.setRange (40.0, 240.0, 1.0);
        bpmSlider.setValue (session.getBpm(), juce::dontSendNotification);
        bpmSlider.setTextValueSuffix (" BPM");
        bpmSlider.onValueChange = [this] { session.setBpm (bpmSlider.getValue()); };

        for (int i = 0; i < DawSession::numTracks * DawSession::numSteps; ++i)
        {
            auto* pad = pads.add (new juce::TextButton());
            pad->onClick = [this, i]
            {
                session.toggleStep (i / DawSession::numSteps, i % DawSession::numSteps);
                refresh();
            };
            addAndMakeVisible (pad);
        }

        setSize (900, 280);
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff1c1d21));
        g.setColour (juce::Colours::white);
        const char* names[] { "C2", "C3", "C4", "C5" };

        for (int t = 0; t < DawSession::numTracks; ++t)
            g.drawText (names[t], 10, 56 + t * 52, 40, 52, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto bar = getLocalBounds().removeFromTop (48).reduced (8);

        for (auto* b : { &playButton, &stopButton, &undoButton, &redoButton, &exportButton })
            b->setBounds (bar.removeFromLeft (80).reduced (2));

        bpmSlider.setBounds (bar.removeFromLeft (190).reduced (6, 2));
        const int width = (getWidth() - 60) / DawSession::numSteps;

        for (int i = 0; i < pads.size(); ++i)
            pads[i]->setBounds (juce::Rectangle<int> (50 + (i % DawSession::numSteps) * width,
                                                      56 + (i / DawSession::numSteps) * 52,
                                                      width, 52).reduced (2, 6));
    }

private:
    void refresh()
    {
        for (int i = 0; i < pads.size(); ++i)
        {
            const int step = i % DawSession::numSteps;
            const bool on = session.isStepOn (i / DawSession::numSteps, step);
            pads[i]->setColour (juce::TextButton::buttonColourId,
                                juce::Colour (on ? 0xffff9f43 : (step / 4) % 2 == 0 ? 0xff3a3d45 : 0xff2d3037));
        }
    }

    void chooseExportFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Export WAV", juce::File(), "*.wav");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                if (const auto file = fc.getResult(); file != juce::File())
                    if (! session.exportWav (file.withFileExtension (".wav")))
                        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                "Export failed", "Could not write the file.");
            });
    }

    DawSession session;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, undoButton { "Undo" },
                     redoButton { "Redo" }, exportButton { "Export" };
    juce::Slider bpmSlider;
    juce::OwnedArray<juce::TextButton> pads;
    std::unique_ptr<juce::FileChooser> chooser;
};

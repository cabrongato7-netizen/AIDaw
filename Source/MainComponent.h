#pragma once
#include "PianoRoll.h"

class MainComponent final : public juce::Component
{
public:
    MainComponent()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &playButton, &stopButton, &undoButton,
                 &redoButton, &openButton, &saveButton, &exportButton, &addButton, &bpmSlider, &rollView })
            addAndMakeVisible (c);

        playButton.onClick   = [this] { session.play(); };
        stopButton.onClick   = [this] { session.stop(); };
        undoButton.onClick   = [this] { session.undo(); refresh(); };
        redoButton.onClick   = [this] { session.redo(); refresh(); };
        openButton.onClick   = [this] { chooseFile (Action::open); };
        saveButton.onClick   = [this] { chooseFile (Action::save); };
        exportButton.onClick = [this] { chooseFile (Action::exportWav); };
        addButton.onClick    = [this] { session.addTrack(); selected = session.getNumTracks() - 1; refresh(); };

        bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
        bpmSlider.setRange (40.0, 240.0, 1.0);
        bpmSlider.setTextValueSuffix (" BPM");
        bpmSlider.onValueChange = [this] { session.setBpm (bpmSlider.getValue()); };

        for (int t = 0; t < DawSession::maxTracks; ++t)
        {
            auto* name = names.add (new juce::TextButton ("Track " + juce::String (t + 1)));
            name->onClick = [this, t] { selected = t; refresh(); };
            addChildComponent (name);

            for (int s = 0; s < DawSession::numSteps; ++s)
            {
                auto* pad = pads.add (new juce::TextButton());
                pad->onClick = [this, t, s] { session.toggleStep (t, s); selected = t; refresh(); };
                addChildComponent (pad);
            }
        }

        rollView.setViewedComponent (&roll, false);
        rollView.setScrollBarsShown (true, false);
        roll.onChange = [this] { refreshPads(); };

        setSize (1000, 700);
        refresh();
        rollView.setViewPosition (0, (PianoRoll::highest - 72) * PianoRoll::rowHeight);
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1c1d21)); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8);
        auto bar = area.removeFromTop (32);

        for (auto* b : { &playButton, &stopButton, &undoButton, &redoButton,
                         &openButton, &saveButton, &exportButton, &addButton })
            b->setBounds (bar.removeFromLeft (80).reduced (2));

        bpmSlider.setBounds (bar.removeFromLeft (190).reduced (6, 2));
        area.removeFromTop (6);

        for (int t = 0; t < session.getNumTracks(); ++t)
        {
            auto row = area.removeFromTop (32);
            names[t]->setBounds (row.removeFromLeft (80).reduced (2));
            const int width = row.getWidth() / DawSession::numSteps;

            for (int s = 0; s < DawSession::numSteps; ++s)
                pads[t * DawSession::numSteps + s]->setBounds (row.removeFromLeft (width).reduced (2));
        }

        area.removeFromTop (8);
        rollView.setBounds (area);
        roll.setSize (area.getWidth() - rollView.getScrollBarThickness(), roll.getHeight());
    }

private:
    enum class Action { open, save, exportWav };

    void refresh()
    {
        const int count = session.getNumTracks();
        selected = juce::jlimit (0, count - 1, selected);
        roll.track = selected;
        bpmSlider.setValue (session.getBpm(), juce::dontSendNotification);

        for (int t = 0; t < DawSession::maxTracks; ++t)
        {
            names[t]->setVisible (t < count);
            names[t]->setColour (juce::TextButton::buttonColourId,
                                 juce::Colour (t == selected ? 0xff4b6584 : 0xff25272d));
        }

        refreshPads();
        resized();
        roll.repaint();
    }

    void refreshPads()
    {
        for (int i = 0; i < pads.size(); ++i)
        {
            const int track = i / DawSession::numSteps, step = i % DawSession::numSteps;
            const bool exists = track < session.getNumTracks();
            pads[i]->setVisible (exists);

            if (exists)
                pads[i]->setColour (juce::TextButton::buttonColourId,
                                    juce::Colour (session.isStepOn (track, step) ? 0xffff9f43
                                                  : (step / 4) % 2 == 0 ? 0xff3a3d45 : 0xff2d3037));
        }

        roll.repaint();
    }

    void chooseFile (Action action)
    {
        const bool wav = action == Action::exportWav, opening = action == Action::open;
        const juce::String extension = wav ? ".wav" : ".aidaw";
        chooser = std::make_unique<juce::FileChooser> (wav ? "Export WAV" : opening ? "Open project" : "Save project",
                                                       juce::File(), "*" + extension);
        const int flags = juce::FileBrowserComponent::canSelectFiles
                        | (opening ? juce::FileBrowserComponent::openMode
                                   : juce::FileBrowserComponent::saveMode
                                         | juce::FileBrowserComponent::warnAboutOverwriting);

        chooser->launchAsync (flags, [this, action, extension] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File())
                return;

            bool ok = false;

            if (action == Action::open)
            {
                ok = session.load (file);
                selected = 0;
                refresh();
            }
            else
            {
                file = file.withFileExtension (extension);
                ok = action == Action::save ? session.save (file) : session.exportWav (file);
            }

            if (! ok)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                        "File error", "That did not work: " + file.getFileName());
        });
    }

    DawSession session;
    PianoRoll roll { session };
    juce::Viewport rollView;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, undoButton { "Undo" },
                     redoButton { "Redo" }, openButton { "Open" }, saveButton { "Save" },
                     exportButton { "Export" }, addButton { "+ Track" };
    juce::Slider bpmSlider;
    juce::OwnedArray<juce::TextButton> names, pads;
    std::unique_ptr<juce::FileChooser> chooser;
    int selected = 0;
};

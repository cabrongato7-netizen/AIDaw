#pragma once
#include "UI/ChannelRack.h"
#include "UI/ChatSidebar.h"
#include "UI/Mixer.h"
#include "UI/PianoRoll.h"

class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent()
    {
        for (auto* c : std::initializer_list<juce::Component*> { &playButton, &stopButton, &undoButton, &redoButton,
                 &openButton, &saveButton, &exportButton, &addButton, &bpm, &barsBox, &barBox, &rackView,
                 &rollTab, &mixerTab, &rollView, &chat })
            addAndMakeVisible (c);

        addChildComponent (mixerView);
        rackView.setViewedComponent (&rack, false);
        rollView.setViewedComponent (&roll, false);
        mixerView.setViewedComponent (&mixer, false);
        rackView.setScrollBarsShown (true, false);

        playButton.onClick   = [this] { session.play(); };
        stopButton.onClick   = [this] { session.stop(); };
        undoButton.onClick   = [this] { session.undo(); refresh(); };
        redoButton.onClick   = [this] { session.redo(); refresh(); };
        openButton.onClick   = [this] { chooseFile (Action::open); };
        saveButton.onClick   = [this] { chooseFile (Action::save); };
        exportButton.onClick = [this] { chooseFile (Action::exportWav); };
        addButton.onClick    = [this]
        {
            session.begin ("Add track");
            if (const int t = session.addTrack ("Synth " + juce::String (session.getNumTracks() + 1), false); t >= 0)
                rack.selected = t;
            refresh();
        };

        // LCD tempo readout: drag up or down, or double-click to type.
        bpm.setSliderStyle (juce::Slider::LinearBarVertical);
        bpm.setRange (40.0, 240.0, 0.01);
        bpm.setNumDecimalPlacesToDisplay (2);
        bpm.setTextValueSuffix (" BPM");
        bpm.setSliderSnapsToMousePosition (false);
        bpm.setColour (juce::Slider::textBoxTextColourId, theme::orange);
        bpm.onDragStart = [this] { session.begin ("Tempo"); };
        bpm.onValueChange = [this]
        {
            if (! bpm.isMouseButtonDown())
                session.begin ("Tempo");
            session.setBpm (bpm.getValue());
        };

        for (int i = 1; i <= DawSession::maxBars; ++i)
            barsBox.addItem (juce::String (i) + (i == 1 ? " bar" : " bars"), i);

        barsBox.onChange = [this]
        {
            session.begin ("Pattern length");
            session.setBars (barsBox.getSelectedId());
            refresh();
        };
        barBox.onChange = [this] { rack.bar = barBox.getSelectedId() - 1; rack.repaint(); };

        rollTab.onClick  = [this] { showMixer (false); };
        mixerTab.onClick = [this] { showMixer (true); };
        rack.onChange = [this] { refresh(); };
        roll.onChange = [this] { rack.repaint(); };
        chat.onProjectChanged = [this] { refresh(); };

        setWantsKeyboardFocus (true);
        setSize (1280, 760);
        showMixer (false);
        refresh();
        rollView.setViewPosition (0, (PianoRoll::highest - 72) * PianoRoll::rowHeight);
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background);
        g.setGradientFill ({ theme::header.brighter (0.15f), 0.0f, 0.0f, theme::header.darker (0.2f), 0.0f, 48.0f, false });
        g.fillRect (0, 0, getWidth(), 48);
        g.setColour (theme::border);
        g.fillRect (0, 48, getWidth(), 2);
    }

    void resized() override
    {
        auto area = getLocalBounds();
        auto bar = area.removeFromTop (48).reduced (6, 8);
        bpm.setBounds (bar.removeFromLeft (130));
        bar.removeFromLeft (8);

        for (auto* b : { &playButton, &stopButton, &undoButton, &redoButton, &openButton, &saveButton, &exportButton, &addButton })
            b->setBounds (bar.removeFromLeft (68).reduced (1, 0));

        barsBox.setBounds (bar.removeFromLeft (90).reduced (4, 2));
        barBox.setBounds (bar.removeFromLeft (100).reduced (4, 2));

        area.removeFromTop (2);
        chat.setBounds (area.removeFromRight (320));
        area = area.reduced (6);

        rackView.setBounds (area.removeFromTop (juce::jmin (rack.getHeight(), area.getHeight() / 2)));
        rack.setSize (rackView.getWidth() - rackView.getScrollBarThickness(), rack.getHeight());
        rack.sync();

        area.removeFromTop (6);
        auto tabs = area.removeFromTop (26);
        rollTab.setBounds (tabs.removeFromLeft (100).reduced (1));
        mixerTab.setBounds (tabs.removeFromLeft (100).reduced (1));
        rollView.setBounds (area);
        mixerView.setBounds (area);
        roll.setSize (juce::jmax (area.getWidth() - rollView.getScrollBarThickness(),
                                  PianoRoll::keyWidth + session.getNumSteps() * 10), roll.getHeight());
        mixer.setSize (juce::jmax (area.getWidth(), session.getNumTracks() * Mixer::stripWidth),
                       area.getHeight() - mixerView.getScrollBarThickness());
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        const auto command = juce::ModifierKeys::commandModifier;

        if (key == juce::KeyPress ('z', command, 0))      undoButton.triggerClick();
        else if (key == juce::KeyPress ('y', command, 0)) redoButton.triggerClick();
        else if (key == juce::KeyPress::spaceKey)         (session.isPlaying() ? stopButton : playButton).triggerClick();
        else return false;

        return true;
    }

private:
    enum class Action { open, save, exportWav };

    void showMixer (bool show)
    {
        mixerView.setVisible (show);
        rollView.setVisible (! show);
        mixerTab.setToggleState (show, juce::dontSendNotification);
        rollTab.setToggleState (! show, juce::dontSendNotification);
    }

    // Brings every panel into line with the project.
    void refresh()
    {
        rack.selected = juce::jlimit (0, session.getNumTracks() - 1, rack.selected);
        roll.track = rack.selected;
        bpm.setValue (session.getBpm(), juce::dontSendNotification);
        barsBox.setSelectedId (session.getBars(), juce::dontSendNotification);

        rack.bar = juce::jlimit (0, session.getBars() - 1, rack.bar);
        barBox.clear (juce::dontSendNotification);
        for (int i = 1; i <= session.getBars(); ++i)
            barBox.addItem ("Edit bar " + juce::String (i), i);
        barBox.setSelectedId (rack.bar + 1, juce::dontSendNotification);

        rack.sync();
        mixer.sync();
        resized();
        roll.repaint();
    }

    void timerCallback() override
    {
        playButton.setToggleState (session.isPlaying(), juce::dontSendNotification);
        const int step = session.getPlayStep();

        if (step != roll.playStep)
        {
            roll.playStep = step;
            rack.playStep = step >= 0 && step / 16 == rack.bar ? step % 16 : -1;
            roll.repaint();
            rack.repaint();
        }
    }

    void chooseFile (Action action)
    {
        const bool wav = action == Action::exportWav, opening = action == Action::open;
        const juce::String extension = wav ? ".wav" : ".aidaw";
        chooser = std::make_unique<juce::FileChooser> (wav ? "Export WAV" : opening ? "Open project" : "Save project",
                                                       juce::File(), "*" + extension);
        const int flags = juce::FileBrowserComponent::canSelectFiles
                        | (opening ? juce::FileBrowserComponent::openMode
                                   : juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting);

        chooser->launchAsync (flags, [this, action, extension] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File())
                return;

            bool ok = false;

            if (action == Action::open)
            {
                ok = session.load (file);
                rack.selected = 0;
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
    ChannelRack rack { session };
    PianoRoll roll { session };
    Mixer mixer { session };
    ChatSidebar chat { session };
    juce::Viewport rackView, rollView, mixerView;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" }, undoButton { "Undo" }, redoButton { "Redo" },
                     openButton { "Open" }, saveButton { "Save" }, exportButton { "Export" }, addButton { "+ Track" },
                     rollTab { "Piano Roll" }, mixerTab { "Mixer" };
    juce::Slider bpm;
    juce::ComboBox barsBox, barBox;
    std::unique_ptr<juce::FileChooser> chooser;
};

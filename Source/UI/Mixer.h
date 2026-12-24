#pragma once
#include "../DawSession.h"
#include "../Theme/FLStudioLookAndFeel.h"

// One strip per track with a volume fader.
class Mixer final : public juce::Component
{
public:
    static constexpr int stripWidth = 74;

    explicit Mixer (DawSession& s) : session (s) {}

    void sync()
    {
        while (faders.size() < session.getNumTracks())
        {
            const int track = faders.size();
            auto* f = faders.add (new juce::Slider (juce::Slider::LinearVertical, juce::Slider::TextBoxBelow));
            f->setRange (-60.0, 6.0, 0.1);
            f->setTextValueSuffix (" dB");
            f->onDragStart = [this] { session.begin ("Mix"); };
            f->onValueChange = [this, f, track] { session.setVolumeDb (track, (float) f->getValue()); };
            addAndMakeVisible (f);
        }

        while (faders.size() > session.getNumTracks())
            faders.removeLast();

        for (int i = 0; i < faders.size(); ++i)
            faders[i]->setValue (session.getVolumeDb (i), juce::dontSendNotification);

        resized();
        repaint();
    }

    void resized() override
    {
        for (int i = 0; i < faders.size(); ++i)
            faders[i]->setBounds (i * stripWidth + 4, 28, stripWidth - 8, getHeight() - 34);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::background);

        for (int i = 0; i < faders.size(); ++i)
        {
            g.setColour (theme::panel);
            g.fillRect (i * stripWidth + 1, 0, stripWidth - 2, getHeight());
            g.setColour (theme::text);
            g.drawText (session.getTrackName (i), i * stripWidth, 4, stripWidth, 20, juce::Justification::centred);
        }
    }

private:
    DawSession& session;
    juce::OwnedArray<juce::Slider> faders;
};

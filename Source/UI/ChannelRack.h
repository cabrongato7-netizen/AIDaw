#pragma once
#include "../DawSession.h"
#include "../Theme/FLStudioLookAndFeel.h"

// One row per drum sound or synth track: pan and volume knobs, mute LED, channel button, 16 steps.
class ChannelRack final : public juce::Component
{
public:
    static constexpr int rowHeight = 32, headerWidth = 190;

    explicit ChannelRack (DawSession& s) : session (s) {}

    int selected = 0, bar = 0, playStep = -1;
    std::function<void()> onChange;

    // Call after the project changes. Knobs are only recreated when the row count changes.
    void sync()
    {
        rows = session.getRows();

        if (pans.size() != (int) rows.size())
        {
            pans.clear();
            volumes.clear();

            for (int i = 0; i < (int) rows.size(); ++i)
            {
                addKnob (pans, i, -1.0, 1.0, true);
                addKnob (volumes, i, -60.0, 6.0, false);
            }
        }

        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto& r = rows[(size_t) i];
            pans[i]->setValue (session.getPan (r.track), juce::dontSendNotification);
            volumes[i]->setValue (session.getVolumeDb (r.track), juce::dontSendNotification);
            pans[i]->setVisible (r.firstOfTrack);
            volumes[i]->setVisible (r.firstOfTrack);
            pans[i]->setBounds (18, i * rowHeight + 2, 28, 28);
            volumes[i]->setBounds (48, i * rowHeight + 2, 28, 28);
        }

        setSize (getWidth(), (int) rows.size() * rowHeight);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::panel);

        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto& r = rows[(size_t) i];
            const int y = i * rowHeight;

            g.setColour (session.isMuted (r.track) ? theme::border : theme::led);
            g.fillEllipse (5.0f, (float) y + 12.0f, 9.0f, 9.0f);

            const auto hue = juce::Colour::fromHSV (0.08f + 0.17f * (float) r.track, 0.35f, 0.55f, 1.0f);
            g.setColour (r.track == selected ? theme::orange : hue);
            g.fillRoundedRectangle (82.0f, (float) y + 4.0f, 104.0f, 24.0f, 4.0f);
            g.setColour (theme::border);
            g.drawText (r.name, 82, y + 4, 104, 24, juce::Justification::centred);

            for (int s = 0; s < 16; ++s)
            {
                const int step = bar * 16 + s;
                const bool on = session.hasNote (r.track, r.pitch, step);
                auto colour = on ? theme::orange : juce::Colour ((s / 4) % 2 == 0 ? 0xff444b54 : 0xff6a625e);

                g.setColour (step == playStep ? colour.brighter (0.6f) : colour);
                g.fillRoundedRectangle (juce::Rectangle<float> ((float) headerWidth + (float) s * stepWidth(), (float) y,
                                                                stepWidth(), (float) rowHeight).reduced (1.5f, 4.0f), 3.0f);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = e.y / rowHeight;
        if (i < 0 || i >= (int) rows.size())
            return;

        const auto r = rows[(size_t) i];
        selected = r.track;

        if (e.x < 18)
        {
            session.begin ("Mute");
            session.setMuted (r.track, ! session.isMuted (r.track));
        }
        else if (e.x >= headerWidth)
        {
            const int step = bar * 16 + juce::jmin (15, (int) ((float) (e.x - headerWidth) / stepWidth()));
            session.begin ("Toggle step");

            if (session.hasNote (r.track, r.pitch, step))
                session.removeNote (r.track, r.pitch, step);
            else
                session.addNote (r.track, r.pitch, step);
        }

        if (onChange)
            onChange();
    }

private:
    float stepWidth() const { return (float) (getWidth() - headerWidth) / 16.0f; }

    void addKnob (juce::OwnedArray<juce::Slider>& list, int row, double lo, double hi, bool isPan)
    {
        auto* k = list.add (new juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox));
        k->setRange (lo, hi);
        k->setTooltip (isPan ? "Pan" : "Volume");
        k->onDragStart = [this] { session.begin ("Mix"); };
        k->onValueChange = [this, k, row, isPan]
        {
            const int track = rows[(size_t) row].track;
            if (isPan) session.setPan (track, (float) k->getValue());
            else       session.setVolumeDb (track, (float) k->getValue());
        };
        addAndMakeVisible (k);
    }

    DawSession& session;
    std::vector<DawSession::Row> rows;
    juce::OwnedArray<juce::Slider> pans, volumes;
};

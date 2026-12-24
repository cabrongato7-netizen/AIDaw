#pragma once
#include "../DawSession.h"
#include "../Theme/FLStudioLookAndFeel.h"

// Click to add a note, drag to lengthen, right-click to delete, scroll over a note for velocity.
class PianoRoll final : public juce::Component
{
public:
    static constexpr int lowest = 24, highest = 96, rowHeight = 14, keyWidth = 50;

    explicit PianoRoll (DawSession& s) : session (s) { setSize (800, (highest - lowest + 1) * rowHeight); }

    int track = 0, playStep = -1;
    std::function<void()> onChange;

    void paint (juce::Graphics& g) override
    {
        for (int pitch = lowest; pitch <= highest; ++pitch)
        {
            const int y = (highest - pitch) * rowHeight;
            const bool black = ((0x54a >> (pitch % 12)) & 1) != 0;

            g.setColour (black ? theme::background : theme::panel);
            g.fillRect (keyWidth, y, getWidth() - keyWidth, rowHeight - 1);
            g.setColour (black ? theme::border : juce::Colour (0xffd9dde2));
            g.fillRect (0, y, keyWidth - 2, rowHeight - 1);

            if (pitch % 12 == 0)
            {
                g.setColour (theme::border);
                g.drawText ("C" + juce::String (pitch / 12 - 1), 4, y, keyWidth, rowHeight, juce::Justification::centredLeft);
            }
        }

        for (int step = 0; step <= session.getNumSteps(); ++step)
        {
            g.setColour (step % 16 == 0 ? theme::orange.withAlpha (0.6f) : step % 4 == 0 ? juce::Colour (0xff59616b) : theme::border);
            g.fillRect ((float) keyWidth + (float) step * stepWidth(), 0.0f, 1.0f, (float) getHeight());
        }

        for (const auto& n : session.getNotes (track))
        {
            const juce::Rectangle<float> r ((float) keyWidth + (float) n.step * stepWidth() + 1.0f,
                                            (float) ((highest - n.pitch) * rowHeight),
                                            (float) n.length * stepWidth() - 2.0f, (float) rowHeight - 1.0f);
            g.setColour (theme::mint.withAlpha (0.35f + 0.65f * (float) n.velocity / 127.0f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (juce::Colours::white);
            g.fillRect (r.getX() + 2.0f, r.getCentreY() - 1.0f, juce::jmax (1.0f, (r.getWidth() - 4.0f) * (float) n.velocity / 127.0f), 2.0f);
        }

        if (playStep >= 0)
        {
            g.setColour (theme::orange);
            g.fillRect ((float) keyWidth + (float) playStep * stepWidth(), 0.0f, 2.0f, (float) getHeight());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStart = -1;
        const int step = stepAt (e.x), pitch = highest - e.y / rowHeight;

        if (e.x < keyWidth || step >= session.getNumSteps() || pitch < lowest)
            return;

        if (e.mods.isPopupMenu())
        {
            session.begin ("Delete note");
            session.removeNote (track, pitch, step);
        }
        else
        {
            dragPitch = pitch;
            dragStart = step;

            for (const auto& n : session.getNotes (track))
                if (n.pitch == pitch && step >= n.step && step < n.step + n.length)
                    dragStart = n.step;

            session.begin ("Edit note");

            if (! session.hasNote (track, pitch, step))
                session.addNote (track, pitch, step);
        }

        changed();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStart < 0 || e.getDistanceFromDragStart() < 3)
            return;

        const int end = juce::jlimit (dragStart + 1, session.getNumSteps(), stepAt (e.x) + 1);
        session.setLength (track, dragPitch, dragStart, end - dragStart);
        changed();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int step = stepAt (e.x), pitch = highest - e.y / rowHeight;

        if (e.x >= keyWidth && session.hasNote (track, pitch, step) && wheel.deltaY != 0.0f)
        {
            session.begin ("Velocity");
            session.changeVelocity (track, pitch, step, wheel.deltaY > 0 ? 8 : -8);
            changed();
        }
        else
        {
            juce::Component::mouseWheelMove (e, wheel);
        }
    }

private:
    float stepWidth() const { return (float) (getWidth() - keyWidth) / (float) session.getNumSteps(); }
    int stepAt (int x) const { return juce::jmax (0, (int) ((float) (x - keyWidth) / stepWidth())); }
    void changed() { repaint(); if (onChange) onChange(); }

    DawSession& session;
    int dragStart = -1, dragPitch = 60;
};

#pragma once
#include "DawSession.h"

// Click to add a note, drag to lengthen, right-click to delete, scroll over a note for velocity.
class PianoRoll final : public juce::Component
{
public:
    static constexpr int lowest = 24, highest = 96, rowHeight = 14, keyWidth = 50;

    explicit PianoRoll (DawSession& s) : session (s) { setSize (800, (highest - lowest + 1) * rowHeight); }

    int track = 0;
    std::function<void()> onChange;

    void paint (juce::Graphics& g) override
    {
        for (int pitch = lowest; pitch <= highest; ++pitch)
        {
            const int y = (highest - pitch) * rowHeight;
            const bool black = ((0x54a >> (pitch % 12)) & 1) != 0;   // C#, D#, F#, G#, A#

            g.setColour (juce::Colour (black ? 0xff25272d : 0xff30333a));
            g.fillRect (keyWidth, y, getWidth() - keyWidth, rowHeight - 1);
            g.setColour (black ? juce::Colours::black : juce::Colours::white);
            g.fillRect (0, y, keyWidth - 2, rowHeight - 1);

            if (pitch % 12 == 0)
            {
                g.setColour (juce::Colours::black);
                g.drawText ("C" + juce::String (pitch / 12 - 1), 4, y, keyWidth, rowHeight,
                            juce::Justification::centredLeft);
            }
        }

        g.setColour (juce::Colour (0xff6a6e78));
        for (int step = 0; step <= DawSession::numSteps; step += 4)
            g.fillRect ((float) keyWidth + (float) step * stepWidth(), 0.0f, 1.0f, (float) getHeight());

        for (const auto& n : session.getNotes (track))
        {
            g.setColour (juce::Colour (0xffff9f43).withAlpha (0.3f + 0.7f * (float) n.velocity / 127.0f));
            g.fillRect ((float) keyWidth + (float) n.step * stepWidth() + 1.0f,
                        (float) ((highest - n.pitch) * rowHeight),
                        (float) n.length * stepWidth() - 2.0f, (float) rowHeight - 1.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStart = -1;
        const int step = stepAt (e.x), pitch = highest - e.y / rowHeight;

        if (e.x < keyWidth || step >= DawSession::numSteps || pitch < lowest)
            return;

        const auto* note = noteAt (pitch, step);

        if (e.mods.isPopupMenu())
            session.removeNote (track, pitch, step);
        else
        {
            dragPitch = pitch;

            if (note != nullptr)
            {
                dragStart = note->step;
                session.beginEdit ("Note length");
            }
            else
            {
                dragStart = step;
                session.addNote (track, pitch, step);
            }
        }

        changed();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragStart < 0)
            return;

        const int end = juce::jlimit (dragStart + 1, DawSession::numSteps, stepAt (e.x) + 1);
        session.setLength (track, dragPitch, dragStart, end - dragStart);
        changed();
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const int step = stepAt (e.x), pitch = highest - e.y / rowHeight;

        if (e.x >= keyWidth && noteAt (pitch, step) != nullptr && wheel.deltaY != 0.0f)
        {
            session.changeVelocity (track, pitch, step, wheel.deltaY > 0 ? 8 : -8);
            changed();
        }
        else
        {
            juce::Component::mouseWheelMove (e, wheel);   // scroll the view
        }
    }

private:
    float stepWidth() const { return (float) (getWidth() - keyWidth) / (float) DawSession::numSteps; }
    int stepAt (int x) const { return juce::jmax (0, (int) ((float) (x - keyWidth) / stepWidth())); }

    const DawSession::NoteInfo* noteAt (int pitch, int step)
    {
        notes = session.getNotes (track);

        for (const auto& n : notes)
            if (n.pitch == pitch && step >= n.step && step < n.step + n.length)
                return &n;

        return nullptr;
    }

    void changed()
    {
        repaint();

        if (onChange)
            onChange();
    }

    DawSession& session;
    juce::Array<DawSession::NoteInfo> notes;
    int dragStart = -1, dragPitch = 60;
};

#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
    const juce::Colour background { 0xff1e2226 }, panel { 0xff282d33 }, header { 0xff323840 }, border { 0xff14171a },
        orange { 0xffff8c2a }, mint { 0xff2ee59d }, led { 0xff4ade80 }, text { 0xffd5dbe1 };
}

class FLStudioLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    FLStudioLookAndFeel()
    {
        using namespace theme;
        setColour (juce::ResizableWindow::backgroundColourId, background);
        setColour (juce::TextButton::buttonColourId, header);
        setColour (juce::TextButton::buttonOnColourId, orange);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, border);
        setColour (juce::ComboBox::backgroundColourId, border);
        setColour (juce::ComboBox::outlineColourId, header);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, orange);
        setColour (juce::TextEditor::backgroundColourId, border);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, header);
        setColour (juce::TextEditor::focusedOutlineColourId, orange);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff59616b));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour,
                               bool over, bool down) override
    {
        const auto area = b.getLocalBounds().toFloat().reduced (1.0f);
        auto base = b.getToggleState() ? theme::orange : colour;
        base = down ? base.darker (0.3f) : over ? base.brighter (0.12f) : base;

        if (b.getToggleState())   // LED glow
        {
            g.setColour (theme::orange.withAlpha (0.35f));
            g.fillRoundedRectangle (area.expanded (1.0f), 5.0f);
        }

        g.setGradientFill ({ base.brighter (0.12f), 0.0f, area.getY(), base.darker (0.15f), 0.0f, area.getBottom(), false });
        g.fillRoundedRectangle (area, 4.0f);
        g.setColour (theme::border);
        g.drawRoundedRectangle (area, 4.0f, 1.0f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position,
                           float start, float end, juce::Slider&) override
    {
        const auto centre = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float radius = (float) juce::jmin (w, h) * 0.5f - 2.0f;
        const float angle = start + position * (end - start);

        g.setColour (theme::border);
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));
        g.setColour (juce::Colour (0xff6b737d));
        g.fillEllipse (juce::Rectangle<float> (radius * 1.4f, radius * 1.4f).withCentre (centre));
        g.setColour (theme::orange);
        g.drawLine ({ centre, centre.getPointOnCircumference (radius, angle) }, 2.0f);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float position, float min, float max,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearVertical)
        {
            if (style == juce::Slider::LinearBarVertical)   // LCD readout; the text box draws the digits
            {
                g.fillAll (juce::Colour (0xff0d100f));
                return;
            }

            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, position, min, max, style, s);
            return;
        }

        const float middle = (float) x + (float) w * 0.5f;
        g.setColour (theme::border);
        g.fillRoundedRectangle (middle - 3.0f, (float) y, 6.0f, (float) h, 3.0f);
        g.setColour (juce::Colour (0xff59616b));
        for (int i = 0; i <= 10; ++i)
            g.fillRect (middle + 9.0f, (float) y + (float) h * (float) i / 10.0f, 7.0f, 1.0f);

        g.setColour (juce::Colour (0xffb9c0c8));
        g.fillRoundedRectangle (middle - 13.0f, position - 7.0f, 26.0f, 14.0f, 3.0f);
        g.setColour (theme::orange);
        g.fillRect (middle - 11.0f, position - 1.0f, 22.0f, 2.0f);
    }
};

#include "MainComponent.h"

class AIDawApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "AI DAW"; }
    const juce::String getApplicationVersion() override { return "0.5.0"; }

    void initialise (const juce::String&) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);
        window = std::make_unique<Window>();
    }

    void shutdown() override
    {
        window.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

private:
    struct Window final : juce::DocumentWindow
    {
        Window() : DocumentWindow ("AI DAW", theme::background, allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, false);
            setResizeLimits (1200, 640, 4000, 2400);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    FLStudioLookAndFeel lookAndFeel;
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (AIDawApplication)

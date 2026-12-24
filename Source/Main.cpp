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
            setResizeLimits (900, 560, 8000, 4000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);

            // Maximise on small or scaled screens, so the AI sidebar is never off the edge.
            if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                if (getWidth() >= display->userArea.getWidth() || getHeight() >= display->userArea.getHeight())
                    setFullScreen (true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    FLStudioLookAndFeel lookAndFeel;
    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (AIDawApplication)

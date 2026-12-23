#include "MainComponent.h"

class AIDawApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "AI DAW"; }
    const juce::String getApplicationVersion() override { return "0.4.0"; }

    void initialise (const juce::String&) override { window = std::make_unique<Window>(); }
    void shutdown() override                       { window.reset(); }

private:
    struct Window final : juce::DocumentWindow
    {
        Window() : DocumentWindow ("AI DAW", juce::Colour (0xff1c1d21), allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, false);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }

        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<Window> window;
};

START_JUCE_APPLICATION (AIDawApplication)

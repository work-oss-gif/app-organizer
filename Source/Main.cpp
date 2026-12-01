#include <JuceHeader.h>
#include "MainComponent.h"

class OverdubApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Overdub Desktop"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override { mainWindow = std::make_unique<MainWindow>(); }
    void shutdown() override                       { mainWindow.reset(); }
    void systemRequestedQuit() override            { quit(); }

    class MainWindow : public juce::DocumentWindow
    {
    public:
        MainWindow() : DocumentWindow ("Overdub Desktop", juce::Colour (0xff2b2b2b), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);   // real Windows 11 title bar: minimize / maximize / close
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (960, 600, 10000, 10000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (OverdubApp)

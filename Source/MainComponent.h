#pragma once
#include <JuceHeader.h>
#include "Engine.h"

// DP-style medium-gray colours
namespace Pal
{
    const juce::Colour bg       { 0xff2b2b2b };
    const juce::Colour panel    { 0xff474747 };
    const juce::Colour bar      { 0xff4f4f4f };
    const juce::Colour title    { 0xff5e5e5e };
    const juce::Colour lane     { 0xff454545 };
    const juce::Colour laneSel  { 0xff4f5664 };
    const juce::Colour grid     { 0xff565656 };
    const juce::Colour box      { 0xff2e2e2e };
    const juce::Colour text     { 0xfff0f0f0 };
    const juce::Colour muted    { 0xffcfcfcf };
    const juce::Colour rec      { 0xffff4b52 };
    const juce::Colour play     { 0xff3fd25a };
    const juce::Colour accent   { 0xff6aa8ff };
}

class DarkLook : public juce::LookAndFeel_V4
{
public:
    DarkLook();
};

class MainComponent;

//==============================================================================
class Meter : public juce::Component
{
public:
    std::function<float()> level;
    void paint (juce::Graphics&) override;
};

//==============================================================================
class TrackHeader : public juce::Component
{
public:
    TrackHeader (MainComponent&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    MainComponent& owner; int index;
    juce::Label name;
    juce::TextButton arm { "R" }, mute { "M" }, solo { "S" };
};

//==============================================================================
class LaneView : public juce::Component
{
public:
    explicit LaneView (MainComponent&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    MainComponent& owner;
    int selTrack = -1, selClip = -1;
    static constexpr int rulerH = 28;
};

//==============================================================================
class ChannelStrip : public juce::Component
{
public:
    ChannelStrip (MainComponent&, int index);  // index -1 = master
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    MainComponent& owner; int index;
    juce::Label name;
    juce::OwnedArray<juce::TextButton> slots;
    juce::Slider pan, fader;
    Meter meter;
    juce::TextButton mute { "M" }, solo { "S" }, arm { "R" };
};

//==============================================================================
class PluginWindow : public juce::DocumentWindow
{
public:
    PluginWindow (MainComponent&, juce::AudioPluginInstance&, Track*, int slot, const juce::String& title);
    ~PluginWindow() override;
    void closeButtonPressed() override;
    MainComponent& owner; Track* track; int slot;
};

//==============================================================================
class MainComponent : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    MainComponent();
    ~MainComponent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    Engine engine;
    double pxPerSec = 60.0;
    int rowH = 72;
    int headerW = 220;

    void rebuildTracks();
    void refreshAll();
    void setStatus (const juce::String&);
    void selectTrackForRecording (int index);
    void showSlotMenu (int trackIndex, int slot, juce::Component* target);
    void openPluginEditor (int trackIndex, int slot);
    void closePluginWindow (Track*, int slot);
    void closePluginWindowsFor (Track*);
    void showPluginManager();
    void showAudioSettings();
    void exportMix();
    void record();
    void addTrack();
    void deleteSelectedClip();
    void zoom (double factor);
    void updateLaneSize();

    LaneView lanes { *this };

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    DarkLook look;
    // transport bar
    juce::TextButton toStartBtn { "|<" }, stopBtn { "Stop" }, playBtn { "Play" }, recBtn { "Rec" };
    juce::Label counter, bbt, status;
    juce::Slider tempo;
    juce::ToggleButton click { "Click" };
    juce::TextButton audioBtn { "Audio Settings" }, pluginsBtn { "Plugins..." }, exportBtn { "Export WAV" },
                     addTrackBtn { "+ Track" }, zoomIn { "+" }, zoomOut { "-" };
    juce::Label inputLabel { {}, "Input" };
    Meter inputMeter;

    // tracks area
    juce::Viewport tracksViewport, laneViewport;
    juce::Component tracksArea;
    juce::OwnedArray<TrackHeader> headers;

    // mixer
    juce::Viewport mixerViewport;
    juce::Component mixerArea;
    juce::OwnedArray<ChannelStrip> strips;
    std::unique_ptr<ChannelStrip> masterStrip;

    juce::OwnedArray<PluginWindow> pluginWindows;
    std::unique_ptr<juce::DocumentWindow> pluginManager;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

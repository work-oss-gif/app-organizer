#pragma once
#include <JuceHeader.h>
#include "Engine.h"
#include <set>

// Fixed colours that mean something (same in every theme)
namespace Pal
{
    const juce::Colour rec    { 0xffff4b52 };
    const juce::Colour play   { 0xff3fd25a };
    const juce::Colour accent { 0xff6aa8ff };
    const juce::Colour select { 0xff3d6fbf };
}

// Theme colours (DP Gray / Dark / Light)
struct Theme
{
    juce::Colour bg, panel, bar, title, lane, laneSel, grid, box, text, muted, head, headSel, strip, button;
    static Theme gray();
    static Theme dark();
    static Theme light();
};
extern Theme T;

class Look : public juce::LookAndFeel_V4
{
public:
    void apply();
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
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void refresh();
    MainComponent& owner; int index;
    juce::Label name;
    juce::TextButton arm { "R" }, mute { "M" }, solo { "S" };
private:
    bool resizing = false; int startH = 72;
};

//==============================================================================
class LaneView : public juce::Component
{
public:
    explicit LaneView (MainComponent&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    MainComponent& owner;
    static constexpr int rulerH = 30;
private:
    enum class Drag { none, ruler, part, trimL, trimR };
    Drag drag = Drag::none;
    bool moved = false;
    int downRow = -1, trimTrack = -1, trimClip = -1;
    juce::int64 downPos = 0, trimStart = 0, trimOffset = 0, trimLength = 0;
    int hitClip (int row, int x) const;
    int edgeAt (int row, int x, int& clipIndex) const; // -1 left edge, +1 right edge, 0 none
};

//==============================================================================
class InfoPanel : public juce::Component
{
public:
    explicit InfoPanel (MainComponent&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    MainComponent& owner;
private:
    struct Bite { int track, clip; };
    std::vector<Bite> bites;
    juce::Rectangle<int> listArea, swatchArea;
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
class MainComponent : public juce::Component, public juce::MenuBarModel, private juce::Timer, private juce::ChangeListener
{
public:
    MainComponent();
    ~MainComponent() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
    void menuItemSelected (int, int) override;

    Engine engine;
    double pxPerSec = 60.0;
    int headerW = 220;

    // ----- selection (shared by the timeline, headers, mixer and side panel) -----
    std::set<int> selTracks;
    int primaryTrack = 0;
    std::vector<std::pair<int, int>> selClips;           // (track, clip)
    struct Part { bool on = false; juce::int64 a = 0, b = 0; std::set<int> tracks; } part;
    bool isClipSelected (int t, int c) const;

    // geometry
    int rowTop (int index) const;
    int rowAt (int y) const;              // y inside the lanes (below the ruler)
    int totalRowsHeight() const;
    juce::int64 xToPos (double x) const { return (juce::int64) (x / pxPerSec * engine.getSampleRate()); }
    double posToX (juce::int64 p) const { return (double) p / engine.getSampleRate() * pxPerSec; }

    // actions
    void rebuildTracks();
    void refreshAll();
    void setStatus (const juce::String&);
    void selectTracks (const std::set<int>&, int primary);   // selected tracks are armed
    void selectTrack (int index) { selectTracks ({ index }, index); }
    void showSlotMenu (int trackIndex, int slot, juce::Component* target);
    void openPluginEditor (int trackIndex, int slot);
    void closePluginWindow (Track*, int slot);
    void closePluginWindowsFor (Track*);
    void showPluginManager();
    void showAudioSettings();
    void showShortcuts();
    void exportMix();
    void record();
    void addTrack();
    void deleteTrack (int index);
    void deleteSelection();          // part if any, else selected clips
    void cutPart (bool keepMiddle);
    void splitAtPlayhead();
    void duplicateSelected();
    void selectAllClips();
    void clearSelection();
    void zoom (double factor);
    void nudgeBar (int dir);
    void playFrom (juce::int64 pos);
    void setTheme (int which);       // 0 gray, 1 dark, 2 light
    void setTrackColour (int index, juce::Colour c);
    void showClipMenu (int t, int c, juce::int64 at);
    void showLaneMenu (int t, juce::int64 at);
    void showTrackMenu (int t);
    void updateLaneSize();
    static juce::Array<juce::Colour> swatches();

    LaneView lanes { *this };
    juce::Component tracksArea;
    juce::OwnedArray<TrackHeader> headers;
    int themeIndex = 0;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void updatePartButtons();

    Look look;
    juce::MenuBarComponent menuBar { this };
    // transport bar
    juce::TextButton toStartBtn { "|<" }, backBtn { "<<" }, fwdBtn { ">>" }, stopBtn { "Stop" }, playBtn { "Play" }, recBtn { "Rec" };
    juce::Label counter, bbt, status;
    juce::Slider tempo;
    juce::ToggleButton click { "Click" }, countoffBtn { "Count-off" }, loopBtn { "Loop" };
    juce::TextButton audioBtn { "Audio Settings" }, pluginsBtn { "Plugins..." }, exportBtn { "Export WAV" },
                     addTrackBtn { "+ Track" }, zoomIn { "+" }, zoomOut { "-" },
                     delPartBtn { "Delete part" }, splitPartBtn { "Split into own clip" }, clearPartBtn { "Clear" };
    juce::Label partLabel;
    juce::Label inputLabel { {}, "Input" };
    Meter inputMeter;

    juce::Viewport tracksViewport, laneViewport;
    InfoPanel side { *this };

    juce::Viewport mixerViewport;
    juce::Component mixerArea;
    juce::OwnedArray<ChannelStrip> strips;
    std::unique_ptr<ChannelStrip> masterStrip;

    juce::OwnedArray<PluginWindow> pluginWindows;
    std::unique_ptr<juce::DocumentWindow> pluginManager;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

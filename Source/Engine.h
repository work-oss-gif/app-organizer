#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include <map>
#include <set>

// One recorded piece of audio placed on a track.
struct Clip
{
    std::shared_ptr<juce::AudioBuffer<float>> audio; // the whole take (mono or stereo)
    juce::int64 start = 0;      // where it sits on the timeline (samples)
    juce::int64 offset = 0;     // first sample of the take that is used (for trims)
    juce::int64 length = 0;     // how many samples are used
    juce::String name;
    std::vector<float> peaks;   // min/max pairs for drawing the waveform
    juce::File file;            // where the take was saved as WAV
};

static constexpr int numInsertSlots = 4;

// One track: clips + a 4-slot VST3 insert rack + fader/pan/mute/solo/arm.
struct Track
{
    juce::String name;
    juce::Colour colour;
    std::vector<Clip> clips;

    std::array<std::unique_ptr<juce::AudioPluginInstance>, numInsertSlots> slots;
    std::array<std::atomic<bool>, numInsertSlots> bypass {};

    std::atomic<float> gainDb { 0.0f };
    std::atomic<float> pan { 0.0f };     // -1 .. +1
    std::atomic<bool> mute { false }, solo { false }, armed { false };
    std::atomic<float> meter { 0.0f };   // peak level for the UI
    int height = 72;                     // track height in the timeline (pixels)
};

class Engine : public juce::AudioIODeviceCallback
{
public:
    Engine();
    ~Engine() override;

    // --- devices + plugins ---
    juce::AudioDeviceManager deviceManager;
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    juce::File appDataDir() const;
    void saveKnownPlugins();

    // --- tracks (structural changes happen on the message thread under 'lock') ---
    juce::CriticalSection lock;
    std::vector<std::shared_ptr<Track>> tracks;
    std::shared_ptr<Track> addTrack (const juce::String& name);
    void removeTrack (int index);

    // --- transport ---
    void play();
    void stop();               // stop; if already stopped, go back to start
    void toStart();
    void setPosition (juce::int64 samples);
    juce::int64 getPosition() const { return position.load(); }
    bool isPlaying() const { return playing.load(); }
    bool isRecording() const { return recording.load(); }
    bool isCounting() const { return counting.load(); }
    bool startRecording (juce::String& error);   // records input 1 onto every armed track (after the count-off)
    void setArmed (int trackIndex, bool on);      // while recording this punches the track in / out
    std::atomic<bool> countoff { true };
    std::atomic<bool> loop { false };
    std::atomic<juce::int64> loopStart { 0 }, loopEnd { 0 };
    double getSampleRate() const { return sampleRate.load(); }
    std::atomic<double> tempo { 120.0 };
    std::atomic<bool> metronome { true };
    std::atomic<float> masterGainDb { 0.0f };
    std::atomic<float> masterMeter { 0.0f }, inputMeter { 0.0f };
    juce::int64 recordStart() const { return recStart; }
    juce::int64 recordedSamples() const { return recWritePos.load(); }

    // --- plugins in insert slots ---
    bool loadPlugin (int trackIndex, int slot, const juce::PluginDescription& desc, juce::String& error);
    void removePlugin (int trackIndex, int slot);

    // --- editing ---
    void deleteClip (int trackIndex, int clipIndex);
    bool splitClip (int trackIndex, int clipIndex, juce::int64 at);
    void cutRange (const std::set<int>& trackIndexes, juce::int64 a, juce::int64 b, bool keepMiddleAsClip);
    void duplicateClip (int trackIndex, int clipIndex);
    void trimClip (int trackIndex, int clipIndex, juce::int64 start, juce::int64 offset, juce::int64 length);

    // --- export: renders the whole song through all plugins to a WAV file ---
    bool exportMix (const juce::File& file, juce::String& error, std::function<void (double)> progress);
    juce::int64 songLength() const;

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;

    std::function<void()> onTakeFinished; // called on the message thread after a take is saved

private:
    void renderBlock (juce::AudioBuffer<float>& out, juce::int64 pos, int numSamples, bool withClick);
    void addClicks (juce::AudioBuffer<float>& out, juce::int64 pos, int numSamples);
    void finishRecording();
    void prepareAllPlugins();
    static std::vector<float> makePeaks (const juce::AudioBuffer<float>&, juce::int64 offset, juce::int64 length);

    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<int> blockSize { 512 };
    std::atomic<juce::int64> position { 0 };
    std::atomic<bool> playing { false }, recording { false };

    juce::AudioBuffer<float> trackBuf, mixBuf;
    juce::MidiBuffer midi;

    std::unique_ptr<juce::AudioBuffer<float>> recBuffer;
    std::atomic<juce::int64> recWritePos { 0 };
    juce::int64 recStart = 0;
    struct Seg { juce::int64 a, b; };
    std::map<Track*, std::vector<Seg>> recLog;   // when each track was armed during the take
    std::atomic<bool> counting { false };
    juce::int64 countPos = 0;
    int takeCounter = 0;

    double clickPhase = 0.0; int clickRemaining = 0; float clickFreq = 1000.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Engine)
};

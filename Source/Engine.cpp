#include "Engine.h"

using namespace juce;

static const Colour trackColours[] = { Colour (0xffff7b8a), Colour (0xffff9f43), Colour (0xff6fd36f), Colour (0xff5fb8ff),
                                       Colour (0xffc99bff), Colour (0xff4fd8d8), Colour (0xfff2d84b), Colour (0xffff8fc4) };

Engine::Engine()
{
    addDefaultFormatsToManager (formatManager);
    trackBuf.setSize (8, 4096);   // work buffers exist even if no sound card starts
    mixBuf.setSize (2, 4096);

    auto listFile = appDataDir().getChildFile ("plugins.xml");
    if (listFile.existsAsFile())
        if (auto xml = parseXML (listFile))
            knownPlugins.recreateFromXml (*xml);

    auto err = deviceManager.initialiseWithDefaultDevices (2, 2);
    if (err.isNotEmpty())
    {
        DBG ("Audio device: " << err);
    }
    deviceManager.addAudioCallback (this);
}

Engine::~Engine()
{
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
    const ScopedLock sl (lock);
    tracks.clear();
}

File Engine::appDataDir() const
{
    auto dir = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Overdub Desktop");
    dir.createDirectory();
    return dir;
}

void Engine::saveKnownPlugins()
{
    if (auto xml = knownPlugins.createXml())
        xml->writeTo (appDataDir().getChildFile ("plugins.xml"));
}

std::shared_ptr<Track> Engine::addTrack (const String& name)
{
    auto t = std::make_shared<Track>();
    t->name = name;
    {
        const ScopedLock sl (lock);
        t->colour = trackColours[tracks.size() % 8];
        tracks.push_back (t);
    }
    return t;
}

void Engine::removeTrack (int index)
{
    std::shared_ptr<Track> gone;
    {
        const ScopedLock sl (lock);
        if (index < 0 || index >= (int) tracks.size()) return;
        gone = tracks[(size_t) index];
        tracks.erase (tracks.begin() + index);
    }
    gone.reset(); // plugins are released here, outside the audio lock
}

//==============================================================================
void Engine::play()
{
    if (! recording) playing = true;
}

void Engine::stop()
{
    if (counting)
    {
        counting = false;
        recBuffer.reset();
        return;
    }
    if (recording)
    {
        recording = false;
        playing = false;
        finishRecording();
    }
    else if (playing)
        playing = false;
    else
        position = 0;
}

void Engine::toStart()
{
    if (! recording) position = 0;
}

void Engine::setPosition (int64 samples)
{
    if (! recording) position = jmax ((int64) 0, samples);
}

bool Engine::startRecording (String& error)
{
    if (recording || counting) return false;
    bool anyArmed = false;
    {
        const ScopedLock sl (lock);
        for (auto& t : tracks) anyArmed = anyArmed || t->armed.load();
    }
    if (! anyArmed) { error = "Arm a track first (select it, or click its R button)."; return false; }

    auto* dev = deviceManager.getCurrentAudioDevice();
    if (dev == nullptr || dev->getActiveInputChannels().countNumberOfSetBits() == 0)
    {
        error = "No microphone input is turned on. Open Audio Settings and pick an input.";
        return false;
    }

    // room for 10 minutes; allocated here (not on the audio thread)
    recBuffer = std::make_unique<AudioBuffer<float>> (1, (int) (getSampleRate() * 600.0));
    recBuffer->clear();
    recWritePos = 0;
    playing = false;
    recStart = position.load();
    {
        const ScopedLock sl (lock);
        recLog.clear();
        for (auto& t : tracks)
            if (t->armed) recLog[t.get()].push_back ({ recStart, -1 });
    }
    if (countoff) { countPos = 0; counting = true; }   // 4 clicks first, then recording starts
    else { recording = true; playing = true; }
    return true;
}

void Engine::setArmed (int trackIndex, bool on)
{
    const ScopedLock sl (lock);
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return;
    auto* t = tracks[(size_t) trackIndex].get();
    if (t->armed.load() == on) return;
    t->armed = on;
    if (recording || counting)
    {
        const auto p = counting ? recStart : position.load();
        auto& segs = recLog[t];
        if (on) segs.push_back ({ p, -1 });
        else if (! segs.empty() && segs.back().b < 0) segs.back().b = p;
    }
}

void Engine::finishRecording()
{
    const auto len = recWritePos.load();
    auto sr = getSampleRate();
    if (recBuffer == nullptr || len < (int64) (sr * 0.1)) { recBuffer.reset(); return; }

    auto take = std::make_shared<AudioBuffer<float>> (1, (int) len);
    take->copyFrom (0, 0, *recBuffer, 0, 0, (int) len);
    recBuffer.reset();
    ++takeCounter;

    // keep the take safe on disk: Documents\Overdub Desktop\Takes
    auto dir = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Overdub Desktop").getChildFile ("Takes");
    dir.createDirectory();
    auto file = dir.getNonexistentChildFile ("Take " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"), ".wav");
    {
        WavAudioFormat wav;
        if (auto stream = std::unique_ptr<OutputStream> (file.createOutputStream()))
        {
            auto options = AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (1).withBitsPerSample (24);
            if (auto writer = wav.createWriterFor (stream, options))
                writer->writeFromAudioSampleBuffer (*take, 0, take->getNumSamples());
        }
    }

    auto peaks = makePeaks (*take, 0, len);
    {
        const ScopedLock sl (lock);
        const auto end = recStart + len;
        for (auto& tp : tracks)
        {
            auto it = recLog.find (tp.get());
            if (it == recLog.end()) continue;
            for (auto seg : it->second)
            {
                // one clip for every stretch this track was armed (punch in / out)
                const auto a = jmax (seg.a, recStart), b = jmin (seg.b < 0 ? end : seg.b, end);
                if (b - a < (int64) (sr * 0.05)) continue;
                Clip c;
                c.audio = take; c.start = a; c.offset = a - recStart; c.length = b - a;
                c.name = tp->name + " Take " + String ((int) tp->clips.size() + 1);
                c.peaks = peaks; c.file = file;
                tp->clips.push_back (std::move (c));
            }
        }
        recLog.clear();
    }
    if (onTakeFinished) onTakeFinished();
}

std::vector<float> Engine::makePeaks (const AudioBuffer<float>& b, int64 offset, int64 length)
{
    const int step = 256;
    std::vector<float> p;
    p.reserve ((size_t) (length / step + 1) * 2);
    for (int64 s = 0; s < length; s += step)
    {
        float lo = 0, hi = 0;
        const auto n = (int) jmin ((int64) step, length - s);
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto r = b.findMinMax (ch, (int) (offset + s), n);
            lo = jmin (lo, r.getStart()); hi = jmax (hi, r.getEnd());
        }
        p.push_back (lo); p.push_back (hi);
    }
    return p;
}

void Engine::deleteClip (int trackIndex, int clipIndex)
{
    const ScopedLock sl (lock);
    if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return;
    auto& clips = tracks[(size_t) trackIndex]->clips;
    if (clipIndex >= 0 && clipIndex < (int) clips.size())
        clips.erase (clips.begin() + clipIndex);
}

bool Engine::splitClip (int ti, int ci, int64 at)
{
    const ScopedLock sl (lock);
    if (ti < 0 || ti >= (int) tracks.size()) return false;
    auto& clips = tracks[(size_t) ti]->clips;
    if (ci < 0 || ci >= (int) clips.size()) return false;
    auto c = clips[(size_t) ci];
    const auto minLen = (int64) (getSampleRate() * 0.01);
    if (at <= c.start + minLen || at >= c.start + c.length - minLen) return false;
    Clip right = c;
    right.start = at; right.offset = c.offset + (at - c.start); right.length = c.start + c.length - at;
    clips[(size_t) ci].length = at - c.start;
    clips.insert (clips.begin() + ci + 1, right);
    return true;
}

void Engine::cutRange (const std::set<int>& trackIndexes, int64 a, int64 b, bool keepMiddle)
{
    const ScopedLock sl (lock);
    const auto minLen = (int64) (getSampleRate() * 0.01);
    for (auto ti : trackIndexes)
    {
        if (ti < 0 || ti >= (int) tracks.size()) continue;
        std::vector<Clip> out;
        for (auto& c : tracks[(size_t) ti]->clips)
        {
            const auto end = c.start + c.length;
            if (end <= a || c.start >= b) { out.push_back (c); continue; }
            auto piece = [&c] (int64 s0, int64 e0) { Clip p = c; p.start = s0; p.offset = c.offset + (s0 - c.start); p.length = e0 - s0; return p; };
            if (c.start < a && a - c.start > minLen) out.push_back (piece (c.start, a));
            const auto ms = jmax (a, c.start), me = jmin (b, end);
            if (keepMiddle && me - ms > minLen) out.push_back (piece (ms, me));
            if (end > b && end - b > minLen) out.push_back (piece (b, end));
        }
        tracks[(size_t) ti]->clips = std::move (out);
    }
}

void Engine::duplicateClip (int ti, int ci)
{
    const ScopedLock sl (lock);
    if (ti < 0 || ti >= (int) tracks.size()) return;
    auto& clips = tracks[(size_t) ti]->clips;
    if (ci < 0 || ci >= (int) clips.size()) return;
    Clip copy = clips[(size_t) ci];
    copy.start += copy.length;
    clips.push_back (copy);
}

void Engine::trimClip (int ti, int ci, int64 start, int64 offset, int64 length)
{
    const ScopedLock sl (lock);
    if (ti < 0 || ti >= (int) tracks.size()) return;
    auto& clips = tracks[(size_t) ti]->clips;
    if (ci < 0 || ci >= (int) clips.size()) return;
    auto& c = clips[(size_t) ci];
    const auto full = (int64) c.audio->getNumSamples();
    offset = jlimit ((int64) 0, full - 1, offset);
    length = jlimit ((int64) 1, full - offset, length);
    c.start = jmax ((int64) 0, start); c.offset = offset; c.length = length;
}

int64 Engine::songLength() const
{
    int64 end = 0;
    const ScopedLock sl (lock);
    for (auto& t : tracks)
        for (auto& c : t->clips)
            end = jmax (end, c.start + c.length);
    return end;
}

//==============================================================================
bool Engine::loadPlugin (int trackIndex, int slot, const PluginDescription& desc, String& error)
{
    if (slot < 0 || slot >= numInsertSlots) return false;
    auto instance = formatManager.createPluginInstance (desc, getSampleRate(), blockSize.load(), error);
    if (instance == nullptr)
    {
        if (error.isEmpty()) error = "The plugin could not be opened.";
        return false;
    }

    // ask for plain stereo in / stereo out
    auto layout = instance->getBusesLayout();
    if (layout.inputBuses.size() > 0)  layout.inputBuses.getReference (0)  = AudioChannelSet::stereo();
    if (layout.outputBuses.size() > 0) layout.outputBuses.getReference (0) = AudioChannelSet::stereo();
    instance->setBusesLayout (layout);
    instance->prepareToPlay (getSampleRate(), blockSize.load());

    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock sl (lock);
        if (trackIndex < 0 || trackIndex >= (int) tracks.size()) return false;
        auto& t = *tracks[(size_t) trackIndex];
        old = std::move (t.slots[(size_t) slot]);
        t.slots[(size_t) slot] = std::move (instance);
        t.bypass[(size_t) slot] = false;
    }
    old.reset();
    return true;
}

void Engine::removePlugin (int trackIndex, int slot)
{
    std::unique_ptr<AudioPluginInstance> old;
    {
        const ScopedLock sl (lock);
        if (trackIndex < 0 || trackIndex >= (int) tracks.size() || slot < 0 || slot >= numInsertSlots) return;
        old = std::move (tracks[(size_t) trackIndex]->slots[(size_t) slot]);
    }
    old.reset();
}

void Engine::prepareAllPlugins()
{
    const ScopedLock sl (lock);
    for (auto& t : tracks)
        for (auto& p : t->slots)
            if (p != nullptr) p->prepareToPlay (getSampleRate(), blockSize.load());
}

//==============================================================================
void Engine::renderBlock (AudioBuffer<float>& out, int64 pos, int n, bool withClick)
{
    out.clear (0, n);
    bool anySolo = false;
    for (auto& t : tracks) anySolo = anySolo || t->solo.load();

    for (auto& tp : tracks)
    {
        auto& t = *tp;
        for (int ch = 0; ch < trackBuf.getNumChannels(); ++ch) trackBuf.clear (ch, 0, n);

        // 1) clips -> track buffer
        for (auto& c : t.clips)
        {
            const auto s0 = jmax (pos, c.start), e0 = jmin (pos + n, c.start + c.length);
            if (s0 >= e0) continue;
            const auto src = (int) (c.offset + (s0 - c.start)), dst = (int) (s0 - pos), len = (int) (e0 - s0);
            for (int ch = 0; ch < 2; ++ch)
                trackBuf.addFrom (ch, dst, *c.audio, jmin (ch, c.audio->getNumChannels() - 1), src, len);
        }

        // 2) insert rack (VST3 plugins, top to bottom)
        for (int sIdx = 0; sIdx < numInsertSlots; ++sIdx)
        {
            auto* p = t.slots[(size_t) sIdx].get();
            if (p == nullptr || t.bypass[(size_t) sIdx]) continue;
            const int nch = jlimit (2, trackBuf.getNumChannels(), jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()));
            AudioBuffer<float> view (trackBuf.getArrayOfWritePointers(), nch, n);
            midi.clear();
            p->processBlock (view, midi);
        }

        // 3) fader + pan (constant power), mute / solo
        const bool silent = t.mute || (anySolo && ! t.solo);
        const float g = silent ? 0.0f : Decibels::decibelsToGain (t.gainDb.load(), -60.0f);
        const float ang = (t.pan.load() + 1.0f) * MathConstants<float>::pi * 0.25f;
        const float lg = g * std::cos (ang) * MathConstants<float>::sqrt2, rg = g * std::sin (ang) * MathConstants<float>::sqrt2;
        out.addFrom (0, 0, trackBuf, 0, 0, n, lg);
        out.addFrom (1, 0, trackBuf, 1, 0, n, rg);
        const float peak = jmax (trackBuf.getMagnitude (0, 0, n) * lg, trackBuf.getMagnitude (1, 0, n) * rg);
        t.meter = jmax (peak, t.meter.load() * 0.85f);
    }

    out.applyGain (0, n, Decibels::decibelsToGain (masterGainDb.load(), -60.0f));
    masterMeter = jmax (out.getMagnitude (0, n), masterMeter.load() * 0.85f);

    // metronome click (not included in exports)
    if (withClick && metronome) addClicks (out, pos, n);
}

void Engine::addClicks (AudioBuffer<float>& out, int64 pos, int n)
{
    const double sr = getSampleRate(), beatLen = sr * 60.0 / jmax (20.0, tempo.load());
    auto beat = (int64) std::ceil ((double) pos / beatLen);
    for (int i = 0; i < n; ++i)
    {
        if ((double) (pos + i) >= (double) beat * beatLen)
        {
            clickRemaining = (int) (sr * 0.03);
            clickFreq = (beat % 4 == 0) ? 1600.0f : 1000.0f;
            clickPhase = 0;
            ++beat;
        }
        if (clickRemaining > 0)
        {
            const float env = (float) clickRemaining / (float) (sr * 0.03);
            const float v = 0.25f * env * (float) std::sin (clickPhase);
            clickPhase += MathConstants<double>::twoPi * clickFreq / sr;
            out.addSample (0, i, v); out.addSample (1, i, v);
            --clickRemaining;
        }
    }
}

void Engine::audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut,
                                               int n, const AudioIODeviceCallbackContext&)
{
    if (n > mixBuf.getNumSamples())
    {
        for (int ch = 0; ch < numOut; ++ch) if (out[ch] != nullptr) FloatVectorOperations::clear (out[ch], n);
        return;
    }

    // input meter + recording (input 1)
    const float* mic = (numIn > 0) ? in[0] : nullptr;
    if (mic != nullptr)
    {
        auto r = FloatVectorOperations::findMinAndMax (mic, n);
        inputMeter = jmax (jmax (std::abs (r.getStart()), std::abs (r.getEnd())), inputMeter.load() * 0.85f);
    }
    if (recording && recBuffer != nullptr)
    {
        const auto w = recWritePos.load();
        const auto room = (int) jmin ((int64) n, (int64) recBuffer->getNumSamples() - w);
        if (room > 0)
        {
            if (mic != nullptr) recBuffer->copyFrom (0, (int) w, mic, room);
            recWritePos = w + room;
        }
    }

    if (counting)
    {
        // count-off: 4 clicks, then recording starts at the same spot
        mixBuf.clear (0, n);
        addClicks (mixBuf, countPos, n);
        countPos += n;
        const double beatLen = getSampleRate() * 60.0 / jmax (20.0, tempo.load());
        if ((double) countPos >= 4.0 * beatLen) { counting = false; recording = true; playing = true; }
    }
    else if (playing)
    {
        const ScopedTryLock sl (lock);
        if (sl.isLocked())
        {
            renderBlock (mixBuf, position.load(), n, true);
            position += n;
            const auto ls = loopStart.load(), le = loopEnd.load();
            if (loop && ! recording && le > ls && position.load() >= le) position = ls;
        }
        else mixBuf.clear (0, n);
    }
    else
    {
        mixBuf.clear (0, n);
        masterMeter = masterMeter.load() * 0.85f;
        const ScopedTryLock sl (lock);
        if (sl.isLocked()) for (auto& t : tracks) t->meter = t->meter.load() * 0.85f;
    }

    for (int ch = 0; ch < numOut; ++ch)
        if (out[ch] != nullptr)
        {
            if (ch < 2) FloatVectorOperations::copy (out[ch], mixBuf.getReadPointer (ch), n);
            else FloatVectorOperations::clear (out[ch], n);
        }
}

void Engine::audioDeviceAboutToStart (AudioIODevice* device)
{
    sampleRate = device->getCurrentSampleRate();
    blockSize = device->getCurrentBufferSizeSamples();
    const int maxBlock = jmax (4096, blockSize.load() * 2);
    trackBuf.setSize (8, maxBlock);
    mixBuf.setSize (2, maxBlock);
    prepareAllPlugins();
}

void Engine::audioDeviceStopped() {}

//==============================================================================
bool Engine::exportMix (const File& file, String& error, std::function<void (double)> progress)
{
    if (recording) { error = "Stop recording first."; return false; }
    playing = false;
    const auto len = songLength();
    if (len <= 0) { error = "Nothing to export yet. Record a take first."; return false; }

    deviceManager.removeAudioCallback (this);   // take the engine off the sound card while we render
    bool ok = false;
    {
        file.deleteFile();
        WavAudioFormat wav;
        std::unique_ptr<OutputStream> stream (file.createOutputStream());
        auto options = AudioFormatWriterOptions().withSampleRate (getSampleRate()).withNumChannels (2).withBitsPerSample (24);
        if (stream != nullptr)
        {
            if (auto writer = wav.createWriterFor (stream, options))
            {
                prepareAllPlugins();
                const int bs = jlimit (64, jmin (trackBuf.getNumSamples(), mixBuf.getNumSamples()), blockSize.load());
                const auto total = len + (int64) (getSampleRate() * 2.0); // 2 s tail for reverbs / delays
                for (int64 p = 0; p < total; p += bs)
                {
                    const int n = (int) jmin ((int64) bs, total - p);
                    {
                        const ScopedLock sl (lock);
                        renderBlock (mixBuf, p, n, false);
                    }
                    writer->writeFromAudioSampleBuffer (mixBuf, 0, n);
                    if (progress) progress ((double) p / (double) total);
                }
                ok = true;
            }
        }
        if (! ok) error = "Could not write the WAV file.";
    }
    deviceManager.addAudioCallback (this);
    return ok;
}

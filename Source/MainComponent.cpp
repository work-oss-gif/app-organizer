#include "MainComponent.h"

using namespace juce;

//==============================================================================
DarkLook::DarkLook()
{
    auto scheme = LookAndFeel_V4::ColourScheme ({ Pal::panel, Pal::bar, Pal::box, Colour (0xff222222), Pal::text,
                                                  Colour (0xff5c5c5c), Colours::white, Pal::accent, Pal::text });
    setColourScheme (scheme);
    setColour (TextButton::buttonColourId, Colour (0xff5c5c5c));
    setColour (TextButton::buttonOnColourId, Pal::accent.darker (0.3f));
    setColour (TextButton::textColourOffId, Pal::text);
    setColour (Slider::thumbColourId, Colour (0xffd9d9d9));
    setColour (Slider::trackColourId, Pal::accent);
    setColour (Slider::rotarySliderFillColourId, Pal::accent);
    setColour (Label::textColourId, Pal::text);
    setColour (DocumentWindow::backgroundColourId, Pal::panel);
    setColour (ResizableWindow::backgroundColourId, Pal::panel);
    setColour (PopupMenu::backgroundColourId, Colour (0xff2f2f2f));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff3d6fbf));
}

static String timeText (double sec)
{
    const int m = (int) (sec / 60.0);
    return String (m) + ":" + String (std::fmod (sec, 60.0), 2).paddedLeft ('0', 5);
}

//==============================================================================
void Meter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff1a1a1a));
    g.fillRect (r);
    const float v = level ? level() : 0.0f;
    const float db = v > 0.00001f ? Decibels::gainToDecibels (v) : -60.0f;
    const float frac = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    const bool vertical = r.getHeight() > r.getWidth();
    ColourGradient grad = vertical ? ColourGradient (Pal::play, r.getBottomLeft(), Pal::rec, r.getTopLeft(), false)
                                   : ColourGradient (Pal::play, r.getTopLeft(), Pal::rec, r.getTopRight(), false);
    grad.addColour (0.7, Pal::play); grad.addColour (0.87, Colour (0xffffe14d));
    g.setGradientFill (grad);
    if (vertical) g.fillRect (r.withTop (r.getBottom() - r.getHeight() * frac));
    else g.fillRect (r.withWidth (r.getWidth() * frac));
}

//==============================================================================
TrackHeader::TrackHeader (MainComponent& o, int i) : owner (o), index (i)
{
    addAndMakeVisible (name);
    name.setEditable (false, true, false);
    name.setColour (Label::textColourId, Colour (0xff141414));
    name.setFont (FontOptions (13.0f, Font::bold));
    name.onTextChange = [this] { const ScopedLock sl (owner.engine.lock); if (index < (int) owner.engine.tracks.size()) owner.engine.tracks[(size_t) index]->name = name.getText(); owner.refreshAll(); };
    for (auto* b : { &arm, &mute, &solo })
    {
        addAndMakeVisible (*b);
        b->setClickingTogglesState (true);
    }
    arm.setColour (TextButton::buttonOnColourId, Pal::rec);
    mute.setColour (TextButton::buttonOnColourId, Colour (0xffffb02e));
    solo.setColour (TextButton::buttonOnColourId, Colour (0xffffe14d));
    mute.setColour (TextButton::textColourOnId, Colours::black);
    solo.setColour (TextButton::textColourOnId, Colours::black);
    auto& t = *owner.engine.tracks[(size_t) index];
    arm.onClick  = [this, &t] { t.armed = arm.getToggleState(); owner.refreshAll(); };
    mute.onClick = [this, &t] { t.mute = mute.getToggleState(); owner.refreshAll(); };
    solo.onClick = [this, &t] { t.solo = solo.getToggleState(); owner.refreshAll(); };
    arm.setTooltip ("Arm for recording");
    refresh();
}

void TrackHeader::refresh()
{
    auto& t = *owner.engine.tracks[(size_t) index];
    name.setText (t.name, dontSendNotification);
    arm.setToggleState (t.armed, dontSendNotification);
    mute.setToggleState (t.mute, dontSendNotification);
    solo.setToggleState (t.solo, dontSendNotification);
    repaint();
}

void TrackHeader::paint (Graphics& g)
{
    auto& t = *owner.engine.tracks[(size_t) index];
    g.fillAll (owner.lanes.selTrack == index ? Colour (0xff5b6577) : Colour (0xff4d4d4d));
    g.setColour (t.colour);
    g.fillRect (6, 8, getWidth() - 12, 24);
    g.setColour (Colour (0xff2e2e2e));
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void TrackHeader::resized()
{
    name.setBounds (10, 8, getWidth() - 20, 24);
    int x = 8;
    for (auto* b : { &arm, &mute, &solo }) { b->setBounds (x, 38, 34, 24); x += 38; }
}

void TrackHeader::mouseDown (const MouseEvent&) { owner.selectTrackForRecording (index); }

//==============================================================================
LaneView::LaneView (MainComponent& o) : owner (o) {}

void LaneView::paint (Graphics& g)
{
    auto& e = owner.engine;
    const double sr = e.getSampleRate(), px = owner.pxPerSec;
    const double beatSec = 60.0 / jmax (20.0, e.tempo.load()), barSec = beatSec * 4.0;
    g.fillAll (Colour (0xff404040));

    // ruler
    g.setColour (Colour (0xff4a4a4a));
    g.fillRect (0, 0, getWidth(), rulerH);
    g.setFont (FontOptions (11.0f));
    for (int bar = 0; bar * barSec * px < getWidth(); ++bar)
    {
        const int x = (int) (bar * barSec * px);
        g.setColour (Colour (0xff8a8a8a)); g.drawVerticalLine (x, 6.0f, (float) rulerH);
        g.setColour (Pal::text); g.drawText (String (bar + 1), x + 3, 3, 40, 12, Justification::left);
        if (bar % 4 == 0) { g.setColour (Pal::muted); g.drawText (timeText (bar * barSec), x + 3, 15, 60, 12, Justification::left); }
    }

    const ScopedLock sl (e.lock);
    for (int i = 0; i < (int) e.tracks.size(); ++i)
    {
        auto& t = *e.tracks[(size_t) i];
        const int y = rulerH + i * owner.rowH;
        g.setColour (i == selTrack ? Pal::laneSel : Pal::lane);
        g.fillRect (0, y, getWidth(), owner.rowH - 1);
        g.setColour (Pal::grid);
        for (int bar = 0; bar * barSec * px < getWidth(); ++bar) g.drawVerticalLine ((int) (bar * barSec * px), (float) y, (float) (y + owner.rowH - 1));

        for (int c = 0; c < (int) t.clips.size(); ++c)
        {
            auto& clip = t.clips[(size_t) c];
            const float x0 = (float) (clip.start / sr * px), w = (float) jmax (2.0, clip.length / sr * px);
            Rectangle<float> r (x0, (float) y + 4, w, (float) owner.rowH - 9);
            g.setColour (t.colour);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (Colour (0x26000000));
            g.fillRect (r.withHeight (15.0f).reduced (4.0f, 0));
            g.setColour (Colour (0xff141414));
            g.setFont (FontOptions (11.0f, Font::bold));
            g.drawText (clip.name, r.withHeight (15.0f).reduced (8.0f, 0).toNearestInt(), Justification::left, true);

            // waveform from peaks (each peak pair = 256 samples)
            auto wave = r.withTrimmedTop (16.0f).reduced (1.0f, 2.0f);
            const float mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;
            const int startPeak = (int) (clip.offset / 256), numPeaks = (int) (clip.peaks.size() / 2);
            for (int xp = 0; xp < (int) wave.getWidth(); ++xp)
            {
                const int pIdx = startPeak + (int) ((double) xp / px * sr / 256.0);
                const int pEnd = jmax (pIdx + 1, startPeak + (int) ((double) (xp + 1) / px * sr / 256.0));
                float lo = 0, hi = 0;
                for (int k = pIdx; k < pEnd && k < numPeaks; ++k) { lo = jmin (lo, clip.peaks[(size_t) k * 2]); hi = jmax (hi, clip.peaks[(size_t) k * 2 + 1]); }
                g.drawVerticalLine ((int) wave.getX() + xp, mid - hi * half, mid - lo * half + 1.0f);
            }
            if (i == selTrack && c == selClip)
            {
                g.setColour (Colours::white);
                g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 2.0f);
            }
        }
    }

    // recording in progress
    if (e.isRecording())
    {
        const float x0 = (float) (e.recordStart() / sr * px), w = (float) (e.recordedSamples() / sr * px);
        for (int i = 0; i < (int) e.tracks.size(); ++i)
            if (e.tracks[(size_t) i]->armed)
            {
                Rectangle<float> r (x0, (float) (rulerH + i * owner.rowH + 4), w, (float) owner.rowH - 9);
                g.setColour (Pal::rec.withAlpha (0.4f)); g.fillRoundedRectangle (r, 8.0f);
                g.setColour (Pal::rec); g.drawRoundedRectangle (r, 8.0f, 1.0f);
            }
    }

    // playhead
    const float phx = (float) (e.getPosition() / sr * px);
    g.setColour (Colours::white);
    g.drawVerticalLine ((int) phx, 0.0f, (float) getHeight());
}

void LaneView::mouseDown (const MouseEvent& ev)
{
    auto& e = owner.engine;
    const double sr = e.getSampleRate();
    if (ev.y < rulerH) { e.setPosition ((int64) (ev.x / owner.pxPerSec * sr)); repaint(); return; }
    const int i = (ev.y - rulerH) / owner.rowH;
    selClip = -1;
    {
        const ScopedLock sl (e.lock);
        if (i >= 0 && i < (int) e.tracks.size())
        {
            auto& clips = e.tracks[(size_t) i]->clips;
            for (int c = (int) clips.size() - 1; c >= 0; --c)
            {
                const double x0 = clips[(size_t) c].start / sr * owner.pxPerSec, x1 = x0 + clips[(size_t) c].length / sr * owner.pxPerSec;
                if (ev.x >= x0 && ev.x <= x1) { selClip = c; break; }
            }
        }
    }
    if (i >= 0 && i < (int) e.tracks.size()) owner.selectTrackForRecording (i);
    if (selClip < 0) e.setPosition ((int64) (ev.x / owner.pxPerSec * sr));
    owner.grabKeyboardFocus();
    repaint();
}

//==============================================================================
ChannelStrip::ChannelStrip (MainComponent& o, int i) : owner (o), index (i)
{
    addAndMakeVisible (name);
    name.setJustificationType (Justification::centred);
    name.setFont (FontOptions (11.0f, Font::bold));
    addAndMakeVisible (fader);
    fader.setSliderStyle (Slider::LinearVertical);
    fader.setTextBoxStyle (Slider::TextBoxBelow, false, 58, 18);
    fader.setRange (-60.0, 6.0, 0.1);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.setTextValueSuffix (" dB");
    addAndMakeVisible (meter);

    if (index < 0)
    {
        name.setText ("MASTER", dontSendNotification);
        fader.setValue (owner.engine.masterGainDb.load(), dontSendNotification);
        fader.onValueChange = [this] { owner.engine.masterGainDb = (float) fader.getValue(); };
        meter.level = [this] { return owner.engine.masterMeter.load(); };
        return;
    }

    auto t = owner.engine.tracks[(size_t) index];
    for (int s = 0; s < numInsertSlots; ++s)
    {
        auto* b = slots.add (new TextButton());
        addAndMakeVisible (b);
        b->onClick = [this, s, b] { owner.showSlotMenu (index, s, b); };
    }
    addAndMakeVisible (pan);
    pan.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    pan.setTextBoxStyle (Slider::TextBoxBelow, false, 50, 16);
    pan.setRange (-100.0, 100.0, 1.0);
    pan.setDoubleClickReturnValue (true, 0.0);
    pan.textFromValueFunction = [] (double v) { const int iv = roundToInt (v); return iv == 0 ? String ("C") : (iv < 0 ? "<" + String (-iv) : String (iv) + ">"); };
    pan.onValueChange = [this, t] { t->pan = (float) (pan.getValue() / 100.0); };
    fader.onValueChange = [this, t] { t->gainDb = (float) fader.getValue(); };
    meter.level = [t] { return t->meter.load(); };

    for (auto* b : { &solo, &mute, &arm })
    {
        addAndMakeVisible (*b);
        b->setClickingTogglesState (true);
    }
    arm.setColour (TextButton::buttonOnColourId, Pal::rec);
    mute.setColour (TextButton::buttonOnColourId, Colour (0xffffb02e));
    solo.setColour (TextButton::buttonOnColourId, Colour (0xffffe14d));
    mute.setColour (TextButton::textColourOnId, Colours::black);
    solo.setColour (TextButton::textColourOnId, Colours::black);
    arm.onClick  = [this, t] { t->armed = arm.getToggleState(); owner.refreshAll(); };
    mute.onClick = [this, t] { t->mute = mute.getToggleState(); owner.refreshAll(); };
    solo.onClick = [this, t] { t->solo = solo.getToggleState(); owner.refreshAll(); };
    refresh();
}

void ChannelStrip::refresh()
{
    if (index < 0) return;
    auto t = owner.engine.tracks[(size_t) index];
    name.setText (t->name, dontSendNotification);
    name.setColour (Label::backgroundColourId, t->colour);
    name.setColour (Label::textColourId, Colour (0xff141414));
    pan.setValue (t->pan.load() * 100.0, dontSendNotification);
    fader.setValue (t->gainDb.load(), dontSendNotification);
    arm.setToggleState (t->armed, dontSendNotification);
    mute.setToggleState (t->mute, dontSendNotification);
    solo.setToggleState (t->solo, dontSendNotification);
    for (int s = 0; s < numInsertSlots; ++s)
    {
        auto* p = t->slots[(size_t) s].get();
        auto* b = slots[s];
        b->setButtonText (p != nullptr ? p->getName() : "+ insert");
        const bool off = p != nullptr && t->bypass[(size_t) s];
        b->setColour (TextButton::buttonColourId, p == nullptr ? Pal::box : (off ? Colour (0xff5c5c5c) : Colour (0xff3d6fbf)));
        b->setColour (TextButton::textColourOffId, p == nullptr ? Pal::muted : Colours::white);
        b->setTooltip (p != nullptr ? p->getName() + (off ? " (bypassed)" : "") + " - click for options" : "Add a VST3 plugin");
    }
}

void ChannelStrip::paint (Graphics& g)
{
    g.fillAll (index < 0 ? Colour (0xff5e5e5e) : Colour (0xff555555));
    g.setColour (Colour (0xff2e2e2e));
    g.drawRect (getLocalBounds());
    if (index >= 0)
    {
        g.setColour (Pal::muted);
        g.setFont (FontOptions (9.0f, Font::bold));
        g.drawText ("INSERTS", 4, 4, getWidth() - 8, 12, Justification::left);
    }
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (4);
    name.setBounds (r.removeFromBottom (20));
    if (index >= 0)
    {
        r.removeFromTop (14);
        for (auto* b : slots) { b->setBounds (r.removeFromTop (20)); r.removeFromTop (2); }
        r.removeFromTop (4);
        auto row = r.removeFromBottom (22);
        const int w = row.getWidth() / 3;
        solo.setBounds (row.removeFromLeft (w).reduced (1, 0));
        mute.setBounds (row.removeFromLeft (w).reduced (1, 0));
        arm.setBounds (row.reduced (1, 0));
        r.removeFromBottom (4);
        pan.setBounds (r.removeFromTop (62));
    }
    auto meterArea = r.removeFromRight (10);
    meter.setBounds (meterArea.withTrimmedBottom (22));
    fader.setBounds (r);
}

//==============================================================================
PluginWindow::PluginWindow (MainComponent& o, AudioPluginInstance& plugin, Track* t, int s, const String& titleText)
    : DocumentWindow (titleText, Pal::panel, DocumentWindow::closeButton | DocumentWindow::minimiseButton), owner (o), track (t), slot (s)
{
    setUsingNativeTitleBar (true);
    AudioProcessorEditor* ed = plugin.hasEditor() ? plugin.createEditorAndMakeActive() : nullptr;
    if (ed == nullptr) ed = new GenericAudioProcessorEditor (plugin);
    setContentOwned (ed, true);
    setResizable (ed->isResizable(), false);
    centreWithSize (getWidth(), getHeight());
    setVisible (true);
}

PluginWindow::~PluginWindow() { clearContentComponent(); }

void PluginWindow::closeButtonPressed() { owner.closePluginWindow (track, slot); }

//==============================================================================
MainComponent::MainComponent()
{
    setLookAndFeel (&look);
    LookAndFeel::setDefaultLookAndFeel (&look);
    setWantsKeyboardFocus (true);

    for (auto* b : { &toStartBtn, &stopBtn, &playBtn, &recBtn, &audioBtn, &pluginsBtn, &exportBtn, &addTrackBtn, &zoomIn, &zoomOut })
        addAndMakeVisible (*b);
    toStartBtn.setTooltip ("Return to start (Enter)");
    playBtn.setColour (TextButton::buttonColourId, Colour (0xff2f6b3a));
    recBtn.setColour (TextButton::buttonColourId, Colour (0xff8e2a2f));
    toStartBtn.onClick = [this] { engine.toStart(); };
    stopBtn.onClick = [this] { engine.stop(); };
    playBtn.onClick = [this] { engine.play(); };
    recBtn.onClick = [this] { record(); };
    audioBtn.onClick = [this] { showAudioSettings(); };
    pluginsBtn.onClick = [this] { showPluginManager(); };
    exportBtn.onClick = [this] { exportMix(); };
    addTrackBtn.onClick = [this] { addTrack(); };
    zoomIn.onClick = [this] { zoom (1.25); };
    zoomOut.onClick = [this] { zoom (0.8); };

    addAndMakeVisible (counter);
    counter.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 26.0f, Font::bold));
    counter.setColour (Label::backgroundColourId, Colour (0xff0c0c0c));
    counter.setColour (Label::textColourId, Colour (0xfff2f6ff));
    counter.setJustificationType (Justification::centred);
    addAndMakeVisible (bbt);
    bbt.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 13.0f, Font::plain));
    bbt.setColour (Label::textColourId, Colour (0xffb9c3d6));

    addAndMakeVisible (tempo);
    tempo.setSliderStyle (Slider::IncDecButtons);
    tempo.setRange (40.0, 240.0, 1.0);
    tempo.setValue (120.0, dontSendNotification);
    tempo.setTextValueSuffix (" bpm");
    tempo.onValueChange = [this] { engine.tempo = tempo.getValue(); lanes.repaint(); };
    addAndMakeVisible (click);
    click.setToggleState (true, dontSendNotification);
    click.onClick = [this] { engine.metronome = click.getToggleState(); };
    addAndMakeVisible (inputLabel);
    addAndMakeVisible (inputMeter);
    inputMeter.level = [this] { return engine.inputMeter.load(); };

    addAndMakeVisible (status);
    status.setColour (Label::backgroundColourId, Colour (0xff4a4a4a));

    addAndMakeVisible (tracksViewport);
    tracksViewport.setViewedComponent (&tracksArea, false);
    tracksViewport.setScrollBarsShown (true, false);
    tracksArea.addAndMakeVisible (laneViewport);
    laneViewport.setViewedComponent (&lanes, false);
    laneViewport.setScrollBarsShown (false, true);

    addAndMakeVisible (mixerViewport);
    mixerViewport.setViewedComponent (&mixerArea, false);

    engine.knownPlugins.addChangeListener (this);
    engine.onTakeFinished = [this] { MessageManager::callAsync ([this] { refreshAll(); setStatus ("Take saved (also kept as a WAV in Documents\\Overdub Desktop\\Takes)."); }); };

    for (auto* n : { "Lead Vocal", "Harmony", "Acoustic Gtr" }) engine.addTrack (n);
    engine.tracks[0]->armed = true;
    lanes.selTrack = 0;
    rebuildTracks();

    setStatus (engine.knownPlugins.getNumTypes() == 0
                   ? "Welcome! Click Plugins... and press Scan to find your VST3 plugins. Then click '+ insert' on a mixer strip."
                   : "Ready. Select a track (it gets armed), press Rec (or R) and sing. Space = play/stop.");
    setSize (1400, 860);
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    engine.knownPlugins.removeChangeListener (this);
    pluginWindows.clear();
    pluginManager.reset();
    strips.clear(); masterStrip.reset(); headers.clear();
    LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MainComponent::setStatus (const String& s) { status.setText ("  " + s, dontSendNotification); }

void MainComponent::paint (Graphics& g) { g.fillAll (Pal::bg); }

void MainComponent::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (56).reduced (8, 8);
    for (auto* b : { &toStartBtn, &stopBtn, &playBtn, &recBtn }) { b->setBounds (top.removeFromLeft (54)); top.removeFromLeft (4); }
    top.removeFromLeft (8);
    counter.setBounds (top.removeFromLeft (190));
    top.removeFromLeft (8);
    bbt.setBounds (top.removeFromLeft (120));
    tempo.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (6);
    click.setBounds (top.removeFromLeft (70));
    exportBtn.setBounds (top.removeFromRight (100)); top.removeFromRight (4);
    pluginsBtn.setBounds (top.removeFromRight (90)); top.removeFromRight (4);
    audioBtn.setBounds (top.removeFromRight (120)); top.removeFromRight (10);
    inputMeter.setBounds (top.removeFromRight (110).withSizeKeepingCentre (110, 10));
    inputLabel.setBounds (top.removeFromRight (44));

    status.setBounds (r.removeFromBottom (24));
    auto mix = r.removeFromBottom (jmin (380, r.getHeight() / 2));
    mixerViewport.setBounds (mix.reduced (3));

    auto toolbar = r.removeFromTop (30).reduced (4, 3);
    addTrackBtn.setBounds (toolbar.removeFromLeft (80));
    zoomIn.setBounds (toolbar.removeFromRight (30)); toolbar.removeFromRight (4);
    zoomOut.setBounds (toolbar.removeFromRight (30));
    tracksViewport.setBounds (r.reduced (3));
    rebuildTracks();
}

void MainComponent::updateLaneSize()
{
    const auto n = (int) engine.tracks.size();
    const double sr = engine.getSampleRate();
    const double lenSec = jmax (180.0, engine.songLength() / sr + 60.0);
    const int laneH = LaneView::rulerH + n * rowH;
    const int visW = jmax (200, tracksViewport.getMaximumVisibleWidth() - headerW);
    tracksArea.setSize (tracksViewport.getMaximumVisibleWidth(), laneH + 16);
    laneViewport.setBounds (headerW, 0, visW, laneH + 16);
    lanes.setSize (jmax (visW, (int) (lenSec * pxPerSec)), laneH);
}

void MainComponent::rebuildTracks()
{
    headers.clear();
    strips.clear();
    const int n = (int) engine.tracks.size();
    for (int i = 0; i < n; ++i)
    {
        auto* h = headers.add (new TrackHeader (*this, i));
        tracksArea.addAndMakeVisible (h);
        h->setBounds (0, LaneView::rulerH + i * rowH, headerW, rowH);
        auto* s = strips.add (new ChannelStrip (*this, i));
        mixerArea.addAndMakeVisible (s);
        s->setBounds (i * 98, 0, 96, jmax (300, mixerViewport.getMaximumVisibleHeight()));
    }
    masterStrip = std::make_unique<ChannelStrip> (*this, -1);
    mixerArea.addAndMakeVisible (*masterStrip);
    masterStrip->setBounds (n * 98 + 10, 0, 96, jmax (300, mixerViewport.getMaximumVisibleHeight()));
    mixerArea.setSize (n * 98 + 120, jmax (300, mixerViewport.getMaximumVisibleHeight()));
    updateLaneSize();
    lanes.repaint();
}

void MainComponent::refreshAll()
{
    for (auto* h : headers) h->refresh();
    for (auto* s : strips) s->refresh();
    updateLaneSize();
    lanes.repaint();
}

void MainComponent::selectTrackForRecording (int index)
{
    // the selected track is armed, the others are disarmed (same rule as the web app)
    {
        const ScopedLock sl (engine.lock);
        if (! engine.isRecording())
            for (int i = 0; i < (int) engine.tracks.size(); ++i) engine.tracks[(size_t) i]->armed = (i == index);
    }
    lanes.selTrack = index;
    refreshAll();
}

void MainComponent::addTrack()
{
    if (engine.isRecording()) return;
    engine.addTrack ("Track " + String ((int) engine.tracks.size() + 1));
    rebuildTracks();
    selectTrackForRecording ((int) engine.tracks.size() - 1);
}

void MainComponent::record()
{
    String err;
    if (! engine.startRecording (err)) setStatus (err);
    else setStatus ("Recording... press Stop (or Space) when you are done.");
}

void MainComponent::deleteSelectedClip()
{
    if (engine.isRecording() || lanes.selClip < 0) return;
    engine.deleteClip (lanes.selTrack, lanes.selClip);
    lanes.selClip = -1;
    refreshAll();
    setStatus ("Clip deleted (the WAV file in Takes is kept).");
}

void MainComponent::zoom (double f)
{
    pxPerSec = jlimit (10.0, 800.0, pxPerSec * f);
    updateLaneSize();
    lanes.repaint();
}

bool MainComponent::keyPressed (const KeyPress& k)
{
    if (k == KeyPress::spaceKey) { if (engine.isPlaying()) engine.stop(); else engine.play(); return true; }
    if (k == KeyPress::returnKey || k == KeyPress::homeKey) { engine.toStart(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { deleteSelectedClip(); return true; }
    if (k.getTextCharacter() == 'r' || k.getTextCharacter() == 'R') { record(); return true; }
    if (k.getTextCharacter() == 't' || k.getTextCharacter() == 'T') { addTrack(); return true; }
    if (k.getTextCharacter() == '=') { zoom (1.25); return true; }
    if (k.getTextCharacter() == '-') { zoom (0.8); return true; }
    if (k == KeyPress::upKey || k == KeyPress::downKey)
    {
        const int n = (int) engine.tracks.size();
        if (n > 0) selectTrackForRecording (jlimit (0, n - 1, lanes.selTrack + (k == KeyPress::upKey ? -1 : 1)));
        return true;
    }
    return false;
}

void MainComponent::timerCallback()
{
    const double sr = engine.getSampleRate();
    const double sec = engine.getPosition() / sr;
    const int h = (int) (sec / 3600.0), m = (int) std::fmod (sec / 60.0, 60.0);
    counter.setText (String (h) + ":" + String (m).paddedLeft ('0', 2) + ":" + String (std::fmod (sec, 60.0), 2).paddedLeft ('0', 5), dontSendNotification);
    const double beats = sec / (60.0 / jmax (20.0, engine.tempo.load()));
    bbt.setText ("bar " + String ((int) (beats / 4) + 1) + "|" + String ((int) std::fmod (beats, 4.0) + 1), dontSendNotification);
    recBtn.setColour (TextButton::buttonColourId, engine.isRecording() ? Pal::rec : Colour (0xff8e2a2f));
    playBtn.setColour (TextButton::buttonColourId, engine.isPlaying() ? Pal::play.darker (0.2f) : Colour (0xff2f6b3a));
    inputMeter.repaint();
    for (auto* s : strips) s->meter.repaint();
    if (masterStrip) masterStrip->meter.repaint();
    lanes.repaint();

    // keep the playhead in view while playing
    if (engine.isPlaying())
    {
        const int x = (int) (sec * pxPerSec);
        auto vp = laneViewport.getViewPosition();
        if (x > vp.x + laneViewport.getMaximumVisibleWidth() - 40 || x < vp.x) laneViewport.setViewPosition (jmax (0, x - 60), vp.y);
    }
}

void MainComponent::changeListenerCallback (ChangeBroadcaster*)
{
    engine.saveKnownPlugins();
    setStatus (String (engine.knownPlugins.getNumTypes()) + " plugins found. Click '+ insert' on a mixer strip to use one.");
}

//==============================================================================
void MainComponent::showSlotMenu (int trackIndex, int slot, Component* target)
{
    if (trackIndex < 0 || trackIndex >= (int) engine.tracks.size()) return;
    auto track = engine.tracks[(size_t) trackIndex];
    auto* current = track->slots[(size_t) slot].get();
    auto types = engine.knownPlugins.getTypes();

    PopupMenu pluginsMenu;
    KnownPluginList::addToMenu (pluginsMenu, types, KnownPluginList::sortByManufacturer);

    PopupMenu m;
    const int openId = 100000, bypassId = 100001, removeId = 100002, scanId = 100003;
    if (current != nullptr)
    {
        m.addSectionHeader (current->getName());
        m.addItem (openId, "Open plugin window");
        m.addItem (bypassId, "Bypass", true, track->bypass[(size_t) slot].load());
        m.addSubMenu ("Replace with", pluginsMenu, types.size() > 0);
        m.addSeparator();
        m.addItem (removeId, "Remove");
    }
    else
    {
        if (types.isEmpty()) m.addItem (scanId, "No plugins yet - scan for VST3 plugins...");
        else
        {
            m.addSectionHeader ("Add a VST3 plugin");
            KnownPluginList::addToMenu (m, types, KnownPluginList::sortByManufacturer);
            m.addSeparator();
            m.addItem (scanId, "Scan for more plugins...");
        }
    }

    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [this, track, trackIndex, slot, types] (int result)
    {
        if (result == 0) return;
        if (result == 100000) { openPluginEditor (trackIndex, slot); return; }
        if (result == 100001) { track->bypass[(size_t) slot] = ! track->bypass[(size_t) slot].load(); refreshAll(); return; }
        if (result == 100002) { closePluginWindow (track.get(), slot); engine.removePlugin (trackIndex, slot); refreshAll(); setStatus ("Plugin removed."); return; }
        if (result == 100003) { showPluginManager(); return; }
        const int idx = KnownPluginList::getIndexChosenByMenu (types, result);
        if (idx < 0) return;
        closePluginWindow (track.get(), slot);
        String err;
        MouseCursor::showWaitCursor();
        const bool ok = engine.loadPlugin (trackIndex, slot, types.getReference (idx), err);
        MouseCursor::hideWaitCursor();
        refreshAll();
        if (! ok) { setStatus ("Could not load " + types.getReference (idx).name + ": " + err); return; }
        setStatus (types.getReference (idx).name + " added to " + track->name + ".");
        openPluginEditor (trackIndex, slot);
    });
}

void MainComponent::openPluginEditor (int trackIndex, int slot)
{
    if (trackIndex < 0 || trackIndex >= (int) engine.tracks.size()) return;
    auto* track = engine.tracks[(size_t) trackIndex].get();
    auto* p = track->slots[(size_t) slot].get();
    if (p == nullptr) return;
    for (auto* w : pluginWindows) if (w->track == track && w->slot == slot) { w->toFront (true); return; }
    pluginWindows.add (new PluginWindow (*this, *p, track, slot, p->getName() + " - " + track->name));
}

void MainComponent::closePluginWindow (Track* track, int slot)
{
    for (int i = pluginWindows.size(); --i >= 0;)
        if (pluginWindows[i]->track == track && pluginWindows[i]->slot == slot) pluginWindows.remove (i);
}

void MainComponent::closePluginWindowsFor (Track* track)
{
    for (int i = pluginWindows.size(); --i >= 0;)
        if (pluginWindows[i]->track == track) pluginWindows.remove (i);
}

void MainComponent::showPluginManager()
{
    if (pluginManager != nullptr) { pluginManager->toFront (true); return; }
    struct ManagerWindow : public DocumentWindow
    {
        ManagerWindow (MainComponent& o) : DocumentWindow ("Plugins (VST3)", Pal::panel, DocumentWindow::closeButton), owner (o)
        {
            setUsingNativeTitleBar (true);
            auto dead = o.engine.appDataDir().getChildFile ("RecentlyCrashedPluginsList");
            auto* list = new PluginListComponent (o.engine.formatManager, o.engine.knownPlugins, dead, nullptr, false);
            list->setSize (720, 460);
            setContentOwned (list, true);
            setResizable (true, false);
            centreWithSize (720, 460);
            setVisible (true);
        }
        void closeButtonPressed() override { MessageManager::callAsync ([o = &owner] { o->pluginManager.reset(); }); }
        MainComponent& owner;
    };
    pluginManager = std::make_unique<ManagerWindow> (*this);
    setStatus ("Press 'Options...' then 'Scan for new or updated VST3 plug-ins'. Plugins in C:\\Program Files\\Common Files\\VST3 are found.");
}

void MainComponent::showAudioSettings()
{
    auto* sel = new AudioDeviceSelectorComponent (engine.deviceManager, 1, 2, 2, 2, false, false, true, false);
    sel->setSize (520, 420);
    DialogWindow::LaunchOptions o;
    o.content.setOwned (sel);
    o.dialogTitle = "Audio Settings";
    o.dialogBackgroundColour = Pal::panel;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

void MainComponent::exportMix()
{
    chooser = std::make_unique<FileChooser> ("Export mix as WAV",
                                             File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Overdub Desktop").getChildFile ("Mix.wav"), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
    {
        auto file = fc.getResult();
        if (file == File()) return;
        if (! file.hasFileExtension ("wav")) file = file.withFileExtension ("wav");
        String err;
        setStatus ("Exporting the mix through all plugins...");
        MouseCursor::showWaitCursor();
        const bool ok = engine.exportMix (file, err, nullptr);
        MouseCursor::hideWaitCursor();
        setStatus (ok ? "Mix exported to " + file.getFullPathName() : "Export failed: " + err);
    });
}

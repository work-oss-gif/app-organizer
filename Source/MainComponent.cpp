#include "MainComponent.h"

using namespace juce;

//==============================================================================
// Themes
Theme Theme::gray()
{
    return { Colour (0xff2b2b2b), Colour (0xff474747), Colour (0xff4f4f4f), Colour (0xff5e5e5e), Colour (0xff454545), Colour (0xff4f5664),
             Colour (0xff565656), Colour (0xff2e2e2e), Colour (0xfff0f0f0), Colour (0xffcfcfcf), Colour (0xff4d4d4d), Colour (0xff5b6577),
             Colour (0xff555555), Colour (0xff5c5c5c) };
}
Theme Theme::dark()
{
    return { Colour (0xff141414), Colour (0xff1e1e1e), Colour (0xff232323), Colour (0xff2c2c2c), Colour (0xff1f1f1f), Colour (0xff27324a),
             Colour (0xff2c2c2c), Colour (0xff111111), Colour (0xffe8e8e8), Colour (0xffa9a9a9), Colour (0xff252525), Colour (0xff2d3a55),
             Colour (0xff262626), Colour (0xff333333) };
}
Theme Theme::light()
{
    return { Colour (0xffc4c4c4), Colour (0xffeeeeee), Colour (0xffe3e3e3), Colour (0xffd5d5d5), Colour (0xfff8f8f8), Colour (0xffdde8fb),
             Colour (0xffd9d9d9), Colour (0xffffffff), Colour (0xff1c1c1c), Colour (0xff4f4f4f), Colour (0xffe6e6e6), Colour (0xffc8d8f4),
             Colour (0xffe0e0e0), Colour (0xfff8f8f8) };
}
Theme T = Theme::gray();

void Look::apply()
{
    setColourScheme (LookAndFeel_V4::ColourScheme ({ T.panel, T.bar, T.box, T.grid, T.text, T.button, Colours::white, Pal::accent, T.text }));
    setColour (TextButton::buttonColourId, T.button);
    setColour (TextButton::buttonOnColourId, Pal::accent.darker (0.3f));
    setColour (TextButton::textColourOffId, T.text);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (ToggleButton::textColourId, T.text);
    setColour (ToggleButton::tickColourId, T.text);
    setColour (Slider::thumbColourId, T.text.interpolatedWith (T.bg, 0.15f));
    setColour (Slider::trackColourId, Pal::accent);
    setColour (Slider::rotarySliderFillColourId, Pal::accent);
    setColour (Slider::textBoxTextColourId, T.text);
    setColour (Slider::textBoxBackgroundColourId, T.box);
    setColour (Label::textColourId, T.text);
    setColour (DocumentWindow::backgroundColourId, T.panel);
    setColour (ResizableWindow::backgroundColourId, T.panel);
    setColour (PopupMenu::backgroundColourId, T.panel.darker (0.2f));
    setColour (PopupMenu::textColourId, T.text);
    setColour (PopupMenu::highlightedBackgroundColourId, Pal::select);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (PopupMenu::headerTextColourId, T.muted);
    setColour (ListBox::backgroundColourId, T.box);
}

static String timeText (double sec)
{
    const int m = (int) (sec / 60.0);
    return String (m) + ":" + String (std::fmod (sec, 60.0), 2).paddedLeft ('0', 5);
}

static Colour inkOn (Colour c) { return c.getPerceivedBrightness() > 0.55f ? Colour (0xff141414) : Colours::white; }

Array<Colour> MainComponent::swatches()
{
    return { Colour (0xffff7b8a), Colour (0xffff9f43), Colour (0xfff2d84b), Colour (0xff6fd36f), Colour (0xff4fd8d8), Colour (0xff5fb8ff),
             Colour (0xffc99bff), Colour (0xffff8fc4), Colour (0xffb5e36b), Colour (0xffd9a27a), Colour (0xffa0aec0), Colour (0xffe8e8e8) };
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
    name.setFont (FontOptions (13.0f, Font::bold));
    name.setInterceptsMouseClicks (false, false); // clicks go to the header (select/drag); double-click renames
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
    arm.onClick  = [this] { owner.engine.setArmed (index, arm.getToggleState()); owner.refreshAll(); };
    mute.onClick = [this] { owner.engine.tracks[(size_t) index]->mute = mute.getToggleState(); owner.refreshAll(); };
    solo.onClick = [this] { owner.engine.tracks[(size_t) index]->solo = solo.getToggleState(); owner.refreshAll(); };
    arm.setTooltip ("Arm for recording (works while recording too: punch in / out)");
    refresh();
}

void TrackHeader::refresh()
{
    auto& t = *owner.engine.tracks[(size_t) index];
    name.setText (t.name, dontSendNotification);
    name.setColour (Label::textColourId, inkOn (t.colour));
    arm.setToggleState (t.armed, dontSendNotification);
    mute.setToggleState (t.mute, dontSendNotification);
    solo.setToggleState (t.solo, dontSendNotification);
    repaint();
}

void TrackHeader::paint (Graphics& g)
{
    auto& t = *owner.engine.tracks[(size_t) index];
    g.fillAll (owner.selTracks.count (index) ? T.headSel : T.head);
    g.setColour (t.colour);
    g.fillRoundedRectangle (6.0f, 6.0f, (float) getWidth() - 12.0f, 24.0f, 4.0f);
    g.setColour (T.grid);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());
}

void TrackHeader::resized()
{
    name.setBounds (10, 6, getWidth() - 20, 24);
    int x = 8;
    const int y = jmin (36, getHeight() - 28);
    for (auto* b : { &arm, &mute, &solo }) { b->setBounds (x, y, 34, 24); x += 38; }
}

void TrackHeader::mouseMove (const MouseEvent& e)
{
    setMouseCursor (e.y > getHeight() - 6 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
}

void TrackHeader::mouseDown (const MouseEvent& e)
{
    resizing = false;
    if (e.mods.isPopupMenu()) { owner.showTrackMenu (index); return; }
    if (e.y > getHeight() - 6) { resizing = true; startH = owner.engine.tracks[(size_t) index]->height; return; }
    if (e.getNumberOfClicks() == 2 && name.getBounds().contains (e.getPosition())) { name.showEditor(); return; }
    std::set<int> sel;
    if (e.mods.isShiftDown()) sel = owner.selTracks;
    sel.insert (index);
    owner.selectTracks (sel, index);
}

void TrackHeader::mouseDrag (const MouseEvent& e)
{
    if (resizing)
    {
        owner.engine.tracks[(size_t) index]->height = jlimit (40, 220, startH + e.getDistanceFromDragStartY());
        owner.rebuildTracks();
        return;
    }
    // drag across track names to select (and arm) several tracks
    auto rel = e.getEventRelativeTo (&owner.tracksArea);
    const int row = owner.rowAt (rel.y - LaneView::rulerH);
    if (row < 0) return;
    std::set<int> sel;
    if (e.mods.isShiftDown()) sel = owner.selTracks;
    for (int r = jmin (index, row); r <= jmax (index, row); ++r) sel.insert (r);
    owner.selectTracks (sel, row);
}

void TrackHeader::mouseUp (const MouseEvent&)
{
    if (! resizing && owner.selTracks.size() > 1)
        owner.setStatus (String ((int) owner.selTracks.size()) + " tracks selected and armed.");
    resizing = false;
}

//==============================================================================
LaneView::LaneView (MainComponent& o) : owner (o) {}

int LaneView::hitClip (int row, int x) const
{
    auto& e = owner.engine;
    if (row < 0 || row >= (int) e.tracks.size()) return -1;
    auto& clips = e.tracks[(size_t) row]->clips;
    for (int c = (int) clips.size() - 1; c >= 0; --c)
    {
        const double x0 = owner.posToX (clips[(size_t) c].start), x1 = x0 + owner.posToX (clips[(size_t) c].length);
        if (x >= x0 && x <= x1) return c;
    }
    return -1;
}

int LaneView::edgeAt (int row, int x, int& clipIndex) const
{
    auto& e = owner.engine;
    clipIndex = -1;
    if (row < 0 || row >= (int) e.tracks.size()) return 0;
    auto& clips = e.tracks[(size_t) row]->clips;
    for (int c = (int) clips.size() - 1; c >= 0; --c)
    {
        const double x0 = owner.posToX (clips[(size_t) c].start), x1 = x0 + owner.posToX (clips[(size_t) c].length);
        if (std::abs (x - x0) <= 5) { clipIndex = c; return -1; }
        if (std::abs (x - x1) <= 5) { clipIndex = c; return 1; }
    }
    return 0;
}

void LaneView::paint (Graphics& g)
{
    auto& e = owner.engine;
    const double sr = e.getSampleRate(), px = owner.pxPerSec;
    const double beatSec = 60.0 / jmax (20.0, e.tempo.load()), barSec = beatSec * 4.0;
    g.fillAll (T.bg.brighter (0.08f));

    // ruler with bars and times
    g.setColour (T.bar);
    g.fillRect (0, 0, getWidth(), rulerH);
    if (e.loop && e.loopEnd.load() > e.loopStart.load())
    {
        g.setColour (Pal::accent);
        g.fillRect ((float) owner.posToX (e.loopStart.load()), 0.0f, (float) owner.posToX (e.loopEnd.load() - e.loopStart.load()), 6.0f);
    }
    g.setFont (FontOptions (11.0f));
    for (int bar = 0; bar * barSec * px < getWidth(); ++bar)
    {
        const int x = (int) (bar * barSec * px);
        g.setColour (T.muted.withAlpha (0.7f)); g.drawVerticalLine (x, 8.0f, (float) rulerH);
        g.setColour (T.text); g.drawText (String (bar + 1), x + 3, 6, 40, 12, Justification::left);
        if (bar % 4 == 0) { g.setColour (T.muted); g.drawText (timeText (bar * barSec), x + 3, 17, 60, 12, Justification::left); }
    }

    const ScopedLock sl (e.lock);
    for (int i = 0; i < (int) e.tracks.size(); ++i)
    {
        auto& t = *e.tracks[(size_t) i];
        const int y = rulerH + owner.rowTop (i), h = t.height;
        g.setColour (owner.selTracks.count (i) ? T.laneSel : T.lane);
        g.fillRect (0, y, getWidth(), h - 1);
        g.setColour (T.grid);
        for (int bar = 0; bar * barSec * px < getWidth(); ++bar) g.drawVerticalLine ((int) (bar * barSec * px), (float) y, (float) (y + h - 1));

        const auto ink = inkOn (t.colour);
        for (int c = 0; c < (int) t.clips.size(); ++c)
        {
            auto& clip = t.clips[(size_t) c];
            const float x0 = (float) owner.posToX (clip.start), w = (float) jmax (2.0, owner.posToX (clip.length));
            if (x0 > getWidth() || x0 + w < 0) continue;
            Rectangle<float> r (x0, (float) y + 4, w, (float) h - 9);
            g.setColour (t.colour);
            g.fillRoundedRectangle (r, 9.0f);
            g.setColour (ink);
            g.setFont (FontOptions (11.0f, Font::bold));
            g.drawText (clip.name, r.withHeight (15.0f).reduced (9.0f, 0).toNearestInt(), Justification::left, true);

            // waveform from the peaks (each peak pair = 256 samples)
            auto wave = r.withTrimmedTop (16.0f).reduced (1.0f, 2.0f);
            const float mid = wave.getCentreY(), half = wave.getHeight() * 0.5f;
            const int startPeak = (int) (clip.offset / 256), numPeaks = (int) (clip.peaks.size() / 2);
            g.setColour (ink.withAlpha (0.75f));
            for (int xp = 0; xp < (int) wave.getWidth(); ++xp)
            {
                const int pIdx = startPeak + (int) ((double) xp / px * sr / 256.0);
                const int pEnd = jmax (pIdx + 1, startPeak + (int) ((double) (xp + 1) / px * sr / 256.0));
                float lo = 0, hi = 0;
                for (int k = pIdx; k < pEnd && k < numPeaks; ++k) { lo = jmin (lo, clip.peaks[(size_t) k * 2]); hi = jmax (hi, clip.peaks[(size_t) k * 2 + 1]); }
                g.drawVerticalLine ((int) wave.getX() + xp, mid - hi * half, mid - lo * half + 1.0f);
            }
            if (owner.isClipSelected (i, c))
            {
                g.setColour (Colours::white);
                g.drawRoundedRectangle (r.reduced (1.0f), 9.0f, 2.0f);
            }
        }

        // part selection on this track
        if (owner.part.on && owner.part.tracks.count (i))
        {
            Rectangle<float> pr ((float) owner.posToX (owner.part.a), (float) y + 2, (float) owner.posToX (owner.part.b - owner.part.a), (float) h - 5);
            g.setColour (Colours::white.withAlpha (0.3f)); g.fillRect (pr);
            g.setColour (Colours::white); g.drawRect (pr, 1.0f);
        }
    }

    // recording / punch-in bars
    if (e.isRecording())
    {
        const float x0 = (float) owner.posToX (e.recordStart()), w = (float) owner.posToX (e.recordedSamples());
        for (int i = 0; i < (int) e.tracks.size(); ++i)
            if (e.tracks[(size_t) i]->armed)
            {
                Rectangle<float> r (x0, (float) (rulerH + owner.rowTop (i) + 4), w, (float) e.tracks[(size_t) i]->height - 9);
                g.setColour (Pal::rec.withAlpha (0.4f)); g.fillRoundedRectangle (r, 9.0f);
                g.setColour (Pal::rec); g.drawRoundedRectangle (r, 9.0f, 1.0f);
            }
    }

    // playhead
    g.setColour (T.text);
    g.drawVerticalLine ((int) owner.posToX (e.getPosition()), 0.0f, (float) getHeight());
}

void LaneView::mouseMove (const MouseEvent& ev)
{
    int ci;
    const int row = owner.rowAt (ev.y - rulerH);
    if (ev.y < rulerH) setMouseCursor (MouseCursor::IBeamCursor);
    else setMouseCursor (edgeAt (row, ev.x, ci) != 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::IBeamCursor);
}

void LaneView::mouseDown (const MouseEvent& ev)
{
    auto& e = owner.engine;
    moved = false;
    drag = Drag::none;
    downPos = jmax ((int64) 0, owner.xToPos (ev.x));
    owner.grabKeyboardFocus();

    if (ev.y < rulerH) { drag = Drag::ruler; return; }

    downRow = owner.rowAt (ev.y - rulerH);
    if (ev.mods.isPopupMenu())
    {
        if (downRow < 0) return;
        if (owner.part.on && owner.part.tracks.count (downRow) && downPos >= owner.part.a && downPos <= owner.part.b) { owner.showLaneMenu (downRow, downPos); return; }
        const int c = hitClip (downRow, ev.x);
        if (c >= 0) owner.showClipMenu (downRow, c, downPos); else owner.showLaneMenu (downRow, downPos);
        return;
    }

    int ci;
    const int edge = (e.isRecording() || e.isCounting()) ? 0 : edgeAt (downRow, ev.x, ci);
    if (edge != 0)
    {
        drag = edge < 0 ? Drag::trimL : Drag::trimR;
        trimTrack = downRow; trimClip = ci;
        auto& c = e.tracks[(size_t) downRow]->clips[(size_t) ci];
        trimStart = c.start; trimOffset = c.offset; trimLength = c.length;
        return;
    }
    drag = Drag::part;
}

void LaneView::mouseDrag (const MouseEvent& ev)
{
    auto& e = owner.engine;
    if (! moved && ev.getDistanceFromDragStart() < 4) return;
    moved = true;
    const auto p = jmax ((int64) 0, owner.xToPos (ev.x));

    if (drag == Drag::ruler)
    {
        // drag on the ruler = loop range (snaps to whole bars)
        const double barSamples = e.getSampleRate() * 240.0 / jmax (20.0, e.tempo.load());
        auto a = (int64) (std::floor ((double) jmin (p, downPos) / barSamples) * barSamples);
        auto b = (int64) (std::ceil ((double) jmax (p, downPos) / barSamples) * barSamples);
        if (b <= a) b = a + (int64) barSamples;
        e.loopStart = a; e.loopEnd = b; e.loop = true;
        owner.refreshAll();
        return;
    }
    if (drag == Drag::trimL || drag == Drag::trimR)
    {
        const auto delta = owner.xToPos (ev.x) - owner.xToPos (ev.getMouseDownX());
        if (drag == Drag::trimL)
        {
            const auto d = jlimit (-trimOffset, trimLength - (int64) (e.getSampleRate() * 0.02), delta);
            e.trimClip (trimTrack, trimClip, trimStart + d, trimOffset + d, trimLength - d);
        }
        else
            e.trimClip (trimTrack, trimClip, trimStart, trimOffset, jmax ((int64) (e.getSampleRate() * 0.02), trimLength + delta));
        repaint();
        return;
    }
    if (drag == Drag::part && ! e.isRecording())
    {
        // drag anywhere = select that part of time, on one or more tracks
        const int row = jmax (0, owner.rowAt (jmax (rulerH, ev.y) - rulerH));
        owner.part.on = true;
        owner.part.a = jmin (p, downPos); owner.part.b = jmax (p, downPos);
        owner.part.tracks.clear();
        for (int r = jmin (row, jmax (0, downRow)); r <= jmax (row, downRow); ++r) if (r < (int) e.tracks.size()) owner.part.tracks.insert (r);
        owner.selClips.clear();
        owner.refreshAll();
    }
}

void LaneView::mouseUp (const MouseEvent& ev)
{
    auto& e = owner.engine;
    if (ev.mods.isPopupMenu()) return;
    if (drag == Drag::ruler && ! moved) { e.setPosition (downPos); repaint(); }
    else if (drag == Drag::ruler && moved) owner.setStatus ("Loop set. Turn it off with the Loop button (or L).");
    else if ((drag == Drag::trimL || drag == Drag::trimR) && moved) owner.setStatus ("Clip trimmed. The cut part is hidden, not deleted: drag the edge back to bring it back.");
    else if (drag == Drag::part && moved) { e.setPosition (owner.part.a); owner.setStatus ("Part selected. Press Delete to remove it, or Split to make it its own clip."); }
    else if (drag == Drag::part && ! moved && downRow >= 0)
    {
        const int c = hitClip (downRow, ev.x);
        owner.part.on = false;
        if (c >= 0)
        {
            if (ev.mods.isShiftDown()) owner.selClips.push_back ({ downRow, c });
            else owner.selClips = { { downRow, c } };
        }
        else { owner.selClips.clear(); e.setPosition (downPos); }
        owner.selectTrack (downRow);
    }
    drag = Drag::none;
    owner.refreshAll();
}

//==============================================================================
InfoPanel::InfoPanel (MainComponent& o) : owner (o) {}

void InfoPanel::paint (Graphics& g)
{
    auto& e = owner.engine;
    g.fillAll (T.panel);
    auto r = getLocalBounds();
    auto titleBar = [&] (Rectangle<int> area, const String& text)
    {
        g.setColour (T.title); g.fillRect (area);
        g.setColour (T.text); g.setFont (FontOptions (12.0f, Font::bold));
        g.drawText (text, area.reduced (8, 0), Justification::centredLeft);
    };

    // Soundbites
    titleBar (r.removeFromTop (22), "Soundbites");
    auto header = r.removeFromTop (18);
    g.setColour (T.muted); g.setFont (FontOptions (10.0f));
    g.drawText ("Name", header.withTrimmedLeft (8), Justification::centredLeft);
    g.drawText ("Start      Length", header.withTrimmedRight (8), Justification::centredRight);
    listArea = r.removeFromTop (jmax (80, r.getHeight() - 250));
    bites.clear();
    {
        const ScopedLock sl (e.lock);
        int y = listArea.getY();
        const double sr = e.getSampleRate();
        for (int t = 0; t < (int) e.tracks.size(); ++t)
            for (int c = 0; c < (int) e.tracks[(size_t) t]->clips.size(); ++c)
            {
                if (y + 20 > listArea.getBottom()) break;
                auto& clip = e.tracks[(size_t) t]->clips[(size_t) c];
                Rectangle<int> row (listArea.getX(), y, listArea.getWidth(), 20);
                if (owner.isClipSelected (t, c)) { g.setColour (Pal::select); g.fillRect (row); }
                g.setColour (e.tracks[(size_t) t]->colour); g.fillRect (row.getX() + 6, row.getCentreY() - 4, 8, 8);
                g.setColour (T.text); g.setFont (FontOptions (11.0f));
                g.drawText (clip.name, row.withTrimmedLeft (20).withTrimmedRight (110), Justification::centredLeft, true);
                g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 10.0f, Font::plain));
                g.drawText (timeText (clip.start / sr) + "  " + timeText (clip.length / sr), row.withTrimmedRight (8), Justification::centredRight);
                bites.push_back ({ t, c });
                y += 20;
            }
        if (bites.empty()) { g.setColour (T.muted); g.setFont (FontOptions (11.0f)); g.drawFittedText ("Takes you record show up here. Click one to jump to it.", listArea.reduced (8), Justification::topLeft, 3); }
    }

    // Track Inspector
    titleBar (r.removeFromTop (22), "Track Inspector");
    r.reduce (8, 6);
    const ScopedLock sl (e.lock);
    if (owner.primaryTrack < 0 || owner.primaryTrack >= (int) e.tracks.size()) return;
    auto& t = *e.tracks[(size_t) owner.primaryTrack];
    auto nameRow = r.removeFromTop (22);
    g.setColour (t.colour); g.fillRoundedRectangle (nameRow.toFloat(), 4.0f);
    g.setColour (inkOn (t.colour)); g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText (t.name, nameRow.reduced (6, 0), Justification::centredLeft);
    r.removeFromTop (6);
    auto line = [&] (const String& k, const String& v)
    {
        auto row = r.removeFromTop (20);
        g.setColour (T.muted); g.setFont (FontOptions (11.0f)); g.drawText (k, row.removeFromLeft (70), Justification::centredLeft);
        g.setColour (T.box); g.fillRect (row.reduced (0, 1));
        g.setColour (T.text); g.drawText (v, row.reduced (5, 0), Justification::centredLeft);
        r.removeFromTop (3);
    };
    int plugins = 0; for (auto& p : t.slots) plugins += p != nullptr;
    line ("Input", "Input 1 (mic)");
    line ("Takes", String ((int) t.clips.size()));
    line ("Volume", String (t.gainDb.load(), 1) + " dB");
    const int pan = roundToInt (t.pan.load() * 100.0f);
    line ("Pan", pan == 0 ? String ("Center") : (pan < 0 ? "Left " + String (-pan) : "Right " + String (pan)));
    line ("Plugins", String (plugins) + " of 4");
    StringArray st; if (t.armed) st.add ("Armed"); if (t.mute) st.add ("Muted"); if (t.solo) st.add ("Solo");
    line ("State", st.isEmpty() ? String ("Normal") : st.joinIntoString (" - "));
    auto colRow = r.removeFromTop (20);
    g.setColour (T.muted); g.drawText ("Color", colRow.removeFromLeft (70), Justification::centredLeft);
    swatchArea = colRow.withHeight (40);
    auto sw = MainComponent::swatches();
    for (int i = 0; i < sw.size(); ++i)
    {
        Rectangle<int> s (swatchArea.getX() + (i % 6) * 22, swatchArea.getY() + (i / 6) * 22, 18, 18);
        g.setColour (sw[i]); g.fillRoundedRectangle (s.toFloat(), 3.0f);
        if (sw[i] == t.colour) { g.setColour (T.text); g.drawRoundedRectangle (s.toFloat().expanded (1.5f), 4.0f, 2.0f); }
    }
}

void InfoPanel::mouseDown (const MouseEvent& ev)
{
    if (listArea.contains (ev.getPosition()))
    {
        const int i = (ev.y - listArea.getY()) / 20;
        if (i >= 0 && i < (int) bites.size())
        {
            auto b = bites[(size_t) i];
            owner.selClips = { { b.track, b.clip } };
            owner.part.on = false;
            owner.engine.setPosition (owner.engine.tracks[(size_t) b.track]->clips[(size_t) b.clip].start);
            owner.selectTrack (b.track);
        }
        return;
    }
    if (swatchArea.contains (ev.getPosition()))
    {
        const int col = (ev.x - swatchArea.getX()) / 22, row = (ev.y - swatchArea.getY()) / 22;
        const int i = row * 6 + col;
        auto sw = MainComponent::swatches();
        if (col >= 0 && col < 6 && i >= 0 && i < sw.size()) owner.setTrackColour (owner.primaryTrack, sw[i]);
    }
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
    pan.onValueChange = [this, t] { t->pan = (float) (pan.getValue() / 100.0); owner.repaint(); };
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
    arm.onClick  = [this] { owner.engine.setArmed (index, arm.getToggleState()); owner.refreshAll(); };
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
    name.setColour (Label::textColourId, inkOn (t->colour));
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
        b->setColour (TextButton::buttonColourId, p == nullptr ? T.box : (off ? T.button : Pal::select));
        b->setColour (TextButton::textColourOffId, p == nullptr ? T.muted : Colours::white);
        b->setTooltip (p != nullptr ? p->getName() + (off ? " (bypassed)" : "") + " - click for options" : "Add a VST3 plugin");
    }
}

void ChannelStrip::paint (Graphics& g)
{
    const bool sel = index >= 0 && owner.selTracks.count (index);
    g.fillAll (index < 0 ? T.title : T.strip);
    g.setColour (sel ? Pal::accent : T.grid);
    g.drawRect (getLocalBounds(), sel ? 2 : 1);
    if (index >= 0)
    {
        g.setColour (T.muted);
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
    : DocumentWindow (titleText, T.panel, DocumentWindow::closeButton | DocumentWindow::minimiseButton), owner (o), track (t), slot (s)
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
    look.apply();
    setLookAndFeel (&look);
    LookAndFeel::setDefaultLookAndFeel (&look);
    setWantsKeyboardFocus (true);

    addAndMakeVisible (menuBar);
    for (auto* b : { &toStartBtn, &backBtn, &fwdBtn, &stopBtn, &playBtn, &recBtn, &audioBtn, &pluginsBtn, &exportBtn, &addTrackBtn,
                     &zoomIn, &zoomOut, &delPartBtn, &splitPartBtn, &clearPartBtn })
    {
        addAndMakeVisible (*b);
        b->setWantsKeyboardFocus (false);
    }
    toStartBtn.setTooltip ("Return to start (Enter)");
    backBtn.setTooltip ("Back one bar (Left arrow)");
    fwdBtn.setTooltip ("Forward one bar (Right arrow)");
    toStartBtn.onClick = [this] { engine.toStart(); };
    backBtn.onClick = [this] { nudgeBar (-1); };
    fwdBtn.onClick = [this] { nudgeBar (1); };
    stopBtn.onClick = [this] { engine.stop(); };
    playBtn.onClick = [this] { engine.play(); };
    recBtn.onClick = [this] { record(); };
    audioBtn.onClick = [this] { showAudioSettings(); };
    pluginsBtn.onClick = [this] { showPluginManager(); };
    exportBtn.onClick = [this] { exportMix(); };
    addTrackBtn.onClick = [this] { addTrack(); };
    zoomIn.onClick = [this] { zoom (1.25); };
    zoomOut.onClick = [this] { zoom (0.8); };
    delPartBtn.onClick = [this] { cutPart (false); };
    splitPartBtn.onClick = [this] { cutPart (true); };
    clearPartBtn.onClick = [this] { clearSelection(); };
    addAndMakeVisible (partLabel);

    addAndMakeVisible (counter);
    counter.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 26.0f, Font::bold));
    counter.setColour (Label::backgroundColourId, Colour (0xff0c0c0c));
    counter.setColour (Label::textColourId, Colour (0xfff2f6ff));
    counter.setJustificationType (Justification::centred);
    addAndMakeVisible (bbt);
    bbt.setFont (FontOptions (Font::getDefaultMonospacedFontName(), 13.0f, Font::plain));

    addAndMakeVisible (tempo);
    tempo.setSliderStyle (Slider::IncDecButtons);
    tempo.setRange (40.0, 240.0, 1.0);
    tempo.setValue (120.0, dontSendNotification);
    tempo.setTextValueSuffix (" bpm");
    tempo.onValueChange = [this] { engine.tempo = tempo.getValue(); lanes.repaint(); };
    for (auto* b : { &click, &countoffBtn, &loopBtn }) { addAndMakeVisible (*b); b->setWantsKeyboardFocus (false); }
    click.setToggleState (true, dontSendNotification);
    countoffBtn.setToggleState (true, dontSendNotification);
    click.onClick = [this] { engine.metronome = click.getToggleState(); };
    countoffBtn.onClick = [this] { engine.countoff = countoffBtn.getToggleState(); };
    loopBtn.onClick = [this]
    {
        if (loopBtn.getToggleState() && engine.loopEnd.load() <= engine.loopStart.load())
        {
            const auto bar = (int64) (engine.getSampleRate() * 240.0 / engine.tempo.load());
            engine.loopStart = 0; engine.loopEnd = bar * 4;
        }
        engine.loop = loopBtn.getToggleState(); lanes.repaint();
    };
    addAndMakeVisible (inputLabel);
    addAndMakeVisible (inputMeter);
    inputMeter.level = [this] { return engine.inputMeter.load(); };

    addAndMakeVisible (status);

    addAndMakeVisible (tracksViewport);
    tracksViewport.setViewedComponent (&tracksArea, false);
    tracksViewport.setScrollBarsShown (true, false);
    tracksArea.addAndMakeVisible (laneViewport);
    laneViewport.setViewedComponent (&lanes, false);
    laneViewport.setScrollBarsShown (false, true);
    addAndMakeVisible (side);

    addAndMakeVisible (mixerViewport);
    mixerViewport.setViewedComponent (&mixerArea, false);

    engine.knownPlugins.addChangeListener (this);
    engine.onTakeFinished = [this] { MessageManager::callAsync ([this] { refreshAll(); setStatus ("Take saved (also kept as a WAV in Documents\\Overdub Desktop\\Takes)."); }); };

    for (auto* n : { "Lead Vocal", "Harmony", "Acoustic Gtr" }) engine.addTrack (n);
    rebuildTracks();
    selectTrack (0);

    setStatus (engine.knownPlugins.getNumTypes() == 0
                   ? "Welcome! Click Plugins... and scan to find your VST3 plugins. Press ? for all keyboard shortcuts."
                   : "Ready. Select a track (it gets armed), press R and sing. Space = play/stop. Press ? for all shortcuts.");
    updatePartButtons();
    setSize (1440, 900);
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

void MainComponent::paint (Graphics& g) { g.fillAll (T.bg); }

bool MainComponent::isClipSelected (int t, int c) const
{
    for (auto& p : selClips) if (p.first == t && p.second == c) return true;
    return false;
}

int MainComponent::rowTop (int index) const
{
    int y = 0;
    for (int i = 0; i < index && i < (int) engine.tracks.size(); ++i) y += engine.tracks[(size_t) i]->height;
    return y;
}

int MainComponent::rowAt (int y) const
{
    if (y < 0) return -1;
    int acc = 0;
    for (int i = 0; i < (int) engine.tracks.size(); ++i) { acc += engine.tracks[(size_t) i]->height; if (y < acc) return i; }
    return (int) engine.tracks.size() - 1;
}

int MainComponent::totalRowsHeight() const { return rowTop ((int) engine.tracks.size()); }

void MainComponent::resized()
{
    auto r = getLocalBounds();
    menuBar.setBounds (r.removeFromTop (24));
    auto top = r.removeFromTop (54).reduced (8, 8);
    for (auto* b : { &toStartBtn, &backBtn, &fwdBtn, &stopBtn, &playBtn, &recBtn }) { b->setBounds (top.removeFromLeft (b == &toStartBtn || b == &backBtn || b == &fwdBtn ? 38 : 54)); top.removeFromLeft (4); }
    top.removeFromLeft (6);
    counter.setBounds (top.removeFromLeft (190));
    top.removeFromLeft (8);
    bbt.setBounds (top.removeFromLeft (96));
    tempo.setBounds (top.removeFromLeft (130));
    top.removeFromLeft (6);
    click.setBounds (top.removeFromLeft (62));
    countoffBtn.setBounds (top.removeFromLeft (92));
    loopBtn.setBounds (top.removeFromLeft (62));
    exportBtn.setBounds (top.removeFromRight (96)); top.removeFromRight (4);
    pluginsBtn.setBounds (top.removeFromRight (86)); top.removeFromRight (4);
    audioBtn.setBounds (top.removeFromRight (116)); top.removeFromRight (8);
    inputMeter.setBounds (top.removeFromRight (90).withSizeKeepingCentre (90, 10));
    inputLabel.setBounds (top.removeFromRight (42));

    status.setBounds (r.removeFromBottom (24));
    auto mix = r.removeFromBottom (jmin (370, r.getHeight() / 2));
    mixerViewport.setBounds (mix.reduced (3));

    auto toolbar = r.removeFromTop (30).reduced (4, 3);
    addTrackBtn.setBounds (toolbar.removeFromLeft (80)); toolbar.removeFromLeft (10);
    zoomIn.setBounds (toolbar.removeFromRight (30)); toolbar.removeFromRight (4);
    zoomOut.setBounds (toolbar.removeFromRight (30)); toolbar.removeFromRight (10);
    partLabel.setBounds (toolbar.removeFromLeft (250));
    delPartBtn.setBounds (toolbar.removeFromLeft (96)); toolbar.removeFromLeft (4);
    splitPartBtn.setBounds (toolbar.removeFromLeft (140)); toolbar.removeFromLeft (4);
    clearPartBtn.setBounds (toolbar.removeFromLeft (60));

    side.setBounds (r.removeFromRight (280).reduced (3));
    tracksViewport.setBounds (r.reduced (3));
    rebuildTracks();
}

void MainComponent::updateLaneSize()
{
    const double sr = engine.getSampleRate();
    const double lenSec = jmax (180.0, engine.songLength() / sr + 60.0);
    const int laneH = LaneView::rulerH + totalRowsHeight();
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
    const int stripH = jmax (300, mixerViewport.getMaximumVisibleHeight());
    for (int i = 0; i < n; ++i)
    {
        auto* h = headers.add (new TrackHeader (*this, i));
        tracksArea.addAndMakeVisible (h);
        h->setBounds (0, LaneView::rulerH + rowTop (i), headerW, engine.tracks[(size_t) i]->height);
        auto* s = strips.add (new ChannelStrip (*this, i));
        mixerArea.addAndMakeVisible (s);
        s->setBounds (i * 98, 0, 96, stripH);
    }
    masterStrip = std::make_unique<ChannelStrip> (*this, -1);
    mixerArea.addAndMakeVisible (*masterStrip);
    masterStrip->setBounds (n * 98 + 10, 0, 96, stripH);
    mixerArea.setSize (n * 98 + 120, stripH);
    updateLaneSize();
    lanes.repaint();
    side.repaint();
}

void MainComponent::refreshAll()
{
    for (auto* h : headers) h->refresh();
    for (auto* s : strips) { s->refresh(); s->repaint(); }
    updateLaneSize();
    updatePartButtons();
    lanes.repaint();
    side.repaint();
}

void MainComponent::updatePartButtons()
{
    const bool on = part.on;
    for (auto* b : { &delPartBtn, &splitPartBtn, &clearPartBtn }) b->setVisible (on);
    if (on)
    {
        const double sr = engine.getSampleRate(), beat = 60.0 / jmax (20.0, engine.tempo.load());
        auto bbtOf = [&] (int64 p) { const double bt = p / sr / beat + 1e-6; return String ((int) (bt / 4) + 1) + "|" + String ((int) std::fmod (bt, 4.0) + 1); };
        partLabel.setText ("Part " + bbtOf (part.a) + " - " + bbtOf (part.b) + "  (" + String ((part.b - part.a) / sr, 2) + "s"
                           + (part.tracks.size() > 1 ? ", " + String ((int) part.tracks.size()) + " tracks)" : ")"), dontSendNotification);
    }
    else partLabel.setText (selClips.size() > 1 ? String ((int) selClips.size()) + " clips selected" : String(), dontSendNotification);
}

void MainComponent::selectTracks (const std::set<int>& sel, int primary)
{
    // selected tracks are armed, the others are disarmed (works while recording too: punch in / out)
    for (int i = 0; i < (int) engine.tracks.size(); ++i) engine.setArmed (i, sel.count (i) > 0);
    selTracks = sel;
    primaryTrack = primary;
    refreshAll();
}

void MainComponent::addTrack()
{
    if (engine.isRecording()) return;
    engine.addTrack ("Track " + String ((int) engine.tracks.size() + 1));
    rebuildTracks();
    selectTrack ((int) engine.tracks.size() - 1);
    setStatus ("Track added, selected and armed.");
}

void MainComponent::deleteTrack (int index)
{
    if (engine.isRecording() || engine.isCounting()) return;
    if (engine.tracks.size() <= 1) { setStatus ("A session needs at least one track."); return; }
    closePluginWindowsFor (engine.tracks[(size_t) index].get());
    engine.removeTrack (index);
    selClips.clear(); part.on = false;
    rebuildTracks();
    selectTrack (0);
    setStatus ("Track deleted.");
}

void MainComponent::record()
{
    String err;
    if (! engine.startRecording (err)) setStatus (err);
    else setStatus (engine.isCounting() ? "Count-off: 1, 2, 3, 4... then sing. Press Stop (or Space) when you are done."
                                        : "Recording... press Stop (or Space) when you are done.");
}

void MainComponent::deleteSelection()
{
    if (engine.isRecording()) return;
    if (part.on) { cutPart (false); return; }
    if (selClips.empty()) { setStatus ("Select a clip (click it) or drag over part of the timeline first."); return; }
    auto sorted = selClips;
    std::sort (sorted.begin(), sorted.end(), [] (auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second > b.second; });
    for (auto& p : sorted) engine.deleteClip (p.first, p.second);
    setStatus (String ((int) selClips.size()) + " clip" + (selClips.size() > 1 ? "s" : "") + " deleted (the WAV files in Takes are kept).");
    selClips.clear();
    refreshAll();
}

void MainComponent::cutPart (bool keepMiddle)
{
    if (! part.on || engine.isRecording()) return;
    engine.cutRange (part.tracks, part.a, part.b, keepMiddle);
    selClips.clear();
    if (keepMiddle)
        for (auto t : part.tracks)
        {
            auto& clips = engine.tracks[(size_t) t]->clips;
            for (int c = 0; c < (int) clips.size(); ++c)
                if (clips[(size_t) c].start >= part.a && clips[(size_t) c].start + clips[(size_t) c].length <= part.b) selClips.push_back ({ t, c });
        }
    part.on = false;
    setStatus (keepMiddle ? "Split done: the part is now its own clip (selected)." : "Part deleted. The rest of the clip stays where it was.");
    refreshAll();
}

void MainComponent::splitAtPlayhead()
{
    const auto p = engine.getPosition();
    int count = 0;
    for (int t = 0; t < (int) engine.tracks.size(); ++t)
    {
        const bool trackPicked = selClips.empty() && selTracks.count (t);
        for (int c = (int) engine.tracks[(size_t) t]->clips.size() - 1; c >= 0; --c)
            if ((trackPicked || isClipSelected (t, c)) && engine.splitClip (t, c, p)) ++count;
    }
    selClips.clear();
    setStatus (count > 0 ? "Split " + String (count) + " clip(s) at the playhead." : "Put the playhead over a selected clip (or a clip on a selected track) to split it.");
    refreshAll();
}

void MainComponent::duplicateSelected()
{
    if (selClips.empty()) { setStatus ("Select a clip first."); return; }
    for (auto& p : selClips) engine.duplicateClip (p.first, p.second);
    setStatus ("Copied right after the original.");
    refreshAll();
}

void MainComponent::selectAllClips()
{
    selClips.clear();
    for (int t = 0; t < (int) engine.tracks.size(); ++t)
        for (int c = 0; c < (int) engine.tracks[(size_t) t]->clips.size(); ++c) selClips.push_back ({ t, c });
    part.on = false;
    refreshAll();
}

void MainComponent::clearSelection()
{
    selClips.clear(); part.on = false;
    refreshAll();
    setStatus ("Selection cleared.");
}

void MainComponent::zoom (double f)
{
    pxPerSec = jlimit (10.0, 800.0, pxPerSec * f);
    updateLaneSize();
    lanes.repaint();
}

void MainComponent::nudgeBar (int dir)
{
    if (engine.isRecording()) return;
    const double bar = engine.getSampleRate() * 240.0 / jmax (20.0, engine.tempo.load());
    const double p = (double) engine.getPosition();
    const double target = dir > 0 ? (std::floor (p / bar + 1e-6) + 1) * bar : (std::ceil (p / bar - 1e-6) - 1) * bar;
    engine.setPosition ((int64) jmax (0.0, target));
}

void MainComponent::playFrom (int64 pos)
{
    if (engine.isRecording()) return;
    engine.setPosition (pos);
    engine.play();
}

void MainComponent::setTheme (int which)
{
    themeIndex = which;
    T = which == 1 ? Theme::dark() : (which == 2 ? Theme::light() : Theme::gray());
    look.apply();
    sendLookAndFeelChange();
    rebuildTracks();
    refreshAll();
    repaint();
    setStatus (String (which == 1 ? "Dark" : (which == 2 ? "Light" : "DP Gray")) + " theme.");
}

void MainComponent::setTrackColour (int index, Colour c)
{
    if (index < 0 || index >= (int) engine.tracks.size()) return;
    engine.tracks[(size_t) index]->colour = c;
    refreshAll();
}

//==============================================================================
// Right-click menus
void MainComponent::showClipMenu (int t, int c, int64 at)
{
    PopupMenu m;
    const bool busy = engine.isRecording() || engine.isCounting();
    m.addSectionHeader (engine.tracks[(size_t) t]->clips[(size_t) c].name);
    m.addItem ("Play from here", ! busy, false, [this, at] { playFrom (at); });
    m.addItem ("Move playhead here", ! busy, false, [this, at] { engine.setPosition (at); });
    m.addSeparator();
    m.addItem ("Select whole clip", [this, t, c] { selClips = { { t, c } }; part.on = false; selectTrack (t); });
    m.addItem ("Split clip here", ! busy, false, [this, t, c, at] { if (engine.splitClip (t, c, at)) setStatus ("Clip split in two."); refreshAll(); });
    m.addItem ("Duplicate clip", ! busy, false, [this, t, c] { engine.duplicateClip (t, c); refreshAll(); });
    m.addItem ("Delete clip", ! busy, false, [this, t, c] { selClips = { { t, c } }; part.on = false; deleteSelection(); });
    m.showMenuAsync (PopupMenu::Options());
}

void MainComponent::showLaneMenu (int t, int64 at)
{
    PopupMenu m;
    const bool busy = engine.isRecording() || engine.isCounting();
    const bool inPart = part.on && part.tracks.count (t) && at >= part.a && at <= part.b;
    m.addSectionHeader (engine.tracks[(size_t) t]->name);
    if (inPart)
    {
        m.addItem ("Delete selected part", ! busy, false, [this] { cutPart (false); });
        m.addItem ("Split part into own clip", ! busy, false, [this] { cutPart (true); });
        m.addItem ("Clear selection", [this] { clearSelection(); });
        m.addSeparator();
    }
    m.addItem ("Play from here", ! busy, false, [this, at] { playFrom (at); });
    m.addItem ("Move playhead here", ! busy, false, [this, at] { engine.setPosition (at); });
    m.addSeparator();
    m.addItem ("Select all clips on this track", [this, t] { selClips.clear(); for (int c = 0; c < (int) engine.tracks[(size_t) t]->clips.size(); ++c) selClips.push_back ({ t, c }); part.on = false; refreshAll(); });
    m.addItem ("Add track", ! busy, false, [this] { addTrack(); });
    m.addItem ("Delete track \"" + engine.tracks[(size_t) t]->name + "\"", ! busy, false, [this, t] { deleteTrack (t); });
    m.showMenuAsync (PopupMenu::Options());
}

void MainComponent::showTrackMenu (int t)
{
    auto& tr = *engine.tracks[(size_t) t];
    const bool busy = engine.isRecording() || engine.isCounting();
    PopupMenu m, colours;
    m.addSectionHeader (tr.name);
    m.addItem ("Armed", true, tr.armed.load(), [this, t] { engine.setArmed (t, ! engine.tracks[(size_t) t]->armed.load()); refreshAll(); });
    m.addItem ("Mute", true, tr.mute.load(), [this, t] { auto& x = *engine.tracks[(size_t) t]; x.mute = ! x.mute.load(); refreshAll(); });
    m.addItem ("Solo", true, tr.solo.load(), [this, t] { auto& x = *engine.tracks[(size_t) t]; x.solo = ! x.solo.load(); refreshAll(); });
    m.addSeparator();
    auto sw = swatches();
    const char* names[] = { "Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink", "Lime", "Tan", "Gray", "White" };
    for (int i = 0; i < sw.size(); ++i)
        colours.addColouredItem (1000 + i, names[i], sw[i], true, sw[i] == tr.colour, nullptr);
    m.addSubMenu ("Track color", colours);
    m.addItem ("Rename...", [this, t] { if (t < headers.size()) headers[t]->name.showEditor(); });
    m.addItem ("Reset height", [this, t] { engine.tracks[(size_t) t]->height = 72; rebuildTracks(); });
    m.addItem ("Add track", ! busy, false, [this] { addTrack(); });
    m.addSeparator();
    m.addItem ("Delete track \"" + tr.name + "\"", ! busy, false, [this, t] { deleteTrack (t); });
    m.showMenuAsync (PopupMenu::Options(), [this, t] (int r) { if (r >= 1000 && r < 1012) setTrackColour (t, swatches()[r - 1000]); });
}

//==============================================================================
// Menu bar
StringArray MainComponent::getMenuBarNames() { return { "File", "Edit", "Region", "Audio", "Project", "Studio", "Setup", "Window", "Help" }; }

PopupMenu MainComponent::getMenuForIndex (int index, const String&)
{
    PopupMenu m;
    const bool busy = engine.isRecording() || engine.isCounting();
    const bool running = engine.isPlaying() || busy;
    switch (index)
    {
        case 0:
            m.addItem ("Export mix to WAV...", ! busy, false, [this] { exportMix(); });
            m.addItem ("Open Takes folder", [] { File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Overdub Desktop").getChildFile ("Takes").startAsProcess(); });
            m.addSeparator();
            m.addItem ("Quit", [] { JUCEApplication::getInstance()->systemRequestedQuit(); });
            break;
        case 1:
            m.addItem ("Delete selected clips   (Del)", ! busy && ! selClips.empty() && ! part.on, false, [this] { deleteSelection(); });
            m.addItem ("Delete selected part   (Del)", ! busy && part.on, false, [this] { cutPart (false); });
            m.addItem ("Split part into own clip", ! busy && part.on, false, [this] { cutPart (true); });
            m.addSeparator();
            m.addItem ("Select all clips", [this] { selectAllClips(); });
            m.addItem ("Select all tracks", [this] { std::set<int> s; for (int i = 0; i < (int) engine.tracks.size(); ++i) s.insert (i); selectTracks (s, primaryTrack); });
            m.addItem ("Clear selection   (Esc)", [this] { clearSelection(); });
            break;
        case 2:
            m.addItem ("Split at playhead", ! busy, false, [this] { splitAtPlayhead(); });
            m.addItem ("Duplicate selected clips", ! busy && ! selClips.empty(), false, [this] { duplicateSelected(); });
            m.addSeparator();
            m.addItem ("Loop the selected part", part.on, false, [this] { engine.loopStart = part.a; engine.loopEnd = part.b; engine.loop = true; loopBtn.setToggleState (true, dontSendNotification); lanes.repaint(); });
            break;
        case 3:
            m.addItem ("Audio settings...", [this] { showAudioSettings(); });
            m.addItem ("Metronome click   (C)", true, engine.metronome.load(), [this] { engine.metronome = ! engine.metronome.load(); click.setToggleState (engine.metronome, dontSendNotification); });
            m.addItem ("Count-off before recording   (K)", true, engine.countoff.load(), [this] { engine.countoff = ! engine.countoff.load(); countoffBtn.setToggleState (engine.countoff, dontSendNotification); });
            break;
        case 4:
            m.addItem ("Add track   (T)", ! busy, false, [this] { addTrack(); });
            m.addItem ("Delete selected track", ! busy, false, [this] { deleteTrack (primaryTrack); });
            m.addItem ("Reset all track heights", [this] { for (auto& t : engine.tracks) t->height = 72; rebuildTracks(); });
            m.addSeparator();
            m.addItem ("VST3 plugins (scan)...", [this] { showPluginManager(); });
            break;
        case 5:
            m.addItem (running ? "Stop   (Space)" : "Play   (Space)", [this, running] { if (running) engine.stop(); else engine.play(); });
            m.addItem ("Record   (R)", ! busy, false, [this] { record(); });
            m.addItem ("Return to start   (Enter)", [this] { engine.toStart(); });
            m.addItem ("Back one bar   (Left)", [this] { nudgeBar (-1); });
            m.addItem ("Forward one bar   (Right)", [this] { nudgeBar (1); });
            m.addItem ("Loop   (L)", true, engine.loop.load(), [this] { loopBtn.setToggleState (! loopBtn.getToggleState(), sendNotification); });
            break;
        case 6:
            m.addItem ("Theme: DP Gray", true, themeIndex == 0, [this] { setTheme (0); });
            m.addItem ("Theme: Dark", true, themeIndex == 1, [this] { setTheme (1); });
            m.addItem ("Theme: Light", true, themeIndex == 2, [this] { setTheme (2); });
            m.addSeparator();
            m.addItem ("Zoom timeline in   (=)", [this] { zoom (1.25); });
            m.addItem ("Zoom timeline out   (-)", [this] { zoom (0.8); });
            break;
        case 7:
            m.addItem ("Keyboard shortcuts   (?)", [this] { showShortcuts(); });
            m.addItem ("Plugins...", [this] { showPluginManager(); });
            break;
        case 8:
            m.addItem ("Keyboard shortcuts   (?)", [this] { showShortcuts(); });
            m.addItem ("How to record", [this] { setStatus ("Select a track (it gets armed), press R, sing after the count-off, press Space to stop. Use headphones."); });
            break;
        default: break;
    }
    return m;
}

void MainComponent::menuItemSelected (int, int) {}

void MainComponent::showShortcuts()
{
    AlertWindow::showMessageBoxAsync (MessageBoxIconType::NoIcon, "Keyboard shortcuts",
        "TRANSPORT\n"
        "Space - Play / Stop\nR or Num 3 - Record\nNum 1 - Play\nNum 0 - Stop (twice: back to start)\nEnter / Home - Return to start\n\n"
        "MOVE AROUND\n"
        "Left / Right - Back / forward one bar\nUp / Down - Select (and arm) track above / below\nL - Loop on / off\nC - Click on / off\nK - Count-off on / off\n= / - - Zoom in / out\n\n"
        "SELECTED TRACKS\n"
        "A - Arm  (also works while recording: punch in / out)\nM - Mute\nS - Solo\nT - Add a track\n\n"
        "EDIT\n"
        "Delete / Backspace - Delete selected part or clips\nEsc - Clear selection\nCtrl+A - Select all clips\n? - This list\n\n"
        "MOUSE\n"
        "Drag anywhere on the timeline - select part of the clips (1 or more tracks)\nDrag a clip's edge - trim it\nDrag on the ruler - set the loop\n"
        "Drag down the track names - select (and arm) several tracks\nDrag a track's bottom edge - change its height\nRight-click - menu for clips, tracks and the timeline");
}

//==============================================================================
bool MainComponent::keyPressed (const KeyPress& k)
{
    const auto ch = CharacterFunctions::toLowerCase (k.getTextCharacter());
    const bool running = engine.isPlaying() || engine.isRecording() || engine.isCounting();
    if (k == KeyPress::spaceKey) { if (running) engine.stop(); else engine.play(); return true; }
    if (k == KeyPress::numberPad0) { engine.stop(); return true; }
    if (k == KeyPress::numberPad1) { engine.play(); return true; }
    if (k == KeyPress::numberPad3 || (ch == 'r' && ! k.getModifiers().isCommandDown())) { record(); return true; }
    if (k == KeyPress::returnKey || k == KeyPress::homeKey) { engine.toStart(); return true; }
    if (k == KeyPress::deleteKey || k == KeyPress::backspaceKey) { deleteSelection(); return true; }
    if (k == KeyPress::escapeKey) { clearSelection(); return true; }
    if (k == KeyPress::leftKey) { nudgeBar (-1); return true; }
    if (k == KeyPress::rightKey) { nudgeBar (1); return true; }
    if (k.getModifiers().isCommandDown() && ch == 'a') { selectAllClips(); return true; }
    if (k.getModifiers().isCommandDown()) return false;
    if (ch == 't') { addTrack(); return true; }
    if (ch == 'l') { loopBtn.setToggleState (! loopBtn.getToggleState(), sendNotification); return true; }
    if (ch == 'c') { click.setToggleState (! click.getToggleState(), sendNotification); return true; }
    if (ch == 'k') { countoffBtn.setToggleState (! countoffBtn.getToggleState(), sendNotification); return true; }
    if (ch == '=' || ch == '+') { zoom (1.25); return true; }
    if (ch == '-') { zoom (0.8); return true; }
    if (ch == '?' || ch == '/') { showShortcuts(); return true; }
    if (ch == 'a' || ch == 'm' || ch == 's')
    {
        if (primaryTrack < 0 || primaryTrack >= (int) engine.tracks.size()) return true;
        auto sel = selTracks.empty() ? std::set<int> { primaryTrack } : selTracks;
        auto& pt = *engine.tracks[(size_t) primaryTrack];
        const bool val = ch == 'a' ? ! pt.armed.load() : (ch == 'm' ? ! pt.mute.load() : ! pt.solo.load());
        for (auto i : sel)
        {
            if (ch == 'a') engine.setArmed (i, val);
            else if (ch == 'm') engine.tracks[(size_t) i]->mute = val;
            else engine.tracks[(size_t) i]->solo = val;
        }
        refreshAll();
        return true;
    }
    if (k == KeyPress::upKey || k == KeyPress::downKey)
    {
        const int n = (int) engine.tracks.size();
        if (n > 0) selectTrack (jlimit (0, n - 1, primaryTrack + (k == KeyPress::upKey ? -1 : 1)));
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
    bbt.setText (engine.isCounting() ? String ("count-off") : "bar " + String ((int) (beats / 4) + 1) + "|" + String ((int) std::fmod (beats, 4.0) + 1), dontSendNotification);
    recBtn.setColour (TextButton::buttonColourId, engine.isRecording() ? Pal::rec : (engine.isCounting() ? Colour (0xffb8860b) : Colour (0xff8e2a2f)));
    playBtn.setColour (TextButton::buttonColourId, engine.isPlaying() ? Pal::play.darker (0.2f) : Colour (0xff2f6b3a));
    inputMeter.repaint();
    for (auto* s : strips) s->meter.repaint();
    if (masterStrip) masterStrip->meter.repaint();
    lanes.repaint();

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
    else if (types.isEmpty()) m.addItem (scanId, "No plugins yet - scan for VST3 plugins...");
    else
    {
        m.addSectionHeader ("Add a VST3 plugin");
        KnownPluginList::addToMenu (m, types, KnownPluginList::sortByManufacturer);
        m.addSeparator();
        m.addItem (scanId, "Scan for more plugins...");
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
        ManagerWindow (MainComponent& o) : DocumentWindow ("Plugins (VST3)", T.panel, DocumentWindow::closeButton), owner (o)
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
    o.dialogBackgroundColour = T.panel;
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

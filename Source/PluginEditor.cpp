#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

// =================================================================== fonts
Font fonts::get (float size, Weight w)
{
    static Typeface::Ptr light   = Typeface::createSystemTypefaceFor (BinaryData::InterLight_otf,   BinaryData::InterLight_otfSize);
    static Typeface::Ptr regular = Typeface::createSystemTypefaceFor (BinaryData::InterRegular_otf, BinaryData::InterRegular_otfSize);
    static Typeface::Ptr medium  = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,  BinaryData::InterMedium_otfSize);
    auto tf = w == Weight::light ? light : (w == Weight::medium ? medium : regular);
    return Font (FontOptions (tf).withHeight (size));
}

static Font labelFont (float size = 9.0f) { return fonts::get (size, fonts::Weight::medium); }

static Point<float> onCircle (Point<float> c, float r, float angle)
{
    return { c.x + r * std::sin (angle), c.y - r * std::cos (angle) };
}

// =================================================================== LookAndFeel
CdpLookAndFeel::CdpLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, pal::button);
    setColour (ComboBox::textColourId, pal::ink);
    setColour (ComboBox::outlineColourId, pal::border);
    setColour (ComboBox::arrowColourId, pal::orange);
    setColour (PopupMenu::backgroundColourId, pal::button);
    setColour (PopupMenu::textColourId, pal::ink);
    setColour (PopupMenu::highlightedBackgroundColourId, pal::orange);
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (BubbleComponent::backgroundColourId, pal::display);
    setColour (BubbleComponent::outlineColourId, pal::display);
    setColour (TooltipWindow::backgroundColourId, pal::display);
    setColour (TooltipWindow::textColourId, pal::red);
    setColour (Label::textColourId, pal::ink);
}

Typeface::Ptr CdpLookAndFeel::getTypefaceForFont (const Font& f)
{
    return fonts::get (f.getHeight()).getTypefacePtr();
}

Font CdpLookAndFeel::getComboBoxFont (ComboBox&) { return fonts::get (11.5f, fonts::Weight::medium); }
Font CdpLookAndFeel::getPopupMenuFont()          { return fonts::get (13.0f); }

void CdpLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (pal::button);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (pal::border);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (pal::orange);
    g.fillPath (arrow);
}

// =================================================================== SteppedKnob
SteppedKnob::SteppedKnob (String titleText, StringArray stepLegends)
    : title (std::move (titleText)), legends (std::move (stepLegends))
{
    setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    setMouseDragSensitivity (140);
    setPopupDisplayEnabled (true, true, nullptr);
    setScrollWheelEnabled (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void SteppedKnob::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto titleArea = b.removeFromTop (22.0f);

    g.setColour (pal::label);
    g.setFont (labelFont (9.0f));
    g.drawFittedText (title, titleArea.toNearestInt(), Justification::centred, 2, 0.9f);

    const float size = jmin (b.getWidth(), b.getHeight());
    const auto c = b.getCentre();
    const float r = size * 0.235f;
    const auto rp = getRotaryParameters();
    const float span = rp.endAngleRadians - rp.startAngleRadians;
    const int n = legends.size();
    const float value = (float) valueToProportionOfLength (getValue());

    // step ticks: orange up to the current position, grey after it
    g.setFont (fonts::get (8.5f));
    for (int i = 0; i < n; ++i)
    {
        const float prop = n > 1 ? (float) i / (float) (n - 1) : 0.0f;
        const float a = rp.startAngleRadians + prop * span;
        const bool lit = prop <= value + 1.0e-4f;
        g.setColour (lit ? pal::orange : pal::tickOff);
        g.drawLine (Line<float> (onCircle (c, r + 4.5f, a), onCircle (c, r + 9.5f, a)), lit ? 1.8f : 1.2f);
        if (legends[i].isNotEmpty())
        {
            g.setColour (pal::inkSoft);
            const auto p = onCircle (c, r + 19.0f, a);
            g.drawText (legends[i], Rectangle<float> (34.0f, 12.0f).withCentre (p), Justification::centred, false);
        }
    }

    // soft shadow + white face
    g.setColour (Colours::black.withAlpha (0.07f));
    g.fillEllipse (Rectangle<float> (2 * r + 4.0f, 2 * r + 4.0f).withCentre (c.translated (0.0f, 2.5f)));
    g.setGradientFill (ColourGradient (Colours::white, c.x, c.y - r, pal::button.darker (0.04f), c.x, c.y + r, false));
    g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c));
    g.setColour (pal::border);
    g.drawEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c), 1.0f);
    g.setColour (pal::border.withAlpha (0.6f));
    g.drawEllipse (Rectangle<float> (1.5f * r, 1.5f * r).withCentre (c), 0.8f);

    // orange pointer
    const float angle = rp.startAngleRadians + value * span;
    Path pointer;
    pointer.startNewSubPath (onCircle (c, r * 0.42f, angle));
    pointer.lineTo (onCircle (c, r * 0.90f, angle));
    g.setColour (pal::orange);
    g.strokePath (pointer, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
}

// =================================================================== LampButton
LampButton::LampButton (String caption, bool pillShape)
    : captionText (std::move (caption)), pill (pillShape)
{
    setClickingTogglesState (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void LampButton::paintButton (Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const float radius = pill ? r.getHeight() * 0.5f : 7.0f;

    g.setColour (Colours::black.withAlpha (0.05f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f), radius);
    g.setColour (down ? pal::buttonDown : (highlighted ? Colours::white : pal::button));
    g.fillRoundedRectangle (r, radius);
    g.setColour (pal::border);
    g.drawRoundedRectangle (r, radius, 1.0f);

    // indicator square (orange when on, beige when off)
    const float sq = 6.0f;
    Rectangle<float> led;
    if (pill)
        led = Rectangle<float> (sq, sq).withCentre ({ r.getRight() - radius * 0.9f - 2.0f, r.getCentreY() });
    else
        led = Rectangle<float> (r.getRight() - sq - 7.0f, r.getY() + 7.0f, sq, sq);
    g.setColour (on ? pal::orange : pal::ledOff);
    g.fillRect (led);

    g.setColour (pal::ink);
    g.setFont (fonts::get (10.5f, fonts::Weight::regular));
    auto textArea = pill ? r.withTrimmedLeft (radius * 0.6f).withTrimmedRight (radius * 0.6f + sq + 4.0f)
                         : r.reduced (6.0f, 4.0f).withTrimmedRight (sq);
    g.drawFittedText (captionText, textArea.toNearestInt(), Justification::centred, 2, 0.85f);
}

// =================================================================== GRMeter
static const float meterMarks[] { 0, 1, 2, 3, 4, 6, 8, 10, 14, 20 };

float GRMeter::position (float db)
{
    db = jlimit (0.0f, 20.0f, db);
    return std::log10 (1.0f + db) / std::log10 (21.0f);
}

void GRMeter::setLevels (float grDb, bool limiting)
{
    const float target = jlimit (0.0f, 22.0f, grDb);
    const float coef = target > needle ? 0.42f : 0.11f;   // moving-coil style ballistics @ 30 Hz
    const float before = needle;
    needle += coef * (target - needle);
    if (std::abs (before - needle) > 0.005f || limiting != limitLed)
    {
        limitLed = limiting;
        repaint();
    }
}

void GRMeter::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);

    // black display
    g.setColour (Colours::black.withAlpha (0.08f));
    g.fillRoundedRectangle (b.translated (0.0f, 2.0f), 9.0f);
    g.setColour (pal::display);
    g.fillRoundedRectangle (b, 9.0f);

    auto face = b.reduced (10.0f).withTrimmedBottom (14.0f);
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (face.toNearestInt());

        const Point<float> pivot { face.getCentreX(), face.getBottom() + face.getHeight() * 0.55f };
        const float R = face.getHeight() * 1.25f;
        const float a0 = degreesToRadians (-27.0f), a1 = degreesToRadians (27.0f);
        auto angleFor = [&] (float db) { return a0 + position (db) * (a1 - a0); };

        Path arc;
        arc.addCentredArc (pivot.x, pivot.y, R, R, 0.0f, a0, a1, true);
        g.setColour (pal::redDim);
        g.strokePath (arc, PathStrokeType (1.2f));
        Path hot;
        hot.addCentredArc (pivot.x, pivot.y, R + 2.5f, R + 2.5f, 0.0f, angleFor (10.0f), a1, true);
        g.setColour (pal::orange);
        g.strokePath (hot, PathStrokeType (3.0f));

        g.setFont (fonts::get (9.5f, fonts::Weight::medium));
        for (float m : meterMarks)
        {
            const float a = angleFor (m);
            const bool major = m < 0.5f || std::abs (m - 10.0f) < 0.5f || m > 19.5f;
            g.setColour (pal::red);
            g.drawLine (Line<float> (onCircle (pivot, R, a), onCircle (pivot, R + 7.0f, a)), major ? 1.6f : 1.0f);
            g.setColour (m >= 10 ? pal::orange : pal::red);
            g.drawText (String ((int) m), Rectangle<float> (22.0f, 11.0f).withCentre (onCircle (pivot, R + 15.0f, a)), Justification::centred, false);
        }
        g.setColour (pal::redDim);
        for (float m = 0.5f; m < 20.0f; m += (m < 4 ? 0.5f : 1.0f))
            g.drawLine (Line<float> (onCircle (pivot, R, angleFor (m)), onCircle (pivot, R + 3.5f, angleFor (m))), 0.6f);

        g.setColour (pal::redDim);
        g.setFont (labelFont (8.0f));
        g.drawText ("GAIN REDUCTION  dB", face.withTrimmedTop (face.getHeight() * 0.62f).withHeight (12.0f), Justification::centred, false);
        g.setColour (pal::red);
        g.setFont (fonts::get (13.0f, fonts::Weight::medium));
        g.drawText (name, face.reduced (4.0f, 2.0f), Justification::bottomLeft, false);

        // needle with a faint glow
        const float na = a0 + position (needle) * (a1 - a0);
        const auto tip = onCircle (pivot, R + 6.0f, na);
        g.setColour (pal::red.withAlpha (0.25f));
        g.drawLine (Line<float> (pivot, tip), 4.0f);
        g.setColour (pal::red.brighter (0.3f));
        g.drawLine (Line<float> (pivot, tip), 1.5f);
    }

    // LIMIT indicator: a display segment like the CDP-2 level meter
    auto strip = Rectangle<float> (face.getX(), face.getBottom() + 2.0f, face.getWidth(), 11.0f);
    auto seg = Rectangle<float> (14.0f, 7.0f).withCentre ({ strip.getRight() - 8.0f, strip.getCentreY() });
    g.setColour (limitLed ? pal::red : pal::redOff);
    g.fillRect (seg);
    g.setColour (limitLed ? pal::red : pal::redDim);
    g.setFont (labelFont (8.0f));
    g.drawText ("LIMIT", strip.withTrimmedRight (22.0f), Justification::centredRight, false);
}

// =================================================================== Readout
void Readout::setText (const String& t, bool lit)
{
    if (t != text || lit != on) { text = t; on = lit; repaint(); }
}

void Readout::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (pal::display);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? pal::red : pal::redDim);
    g.setFont (fonts::get (12.5f, fonts::Weight::medium));
    g.drawText (text, r, Justification::centred, false);
}

// =================================================================== FrontPanel
std::vector<Component*> FrontPanel::Channel::controls() const
{
    return { bypass.get(), limIn.get(), limSlow.get(), compIn.get(), compSlow.get(),
             limThr.get(), limRec.get(), compThr.get(), ratio.get(), compRec.get(), gain.get() };
}

static StringArray everyOther (StringArray s, bool keepLast)
{
    for (int i = 1; i < s.size(); i += 2)
        if (! (keepLast && i == s.size() - 1)) s.set (i, {});
    return s;
}

FrontPanel::FrontPanel (DB33AudioProcessor& p)
{
    using T = db33::Tables;
    auto& vts = p.apvts;

    StringArray limThrL, compThrL, gainL;
    for (int i = 0; i < T::numLimitThresh; ++i) limThrL.add (String ((int) T::limitThresh (i)));
    for (int i = 0; i < T::numCompThresh; ++i)
    {
        const int v = (int) T::compThresh (i);
        compThrL.add ((v > 0 ? "+" : "") + String (v));
    }
    for (int i = 0; i < T::numMakeup; ++i) gainL.add (String ((int) T::makeup (i)));

    for (int c = 0; c < 2; ++c)
    {
        auto& k = ch[c];
        k.bypass   = std::make_unique<LampButton> ("bypass");
        k.limIn    = std::make_unique<LampButton> ("limit in");
        k.limSlow  = std::make_unique<LampButton> ("slow attack");
        k.compIn   = std::make_unique<LampButton> ("compress in");
        k.compSlow = std::make_unique<LampButton> ("slow attack");

        k.limThr  = std::make_unique<SteppedKnob> ("THRESHOLD dBu", limThrL);
        k.limRec  = std::make_unique<SteppedKnob> ("RECOVERY ms", StringArray { "50", "100", "200", "800", "a1", "a2" });
        k.compThr = std::make_unique<SteppedKnob> ("THRESHOLD dBu", everyOther (compThrL, true));
        k.ratio   = std::make_unique<SteppedKnob> ("RATIO", StringArray { "1.5", "2", "3", "4", "6" });
        k.compRec = std::make_unique<SteppedKnob> ("RECOVERY ms", StringArray { "100", "400", "800", "1.5s", "a1", "a2" });
        k.gain    = std::make_unique<SteppedKnob> ("GAIN dB", everyOther (gainL, false));
        k.meter   = std::make_unique<GRMeter> (c == 0 ? "A" : "B");

        for (auto* comp : k.controls()) addAndMakeVisible (comp);
        addAndMakeVisible (*k.meter);

        auto sa = [&] (SteppedKnob& s, const String& id)
        { k.sAtt.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (vts, ids::ch (c, id), s)); };
        auto ba = [&] (LampButton& b, const String& id)
        { k.bAtt.push_back (std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vts, ids::ch (c, id), b)); };

        sa (*k.limThr, ids::limThr);   sa (*k.limRec, ids::limRec);
        sa (*k.compThr, ids::compThr); sa (*k.ratio, ids::ratio);
        sa (*k.compRec, ids::compRec); sa (*k.gain, ids::gain);
        ba (*k.bypass, ids::bypass);   ba (*k.limIn, ids::limIn);   ba (*k.limSlow, ids::limSlow);
        ba (*k.compIn, ids::compIn);   ba (*k.compSlow, ids::compSlow);
    }

    addAndMakeVisible (linkButton);
    linkAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vts, ids::link, linkButton);

    addAndMakeVisible (autoGainButton);
    autoGainButton.setTooltip ("Matches the output level to the input level. Compression stays, loudness doesn't change.");
    autoGainAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (vts, ids::autoGain, autoGainButton);
    autoGainReadout.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (autoGainReadout);

    calBox.addItemList (DB33AudioProcessor::calChoices, 1);
    calBox.setJustificationType (Justification::centred);
    calBox.setTooltip ("Level calibration: which analogue level a full-scale digital sine represents");
    addAndMakeVisible (calBox);
    calAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (vts, ids::cal, calBox);

    setSize (W, H);
}

void FrontPanel::paint (Graphics& g)
{
    // black surround, rounded light panel
    g.fillAll (pal::frame);
    auto plate = getLocalBounds().toFloat().reduced (6.0f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (plate, 18.0f);
    g.setColour (pal::panelEdge);
    g.drawRoundedRectangle (plate, 18.0f, 1.0f);

    // dot grid behind the limiter sections (like the CDP-2 disc area)
    g.setColour (pal::dot);
    for (int y = 64; y < H - 16; y += 14)
        for (int x = 30; x < 452; x += 14)
            g.fillEllipse ((float) x - 0.9f, (float) y - 0.9f, 1.8f, 1.8f);

    // header
    g.setColour (pal::ink);
    g.setFont (fonts::get (27.0f, fonts::Weight::light));
    g.drawText ("thisismade", 40, 6, 220, 30, Justification::centredLeft);
    g.setColour (pal::label);
    g.setFont (fonts::get (9.5f, fonts::Weight::regular));
    g.drawText ("COD-1 / DIODE BRIDGE LIMITER / COMPRESSOR.", 41, 33, 320, 12, Justification::centredLeft);

    // small orange tag like the CDP-2 "AUDIO" badge
    auto tag = Rectangle<float> (370.0f, 15.0f, 54.0f, 16.0f);
    g.setColour (pal::orange);
    g.drawRoundedRectangle (tag, 8.0f, 1.0f);
    g.setFont (labelFont (8.5f));
    g.drawText ("STEREO", tag, Justification::centred, false);

    g.setColour (pal::label);
    g.setFont (labelFont (9.0f));
    g.drawText ("0 dBFS =", 1000, 13, 72, 24, Justification::centredRight);

    // section dividers
    g.setColour (pal::line);
    g.drawHorizontalLine (50, 18.0f, (float) W - 18.0f);
    g.drawHorizontalLine (rowY (1) - 2, 18.0f, (float) W - 18.0f);
    g.drawVerticalLine (458, 51.0f, (float) H - 18.0f);
    g.drawVerticalLine (676, 51.0f, (float) H - 18.0f);

    // numbered section labels, CDP-2 style
    g.setFont (labelFont (9.0f));
    const char* names[2][3] { { "01  LIMITER  A", "02  METER  A", "03  COMPRESSOR  A" },
                              { "04  LIMITER  B", "05  METER  B", "06  COMPRESSOR  B" } };
    for (int c = 0; c < 2; ++c)
    {
        const int y = rowY (c) + 5;
        g.setColour (pal::label);
        g.drawText (names[c][0], 40,  y, 300, 12, Justification::centredLeft);
        g.drawText (names[c][2], 688, y, 300, 12, Justification::centredLeft);
    }
}

void FrontPanel::resized()
{
    linkButton.setBounds (520, 12, 100, 26);
    autoGainButton.setBounds (630, 12, 96, 26);
    autoGainReadout.setBounds (734, 12, 92, 26);
    calBox.setBounds (1078, 12, 120, 26);

    for (int c = 0; c < 2; ++c)
    {
        auto& k = ch[c];
        const int y = rowY (c);

        k.bypass ->setBounds (46,  y + 44, 66, 42);
        k.limIn  ->setBounds (118, y + 44, 66, 42);
        k.limSlow->setBounds (118, y + 104, 66, 42);
        k.limThr ->setBounds (190, y + 16, 132, 158);
        k.limRec ->setBounds (322, y + 16, 132, 158);

        k.meter->setBounds (468, y + 12, 198, 160);

        k.compIn  ->setBounds (688, y + 44, 68, 42);
        k.compSlow->setBounds (688, y + 104, 68, 42);
        SteppedKnob* knobs[] { k.compThr.get(), k.ratio.get(), k.compRec.get(), k.gain.get() };
        for (int i = 0; i < 4; ++i)
            knobs[i]->setBounds (762 + i * 108, y + 16, 108, 158);
    }
}

// =================================================================== Editor
DB33AudioProcessorEditor::DB33AudioProcessorEditor (DB33AudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    panel.setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (FrontPanel::W / 2, FrontPanel::H / 2, FrontPanel::W * 2, FrontPanel::H * 2);
    if (auto* cons = getConstrainer())
        cons->setFixedAspectRatio ((double) FrontPanel::W / (double) FrontPanel::H);
    setSize ((int) (FrontPanel::W * 0.9), (int) (FrontPanel::H * 0.9));
    startTimerHz (30);
}

DB33AudioProcessorEditor::~DB33AudioProcessorEditor()
{
    panel.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void DB33AudioProcessorEditor::paint (Graphics& g) { g.fillAll (pal::frame); }

void DB33AudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) FrontPanel::W;
    panel.setBounds (0, 0, FrontPanel::W, FrontPanel::H);
    panel.setTransform (AffineTransform::scale (s));
}

void DB33AudioProcessorEditor::timerCallback()
{
    const bool mono = proc.numActiveChannels.load() < 2;
    const bool linked = proc.apvts.getRawParameterValue (ids::link)->load() > 0.5f && ! mono;

    for (int c = 0; c < 2; ++c)
        panel.ch[c].meter->setLevels (proc.meterGR[c].load(), proc.meterLim[c].load() > 0.3f);

    // Linked: channel A's controls drive both sides, so B is greyed out.
    for (auto* comp : panel.ch[1].controls())
    {
        const bool en = ! (linked || mono);
        if (comp->isEnabled() != en)
        {
            comp->setEnabled (en);
            comp->setAlpha (en ? 1.0f : 0.45f);
        }
    }
    panel.linkButton.setEnabled (! mono);

    // auto-gain readout: the correction currently applied
    const bool agOn = proc.apvts.getRawParameterValue (ids::autoGain)->load() > 0.5f;
    String txt = "--";
    if (agOn)
    {
        const float a = proc.meterAutoGain[0].load();
        const float b = proc.meterAutoGain[1].load();
        auto fmt = [] (float v) { return (v >= 0 ? "+" : "") + String (v, 1); };
        txt = (linked || mono || std::abs (a - b) < 0.05f) ? fmt (a) + " dB" : fmt (a) + " / " + fmt (b);
    }
    panel.autoGainReadout.setText (txt, agOn);
}

#include "PluginEditor.h"

using namespace ui;

static juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, col::dim);
    setColour (juce::TextButton::buttonColourId, col::edge);
    setColour (juce::TextButton::textColourOffId, col::dim);
    setColour (juce::TextButton::textColourOnId, col::bg);
    setColour (juce::ComboBox::backgroundColourId, col::edge);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::dim);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::edge);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float a0, float a1, juce::Slider& s)
{
    const auto c = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = a0 + pos * (a1 - a0);
    const float lw = 3.5f;

    // body
    g.setColour (juce::Colour (0xff23272f));
    g.fillEllipse (juce::Rectangle<float> (r * 2 - 10, r * 2 - 10).withCentre (centre));

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, r - 2, r - 2, 0, a0, a1, true);
    g.setColour (col::edge);
    g.strokePath (track, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bipolar parameters fill from centre
    const auto& range = s.getRange();
    const bool bipolar = range.getStart() < 0.0 && range.getEnd() > 0.0;
    const float from = bipolar ? a0 + (float) s.valueToProportionOfLength (0.0) * (a1 - a0) : a0;

    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, r - 2, r - 2, 0, std::min (from, angle), std::max (from, angle), true);
    g.setColour (c);
    g.strokePath (arc, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -(r - 9), 3.0f, r * 0.45f, 1.5f);
    g.setColour (col::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId)
                                : b.findColour (juce::TextButton::buttonColourId);
    if (over) c = c.brighter (0.12f);
    if (down) c = c.darker (0.2f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 4.0f);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name, juce::Colour c)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, c);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxHighlightColourId, c.withAlpha (0.4f));
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (11.5f));
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    slider.setBounds (r);
}

Toggle::Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text, juce::Colour on)
{
    setButtonText (text);
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, on);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

//==============================================================================
void GainMeter::update()
{
    const float v = source ? source() : 0.0f;
    shown = std::abs (v) > std::abs (shown) ? v : shown * 0.85f + v * 0.15f;
    repaint();
}

void GainMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (! vertical)
    {
        g.setColour (col::dim);
        g.setFont (font (10.0f));
        g.drawText ("GAIN REDUCTION (dB)", r.removeFromTop (16), juce::Justification::left);
        auto labels = r.removeFromBottom (14);
        for (int db : { 2, 5, 10, 15, 20, 25 })
        {
            const float xx = r.getRight() - (float) db / range * r.getWidth();
            g.drawText (juce::String (db), juce::Rectangle<float> (xx - 15, labels.getY() + 2, 30, 12), juce::Justification::centred);
        }
    }
    g.setColour (juce::Colour (0xff0d0f12));
    g.fillRoundedRectangle (r, 3.0f);

    const float norm = juce::jlimit (-1.0f, 1.0f, shown / range);
    if (vertical)
    {
        const float mid = r.getCentreY();
        const float len = norm * r.getHeight() * 0.5f;
        g.setColour (norm >= 0 ? colour : colour.withRotatedHue (0.5f));
        if (len >= 0) g.fillRect (r.getX() + 2, mid - len, r.getWidth() - 4, len);
        else          g.fillRect (r.getX() + 2, mid, r.getWidth() - 4, -len);
        g.setColour (col::dim);
        g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
    }
    else
    {
        // gain reduction only, from the right (like a GR needle going left)
        const float len = std::min (1.0f, -std::min (0.0f, shown) / range) * r.getWidth();
        g.setColour (colour);
        g.fillRect (r.getRight() - len, r.getY() + 2, len, r.getHeight() - 4);
        g.setColour (col::dim);
        for (int db : { 2, 5, 10, 15, 20, 25 })
        {
            const float xx = r.getRight() - (float) db / range * r.getWidth();
            g.drawVerticalLine ((int) xx, r.getY(), r.getY() + 4);
        }
    }
}

//==============================================================================
void Panel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.removeFromTop (3).reduced (12, 0), 1.5f);
    g.setColour (col::text);
    g.setFont (font (14.0f, true));
    g.drawText (title, 12, 8, 200, 20, juce::Justification::centredLeft);
    if (subtitle.isNotEmpty())
    {
        g.setColour (col::dim);
        g.setFont (font (11.0f));
        g.drawText (subtitle, 12, 26, getWidth() - 24, 14, juce::Justification::centredLeft);
    }
}

//==============================================================================
Spectrum::Spectrum (SubForgeProcessor& p) : proc (p)
{
    ringIn.assign (size, 0.0f);
    ringOut.assign (size, 0.0f);
    work.assign (size * 2, 0.0f);
    smIn.assign (size / 2, -120.0f);
    smOut.assign (size / 2, -120.0f);
}

float Spectrum::freqToX (float f) const
{
    return (float) getWidth() * std::log (f / fMin) / std::log (fMax / fMin);
}

float Spectrum::xToFreq (float x) const
{
    return fMin * std::pow (fMax / fMin, x / (float) getWidth());
}

void Spectrum::computeSpectrum (const std::vector<float>& ring, std::vector<float>& sm)
{
    for (int i = 0; i < size; ++i)
        work[(size_t) i] = ring[(size_t) ((writePos + i) % size)];
    std::fill (work.begin() + size, work.end(), 0.0f);
    window.multiplyWithWindowingTable (work.data(), (size_t) size);
    fft.performFrequencyOnlyForwardTransform (work.data());

    for (int i = 0; i < size / 2; ++i)
    {
        const float db = sf::gainToDb (work[(size_t) i] * 4.0f / (float) size);
        float& s = sm[(size_t) i];
        s = db > s ? 0.4f * s + 0.6f * db : 0.85f * s + 0.15f * db;
    }
}

void Spectrum::update()
{
    auto& fifo = proc.anaFifo;
    int s1, z1, s2, z2;
    const int ready = fifo.getNumReady();
    fifo.prepareToRead (ready, s1, z1, s2, z2);
    auto copy = [this] (int start, int num)
    {
        for (int i = 0; i < num; ++i)
        {
            ringIn[(size_t) writePos]  = proc.anaIn[(size_t) (start + i)];
            ringOut[(size_t) writePos] = proc.anaOut[(size_t) (start + i)];
            writePos = (writePos + 1) % size;
        }
    };
    copy (s1, z1);
    copy (s2, z2);
    fifo.finishedRead (z1 + z2);

    computeSpectrum (ringIn, smIn);
    computeSpectrum (ringOut, smOut);
    repaint();
}

juce::Path Spectrum::spectrumPath (const std::vector<float>& sm, bool closed) const
{
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    const float h = (float) getHeight();
    auto dbToY = [h] (float db) { return juce::jmap (juce::jlimit (-96.0f, 0.0f, db), -96.0f, 0.0f, h, 6.0f); };

    juce::Path p;
    for (int x = 0; x <= getWidth(); x += 2)
    {
        const float bin = xToFreq ((float) x) * (float) size / (float) sr;
        const int b0 = juce::jlimit (0, size / 2 - 2, (int) bin);
        const float frac = juce::jlimit (0.0f, 1.0f, bin - (float) b0);
        const float db = sm[(size_t) b0] + frac * (sm[(size_t) b0 + 1] - sm[(size_t) b0]);
        if (x == 0) p.startNewSubPath (0.0f, dbToY (db));
        else        p.lineTo ((float) x, dbToY (db));
    }
    if (closed)
    {
        p.lineTo ((float) getWidth(), h);
        p.lineTo (0.0f, h);
        p.closeSubPath();
    }
    return p;
}

void Spectrum::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0b0c0f));
    g.fillRoundedRectangle (r, 8.0f);

    g.saveState();
    juce::Path clip;
    clip.addRoundedRectangle (r, 8.0f);
    g.reduceClipRegion (clip);

    const auto [xl, xh] = sf::clampCrossovers (proc.apvts.getRawParameterValue ("xLow")->load(),
                                               proc.apvts.getRawParameterValue ("xHigh")->load(), proc.getSampleRate());
    const float pxl = freqToX (xl), pxh = freqToX (xh);

    // band regions
    g.setColour (col::sub.withAlpha (0.07f));   g.fillRect (0.0f, 0.0f, pxl, r.getHeight());
    g.setColour (col::low.withAlpha (0.06f));   g.fillRect (pxl, 0.0f, pxh - pxl, r.getHeight());
    g.setColour (col::upper.withAlpha (0.04f)); g.fillRect (pxh, 0.0f, r.getWidth() - pxh, r.getHeight());

    // grid
    g.setFont (font (10.0f));
    for (float decade : { 10.0f, 100.0f, 1000.0f, 10000.0f })
        for (int m = 1; m <= 9; ++m)
        {
            const float f = decade * (float) m;
            if (f < fMin || f > fMax) continue;
            const bool major = (m == 1 || m == 2 || m == 5);
            const float x = freqToX (f);
            g.setColour (juce::Colours::white.withAlpha (major ? 0.07f : 0.03f));
            g.drawVerticalLine ((int) x, 0.0f, r.getHeight());
            if (major)
            {
                g.setColour (col::dim.withAlpha (0.8f));
                g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f),
                            (int) x + 3, getHeight() - 15, 40, 12, juce::Justification::left);
            }
        }
    for (int db = -84; db < 0; db += 12)
    {
        const float y = juce::jmap ((float) db, -96.0f, 0.0f, r.getHeight(), 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawHorizontalLine ((int) y, 0.0f, r.getWidth());
    }

    // spectra
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillPath (spectrumPath (smIn, true));
    juce::ColourGradient grad (col::sub, 0, 0, col::upper, r.getWidth(), 0, false);
    grad.addColour (0.45, col::low);
    g.setGradientFill (grad);
    g.strokePath (spectrumPath (smOut, false), juce::PathStrokeType (1.8f));

    // band labels
    g.setFont (font (11.0f, true));
    g.setColour (col::sub);   g.drawText ("SUB",   6, 6, (int) pxl - 8, 14, juce::Justification::left);
    if (pxh - pxl > 36.0f) { g.setColour (col::low); g.drawText ("LOW", (int) pxl + 6, 6, 60, 14, juce::Justification::left); }
    g.setColour (col::upper); g.drawText ("UPPER", (int) pxh + 6, 6, 60, 14, juce::Justification::left);

    // crossover handles
    auto* pl = proc.apvts.getParameter ("xLow");
    auto* ph = proc.apvts.getParameter ("xHigh");
    auto freqLabel = [] (float f)
    {
        if (f >= 1000.0f) return juce::String (f / 1000.0f, 2) + " kHz";
        return f < 100.0f ? juce::String (f, 1) + " Hz" : juce::String ((int) std::round (f)) + " Hz";
    };
    const float midY = r.getHeight() * 0.5f;
    for (auto [px, param, f, isLow] : { std::tuple { pxl, pl, xl, true }, std::tuple { pxh, ph, xh, false } })
    {
        const bool active = (param == hover || param == dragging);
        g.setColour (juce::Colours::white.withAlpha (active ? 0.9f : 0.45f));
        g.drawLine (px, 0.0f, px, r.getHeight(), active ? 2.0f : 1.2f);
        // handles sit slightly apart so stacked lines still show two grips
        g.fillEllipse (px - 4, midY - 4 + (isLow ? -6.0f : 6.0f), 8, 8);
        g.setFont (font (10.5f));
        if (isLow) g.drawText (freqLabel (f), (int) px - 70, (int) midY - 16, 64, 12, juce::Justification::right);
        else       g.drawText (freqLabel (f), (int) px + 6,  (int) midY + 6,  64, 12, juce::Justification::left);
    }
    g.restoreState();
}

std::pair<float, float> Spectrum::crossovers() const
{
    return sf::clampCrossovers (proc.apvts.getRawParameterValue ("xLow")->load(),
                                proc.apvts.getRawParameterValue ("xHigh")->load(), proc.getSampleRate());
}

float Spectrum::topFreq() const
{
    const double sr = proc.getSampleRate();
    return sr > 0 ? std::min (sf::kMaxFreq, (float) (sr * 0.45)) : sf::kMaxFreq;
}

bool Spectrum::linesStacked() const
{
    const auto [xl, xh] = crossovers();
    return freqToX (xh) - freqToX (xl) < 4.0f;
}

juce::RangedAudioParameter* Spectrum::hit (float x) const
{
    const auto [xl, xh] = crossovers();
    const float dl = std::abs (x - freqToX (xl)), dh = std::abs (x - freqToX (xh));
    if (std::min (dl, dh) > 10.0f) return nullptr;
    return dl < dh ? proc.apvts.getParameter ("xLow") : proc.apvts.getParameter ("xHigh");
}

// Each line can go anywhere, and right up against the other, but never past it
void Spectrum::moveCrossover (juce::RangedAudioParameter* param, float f)
{
    const auto [xl, xh] = crossovers();
    if (param == proc.apvts.getParameter ("xLow"))
        f = juce::jlimit (sf::kMinFreq, xh / sf::kMinCrossoverGap, f);
    else
        f = juce::jlimit (xl * sf::kMinCrossoverGap, topFreq(), f);
    param->setValueNotifyingHost (param->convertTo0to1 (f));
}

void Spectrum::mouseMove (const juce::MouseEvent& e)
{
    hover = hit ((float) e.x);
    setMouseCursor (hover ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void Spectrum::mouseExit (const juce::MouseEvent&)
{
    hover = nullptr;
}

void Spectrum::mouseDown (const juce::MouseEvent& e)
{
    dragging = hit ((float) e.x);
    stackedGrab = dragging != nullptr && linesStacked();
    dragStartX = e.x;
    if (dragging != nullptr && ! stackedGrab)
    {
        dragStartFreq = dragging->convertFrom0to1 (dragging->getValue());
        dragging->beginChangeGesture();
    }
}

void Spectrum::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == nullptr) return;
    const int dx = e.x - dragStartX;

    if (stackedGrab)
    {
        // Lines sit on top of each other: dragging left takes the Sub/Low line, right takes Low/Upper
        if (dx == 0) return;
        dragging = proc.apvts.getParameter (dx < 0 ? "xLow" : "xHigh");
        dragStartFreq = dragging->convertFrom0to1 (dragging->getValue());
        dragging->beginChangeGesture();
        stackedGrab = false;
    }

    // Shift = fine adjustment (1/10 speed) for nudging lines right up to each other
    const float speed = e.mods.isShiftDown() ? 0.1f : 1.0f;
    const float octaves = (float) dx / (float) getWidth() * std::log2 (fMax / fMin) * speed;
    moveCrossover (dragging, dragStartFreq * std::pow (2.0f, octaves));
}

void Spectrum::mouseUp (const juce::MouseEvent&)
{
    if (dragging != nullptr && ! stackedGrab) dragging->endChangeGesture();
    dragging = nullptr;
    stackedGrab = false;
}

// Scroll over a line to nudge it: 1/48 octave per step (1/192 with Shift)
void Spectrum::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    auto* param = hit ((float) e.x);
    if (param == nullptr) return;
    const float delta = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
    if (delta == 0.0f) return;

    if (linesStacked())  // stacked: scrolling down/left moves the lower line, up/right the upper one
        param = proc.apvts.getParameter (delta < 0 ? "xLow" : "xHigh");

    const float step = (e.mods.isShiftDown() ? 1.0f / 192.0f : 1.0f / 48.0f) * (delta > 0 ? 1.0f : -1.0f);
    const float f = param->convertFrom0to1 (param->getValue());
    param->beginChangeGesture();
    moveCrossover (param, f * std::pow (2.0f, step));
    param->endChangeGesture();
}

//==============================================================================
std::unique_ptr<Knob> SubForgeEditor::knob (const juce::String& id, const juce::String& name, juce::Colour c)
{
    auto k = std::make_unique<Knob> (proc.apvts, id, name, c);
    addAndMakeVisible (*k);
    return k;
}

Toggle* SubForgeEditor::toggle (const juce::String& id, const juce::String& text, juce::Colour c)
{
    toggles.push_back (std::make_unique<Toggle> (proc.apvts, id, text, c));
    addAndMakeVisible (*toggles.back());
    return toggles.back().get();
}

SubForgeEditor::SubForgeEditor (SubForgeProcessor& p)
    : AudioProcessorEditor (&p), proc (p), spectrum (p)
{
    setLookAndFeel (&lnf);

    subPanel.title = "SUB";   subPanel.accent = col::sub;   subPanel.subtitle = "below the low crossover";
    lowPanel.title = "LOW";   lowPanel.accent = col::low;   lowPanel.subtitle = "between the crossovers";
    upPanel.title  = "UPPER"; upPanel.accent  = col::upper; upPanel.subtitle  = "everything above";
    fetPanel.title = "FET COMPRESSOR"; fetPanel.accent = col::fet;
    fetPanel.subtitle = "1176-style  /  7 = fastest";
    for (auto* c : { &subPanel, &lowPanel, &upPanel, &fetPanel })
        addAndMakeVisible (*c);
    addAndMakeVisible (spectrum);

    const auto white = col::text;
    for (auto [id, name] : { std::pair { "inGain", "Input" }, { "outGain", "Output" }, { "mix", "Mix" },
                             { "amount", "Amount" }, { "time", "Time" } })
        globalKnobs.push_back (knob (id, name, white));

    monoBox.addItemList ({ "Stereo", "Mono Lows", "Mono Full" }, 1);
    addAndMakeVisible (monoBox);
    monoAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "monoMode", monoBox);
    monoLabel.setText ("Mono", juce::dontSendNotification);
    monoLabel.setFont (font (11.5f));
    monoLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (monoLabel);

    auto bandKnobs = [this] (const juce::String& b, juce::Colour c, std::vector<std::unique_ptr<Knob>>& v)
    {
        v.push_back (knob (b + "AboveThr", "Above Thr", c));
        v.push_back (knob (b + "AboveRatio", "Above Ratio", c));
        v.push_back (knob (b + "BelowThr", "Below Thr", c));
        v.push_back (knob (b + "BelowRatio", "Below Ratio", c));
        v.push_back (knob (b + "Attack", "Attack", c));
        v.push_back (knob (b + "Release", "Release", c));
        v.push_back (knob (b + "Gain", "Gain", c));
    };
    bandKnobs ("sub", col::sub, subKnobs);
    subKnobs.push_back (knob ("subHarm", "Harmonics", col::sub));
    bandKnobs ("low", col::low, lowKnobs);
    upKnobs.push_back (knob ("upGain", "Gain", col::upper));

    subSolo = toggle ("subSolo", "S", col::sub);
    subByp  = toggle ("subBypass", "Byp", col::dim);
    lowSolo = toggle ("lowSolo", "S", col::low);
    lowByp  = toggle ("lowBypass", "Byp", col::dim);
    upSolo  = toggle ("upSolo", "Solo", col::upper);
    upMute  = toggle ("upMute", "Mute", col::dim);
    fetOn   = toggle ("fetOn", "ON", col::fet);
    subSolo->setTooltip ("Solo the sub band");
    subByp->setTooltip ("Bypass the sub band's dynamics (gain still applies)");

    for (auto [m, src, c] : { std::tuple { &subMeter, &proc.subDyn.meterDb, col::sub },
                              std::tuple { &lowMeter, &proc.lowDyn.meterDb, col::low },
                              std::tuple { &fetMeter, &proc.fet.meterDb, col::fet } })
    {
        m->source = [src] { return src->load(); };
        m->colour = c;
        addAndMakeVisible (*m);
    }
    fetMeter.vertical = false;
    fetMeter.range = 30.0f;

    for (auto [id, name] : { std::pair { "fetInput", "Input" }, { "fetOutput", "Output" }, { "fetAttack", "Attack" },
                             { "fetRelease", "Release" }, { "fetMix", "Mix" } })
        fetKnobs.push_back (knob (id, name, col::fet));

    const juce::StringArray ratios { "4", "8", "12", "20", "ALL" };
    for (int i = 0; i < ratios.size(); ++i)
    {
        auto* b = ratioButtons.add (new juce::TextButton (ratios[i]));
        b->setColour (juce::TextButton::buttonOnColourId, col::fet);
        b->onClick = [this, i]
        {
            auto* param = proc.apvts.getParameter ("fetRatio");
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
            param->endChangeGesture();
        };
        addAndMakeVisible (b);
    }

    targetBox.addItemList ({ "Lows Only", "Full Signal" }, 1);
    addAndMakeVisible (targetBox);
    targetAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "fetTarget", targetBox);

    setSize (1160, 650);
    startTimerHz (30);
}

SubForgeEditor::~SubForgeEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SubForgeEditor::timerCallback()
{
    spectrum.update();
    subMeter.update();
    lowMeter.update();
    fetMeter.update();

    const int ratio = (int) proc.apvts.getRawParameterValue ("fetRatio")->load();
    for (int i = 0; i < ratioButtons.size(); ++i)
        ratioButtons[i]->setToggleState (i == ratio, juce::dontSendNotification);
}

void SubForgeEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::text);
    g.setFont (font (26.0f, true));
    g.drawText ("SUBFORGE", 22, 22, 300, 32, juce::Justification::left);
    g.setColour (col::dim);
    g.setFont (font (12.0f));
    g.drawText ("low-end multiband dynamics  /  sub harmonics  /  FET compression", 22, 56, 500, 16, juce::Justification::left);

    g.setColour (col::dim);
    g.setFont (font (10.0f));
    g.drawText ("drag lines  /  Shift = fine  /  scroll to nudge", getWidth() - 310, 286, 300, 12, juce::Justification::right);
}

void SubForgeEditor::resized()
{
    constexpr int kw = 70, kh = 92;

    // global strip
    int x = getWidth() - 12 - 5 * kw - 100;
    monoLabel.setBounds (x, 18, 90, 14);
    monoBox.setBounds (x, 40, 90, 26);
    x += 100;
    for (auto& k : globalKnobs) { k->setBounds (x, 8, kw, kh); x += kw; }

    spectrum.setBounds (10, 104, getWidth() - 20, 180);

    const int py = 300, ph = getHeight() - py - 10;
    subPanel.setBounds (10, py, 320, ph);
    lowPanel.setBounds (340, py, 320, ph);
    upPanel.setBounds (670, py, 110, ph);
    fetPanel.setBounds (790, py, getWidth() - 800, ph);

    auto layoutBand = [&] (Panel& panel, std::vector<std::unique_ptr<Knob>>& knobs, Toggle* solo, Toggle* byp, GainMeter& meter)
    {
        auto b = panel.getBounds();
        solo->setBounds (b.getRight() - 92, b.getY() + 10, 34, 22);
        byp->setBounds (b.getRight() - 52, b.getY() + 10, 40, 22);
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (b.getX() + 8 + (int) (i % 4) * kw, b.getY() + 50 + (int) (i / 4) * (kh + 2), kw, kh);
        meter.setBounds (b.getRight() - 24, b.getY() + 54, 14, b.getHeight() - 70);
    };
    layoutBand (subPanel, subKnobs, subSolo, subByp, subMeter);
    layoutBand (lowPanel, lowKnobs, lowSolo, lowByp, lowMeter);

    auto ub = upPanel.getBounds();
    upKnobs[0]->setBounds (ub.getX() + 20, ub.getY() + 50, kw, kh);
    upSolo->setBounds (ub.getX() + 15, ub.getY() + 160, 80, 24);
    upMute->setBounds (ub.getX() + 15, ub.getY() + 192, 80, 24);

    auto fb = fetPanel.getBounds();
    fetOn->setBounds (fb.getRight() - 56, fb.getY() + 10, 44, 22);
    targetBox.setBounds (fb.getRight() - 170, fb.getY() + 10, 106, 22);
    for (size_t i = 0; i < fetKnobs.size(); ++i)
        fetKnobs[i]->setBounds (fb.getX() + 10 + (int) i * kw, fb.getY() + 50, kw, kh);

    const int bw = (fb.getWidth() - 20 - 4 * 6) / 5;
    for (int i = 0; i < ratioButtons.size(); ++i)
        ratioButtons[i]->setBounds (fb.getX() + 10 + i * (bw + 6), fb.getY() + 168, bw, 30);

    fetMeter.setBounds (fb.getX() + 10, fb.getY() + 230, fb.getWidth() - 20, 52);
}

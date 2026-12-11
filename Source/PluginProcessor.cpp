#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using APF = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;

juce::String fmt (float v, int decimals, const char* unit)
{
    return juce::String (v, decimals) + unit;
}

std::unique_ptr<APF> makeFloat (const juce::String& id, const juce::String& name,
                                float lo, float hi, float def, float skewCentre,
                                std::function<juce::String (float, int)> toText)
{
    juce::NormalisableRange<float> range (lo, hi);
    if (skewCentre > lo && skewCentre < hi)
        range.setSkewForCentre (skewCentre);
    return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def,
                                  Attr().withStringFromValueFunction (std::move (toText)));
}

auto dbText    = [] (float v, int) { return fmt (v, 1, " dB"); };
auto hzText    = [] (float v, int) { return fmt (v, 0, " Hz"); };
auto msText    = [] (float v, int) { return v < 10.0f ? fmt (v, 2, " ms") : fmt (v, 0, " ms"); };
auto pctText   = [] (float v, int) { return fmt (v, 0, "%"); };
auto ratioText = [] (float v, int) { return v <= 1.001f ? juce::String ("off") : fmt (v, 1, ":1"); };
auto knobText  = [] (float v, int) { return fmt (v, 1, ""); };
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SubForgeProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Global
    layout.add (makeFloat ("inGain",  "Input",  -24.0f, 24.0f, 0.0f, 0.0f, dbText));
    layout.add (makeFloat ("outGain", "Output", -24.0f, 24.0f, 0.0f, 0.0f, dbText));
    layout.add (makeFloat ("mix",     "Mix",      0.0f, 100.0f, 100.0f, 0.0f, pctText));
    layout.add (makeFloat ("amount",  "Amount",   0.0f, 200.0f, 100.0f, 0.0f, pctText));
    layout.add (makeFloat ("time",    "Time",    25.0f, 400.0f, 100.0f, 100.0f, pctText));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "monoMode", 1 }, "Mono",
                                                              juce::StringArray { "Stereo", "Mono Lows", "Mono Full" }, 0));

    // Crossovers
    // Logarithmic 20 Hz..20 kHz so the knob/automation travel matches the display
    auto logRange = []
    {
        const float lo = sf::kMinFreq, hi = sf::kMaxFreq;
        return juce::NormalisableRange<float> (lo, hi,
            [] (float s, float e, float t) { return s * std::pow (e / s, t); },
            [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
            [] (float s, float e, float v) { return juce::jlimit (s, e, v); });
    };
    auto freqText = [] (float v, int) { return v >= 1000.0f ? fmt (v / 1000.0f, 2, " kHz") : fmt (v, 0, " Hz"); };
    layout.add (std::make_unique<APF> (juce::ParameterID { "xLow", 1 },  "Sub/Low X-Over",   logRange(),  60.0f, Attr().withStringFromValueFunction (freqText)));
    layout.add (std::make_unique<APF> (juce::ParameterID { "xHigh", 1 }, "Low/Upper X-Over", logRange(), 200.0f, Attr().withStringFromValueFunction (freqText)));

    // Bands
    struct Def { const char* id; const char* name; float atk, rel, aboveThr, belowThr; };
    for (auto d : { Def { "sub", "Sub", 15.0f, 180.0f, -14.0f, -32.0f },
                    Def { "low", "Low",  5.0f, 120.0f, -12.0f, -30.0f } })
    {
        const juce::String b (d.id), n (d.name);
        layout.add (makeFloat (b + "AboveThr",   n + " Above Thr",   -60.0f, 0.0f, d.aboveThr, 0.0f, dbText));
        layout.add (makeFloat (b + "AboveRatio", n + " Above Ratio",   1.0f, 20.0f, 3.0f, 4.0f, ratioText));
        layout.add (makeFloat (b + "BelowThr",   n + " Below Thr",   -60.0f, 0.0f, d.belowThr, 0.0f, dbText));
        layout.add (makeFloat (b + "BelowRatio", n + " Below Ratio",   1.0f, 8.0f, 1.5f, 2.5f, ratioText));
        layout.add (makeFloat (b + "Attack",     n + " Attack",        0.1f, 200.0f, d.atk, 10.0f, msText));
        layout.add (makeFloat (b + "Release",    n + " Release",       5.0f, 1000.0f, d.rel, 150.0f, msText));
        layout.add (makeFloat (b + "Gain",       n + " Gain",        -24.0f, 24.0f, 0.0f, 0.0f, dbText));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { b + "Solo", 1 },   n + " Solo", false));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { b + "Bypass", 1 }, n + " Dyn Bypass", false));
    }
    layout.add (makeFloat ("subHarm", "Sub Harmonics", 0.0f, 100.0f, 0.0f, 0.0f, pctText));

    // Upper (everything above the low crossover)
    layout.add (makeFloat ("upGain", "Upper Gain", -24.0f, 24.0f, 0.0f, 0.0f, dbText));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "upSolo", 1 }, "Upper Solo", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "upMute", 1 }, "Upper Mute", false));

    // FET (1176-style)
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "fetOn", 1 }, "FET On", false));
    layout.add (makeFloat ("fetInput",   "FET Input",  -12.0f, 36.0f, 6.0f, 0.0f, dbText));
    layout.add (makeFloat ("fetOutput",  "FET Output", -24.0f, 24.0f, 0.0f, 0.0f, dbText));
    layout.add (makeFloat ("fetAttack",  "FET Attack",   1.0f, 7.0f, 3.0f, 0.0f, knobText));
    layout.add (makeFloat ("fetRelease", "FET Release",  1.0f, 7.0f, 5.0f, 0.0f, knobText));
    layout.add (makeFloat ("fetMix",     "FET Mix",      0.0f, 100.0f, 100.0f, 0.0f, pctText));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "fetRatio", 1 }, "FET Ratio",
                                                              juce::StringArray { "4", "8", "12", "20", "All" }, 0));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "fetTarget", 1 }, "FET Target",
                                                              juce::StringArray { "Lows Only", "Full Signal" }, 0));
    return layout;
}

SubForgeProcessor::SubForgeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SubForge", createLayout())
{
    for (auto* param : getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
            params[withId->paramID.toStdString()] = apvts.getRawParameterValue (withId->paramID);

    const char* suffix[] = { "AboveThr", "AboveRatio", "BelowThr", "BelowRatio", "Attack", "Release", "Gain", "Bypass" };
    const char* band[] = { "sub", "low" };
    for (int b = 0; b < 2; ++b)
        for (int k = 0; k < 8; ++k)
            bandRaw[(size_t) b][(size_t) k] = params.at ((juce::String (band[b]) + suffix[k]).toStdString());

    anaIn.resize (fifoSize);
    anaOut.resize (fifoSize);
}

bool SubForgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SubForgeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int maxBlock = std::max (samplesPerBlock, 32);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };

    for (auto* f : { &split1, &split2, &subAllpass, &dryAp1, &dryAp2 })
    {
        f->prepare (spec);
        f->reset();
    }
    split1.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    split2.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    subAllpass.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    dryAp1.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
    dryAp2.setType (juce::dsp::LinkwitzRileyFilterType::allpass);

    subDyn.prepare (sampleRate);
    lowDyn.prepare (sampleRate);
    harmonics.prepare (sampleRate, maxBlock);
    fet.prepare (sampleRate);

    for (auto* b : { &subBuf, &lowBuf, &upBuf, &dryBuf })
        b->setSize (2, maxBlock, false, true, false);
    tmpIn.assign ((size_t) maxBlock, 0.0f);
    tmpOut.assign ((size_t) maxBlock, 0.0f);

    for (auto* s : { &inGainS, &outGainS, &mixS, &upGainS })
        s->reset (sampleRate, 0.03);
    inGainS.setCurrentAndTargetValue (sf::dbToGain (p ("inGain")));
    outGainS.setCurrentAndTargetValue (sf::dbToGain (p ("outGain")));
    mixS.setCurrentAndTargetValue (p ("mix") * 0.01f);
    upGainS.setCurrentAndTargetValue (sf::dbToGain (p ("upGain")));
}

void SubForgeProcessor::pushAnalyzer (const float* in, const float* out, int n)
{
    int s1, z1, s2, z2;
    anaFifo.prepareToWrite (n, s1, z1, s2, z2);
    if (z1 > 0) { std::copy (in, in + z1, anaIn.data() + s1);           std::copy (out, out + z1, anaOut.data() + s1); }
    if (z2 > 0) { std::copy (in + z1, in + z1 + z2, anaIn.data() + s2); std::copy (out + z1, out + z1 + z2, anaOut.data() + s2); }
    anaFifo.finishedWrite (z1 + z2);
}

void SubForgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    const int nch = std::min (numIn, 2);
    if (nch == 0 || n == 0) return;

    if (n > subBuf.getNumSamples())
    {
        for (auto* b : { &subBuf, &lowBuf, &upBuf, &dryBuf })
            b->setSize (2, n, false, true, true);
        tmpIn.resize ((size_t) n);
        tmpOut.resize ((size_t) n);
    }

    // ---- Parameters
    const auto [xLow, xHigh] = sf::clampCrossovers (p ("xLow"), p ("xHigh"), getSampleRate());
    split1.setCutoffFrequency (xLow);
    dryAp1.setCutoffFrequency (xLow);
    split2.setCutoffFrequency (xHigh);
    subAllpass.setCutoffFrequency (xHigh);
    dryAp2.setCutoffFrequency (xHigh);

    inGainS.setTargetValue (sf::dbToGain (p ("inGain")));
    outGainS.setTargetValue (sf::dbToGain (p ("outGain")));
    mixS.setTargetValue (p ("mix") * 0.01f);
    upGainS.setTargetValue (sf::dbToGain (p ("upGain")));

    const float amount = p ("amount") * 0.01f;
    const float timeScale = p ("time") * 0.01f;
    const int monoMode = (int) p ("monoMode");

    auto bandParams = [&] (int b)
    {
        const auto& r = bandRaw[(size_t) b];
        sf::BandParams bp;
        bp.aboveThr   = r[0]->load();
        bp.aboveRatio = r[1]->load();
        bp.belowThr   = r[2]->load();
        bp.belowRatio = r[3]->load();
        bp.attackMs   = r[4]->load() * timeScale;
        bp.releaseMs  = r[5]->load() * timeScale;
        bp.gainDb     = r[6]->load();
        bp.bypass     = r[7]->load() > 0.5f;
        bp.amount     = amount;
        return bp;
    };

    // ---- Input analysis + split
    float* io[2] = { buffer.getWritePointer (0), nch > 1 ? buffer.getWritePointer (1) : nullptr };
    float inPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float g = inGainS.getNextValue();
        float mono = 0.0f;
        for (int c = 0; c < nch; ++c)
        {
            const float raw = io[c][i];
            inPk = std::max (inPk, std::abs (raw));
            mono += raw;

            // Dry path gets the same all-pass phase as the summed crossover, so Mix is phase-coherent
            dryBuf.setSample (c, i, dryAp2.processSample (c, dryAp1.processSample (c, raw)));

            const float x = raw * g;
            float sub, rest, low, up;
            split1.processSample (c, x, sub, rest);
            split2.processSample (c, rest, low, up);
            sub = subAllpass.processSample (c, sub);
            subBuf.setSample (c, i, sub);
            lowBuf.setSample (c, i, low);
            upBuf.setSample (c, i, up);
        }
        tmpIn[(size_t) i] = mono / (float) nch;
    }
    inPeak.store (inPk);

    float* subP[2] = { subBuf.getWritePointer (0), nch > 1 ? subBuf.getWritePointer (1) : nullptr };
    float* lowP[2] = { lowBuf.getWritePointer (0), nch > 1 ? lowBuf.getWritePointer (1) : nullptr };
    float* upP[2]  = { upBuf.getWritePointer (0),  nch > 1 ? upBuf.getWritePointer (1)  : nullptr };

    // ---- Band dynamics
    subDyn.process (subP[0], subP[1], n, bandParams (0));
    lowDyn.process (lowP[0], lowP[1], n, bandParams (1));
    harmonics.process (subP[0], subP[1], n, p ("subHarm") * 0.01f, xLow);

    // ---- Mono the lows
    if (monoMode >= 1 && nch == 2)
    {
        for (float** b : { subP, lowP })
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (b[0][i] + b[1][i]);
                b[0][i] = b[1][i] = m;
            }
    }

    // ---- Solo / mute and summing
    const bool subSolo = p ("subSolo") > 0.5f, lowSolo = p ("lowSolo") > 0.5f, upSolo = p ("upSolo") > 0.5f;
    const bool anySolo = subSolo || lowSolo || upSolo;
    const float subOn = (! anySolo || subSolo) ? 1.0f : 0.0f;
    const float lowOn = (! anySolo || lowSolo) ? 1.0f : 0.0f;
    const float upOn  = anySolo ? (upSolo ? 1.0f : 0.0f) : (p ("upMute") > 0.5f ? 0.0f : 1.0f);

    // lows -> subBuf, upper (with gain) -> upBuf
    for (int i = 0; i < n; ++i)
    {
        const float ug = upGainS.getNextValue() * upOn;
        for (int c = 0; c < nch; ++c)
        {
            subP[c][i] = subOn * subP[c][i] + lowOn * lowP[c][i];
            upP[c][i] *= ug;
        }
    }

    // ---- FET stage
    const bool fetOn = p ("fetOn") > 0.5f;
    const bool fetFull = (int) p ("fetTarget") == 1;
    kobdsp::FetParams fp;
    fp.inputDb = p ("fetInput");
    fp.outputDb = p ("fetOutput");
    fp.attackKnob = p ("fetAttack");
    fp.releaseKnob = p ("fetRelease");
    fp.ratioMode = (int) p ("fetRatio");
    fp.mix = p ("fetMix") * 0.01f;

    if (fetOn && ! fetFull)
        fet.process (subP[0], subP[1], n, fp);

    for (int c = 0; c < nch; ++c)
        for (int i = 0; i < n; ++i)
            io[c][i] = subP[c][i] + upP[c][i];

    if (fetOn && fetFull)
        fet.process (io[0], io[1], n, fp);
    if (! fetOn)
        fet.meterDb.store (0.0f);

    // ---- Mix, mono, output
    float outPk = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float m = mixS.getNextValue();
        const float og = outGainS.getNextValue();
        float s[2];
        for (int c = 0; c < nch; ++c)
        {
            const float d = dryBuf.getSample (c, i);
            s[c] = (d + m * (io[c][i] - d)) * og;
        }
        if (monoMode == 2 && nch == 2)
            s[0] = s[1] = 0.5f * (s[0] + s[1]);

        float mono = 0.0f;
        for (int c = 0; c < nch; ++c)
        {
            io[c][i] = s[c];
            outPk = std::max (outPk, std::abs (s[c]));
            mono += s[c];
        }
        tmpOut[(size_t) i] = mono / (float) nch;
    }
    outPeak.store (outPk);

    pushAnalyzer (tmpIn.data(), tmpOut.data(), n);
}

juce::AudioProcessorEditor* SubForgeProcessor::createEditor()
{
    return new SubForgeEditor (*this);
}

void SubForgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SubForgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SubForgeProcessor();
}

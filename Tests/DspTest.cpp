#include "../Source/PluginProcessor.h"
#include <cstdio>
#include "../Source/PluginEditor.h"

static void set (SubForgeProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

// Render a sine (freq, dBFS) for 2 s, return output RMS dB of the last 0.5 s and max abs
static std::pair<float,float> run (SubForgeProcessor& p, float freq, float db, float rPhase = 0.0f)
{
    const double sr = 48000; const int bs = 256;
    p.prepareToPlay (sr, bs);
    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
    const float a = sf::dbToGain (db);
    double ph = 0, sum = 0; long cnt = 0; float mx = 0; bool nan = false;
    const int total = (int) (2.0 * sr);
    for (int pos = 0; pos < total; pos += bs)
    {
        for (int i = 0; i < bs; ++i)
        {
            buf.setSample (0, i, a * (float) std::sin (ph));
            buf.setSample (1, i, a * (float) std::sin (ph + rPhase));
            ph += juce::MathConstants<double>::twoPi * freq / sr;
        }
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < bs; ++i)
            {
                float s = buf.getSample (c, i);
                if (! std::isfinite (s)) nan = true;
                if (pos > total - (int) (0.5 * sr)) { sum += s * s; ++cnt; mx = std::max (mx, std::abs (s)); }
            }
    }
    if (nan) std::printf ("  !! NaN/Inf\n");
    return { sf::gainToDb ((float) std::sqrt (sum / cnt) * 1.41421356f), mx };
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    SubForgeProcessor p;

    std::printf ("1) Neutral settings: crossover should sum flat (expect ~ -6.0 dB everywhere)\n");
    for (auto b : { "sub", "low" }) { set (p, (juce::String (b) + "AboveRatio").toRawUTF8(), 1); set (p, (juce::String (b) + "BelowRatio").toRawUTF8(), 1); }
    for (float f : { 30.f, 60.f, 100.f, 200.f, 400.f, 2000.f })
        std::printf ("   %6.0f Hz -> %6.2f dB\n", f, run (p, f, -6).first);

    std::printf ("1b) Crossovers far apart (150 Hz / 6 kHz) still sum flat; overlap request gets clamped\n");
    set (p, "xLow", 150); set (p, "xHigh", 6000);
    for (float f : { 50.f, 150.f, 1000.f, 6000.f, 15000.f })
        std::printf ("   %6.0f Hz -> %6.2f dB\n", f, run (p, f, -6).first);
    set (p, "xLow", 5000); set (p, "xHigh", 100);
    {
        auto c = sf::clampCrossovers (p.apvts.getRawParameterValue ("xLow")->load(), p.apvts.getRawParameterValue ("xHigh")->load(), 48000);
        std::printf ("   asked low=5000 high=100 -> effective low=%.0f high=%.0f; 1 kHz -> %6.2f dB\n", c.first, c.second, run (p, 1000, -6).first);
    }
    std::printf ("1c) Touching crossovers (both 100 Hz) and nearly touching (100 / 103 Hz): still flat, no NaN\n");
    for (float hi : { 100.f, 103.f })
    {
        set (p, "xLow", 100); set (p, "xHigh", hi);
        for (float f : { 40.f, 100.f, 400.f })
            std::printf ("   hi=%3.0f  %4.0f Hz -> %6.2f dB\n", hi, f, run (p, f, -6).first);
    }
    set (p, "xLow", 150); set (p, "xHigh", 120);
    {
        auto c = sf::clampCrossovers (150, 120, 48000);
        std::printf ("   asked low=150 high=120 -> effective low=%.0f high=%.0f\n", c.first, c.second);
    }
    set (p, "xLow", 60); set (p, "xHigh", 200);

    std::printf ("2) Sub band +6 dB gain: 35 Hz should be ~0 dB, 1 kHz unchanged ~-6 dB\n");
    set (p, "subGain", 6);
    std::printf ("   35 Hz -> %6.2f dB, 1 kHz -> %6.2f dB\n", run (p, 35, -6).first, run (p, 1000, -6).first);
    set (p, "subGain", 0);

    std::printf ("3) Low band compression: thr -20, ratio 4 at 120 Hz, input -6 dB (expect ~ -17 dB)\n");
    set (p, "lowAboveThr", -20); set (p, "lowAboveRatio", 4);
    std::printf ("   120 Hz -> %6.2f dB\n", run (p, 120, -6).first);
    set (p, "lowAboveRatio", 1);

    std::printf ("4) Upward compression on sub: thr -20, ratio 3, input -40 dB (expect boost toward ~ -27 dB)\n");
    set (p, "subBelowThr", -20); set (p, "subBelowRatio", 3);
    std::printf ("   40 Hz -> %6.2f dB\n", run (p, 40, -40).first);
    set (p, "subBelowRatio", 1);

    std::printf ("5) Mono Lows: anti-phase 50 Hz stereo should cancel; 2 kHz anti-phase stays\n");
    set (p, "monoMode", 1);
    std::printf ("   50 Hz -> %6.2f dB, 2 kHz -> %6.2f dB\n", run (p, 50, -6, juce::MathConstants<float>::pi).first, run (p, 2000, -6, juce::MathConstants<float>::pi).first);
    set (p, "monoMode", 2);
    std::printf ("   Mono Full: 2 kHz anti-phase -> %6.2f dB\n", run (p, 2000, -6, juce::MathConstants<float>::pi).first);
    set (p, "monoMode", 0);

    std::printf ("6) FET 1176 on lows: 60 Hz at -6 dB, input +12 dB\n");
    set (p, "fetOn", 1); set (p, "fetInput", 12);
    for (int r = 0; r < 5; ++r)
    {
        set (p, "fetRatio", (float) r);
        auto res = run (p, 60, -6);
        std::printf ("   ratio %s -> %6.2f dB (GR meter %.1f dB, peak %.3f)\n", r == 4 ? "ALL" : juce::String ((int) (r == 0 ? 4 : r * 4 + (r == 3 ? 8 : 0))).toRawUTF8(), res.first, p.fet.meterDb.load(), res.second);
    }
    set (p, "fetRatio", 0); set (p, "fetTarget", 1);
    std::printf ("   Full-signal target, 1 kHz -> %6.2f dB\n", run (p, 1000, -6).first);
    set (p, "fetOn", 0);

    std::printf ("7) Harmonics 100%% on 40 Hz sub: output should stay finite, level ~ -6 dB + harmonics\n");
    set (p, "subHarm", 100);
    auto h = run (p, 40, -6);
    std::printf ("   40 Hz -> %6.2f dB, peak %.3f\n", h.first, h.second);

    // UI snapshot with a bass-ish signal running through
    set (p, "subHarm", 30); set (p, "fetOn", 1); set (p, "subAboveRatio", 3); set (p, "lowAboveRatio", 3); set (p, "subBelowRatio", 1.5f);
    set (p, "xLow", 95); set (p, "xHigh", 104);
    p.prepareToPlay (48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    juce::Random rng (1);
    double ph = 0; juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
    for (int frame = 0; frame < 40; ++frame)
    {
        for (int k = 0; k < 4; ++k)
        {
            for (int i = 0; i < 512; ++i)
            {
                float s = 0.4f * (float) std::sin (ph) + 0.15f * (float) std::sin (ph * 2.5) + 0.03f * (rng.nextFloat() * 2 - 1) + 0.02f * (float) std::sin (ph * 70.0);
                ph += juce::MathConstants<double>::twoPi * 45.0 / 48000.0;
                buf.setSample (0, i, s); buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
        }
        for (auto* c : ed->getChildren())
            if (auto* sp = dynamic_cast<ui::Spectrum*> (c)) sp->update();
            else if (auto* m = dynamic_cast<ui::GainMeter*> (c)) m->update();
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile ("ui.png")); // test render, git-ignored
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("wrote %s\n", out.getFullPathName().toRawUTF8());
    return 0;
}

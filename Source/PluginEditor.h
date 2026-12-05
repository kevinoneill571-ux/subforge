#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace ui
{
namespace col
{
    const juce::Colour bg     { 0xff111317 };
    const juce::Colour panel  { 0xff1a1d23 };
    const juce::Colour edge   { 0xff2a2e36 };
    const juce::Colour text   { 0xffd8dbe2 };
    const juce::Colour dim    { 0xff7d8391 };
    const juce::Colour sub    { 0xffff6b3d };
    const juce::Colour low    { 0xfff5c242 };
    const juce::Colour upper  { 0xff5aa9ff };
    const juce::Colour fet    { 0xff7fd1b9 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
};

struct Knob : juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name, juce::Colour c);
    void resized() override;
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

struct Toggle : juce::TextButton
{
    Toggle (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text, juce::Colour on);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// Bidirectional gain meter: upward (boost) and downward (cut) from centre
struct GainMeter : juce::Component
{
    std::function<float()> source;
    float shown = 0.0f;
    float range = 24.0f;
    bool vertical = true;
    juce::Colour colour;
    void update();
    void paint (juce::Graphics&) override;
};

class Spectrum : public juce::Component
{
public:
    explicit Spectrum (SubForgeProcessor&);
    void update();
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr int order = 13, size = 1 << order;
    static constexpr float fMin = 20.0f, fMax = 20000.0f;
    SubForgeProcessor& proc;
    juce::dsp::FFT fft { order };
    juce::dsp::WindowingFunction<float> window { (size_t) size, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ringIn, ringOut, work, smIn, smOut;
    int writePos = 0;
    juce::RangedAudioParameter* dragging = nullptr;
    juce::RangedAudioParameter* hover = nullptr;
    bool stackedGrab = false;      // both lines under the mouse: pick one from the drag direction
    float dragStartFreq = 0.0f;
    int dragStartX = 0;

    std::pair<float, float> crossovers() const;
    float topFreq() const;
    void moveCrossover (juce::RangedAudioParameter*, float freq);
    bool linesStacked() const;

    float freqToX (float f) const;
    float xToFreq (float x) const;
    juce::RangedAudioParameter* hit (float x) const;
    void computeSpectrum (const std::vector<float>& ring, std::vector<float>& smooth);
    juce::Path spectrumPath (const std::vector<float>& sm, bool closed) const;
};

struct Panel : juce::Component
{
    juce::String title, subtitle;
    juce::Colour accent;
    void paint (juce::Graphics&) override;
};
} // namespace ui

class SubForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SubForgeEditor (SubForgeProcessor&);
    ~SubForgeEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    SubForgeProcessor& proc;
    ui::LookAndFeel lnf;

    ui::Spectrum spectrum;
    ui::Panel subPanel, lowPanel, upPanel, fetPanel;

    // Global
    std::vector<std::unique_ptr<ui::Knob>> globalKnobs;
    juce::ComboBox monoBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> monoAttach;
    juce::Label monoLabel;

    // Bands
    std::vector<std::unique_ptr<ui::Knob>> subKnobs, lowKnobs, upKnobs, fetKnobs;
    std::vector<std::unique_ptr<ui::Toggle>> toggles;
    ui::Toggle *subSolo, *subByp, *lowSolo, *lowByp, *upSolo, *upMute, *fetOn;
    ui::GainMeter subMeter, lowMeter, fetMeter;

    // FET
    juce::OwnedArray<juce::TextButton> ratioButtons;
    juce::ComboBox targetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAttach;

    std::unique_ptr<ui::Knob> knob (const juce::String& id, const juce::String& name, juce::Colour c);
    ui::Toggle* toggle (const juce::String& id, const juce::String& text, juce::Colour c);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubForgeEditor)
};

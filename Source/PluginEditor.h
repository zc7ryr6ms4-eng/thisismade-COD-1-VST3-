#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// ------------------------------------------------------------- palette (thisismade CDP-2 look)
namespace pal
{
    const juce::Colour frame      { 0xff000000 };  // around the panel
    const juce::Colour panel      { 0xfff3f3f1 };  // light grey faceplate
    const juce::Colour panelEdge  { 0xffd9d9d7 };
    const juce::Colour dot        { 0xffd2d2d0 };  // dot grid
    const juce::Colour line       { 0xffc9c9c7 };  // section dividers
    const juce::Colour ink        { 0xff1c1c1e };  // main text
    const juce::Colour inkSoft    { 0xff4a4a48 };  // legends
    const juce::Colour label      { 0xff7c7c7a };  // small section labels
    const juce::Colour button     { 0xfffbfbf9 };  // button / knob face
    const juce::Colour buttonDown { 0xffe9e9e7 };
    const juce::Colour border     { 0xffd3d3d1 };
    const juce::Colour orange     { 0xfffd6900 };  // accent
    const juce::Colour ledOff     { 0xffdacabd };  // beige indicator, off
    const juce::Colour tickOff    { 0xffbdbdbb };
    const juce::Colour display    { 0xff100c0b };  // black display
    const juce::Colour red        { 0xffff2014 };  // display digits
    const juce::Colour redDim     { 0xff8e1713 };
    const juce::Colour redOff     { 0xff2d1a0b };  // unlit segment
}

// ------------------------------------------------------------- fonts / look and feel
namespace fonts
{
    enum class Weight { light, regular, medium };
    juce::Font get (float size, Weight w = Weight::regular);
}

class CdpLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CdpLookAndFeel();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
};

// ------------------------------------------------------------- stepped knob
class SteppedKnob : public juce::Slider
{
public:
    SteppedKnob (juce::String titleText, juce::StringArray stepLegends);
    void paint (juce::Graphics&) override;

private:
    juce::String title;
    juce::StringArray legends;
};

// ------------------------------------------------------------- push button with indicator
class LampButton : public juce::ToggleButton
{
public:
    explicit LampButton (juce::String caption, bool pillShape = false);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::String captionText;
    bool pill;
};

// ------------------------------------------------------------- GR meter in a black display
class GRMeter : public juce::Component
{
public:
    explicit GRMeter (juce::String channelName) : name (std::move (channelName)) {}
    void setLevels (float grDb, bool limiting);
    void paint (juce::Graphics&) override;

private:
    static float position (float db);   // 0..1 across the scale
    juce::String name;
    float needle = 0.0f;
    bool limitLed = false;
};

// ------------------------------------------------------------- small black readout
class Readout : public juce::Component
{
public:
    void setText (const juce::String& t, bool lit);
    void paint (juce::Graphics&) override;

private:
    juce::String text { "--" };
    bool on = false;
};

// ------------------------------------------------------------- the front panel
class FrontPanel : public juce::Component
{
public:
    static constexpr int W = 1240, H = 430;
    explicit FrontPanel (DB33AudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

    struct Channel
    {
        std::unique_ptr<LampButton>  bypass, limIn, limSlow, compIn, compSlow;
        std::unique_ptr<SteppedKnob> limThr, limRec, compThr, ratio, compRec, gain;
        std::unique_ptr<GRMeter>     meter;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sAtt;
        std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> bAtt;
        std::vector<juce::Component*> controls() const;
    };

    Channel ch[2];
    LampButton linkButton { "stereo link", true };
    LampButton autoGainButton { "auto gain", true };
    Readout autoGainReadout;
    juce::ComboBox calBox;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt, autoGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> calAtt;
    static int rowY (int c) { return 52 + c * 188; }
};

// ------------------------------------------------------------- editor
class DB33AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DB33AudioProcessorEditor (DB33AudioProcessor&);
    ~DB33AudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    CdpLookAndFeel lnf;
    DB33AudioProcessor& proc;
    FrontPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DB33AudioProcessorEditor)
};

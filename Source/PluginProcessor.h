#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/DiodeBridgeDynamics.h"

namespace ids
{
    // Per-channel parameter suffixes; full id is "a_" / "b_" + suffix
    inline const juce::String bypass   = "bypass";
    inline const juce::String limIn    = "limIn";
    inline const juce::String limThr   = "limThr";
    inline const juce::String limRec   = "limRec";
    inline const juce::String limSlow  = "limSlow";
    inline const juce::String compIn   = "compIn";
    inline const juce::String compThr  = "compThr";
    inline const juce::String ratio    = "ratio";
    inline const juce::String compRec  = "compRec";
    inline const juce::String compSlow = "compSlow";
    inline const juce::String gain     = "gain";
    // Global
    inline const juce::String link     = "link";
    inline const juce::String cal      = "cal";
    inline const juce::String autoGain = "autoGain";

    inline juce::String ch (int c, const juce::String& s) { return (c == 0 ? "a_" : "b_") + s; }
}

class DB33AudioProcessor : public juce::AudioProcessor
{
public:
    DB33AudioProcessor();
    ~DB33AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Metering (read by the editor)
    std::atomic<float> meterGR[2] { 0.0f, 0.0f };   // total gain reduction dB
    std::atomic<float> meterLim[2] { 0.0f, 0.0f };  // limiter share dB
    std::atomic<float> meterAutoGain[2] { 0.0f, 0.0f }; // auto-gain correction dB
    std::atomic<int>   numActiveChannels { 2 };

    static const juce::StringArray calChoices;
    static float calValue (int idx) { return 14.0f + 2.0f * (float) idx; }

private:
    db33::ChannelSettings readChannel (int c) const;
    int choice (const juce::String& id) const { return (int) std::lround (raw.at (id)->load()); }
    bool flag (const juce::String& id) const { return raw.at (id)->load() > 0.5f; }

    std::map<juce::String, std::atomic<float>*> raw;
    db33::DiodeBridgeDynamics dsp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DB33AudioProcessor)
};

#include "PluginProcessor.h"
#include "PluginEditor.h"

using T = db33::Tables;

const juce::StringArray DB33AudioProcessor::calChoices { "+14 dBu", "+16 dBu", "+18 dBu", "+20 dBu", "+22 dBu", "+24 dBu" };

static juce::StringArray makeList (int n, std::function<juce::String (int)> f)
{
    juce::StringArray s;
    for (int i = 0; i < n; ++i) s.add (f (i));
    return s;
}

static juce::String signedDb (float v) { return (v > 0 ? "+" : "") + juce::String ((int) v); }

juce::AudioProcessorValueTreeState::ParameterLayout DB33AudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    const auto limThr  = makeList (T::numLimitThresh, [] (int i) { return signedDb (T::limitThresh (i)) + " dBu"; });
    const auto compThr = makeList (T::numCompThresh,  [] (int i) { return signedDb (T::compThresh (i)) + " dBu"; });
    const auto ratios  = StringArray { "1.5:1", "2:1", "3:1", "4:1", "6:1" };
    const auto gains   = makeList (T::numMakeup, [] (int i) { return String ((int) T::makeup (i)) + " dB"; });
    const auto limRec  = StringArray { "50 ms", "100 ms", "200 ms", "800 ms", "a1 (100 ms / 2 s)", "a2 (50 ms / 5 s)" };
    const auto compRec = StringArray { "100 ms", "400 ms", "800 ms", "1500 ms", "a1 (100 ms / 2 s)", "a2 (50 ms / 5 s)" };

    int version = 1;
    for (int c = 0; c < 2; ++c)
    {
        const String chName = c == 0 ? "A " : "B ";
        auto group = std::make_unique<AudioProcessorParameterGroup> (c == 0 ? "chA" : "chB", "Channel " + chName.trim(), "|");

        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { ids::ch (c, ids::bypass), version },   chName + "Bypass", false));
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { ids::ch (c, ids::limIn), version },    chName + "Limit In", false));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::limThr), version },   chName + "Limit Threshold", limThr, 6));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::limRec), version },   chName + "Limit Recovery", limRec, 1));
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { ids::ch (c, ids::limSlow), version },  chName + "Limit Attack Slow", false));
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { ids::ch (c, ids::compIn), version },   chName + "Compress In", true));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::compThr), version },  chName + "Compress Threshold", compThr, 8));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::ratio), version },    chName + "Compress Ratio", ratios, 1));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::compRec), version },  chName + "Compress Recovery", compRec, 4));
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { ids::ch (c, ids::compSlow), version }, chName + "Compress Attack Slow", false));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { ids::ch (c, ids::gain), version },     chName + "Gain Make-Up", gains, 0));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ids::link, version }, "Stereo Link", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::cal, version },  "Calibration (0 dBFS =)", calChoices, 2));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ids::autoGain, version }, "Auto Gain", false));
    return layout;
}

DB33AudioProcessor::DB33AudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "THISISMADE", createLayout())
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            raw[rp->getParameterID()] = apvts.getRawParameterValue (rp->getParameterID());
}

bool DB33AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void DB33AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int nch = juce::jmax (1, getTotalNumOutputChannels());
    // 2x oversampling keeps the transformer / diode harmonics from aliasing.
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) nch, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampling->initProcessing ((size_t) samplesPerBlock);
    setLatencySamples ((int) std::round (oversampling->getLatencyInSamples()));

    for (int c = 0; c < 2; ++c) dsp.setChannel (c, readChannel (c));
    dsp.setCalibration (calValue (choice (ids::cal)));
    dsp.setLink (flag (ids::link));
    dsp.setAutoGain (flag (ids::autoGain));
    dsp.prepare (sampleRate * 2.0);
}

db33::ChannelSettings DB33AudioProcessor::readChannel (int c) const
{
    db33::ChannelSettings s;
    s.bypass        = flag   (ids::ch (c, ids::bypass));
    s.limitIn       = flag   (ids::ch (c, ids::limIn));
    s.limitThreshIdx= choice (ids::ch (c, ids::limThr));
    s.limitRecIdx   = choice (ids::ch (c, ids::limRec));
    s.limitSlow     = flag   (ids::ch (c, ids::limSlow));
    s.compIn        = flag   (ids::ch (c, ids::compIn));
    s.compThreshIdx = choice (ids::ch (c, ids::compThr));
    s.ratioIdx      = choice (ids::ch (c, ids::ratio));
    s.compRecIdx    = choice (ids::ch (c, ids::compRec));
    s.compSlow      = flag   (ids::ch (c, ids::compSlow));
    s.makeupIdx     = choice (ids::ch (c, ids::gain));
    return s;
}

static bool sameSettings (const db33::ChannelSettings& a, const db33::ChannelSettings& b)
{
    return a.bypass == b.bypass && a.limitIn == b.limitIn && a.limitThreshIdx == b.limitThreshIdx
        && a.limitRecIdx == b.limitRecIdx && a.limitSlow == b.limitSlow && a.compIn == b.compIn
        && a.compThreshIdx == b.compThreshIdx && a.ratioIdx == b.ratioIdx && a.compRecIdx == b.compRecIdx
        && a.compSlow == b.compSlow && a.makeupIdx == b.makeupIdx;
}

void DB33AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int nch = juce::jmin (buffer.getNumChannels(), 2, getTotalNumInputChannels());
    for (int c = nch; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    if (nch == 0 || oversampling == nullptr) return;
    numActiveChannels = nch;

    // ---- parameters (stereo link: channel A's controls drive both channels)
    const bool linked = flag (ids::link) && nch == 2;
    auto a = readChannel (0);
    auto b = linked ? a : readChannel (1);
    if (! sameSettings (a, dsp.getChannel (0))) dsp.setChannel (0, a);
    if (! sameSettings (b, dsp.getChannel (1))) dsp.setChannel (1, b);
    dsp.setLink (linked);
    dsp.setAutoGain (flag (ids::autoGain));
    dsp.setCalibration (calValue (choice (ids::cal)));

    // ---- process at 2x
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) buffer.getNumSamples());
    auto up = oversampling->processSamplesUp (block);
    float* ptrs[2] { up.getChannelPointer (0), nch > 1 ? up.getChannelPointer (1) : nullptr };
    dsp.process (ptrs, nch, (int) up.getNumSamples());
    oversampling->processSamplesDown (block);

    for (int c = 0; c < 2; ++c)
    {
        const int src = juce::jmin (c, nch - 1);
        meterGR[c]  = dsp.getCompGR (src) + dsp.getLimGR (src);
        meterLim[c] = dsp.getLimGR (src);
        meterAutoGain[c] = dsp.getAutoGainDb (src);
    }
}

juce::AudioProcessorEditor* DB33AudioProcessor::createEditor() { return new DB33AudioProcessorEditor (*this); }

void DB33AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DB33AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DB33AudioProcessor(); }

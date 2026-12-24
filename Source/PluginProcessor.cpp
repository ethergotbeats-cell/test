#include "PluginProcessor.h"
#include "PluginEditor.h"

EtherAudioEC1Processor::EtherAudioEC1Processor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout EtherAudioEC1Processor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("inputGain",  "Input Gain",  juce::NormalisableRange<float> (-12.0f, 24.0f, 0.5f),   4.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("gateThresh", "Gate Thresh", juce::NormalisableRange<float> (-60.0f, -10.0f, 1.0f), -38.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("comp",       "Comp",        juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),    48.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("deEsser",    "De-Esser",    juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),    32.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("low",        "Low",         juce::NormalisableRange<float> (-12.0f, 12.0f, 0.5f),  -1.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("airHigh",    "Air / High",  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.5f),   4.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("reverb",     "Reverb",      juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f),    22.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("output",     "Output",      juce::NormalisableRange<float> (-24.0f, 12.0f, 0.5f),   0.0f));
    params.push_back (std::make_unique<juce::AudioParameterBool>  ("bypass",     "Bypass",      false));

    return { params.begin(), params.end() };
}

void EtherAudioEC1Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32> (getTotalNumOutputChannels());

    inputGain.prepare (spec);
    noiseGate.prepare (spec);
    compressor.prepare (spec);
    deEsserFilter.prepare (spec);
    lowShelf.prepare (spec);
    highShelf.prepare (spec);
    reverb.prepare (spec);
    outputGain.prepare (spec);

    noiseGate.setRatio (4.0f);
    noiseGate.setAttack (10.0f);
    noiseGate.setRelease (120.0f);

    compressor.setAttack (12.0f);
    compressor.setRelease (100.0f);

    updateDSP();
}

void EtherAudioEC1Processor::updateDSP()
{
    const float inDb     = apvts.getRawParameterValue ("inputGain")->load();
    const float gateDb   = apvts.getRawParameterValue ("gateThresh")->load();
    const float compPct  = apvts.getRawParameterValue ("comp")->load();
    const float deEssPct = apvts.getRawParameterValue ("deEsser")->load();
    const float lowDb    = apvts.getRawParameterValue ("low")->load();
    const float highDb   = apvts.getRawParameterValue ("airHigh")->load();
    const float revPct   = apvts.getRawParameterValue ("reverb")->load();
    const float outDb    = apvts.getRawParameterValue ("output")->load();

    inputGain.setGainDecibels (inDb);
    noiseGate.setThreshold (gateDb);

    compressor.setThreshold (-6.0f - (compPct * 0.30f));
    compressor.setRatio (1.0f + (compPct * 0.05f));

    const float deEssCutDb = -(deEssPct * 0.09f);
    *deEsserFilter.state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter (
        currentSampleRate, 6800.0f, 3.2f, juce::Decibels::decibelsToGain (deEssCutDb));

    *lowShelf.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf (
        currentSampleRate, 180.0f, 0.707f, juce::Decibels::decibelsToGain (lowDb));

    *highShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf (
        currentSampleRate, 10000.0f, 0.707f, juce::Decibels::decibelsToGain (highDb));

    juce::dsp::Reverb::Parameters revParams;
    revParams.roomSize = 0.45f;
    revParams.damping = 0.55f;
    revParams.wetLevel = (revPct / 100.0f) * 0.35f;
    revParams.dryLevel = 1.0f - (revPct / 100.0f) * 0.15f;
    revParams.width = 1.0f;
    reverb.setParameters (revParams);

    outputGain.setGainDecibels (outDb);
}

bool EtherAudioEC1Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void EtherAudioEC1Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    const bool isBypassed = apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    if (! isBypassed)
    {
        updateDSP();
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);

        inputGain.process (context);
        noiseGate.process (context);
        compressor.process (context);
        deEsserFilter.process (context);
        lowShelf.process (context);
        highShelf.process (context);
        reverb.process (context);
        outputGain.process (context);
    }

    float rms = 0.0f;
    if (buffer.getNumChannels() > 0)
        rms = buffer.getRMSLevel (0, 0, buffer.getNumSamples());

    currentLevelDb.store (juce::Decibels::gainToDecibels (rms, -24.0f));
}

void EtherAudioEC1Processor::applyPreset (int presetIndex)
{
    currentProgramIndex = juce::jlimit (0, 2, presetIndex);

    struct PresetValues { float inG, gate, comp, deEss, low, air, rev, out; };
    static const PresetValues presets[3] = {
        { 4.0f, -38.0f, 48.0f, 35.0f, -2.0f, 5.5f, 24.0f, 0.5f },
        { 7.5f, -32.0f, 72.0f, 48.0f,  2.0f, 4.0f, 14.0f, 1.5f },
        { 2.5f, -44.0f, 34.0f, 18.0f,  3.5f, 1.5f, 30.0f, 0.0f }
    };

    const auto& p = presets[currentProgramIndex];
    auto setParam = [this](const juce::String& id, float val)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (val));
    };

    setParam ("inputGain",  p.inG);
    setParam ("gateThresh", p.gate);
    setParam ("comp",       p.comp);
    setParam ("deEsser",    p.deEss);
    setParam ("low",        p.low);
    setParam ("airHigh",    p.air);
    setParam ("reverb",     p.rev);
    setParam ("output",     p.out);
    setParam ("bypass",     0.0f);
}

void EtherAudioEC1Processor::setCurrentProgram (int index) { applyPreset (index); }

const juce::String EtherAudioEC1Processor::getProgramName (int index)
{
    switch (index)
    {
        case 0: return "Crisp Pop";
        case 1: return "Rap / Trap";
        case 2: return "Warm Analog";
        default: return {};
    }
}

void EtherAudioEC1Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void EtherAudioEC1Processor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
}

juce::AudioProcessorEditor* EtherAudioEC1Processor::createEditor()
{
    return new EtherAudioEC1Editor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EtherAudioEC1Processor();
}

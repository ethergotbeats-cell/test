#pragma once
#include "PluginProcessor.h"

class ChromeKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override;
};

class AnalogVUMeter : public juce::Component
{
public:
    void setLevelDb (float db);
    void paint (juce::Graphics& g) override;

private:
    float currentDb = -20.0f;
};

class EtherAudioEC1Editor : public juce::AudioProcessorEditor,
                            private juce::Timer
{
public:
    explicit EtherAudioEC1Editor (EtherAudioEC1Processor&);
    ~EtherAudioEC1Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider& slider, juce::Label& label, const juce::String& text);

    EtherAudioEC1Processor& audioProcessor;
    ChromeKnobLookAndFeel chromeLnf;

    juce::TextButton btnCrispPop { "CRISP POP" };
    juce::TextButton btnRapTrap { "RAP / TRAP" };
    juce::TextButton btnWarmAnalog { "WARM ANALOG" };
    juce::TextButton btnBypass { "BYPASS" };

    AnalogVUMeter vuMeter;

    juce::Slider inputGainSlider, gateThreshSlider, compSlider, deEsserSlider;
    juce::Slider lowSlider, airHighSlider, reverbSlider, outputSlider;

    juce::Label inputGainLabel, gateThreshLabel, compLabel, deEsserLabel;
    juce::Label lowLabel, airHighLabel, reverbLabel, outputLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputGainAtt, gateThreshAtt, compAtt, deEsserAtt;
    std::unique_ptr<SliderAttachment> lowAtt, airHighAtt, reverbAtt, outputAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EtherAudioEC1Editor)
};

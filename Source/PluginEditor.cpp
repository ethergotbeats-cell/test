#include "PluginEditor.h"

void ChromeKnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                              juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (8.0f);
    auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    auto centreX = bounds.getCentreX();
    auto centreY = bounds.getCentreY();
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path arcTrack;
    arcTrack.addCentredArc (centreX, centreY, radius + 4.0f, radius + 4.0f, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (juce::Colour (0xff334155));
    g.strokePath (arcTrack, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path arcValue;
    arcValue.addCentredArc (centreX, centreY, radius + 4.0f, radius + 4.0f, 0.0f, rotaryStartAngle, angle, true);
    juce::ColourGradient arcGrad (juce::Colour (0xff38bdf8), centreX - radius, centreY,
                                  juce::Colour (0xffa855f7), centreX + radius, centreY, false);
    g.setGradientFill (arcGrad);
    g.strokePath (arcValue, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto knobRect = juce::Rectangle<float> (centreX - radius * 0.82f, centreY - radius * 0.82f, radius * 1.64f, radius * 1.64f);
    juce::ColourGradient capGrad (juce::Colours::white, knobRect.getX(), knobRect.getY(),
                                  juce::Colour (0xff1f2937), knobRect.getRight(), knobRect.getBottom(), false);
    g.setGradientFill (capGrad);
    g.fillEllipse (knobRect);
    g.setColour (juce::Colour (0xff0f172a));
    g.drawEllipse (knobRect, 1.5f);

    juce::Path p;
    auto pointerLength = radius * 0.55f;
    p.addRoundedRectangle (-2.0f, -radius * 0.78f, 4.0f, pointerLength, 2.0f);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (centreX, centreY));
    g.setColour (juce::Colour (0xff38bdf8));
    g.fillPath (p);
}

void AnalogVUMeter::setLevelDb (float db)
{
    const float clamped = juce::jlimit (-20.0f, 3.0f, db);
    const float coeff = clamped > currentDb ? 0.35f : 0.14f;
    currentDb += (clamped - currentDb) * coeff;
    repaint();
}

void AnalogVUMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    juce::ColourGradient bg (juce::Colour (0xffe0f2fe), area.getCentreX(), area.getY(),
                             juce::Colour (0xff0f172a), area.getCentreX(), area.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (area, 4.0f);

    g.setColour (juce::Colour (0xff38bdf8));
    g.drawRoundedRectangle (area.reduced (1.0f), 4.0f, 1.5f);

    const float pivotX = area.getCentreX();
    const float pivotY = area.getBottom() + 26.0f;
    const float radius = area.getHeight() * 1.05f;
    const float norm = (currentDb + 20.0f) / 23.0f;
    const float angle = juce::degreesToRadians (-42.0f + norm * 84.0f);

    const float tipX = pivotX + std::sin (angle) * radius;
    const float tipY = pivotY - std::cos (angle) * radius;
    g.setColour (juce::Colour (0xff090d16));
    g.drawLine (pivotX, pivotY, tipX, tipY, 2.0f);

    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("VU", area.toNearestInt().withTrimmedTop (36), juce::Justification::centred);
}

EtherAudioEC1Editor::EtherAudioEC1Editor (EtherAudioEC1Processor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (860, 440);
    setLookAndFeel (&chromeLnf);

    auto styleBtn = [](juce::TextButton& b) {
        b.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f2937));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4f46e5));
        b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    };

    styleBtn (btnCrispPop);
    styleBtn (btnRapTrap);
    styleBtn (btnWarmAnalog);
    styleBtn (btnBypass);
    btnBypass.setClickingTogglesState (true);

    btnCrispPop.onClick   = [this] { audioProcessor.applyPreset (0); };
    btnRapTrap.onClick    = [this] { audioProcessor.applyPreset (1); };
    btnWarmAnalog.onClick = [this] { audioProcessor.applyPreset (2); };

    addAndMakeVisible (btnCrispPop);
    addAndMakeVisible (btnRapTrap);
    addAndMakeVisible (btnWarmAnalog);
    addAndMakeVisible (btnBypass);
    addAndMakeVisible (vuMeter);

    setupKnob (inputGainSlider,  inputGainLabel,  "INPUT GAIN");
    setupKnob (gateThreshSlider, gateThreshLabel, "GATE THRESH");
    setupKnob (compSlider,       compLabel,       "COMP");
    setupKnob (deEsserSlider,    deEsserLabel,    "DE-ESSER");
    setupKnob (lowSlider,        lowLabel,        "LOW");
    setupKnob (airHighSlider,    airHighLabel,    "AIR / HIGH");
    setupKnob (reverbSlider,     reverbLabel,     "REVERB");
    setupKnob (outputSlider,     outputLabel,     "OUTPUT");

    inputGainAtt  = std::make_unique<SliderAttachment> (audioProcessor.apvts, "inputGain",  inputGainSlider);
    gateThreshAtt = std::make_unique<SliderAttachment> (audioProcessor.apvts, "gateThresh", gateThreshSlider);
    compAtt       = std::make_unique<SliderAttachment> (audioProcessor.apvts, "comp",       compSlider);
    deEsserAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "deEsser",    deEsserSlider);
    lowAtt        = std::make_unique<SliderAttachment> (audioProcessor.apvts, "low",        lowSlider);
    airHighAtt    = std::make_unique<SliderAttachment> (audioProcessor.apvts, "airHigh",    airHighSlider);
    reverbAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "reverb",     reverbSlider);
    outputAtt     = std::make_unique<SliderAttachment> (audioProcessor.apvts, "output",     outputSlider);
    bypassAtt     = std::make_unique<ButtonAttachment> (audioProcessor.apvts, "bypass",     btnBypass);

    startTimerHz (30);
}

EtherAudioEC1Editor::~EtherAudioEC1Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EtherAudioEC1Editor::setupKnob (juce::Slider& slider, juce::Label& label, const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff050811));
    slider.setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xff7dd3fc));
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff4b5563));
    addAndMakeVisible (slider);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::Font (11.0f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, juce::Colour (0xff0f172a));
    addAndMakeVisible (label);
}

void EtherAudioEC1Editor::timerCallback()
{
    vuMeter.setLevelDb (audioProcessor.getCurrentLevelDb());
}

void EtherAudioEC1Editor::paint (juce::Graphics& g)
{
    juce::ColourGradient chrome (juce::Colours::white, 0.0f, 0.0f,
                                 juce::Colour (0xff4b5563), 0.0f, (float) getHeight(), false);
    chrome.addColour (0.20, juce::Colour (0xffd9e2ec));
    chrome.addColour (0.35, juce::Colour (0xfff5f7fa));
    chrome.addColour (0.50, juce::Colour (0xff7b8794));
    chrome.addColour (0.80, juce::Colour (0xffe5e7eb));
    g.setGradientFill (chrome);
    g.fillAll();

    g.setColour (juce::Colour (0xff0f172a));
    g.setFont (juce::Font (26.0f, juce::Font::bold));
    g.drawText ("ETHER AUDIO", 24, 18, 260, 32, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xff334155));
    g.setFont (juce::Font (11.0f, juce::Font::bold));
    g.drawText ("MODEL EC-1  //  VOCAL CHANNEL STRIP", 26, 48, 300, 18, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0x441f2937));
    g.drawRoundedRectangle (20.0f, 92.0f, (float) getWidth() - 40.0f, 152.0f, 6.0f, 1.0f);
    g.drawRoundedRectangle (20.0f, 260.0f, (float) getWidth() - 40.0f, 152.0f, 6.0f, 1.0f);
}

void EtherAudioEC1Editor::resized()
{
    btnCrispPop.setBounds (290, 26, 86, 30);
    btnRapTrap.setBounds (384, 26, 86, 30);
    btnWarmAnalog.setBounds (478, 26, 98, 30);
    btnBypass.setBounds (584, 26, 74, 30);
    vuMeter.setBounds (676, 14, 160, 60);

    const int colW = 195;
    auto placeKnob = [&](juce::Slider& s, juce::Label& l, int col, int rowY) {
        int x = 40 + col * colW;
        l.setBounds (x, rowY, 130, 18);
        s.setBounds (x, rowY + 18, 130, 118);
    };

    placeKnob (inputGainSlider,  inputGainLabel,  0, 102);
    placeKnob (gateThreshSlider, gateThreshLabel, 1, 102);
    placeKnob (compSlider,       compLabel,       2, 102);
    placeKnob (deEsserSlider,    deEsserLabel,    3, 102);

    placeKnob (lowSlider,        lowLabel,        0, 270);
    placeKnob (airHighSlider,    airHighLabel,    1, 270);
    placeKnob (reverbSlider,     reverbLabel,     2, 270);
    placeKnob (outputSlider,     outputLabel,     3, 270);
}

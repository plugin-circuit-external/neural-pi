/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
#include "PluginProcessor.h"
//#include "myLookAndFeel.h"
#include <stdlib.h>

//==============================================================================
/** The menu of the tones or impulse responses, with an item to remove the chosen one if it is the user's. */
class FileBox  : public ComboBox
{
public:
    static constexpr int removeItemId = 10000;

    template <typename List>
    void show (const List& files, int selected, bool canRemove)
    {
        StringArray names, shown;
        for (const auto& file : files)
            names.add (file->name);
        if (canRemove)
            names.add ("Remove \"" + files[(size_t) selected]->name + "\"");

        for (int i = 0; i < getNumItems(); ++i)
            shown.add (getItemText (i));

        if (names != shown)
        {
            clear (dontSendNotification);
            for (int i = 0; i < (int) files.size(); ++i)
                addItem (names[i], i + 1);
            if (canRemove)
            {
                addSeparator();
                addItem (names[names.size() - 1], removeItemId);
                setItemEnabled (removeItemId, false);
            }
        }

        shownId = files.empty() ? 0 : selected + 1;
        setSelectedId (shownId, dontSendNotification);
    }

    /** Whether the user is choosing, or has chosen and onChange comes next. */
    bool isChanging() const { return isPopupActive() || getSelectedId() != shownId; }

    void showPopup() override
    {
        // Only a click removes something, not the wheel or an arrow key
        setItemEnabled (removeItemId, true);
        ComboBox::showPopup();
        setItemEnabled (removeItemId, false);
    }

private:
    int shownId = 0;
};

//==============================================================================
/**
*/
class NeuralPiAudioProcessorEditor  : public AudioProcessorEditor,
                                      private Button::Listener,
                                      private Slider::Listener,
                                      private Timer
                                
{
public:
    NeuralPiAudioProcessorEditor (NeuralPiAudioProcessor&);
    ~NeuralPiAudioProcessorEditor();

    //==============================================================================
    void paint (Graphics&) override;
    void resized() override;

    const String gainName{ "gain" };
    const String masterName{ "master" };
    const String bassName{ "bass" };
    const String midName{ "mid" };
    const String trebleName{ "treble" };
    const String presenceName{ "presence" };
    const String delayName{ "delay" };
    const String reverbName{ "reverb" };

private:
    // This reference is provided as a quick way for your editor to
    // access the processor object that created it.
    NeuralPiAudioProcessor& processor;

    Image background = ImageCache::getFromMemory(BinaryData::npi_background_jpg, BinaryData::npi_background_jpgSize);

    // Amp Widgets
    Slider ampGainKnob;
    Slider ampMasterKnob;
    //ImageButton ampOnButton;
    //ImageButton ampLED;
    FileBox modelSelect;
    FileBox irSelect;
    Slider ampBassKnob;
    Slider ampMidKnob;
    Slider ampTrebleKnob;
    Slider ampPresenceKnob;
    Slider ampDelayKnob;
    Slider ampReverbKnob;

    Label GainLabel;
    Label LevelLabel;
    Label BassLabel;
    Label MidLabel;
    Label TrebleLabel;
    Label PresenceLabel;
    Label DelayLabel;
    Label ReverbLabel;
    Label toneDropDownLabel;
    Label irDropDownLabel;
    Label versionLabel;

    TextButton loadButton;
    TextButton loadIR;

    std::unique_ptr<FileChooser> chooser;

    juce::LookAndFeel_V4 blueLookAndFeel;
    juce::LookAndFeel_V4 redLookAndFeel;
    
    virtual void buttonClicked(Button* button) override;
    void modelSelectChanged();
    void loadButtonClicked();
    void irSelectChanged();
    void loadIRClicked();
    void sliderValueChanged(Slider*) override {}
    void showModels();
    void showIrs();

    Slider& getGainSlider();
    Slider& getMasterSlider();
    Slider& getBassSlider();
    Slider& getMidSlider();
    Slider& getTrebleSlider();
    Slider& getPresenceSlider();
    Slider& getDelaySlider();
    Slider& getReverbSlider();

    void timerCallback() override;
    void updateSlider(Slider& slider, const String& paramId);

    AudioProcessorParameter* getParameter(const String& paramId);

    float getParameterValue(const String& paramId);
    void setParameterValue(const String& paramId, float value);
    void setGainKnobColor();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeuralPiAudioProcessorEditor)
};

/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include <nlohmann/json.hpp>
#include "RTNeuralLSTM.h"
#include "Eq4Band.h"
#include "CabSim.h"
#include "Delay.h"

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"

#define GAIN_ID "gain"
#define GAIN_NAME "Gain"
#define MODEL_ID "model"
#define MODEL_NAME "Model"
#define IR_ID "ir"
#define IR_NAME "Ir"
#define MASTER_ID "master"
#define MASTER_NAME "Master"
#define BASS_ID "bass"
#define BASS_NAME "Bass"
#define MID_ID "mid"
#define MID_NAME "Mid"
#define TREBLE_ID "treble"
#define TREBLE_NAME "Treble"
#define PRESENCE_ID "presence"
#define PRESENCE_NAME "Presence"
#define DELAY_ID "delay"
#define DELAY_NAME "Delay"
#define REVERB_ID "reverb"
#define REVERB_NAME "Reverb"

//==============================================================================
/**
*/
class NeuralPiAudioProcessor  : public AudioProcessor
{
public:
    //==============================================================================
    NeuralPiAudioProcessor();
    ~NeuralPiAudioProcessor();

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;

    //==============================================================================
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const String getProgramName (int index) override;
    void changeProgramName (int index, const String& newName) override;

    //==============================================================================
    void getStateInformation (MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // The tones and impulse responses that the parameters Model and Ir choose from, sorted by name. Those of the user are part of the
    // state. Only the main thread changes the lists, and only with the callback lock.
    struct Tone
    {
        String name;
        RT_LSTM::Weights weights;
        bool isShipped = false;
    };

    std::vector<std::unique_ptr<Tone>> tones;
    std::vector<std::unique_ptr<CabSim::Ir>> irs;

    int getModelIndex(float model_param) const { return getIndex(model_param, (int) tones.size()); }
    int getIrIndex(float ir_param) const { return getIndex(ir_param, (int) irs.size()); }
    int getSelectedModel() const { return getModelIndex(modelParam->get()); }
    int getSelectedIr() const { return getIrIndex(irParam->get()); }
    void selectModel(int index);
    void selectIr(int index);

    // These add the file to the list and choose it. A file with the contents of one that is there chooses that one, a second one of
    // the same name gets a number. They return false for files that can't be used.
    bool importTone(const File& file);
    bool importIr(const File& file);
    bool canRemoveModel(int index) const { return isPositiveAndBelow(index, (int) tones.size()) && ! tones[(size_t) index]->isShipped; }
    void removeModel(int index);
    void removeIr(int index);

    // The editor may belong to another processor than the one that plays, see wclap/
    std::function<void (const MemoryBlock&)> onImport;
    std::function<void (bool isIr, const String& name)> onRemove;
    bool readImport(const void* data, size_t size);

    void set_ampEQ(float bass_slider, float mid_slider, float treble_slider, float presence_slider);
    void set_delayParams(float paramValue);
    void set_reverbParams(float paramValue);
    
    float convertLogScale(float in_value, float x_min, float x_max, float y_min, float y_max);

    float decibelToLinear(float dbValue);

    // Pedal/amp states
    int amp_state = 1; // 0 = off, 1 = on
    bool lstm_state = true;
    bool ir_state = true;

    RT_LSTM LSTM;

    juce::dsp::Reverb::Parameters rev_params;

    void reset() override;

private:
    using IrPtr = std::unique_ptr<CabSim::Ir>;
    using TonePtr = std::unique_ptr<Tone>;

    void installTones();
    void useSelectedTone();
    void addTone(TonePtr tone);
    void addIr(IrPtr ir);
    static void writeTone(OutputStream& stream, Tone& tone);
    static void writeIr(OutputStream& stream, const CabSim::Ir& ir);
    static bool readFile(InputStream& stream, TonePtr& tone, IrPtr& ir);
    static int getIndex(float param, int numFiles);
    static void select(AudioParameterFloat* param, int index, int numFiles);

    const Tone* current_tone = nullptr; // whose weights the network has
    dsp::ProcessSpec current_spec { 0.0, 0, 2 };

    Eq4Band eq4band; // Amp EQ

    AudioParameterFloat* gainParam;
    AudioParameterFloat* masterParam;
    AudioParameterFloat* bassParam;
    AudioParameterFloat* midParam;
    AudioParameterFloat* trebleParam;
    AudioParameterFloat* presenceParam;
    AudioParameterFloat* modelParam;
    AudioParameterFloat* irParam;
    AudioParameterFloat* delayParam;
    AudioParameterFloat* reverbParam;

    dsp::IIR::Filter<float> dcBlocker;

    // IR processing
    CabSim cabSimIR;

    // Effects
    enum
    {
        delayIndex,
        reverbIndex
    };

    juce::dsp::ProcessorChain<Delay<float>, juce::dsp::Reverb> fxChain;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeuralPiAudioProcessor)
};

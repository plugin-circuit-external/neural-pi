/*
  ==============================================================================

    This file was auto-generated!

    It contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#if ! NEURALPI_HEADLESS
 #include "PluginEditor.h"
#endif
#include <iostream>
#include <fstream>

static constexpr int userFilesId = 0x3169504e; // "NPi1"
static constexpr size_t maxFiles = 500; // the parameters that choose have a thousand steps

/** The order of the original's files on Windows and macOS. */
template <typename File>
static bool isBefore(const File& a, const File& b)
{
    return a->name.compareIgnoreCase(b->name) < 0;
}

//==============================================================================
NeuralPiAudioProcessor::NeuralPiAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", AudioChannelSet::stereo(), true)
#endif
    )

#endif
{
    installTones();

    // initialize parameters:
    addParameter(gainParam = new AudioParameterFloat(GAIN_ID, GAIN_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(masterParam = new AudioParameterFloat(MASTER_ID, MASTER_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(bassParam = new AudioParameterFloat(BASS_ID, BASS_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(midParam = new AudioParameterFloat(MID_ID, MID_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(trebleParam = new AudioParameterFloat(TREBLE_ID, TREBLE_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(presenceParam = new AudioParameterFloat(PRESENCE_ID, PRESENCE_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
    addParameter(modelParam = new AudioParameterFloat(MODEL_ID, MODEL_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    addParameter(irParam = new AudioParameterFloat(IR_ID, IR_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    addParameter(delayParam = new AudioParameterFloat(DELAY_ID, DELAY_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
    addParameter(reverbParam = new AudioParameterFloat(REVERB_ID, REVERB_NAME, NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
}


NeuralPiAudioProcessor::~NeuralPiAudioProcessor()
{
}

//==============================================================================
const String NeuralPiAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool NeuralPiAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool NeuralPiAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool NeuralPiAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double NeuralPiAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int NeuralPiAudioProcessor::getNumPrograms()
{
    return 1;   // NB: some hosts don't cope very well if you tell them there are 0 programs,
                // so this should be at least 1, even if you're not really implementing programs.
}

int NeuralPiAudioProcessor::getCurrentProgram()
{
    return 0;
}

void NeuralPiAudioProcessor::setCurrentProgram (int index)
{
}

const String NeuralPiAudioProcessor::getProgramName (int index)
{
    return {};
}

void NeuralPiAudioProcessor::changeProgramName (int index, const String& newName)
{
}

//==============================================================================
void NeuralPiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Use this method as the place to do any pre-playback
    // initialisation that you need..
    // set up DC blocker
    dcBlocker.coefficients = dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 35.0f);
    dsp::ProcessSpec spec{ sampleRate, static_cast<uint32> (samplesPerBlock), 2 };
    dcBlocker.prepare(spec);

    // Set up IR
    current_spec = spec;
    cabSimIR.prepare(spec);
    for (auto& ir : irs)
        ir->convolution.prepare(spec);

    // fx chain
    fxChain.prepare(spec);    

    useSelectedTone();
    reset();
}

void NeuralPiAudioProcessor::reset()
{
    LSTM.reset();
    eq4band.reset();
    dcBlocker.reset();
    cabSimIR.reset();
    fxChain.reset();
}

void NeuralPiAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool NeuralPiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    ignoreUnused (layouts);
    return true;
  #else
    // This is the place where you check if the layout is supported.
    // In this template code we only support mono or stereo.
    if (layouts.getMainOutputChannelSet() != AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;

    // This checks if the input layout matches the output layout
   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif


void NeuralPiAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    ScopedNoDenormals noDenormals;

    // Setup Audio Data
    const int numSamples = buffer.getNumSamples();
    const int numInputChannels = getTotalNumInputChannels();
    const int sampleRate = getSampleRate();

    auto block = dsp::AudioBlock<float>(buffer).getSingleChannelBlock(0);
    auto context = juce::dsp::ProcessContextReplacing<float>(block);

    // What is no number becomes 0. More than +40 dBFS is no signal either: the equaliser would ring with it for seconds
    auto* input = buffer.getWritePointer(0);
    for (int i = 0; i < numSamples; ++i)
        input[i] = std::isfinite(input[i]) ? jlimit(-100.0f, 100.0f, input[i]) : 0.0f;

    // Amp =============================================================================
    if (amp_state == 1) {
        auto gain = static_cast<float> (gainParam->get());
        auto master = static_cast<float> (masterParam->get());
        // Note: Default 0.0 -> 1.0 param range is converted to +-12.0 here
        auto bass = (static_cast<float> (bassParam->get() - 0.5) * 24.0);
        auto mid = (static_cast<float> (midParam->get() - 0.5) * 24.0);
        auto treble = (static_cast<float> (trebleParam->get() - 0.5) * 24.0);
        auto presence = (static_cast<float> (presenceParam->get() - 0.5) * 24.0);

        auto delay = (static_cast<float> (delayParam->get()));
        auto reverb = (static_cast<float> (reverbParam->get()));

        // Applying gain adjustment for snapshot models
        if (LSTM.input_size == 1) {
            buffer.applyGain(gain * 2.0);
        } 

        // Process EQ
        eq4band.setParameters(bass, mid, treble, presence);// Better to move this somewhere else? Only need to set when value changes
        eq4band.process(buffer.getReadPointer(0), buffer.getWritePointer(0), midiMessages, numSamples, numInputChannels, sampleRate);

        // Apply LSTM model
        if (lstm_state == true) {
            useSelectedTone();

            // Process LSTM based on input_size (snapshot model or conditioned model)
            if (LSTM.input_size == 1) {
                LSTM.process(buffer.getReadPointer(0), buffer.getWritePointer(0), numSamples);
            } else {
                LSTM.process(buffer.getReadPointer(0), gain, buffer.getWritePointer(0), numSamples);
            }
        }

        // Process IR
        if (ir_state == true && ! irs.empty()) {
            cabSimIR.process(block, *irs[(size_t) getSelectedIr()]);

            // IR generally makes output quieter, add volume here to make ir on/off volume more even
            buffer.applyGain(2.0);
        }

        //    Master Volume 
        buffer.applyGain(master * 2.0); // Adding volume range (2x) mainly for clean models

        // Process Delay, and Reverb
        set_delayParams(delay);
        set_reverbParams(reverb);
        fxChain.process(context);
    }

    // process DC blocker
    auto monoBlock = dsp::AudioBlock<float>(buffer).getSingleChannelBlock(0);
    dcBlocker.process(dsp::ProcessContextReplacing<float>(monoBlock));

    // An output that is no number would stay in the network and the filters
    float sum = 0.0f;
    for (int i = 0; i < numSamples; ++i)
        sum += std::abs(buffer.getSample(0, i));
    if (! std::isfinite(sum)) {
        buffer.clear();
        reset();
    }
    
    for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom(ch, 0, buffer, 0, 0, buffer.getNumSamples());
}

//==============================================================================
bool NeuralPiAudioProcessor::hasEditor() const
{
   #if NEURALPI_HEADLESS
    return false;
   #else
    return true; // (change this to false if you choose to not supply an editor)
   #endif
}

AudioProcessorEditor* NeuralPiAudioProcessor::createEditor()
{
   #if NEURALPI_HEADLESS
    return nullptr;
   #else
    return new NeuralPiAudioProcessorEditor (*this);
   #endif
}

//==============================================================================
void NeuralPiAudioProcessor::getStateInformation(MemoryBlock& destData)
{
    MemoryOutputStream stream(destData, true);

    stream.writeFloat(*gainParam);
    stream.writeFloat(*masterParam);
    stream.writeFloat(*bassParam);
    stream.writeFloat(*midParam);
    stream.writeFloat(*trebleParam);
    stream.writeFloat(*presenceParam);
    stream.writeFloat(*modelParam);
    stream.writeFloat(*irParam);
    stream.writeFloat(*delayParam);
    stream.writeFloat(*reverbParam);

    // The user's files, which the original only has on its own disk. It ignores what follows its ten values
    stream.writeInt(userFilesId);
    int numFiles = (int) irs.size();
    for (auto& tone : tones)
        numFiles += tone->isShipped ? 0 : 1;
    stream.writeInt(numFiles);
    for (auto& tone : tones)
        if (! tone->isShipped)
            writeTone(stream, *tone);
    for (auto& ir : irs)
        writeIr(stream, *ir);
}

void NeuralPiAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    AudioProcessorParameter* const params[] = { gainParam, masterParam, bassParam, midParam, trebleParam, presenceParam, modelParam, irParam, delayParam, reverbParam };
    if (sizeInBytes < (int) (std::size(params) * sizeof(float)))
        return;

    MemoryInputStream stream(data, static_cast<size_t> (sizeInBytes), false);
    float values[std::size(params)];
    for (auto& value : values)
        value = stream.readFloat();

    // A state of the original has no files: those that are there stay
    std::vector<TonePtr> newTones;
    std::vector<IrPtr> newIrs;
    const bool hasFiles = stream.getNumBytesRemaining() >= 8 && stream.readInt() == userFilesId;
    if (hasFiles) {
        for (int i = stream.readInt(); --i >= 0;) {
            TonePtr tone;
            IrPtr ir;
            if (! readFile(stream, tone, ir))
                break; // damaged from here
            if (tone != nullptr && newTones.size() < maxFiles)
                newTones.push_back(std::move(tone));
            if (ir != nullptr && newIrs.size() < maxFiles) {
                if (current_spec.sampleRate > 0)
                    ir->convolution.prepare(current_spec);
                newIrs.push_back(std::move(ir));
            }
        }
    }

    {
        const ScopedLock lock(getCallbackLock());
        if (hasFiles) {
            for (auto& tone : tones)
                if (tone->isShipped)
                    newTones.push_back(std::move(tone));
            std::sort(newTones.begin(), newTones.end(), isBefore<TonePtr>);
            std::sort(newIrs.begin(), newIrs.end(), isBefore<IrPtr>);
            tones.swap(newTones);
            irs.swap(newIrs);
            cabSimIR.reset();
        }
        for (size_t i = 0; i < std::size(params); ++i)
            params[i]->setValueNotifyingHost(std::isfinite(values[i]) ? values[i] : params[i]->getDefaultValue());
        useSelectedTone();
    }
}

//==============================================================================
int NeuralPiAudioProcessor::getIndex(float param, int numFiles)
{
    return jlimit(0, jmax(0, numFiles - 1), (int) std::round(param * (numFiles - 1.0)));
}

void NeuralPiAudioProcessor::select(AudioParameterFloat* param, int index, int numFiles)
{
    param->setValueNotifyingHost(numFiles > 1 ? (float) index / (float) (numFiles - 1) : 0.0f);
}

void NeuralPiAudioProcessor::useSelectedTone()
{
    const auto* tone = tones[(size_t) getSelectedModel()].get();
    if (current_tone != tone) {
        LSTM.load(tone->weights);
        current_tone = tone;
    }
}

void NeuralPiAudioProcessor::selectModel(int index) { select(modelParam, index, (int) tones.size()); }
void NeuralPiAudioProcessor::selectIr(int index) { select(irParam, index, (int) irs.size()); }

/** The index of the file with this name and contents, or -1 with a name that no other has. */
template <typename List, typename IsSame>
static int findOrRename(const List& list, String& name, IsSame&& isSame)
{
    name = name.trim().substring(0, 200).trim();
    if (name.isEmpty())
        name = "Untitled";

    const auto wanted = name;
    for (int number = 2;; ++number) {
        const auto same = std::find_if(list.begin(), list.end(), [&](const auto& file) { return file->name.equalsIgnoreCase(name); });
        if (same == list.end())
            return -1;
        if (isSame(**same))
            return (int) (same - list.begin());
        name = wanted + " " + String(number);
    }
}

void NeuralPiAudioProcessor::addTone(TonePtr tone)
{
    auto index = findOrRename(tones, tone->name, [&](const Tone& other) { return other.weights == tone->weights; });
    const ScopedLock lock(getCallbackLock());
    if (index < 0) {
        const auto position = std::upper_bound(tones.begin(), tones.end(), tone, isBefore<TonePtr>);
        index = (int) (position - tones.begin());
        tones.insert(position, std::move(tone));
    }
    selectModel(index);
    useSelectedTone();
}

static bool isSameSound(const CabSim::Ir& a, const CabSim::Ir& b)
{
    if (a.sampleRate != b.sampleRate || a.samples.getNumChannels() != b.samples.getNumChannels() || a.samples.getNumSamples() != b.samples.getNumSamples())
        return false;
    for (int channel = 0; channel < a.samples.getNumChannels(); ++channel)
        if (! std::equal(a.samples.getReadPointer(channel), a.samples.getReadPointer(channel) + a.samples.getNumSamples(), b.samples.getReadPointer(channel)))
            return false;
    return true;
}

void NeuralPiAudioProcessor::addIr(IrPtr ir)
{
    auto index = findOrRename(irs, ir->name, [&](const CabSim::Ir& other) { return isSameSound(*ir, other); });
    if (current_spec.sampleRate > 0)
        ir->convolution.prepare(current_spec);

    const ScopedLock lock(getCallbackLock());
    if (index < 0) {
        const auto position = std::upper_bound(irs.begin(), irs.end(), ir, isBefore<IrPtr>);
        index = (int) (position - irs.begin());
        irs.insert(position, std::move(ir));
    }
    selectIr(index);
}

bool NeuralPiAudioProcessor::importTone(const File& file)
{
    MemoryBlock json;
    auto tone = std::make_unique<Tone>();
    const auto* text = file.loadFileAsData(json) ? static_cast<const char*> (json.getData()) : nullptr;
    if (text == nullptr || tones.size() >= maxFiles || ! tone->weights.readJson(text, text + json.getSize()))
        return false;

    tone->name = file.getFileNameWithoutExtension();
    MemoryOutputStream stream;
    writeTone(stream, *tone);
    addTone(std::move(tone));
    if (onImport)
        onImport(stream.getMemoryBlock());
    return true;
}

bool NeuralPiAudioProcessor::importIr(const File& file)
{
    AudioFormatManager manager;
    manager.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader(manager.createReaderFor(file));
    if (reader == nullptr || irs.size() >= maxFiles || reader->lengthInSamples < 1 || reader->numChannels < 1)
        return false;

    // As much as the convolution uses
    AudioBuffer<float> samples(jmin(2, (int) reader->numChannels), (int) jmin((int64) CabSim::maxLength, reader->lengthInSamples));
    samples.clear();
    if (! reader->read(samples.getArrayOfWritePointers(), samples.getNumChannels(), 0, samples.getNumSamples()))
        return false;

    MemoryOutputStream stream;
    writeIr(stream, CabSim::Ir(file.getFileNameWithoutExtension(), reader->sampleRate, samples));
    if (! readImport(stream.getData(), stream.getDataSize()))
        return false;
    if (onImport)
        onImport(stream.getMemoryBlock());
    return true;
}

bool NeuralPiAudioProcessor::readImport(const void* data, size_t size)
{
    MemoryInputStream stream(data, size, false);
    TonePtr tone;
    IrPtr ir;
    if (! readFile(stream, tone, ir) || tones.size() >= maxFiles || irs.size() >= maxFiles)
        return false;
    if (tone != nullptr)
        addTone(std::move(tone));
    else
        addIr(std::move(ir));
    return true;
}

void NeuralPiAudioProcessor::removeModel(int index)
{
    if (! canRemoveModel(index))
        return;

    TonePtr removed;
    {
        const ScopedLock lock(getCallbackLock());
        removed = std::move(tones[(size_t) index]);
        tones.erase(tones.begin() + index);
        selectModel(jmin(index, (int) tones.size() - 1));
        useSelectedTone();
    }
    if (onRemove)
        onRemove(false, removed->name);
}

void NeuralPiAudioProcessor::removeIr(int index)
{
    if (! isPositiveAndBelow(index, (int) irs.size()))
        return;

    IrPtr removed;
    {
        const ScopedLock lock(getCallbackLock());
        removed = std::move(irs[(size_t) index]);
        irs.erase(irs.begin() + index);
        selectIr(jmin(index, (int) irs.size() - 1));
        cabSimIR.reset();
    }
    if (onRemove)
        onRemove(true, removed->name);
}

//==============================================================================
// A file in a state: its kind and name, then for a tone the number of inputs and the weights, for an impulse response the sample
// rate, the channels, the length and the samples.
void NeuralPiAudioProcessor::writeTone(OutputStream& stream, Tone& tone)
{
    stream.writeByte(0);
    stream.writeString(tone.name);
    stream.writeInt(tone.weights.input_size);
    tone.weights.forEach([&](float value) { stream.writeFloat(value); });
}

void NeuralPiAudioProcessor::writeIr(OutputStream& stream, const CabSim::Ir& ir)
{
    stream.writeByte(1);
    stream.writeString(ir.name);
    stream.writeDouble(ir.sampleRate);
    stream.writeInt(ir.samples.getNumChannels());
    stream.writeInt(ir.samples.getNumSamples());
    for (int channel = 0; channel < ir.samples.getNumChannels(); ++channel)
        for (int i = 0; i < ir.samples.getNumSamples(); ++i)
            stream.writeFloat(ir.samples.getSample(channel, i));
}

bool NeuralPiAudioProcessor::readFile(InputStream& stream, TonePtr& tone, IrPtr& ir)
{
    if (stream.isExhausted())
        return false;

    const auto kind = stream.readByte();
    const auto name = stream.readString();
    bool isGood = true;
    const auto readValue = [&](float& value) {
        value = stream.getNumBytesRemaining() >= 4 ? stream.readFloat() : std::numeric_limits<float>::quiet_NaN();
        isGood = isGood && std::isfinite(value);
    };

    if (kind == 0) {
        const auto inputs = stream.readInt();
        if (inputs != 1 && inputs != 2)
            return false;
        tone = std::make_unique<Tone>();
        tone->name = name;
        tone->weights = RT_LSTM::Weights(inputs);
        tone->weights.forEach(readValue);
        return isGood;
    }

    const auto sampleRate = stream.readDouble();
    const auto numChannels = stream.readInt(), numSamples = stream.readInt();
    if (kind != 1 || ! (sampleRate >= 1000.0 && sampleRate <= 768000.0) || numChannels < 1 || numChannels > 2 || numSamples < 1 || numSamples > CabSim::maxLength)
        return false;

    AudioBuffer<float> samples(numChannels, numSamples);
    for (int channel = 0; channel < numChannels; ++channel)
        for (int i = 0; i < numSamples; ++i)
            readValue(samples.getWritePointer(channel)[i]);
    if (! isGood)
        return false;
    ir = std::make_unique<CabSim::Ir>(name, sampleRate, samples);
    return true;
}

void NeuralPiAudioProcessor::installTones()
{
    // Default tones, sorted
    const auto add = [this](const char* name, const char* json, int size) {
        auto tone = std::make_unique<Tone>();
        tone->name = name;
        tone->isShipped = true;
        if (tone->weights.readJson(json, json + size))
            tones.push_back(std::move(tone));
    };
    add("BluesJR", BinaryData::BluesJr_json, BinaryData::BluesJr_jsonSize);
    add("HT40_Overdrive", BinaryData::HT40_Overdrive_json, BinaryData::HT40_Overdrive_jsonSize);
    add("TS9", BinaryData::TS9_json, BinaryData::TS9_jsonSize);
}

void NeuralPiAudioProcessor::set_ampEQ(float bass_slider, float mid_slider, float treble_slider, float presence_slider)
{
    eq4band.setParameters(bass_slider, mid_slider, treble_slider, presence_slider);
}

void NeuralPiAudioProcessor::set_delayParams(float paramValue)
{
    auto& del = fxChain.template get<delayIndex>();
    del.setWetLevel(paramValue);
    // Setting delay time as larger steps to minimize clicking, and to start delay time at a reasonable value
    if (paramValue < 0.25) {
        del.setDelayTime(0, 0.25);
    } else if (paramValue < 0.5) {
        del.setDelayTime(0, 0.5);
    } else if (paramValue < 0.75) {
        del.setDelayTime(0, 0.75);
    } else {
        del.setDelayTime(0, 1.0);
    }
    del.setFeedback(0.8-paramValue/2);
}


void NeuralPiAudioProcessor::set_reverbParams(float paramValue)
{
    auto& rev = fxChain.template get<reverbIndex>();
    rev_params = rev.getParameters();

    // Sets reverb params as a function of a single reverb param value ( 0.0 to 1.0)
    rev_params.wetLevel = paramValue;
    rev_params.damping = 0.6 - paramValue/2; // decay is inverse of damping
    rev_params.roomSize = 0.8 - paramValue/2;
    //rev_params.width = paramValue;
    rev.setParameters(rev_params);
}

float NeuralPiAudioProcessor::convertLogScale(float in_value, float x_min, float x_max, float y_min, float y_max)
{
    float b = log(y_max / y_min) / (x_max - x_min);
    float a = y_max / exp(b * x_max);
    float converted_value = a * exp(b * in_value);
    return converted_value;
}


float NeuralPiAudioProcessor::decibelToLinear(float dbValue)
{
    return powf(10.0, dbValue/20.0);
}


//==============================================================================
// This creates new instances of the plugin..
AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NeuralPiAudioProcessor();
}

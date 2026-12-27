/*
  ==============================================================================

  CabSim

  The impulse responses of the user, ready to play. The convolution of the one
  that is chosen fades in over the last one, as JUCE's does after loading a file.

  ==============================================================================
*/
#include "../JuceLibraryCode/JuceHeader.h"

#pragma once

//==============================================================================
class CabSim
{
public:
    static constexpr int maxLength = 1024;

    struct Ir
    {
        Ir(const String& irName, double irSampleRate, const AudioBuffer<float>& irSamples)
            : name(irName), sampleRate(irSampleRate), samples(irSamples)
        {
            convolution.loadImpulseResponse(AudioBuffer<float>(samples), sampleRate,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::no,
                juce::dsp::Convolution::Normalise::yes);
        }

        String name;
        const double sampleRate;
        const AudioBuffer<float> samples;

        juce::dsp::ConvolutionMessageQueue queue { 8 };
        juce::dsp::Convolution convolution { queue };
    };

    //==============================================================================
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        fade.reset(spec.sampleRate, 0.05);
        previousBuffer.setSize(1, (int) spec.maximumBlockSize);
        reset();
    }

    //==============================================================================
    void process(juce::dsp::AudioBlock<float> block, Ir& wanted) noexcept
    {
        if (previous == nullptr && current != &wanted) {
            previous = current;
            current = &wanted;
            current->convolution.reset();
            fade.setCurrentAndTargetValue(1.0f);
            fade.setTargetValue(0.0f);
        }

        if (previous == nullptr) {
            current->convolution.process(juce::dsp::ProcessContextReplacing<float>(block));
            return;
        }

        auto previousBlock = juce::dsp::AudioBlock<float>(previousBuffer).getSubBlock(0, block.getNumSamples());
        previousBlock.copyFrom(block);
        previous->convolution.process(juce::dsp::ProcessContextReplacing<float>(previousBlock));
        current->convolution.process(juce::dsp::ProcessContextReplacing<float>(block));

        auto* output = block.getChannelPointer(0);
        const auto* old = previousBlock.getChannelPointer(0);
        for (size_t i = 0; i < block.getNumSamples(); ++i) {
            const auto gain = fade.getNextValue();
            output[i] = output[i] * (1.0f - gain) + old[i] * gain;
        }

        if (! fade.isSmoothing())
            previous = nullptr;
    }

    //==============================================================================
    /** The next one starts without a fade. */
    void reset() noexcept
    {
        current = previous = nullptr;
    }

private:
    Ir* current = nullptr;
    Ir* previous = nullptr;
    LinearSmoothedValue<float> fade;
    AudioBuffer<float> previousBuffer;
};

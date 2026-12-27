#pragma once

#include <nlohmann/json.hpp>
#include <RTNeural/RTNeural.h>

class RT_LSTM
{
public:
    using Vec2d = std::vector<std::vector<float>>;

    /** What a tone file has in it, in the shape the network takes it. */
    struct Weights
    {
        explicit Weights(int inputs = 1);

        /** For a file that is no tone for this plugin, or a damaged one, this returns false. */
        bool readJson(const char* begin, const char* end);

        /** All of them, always in the same order. */
        template <typename Function>
        void forEach(Function&& function)
        {
            for (auto* matrix : { &input, &recurrent, &dense })
                for (auto& row : *matrix)
                    for (auto& value : row)
                        function(value);
            for (auto* list : { &bias, &dense_bias })
                for (auto& value : *list)
                    function(value);
        }

        bool operator== (const Weights& other) const;

        int input_size; // 1 for a snapshot, 2 if the gain is an input
        Vec2d input, recurrent, dense;
        std::vector<float> bias, dense_bias;
    };

    RT_LSTM() = default;

    void reset();

    /** Neither allocates nor resets: the sound goes on with the new weights. */
    void load(const Weights& weights);

    void process(const float* inData, float* outData, int numSamples);
    void process(const float* inData, float param, float* outData, int numSamples);

    int input_size = 1;
    
private:
    RTNeural::ModelT<float, 1, 1,
        RTNeural::LSTMLayerT<float, 1, 20>,
        RTNeural::DenseT<float, 20, 1>> model;

    RTNeural::ModelT<float, 2, 1,
        RTNeural::LSTMLayerT<float, 2, 20>,
        RTNeural::DenseT<float, 20, 1>> model_cond1;

    alignas(16) float inArray[4] = { 0.0, 0.0, 0.0, 0.0 }; // read as one vector of four
};

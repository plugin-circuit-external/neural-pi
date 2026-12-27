#include "RTNeuralLSTM.h"

using Vec2d = RT_LSTM::Vec2d;

Vec2d transpose(const Vec2d& x)
{
    auto outer_size = x.size();
    auto inner_size = x[0].size();
    Vec2d y(inner_size, std::vector<float>(outer_size, 0.0f));

    for (size_t i = 0; i < outer_size; ++i)
    {
        for (size_t j = 0; j < inner_size; ++j)
            y[j][i] = x[i][j];
    }

    return y;
}

static bool isMatrix(const nlohmann::json& json, size_t rows, size_t columns)
{
    // columns = 0: a list of numbers
    if (! json.is_array() || json.size() != rows)
        return false;

    for (const auto& row : json) {
        if (columns > 0 ? ! isMatrix(row, columns, 0) : ! row.is_number() || ! std::isfinite(row.get<float>()))
            return false;
    }
    return true;
}

static bool isValid(const nlohmann::json& weights_json)
{
    if (! weights_json.is_object() || ! weights_json.contains("model_data") || ! weights_json.contains("state_dict"))
        return false;

    const auto& data = weights_json["model_data"];
    const auto& weights = weights_json["state_dict"];
    if (! data.is_object() || ! weights.is_object())
        return false;

    for (const char* name : { "input_size", "hidden_size" })
        if (! data.contains(name) || ! data[name].is_number_integer())
            return false;
    for (const char* name : { "rec.weight_ih_l0", "rec.weight_hh_l0", "rec.bias_ih_l0", "rec.bias_hh_l0", "lin.weight", "lin.bias" })
        if (! weights.contains(name))
            return false;

    const auto inputs = data["input_size"].get<int64_t>();
    return data.contains("unit_type") && data["unit_type"] == "LSTM" && data["hidden_size"] == 20 && (inputs == 1 || inputs == 2)
        && isMatrix(weights["rec.weight_ih_l0"], 80, (size_t) inputs)
        && isMatrix(weights["rec.weight_hh_l0"], 80, 20)
        && isMatrix(weights["rec.bias_ih_l0"], 80, 0)
        && isMatrix(weights["rec.bias_hh_l0"], 80, 0)
        && isMatrix(weights["lin.weight"], 1, 20)
        && isMatrix(weights["lin.bias"], 1, 0);
}

RT_LSTM::Weights::Weights(int inputs)
    : input_size(inputs),
      input((size_t) inputs, std::vector<float>(80)),
      recurrent(20, std::vector<float>(80)),
      dense(1, std::vector<float>(20)),
      bias(80),
      dense_bias(1)
{
}

bool RT_LSTM::Weights::operator== (const Weights& other) const
{
    return input == other.input && recurrent == other.recurrent && dense == other.dense
        && bias == other.bias && dense_bias == other.dense_bias;
}

bool RT_LSTM::Weights::readJson(const char* begin, const char* end)
{
    // Discarded, not thrown, if it is no JSON
    const auto weights_json = nlohmann::json::parse(begin, end, nullptr, false);
    if (! isValid(weights_json))
        return false;

    input_size = weights_json["/model_data/input_size"_json_pointer];

    Vec2d lstm_weights_ih = weights_json["/state_dict/rec.weight_ih_l0"_json_pointer];
    input = transpose(lstm_weights_ih);

    Vec2d lstm_weights_hh = weights_json["/state_dict/rec.weight_hh_l0"_json_pointer];
    recurrent = transpose(lstm_weights_hh);

    std::vector<float> lstm_bias_ih = weights_json["/state_dict/rec.bias_ih_l0"_json_pointer];
    std::vector<float> lstm_bias_hh = weights_json["/state_dict/rec.bias_hh_l0"_json_pointer];
    for (int i = 0; i < 80; ++i)
        lstm_bias_hh[i] += lstm_bias_ih[i];
    for (float sum : lstm_bias_hh)
        if (! std::isfinite(sum))
            return false;
    bias = lstm_bias_hh;

    dense = weights_json["/state_dict/lin.weight"_json_pointer].get<Vec2d>();
    dense_bias = weights_json["/state_dict/lin.bias"_json_pointer].get<std::vector<float>>();
    return true;
}

template <typename Model>
static void setWeights(Model& model, const RT_LSTM::Weights& weights)
{
    auto& lstm = model.template get<0>();
    lstm.setWVals(weights.input);
    lstm.setUVals(weights.recurrent);
    lstm.setBVals(weights.bias);

    auto& dense = model.template get<1>();
    dense.setWeights(weights.dense);
    float bias = weights.dense_bias[0]; // this version takes no const pointer
    dense.setBias(&bias);
}

void RT_LSTM::load(const Weights& weights)
{
    input_size = weights.input_size;
    if (input_size == 1) {
        setWeights(model, weights);
    } else {
        setWeights(model_cond1, weights);
    }
}

void RT_LSTM::reset()
{
    model.reset();
    model_cond1.reset();
}

void RT_LSTM::process(const float* inData, float* outData, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
        outData[i] = model.forward(inData + i) + inData[i];
}

void RT_LSTM::process(const float* inData, float param, float* outData, int numSamples)
{
    for (int i = 0; i < numSamples; ++i) {
        inArray[0] = inData[i];
        inArray[1] = param;
        outData[i] = model_cond1.forward(inArray) + inData[i];
    }
}

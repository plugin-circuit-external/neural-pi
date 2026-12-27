// What the editor (ui.wasm) tells the plugin (module.wasm) beside parameters, as frames of the kit's protocol. The user's files come
// back with the state.
#pragma once

#include <wclap_juce/protocol.h>

namespace neural_pi_sync
{
enum Type : std::uint8_t
{
    kImport = juce::webclap::protocol::firstPluginType, // a tone or impulse response as in a state
    kRemove                                             // 1 byte, whether it is an impulse response, and the name
};
} // namespace neural_pi_sync

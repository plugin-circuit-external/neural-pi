# NeuralPi

A WCLAP port of [NeuralPi](https://github.com/GuitarML/NeuralPi) by GuitarML (GPL-3.0, version 1.3.0). It is not an official build.

Build: `scripts/build-port.sh ../neural-pi` in `circuit-forge`, after `git submodule update --init modules/{RTNeural,json}` and the same for
`modules/xsimd` in `modules/RTNeural`.

## Without the remote control

The original can also turn the knobs of a second NeuralPi on a Raspberry Pi over the network (OSC). A page can't open such connections:
that part is left out, with its three lines at the bottom of the editor.

## Tones and impulse responses

Import Tone takes LSTM networks of size 20, as a snapshot or with the gain as an input: then the Gain knob is red. Import IR takes sound files,
of which the convolution uses the first 1024 samples. The original copies both into a folder of the user's and lists what it finds there. Here
the session keeps them, all that were imported, with everything they need. So the same place of the parameters Model and Ir is always the
same file, on every computer. The last item of each menu removes the chosen one, where the original asks to delete the file; without
an impulse response the cabinet is off. A second file of the same name gets a number, up to 500 of each kind are possible.

Sessions of the original open. They only have the parameters' values, so an imported tone has to be imported again and chosen.

## What works

Tried by script in the kit's test page: the knobs, the menus, importing good files (also with a capital extension, very long names and names
that no file system takes) and 27 that are no tone or sound file, or damaged ones: they change nothing. States with the editor open and
after reopening, with the audio running and suspended, and 396 damaged ones.

The sound was compared with the unchanged original, built natively with its own JUCE 6: 34 renders with its tones, a snapshot and three
impulse responses, all parameters moving, at 44.1 to 192 kHz with blocks of 1 to 1000 samples. These sources, also built natively, give the
same samples, apart from impulse responses that change again within 50 ms. `module.wasm` differs by rounding, and as much as the original from
itself when its input changes in the last bit: these networks feed their output back.

As the original, it runs the networks at the host's sample rate, though they are trained at 44.1 kHz: at other rates they sound different.

## What was changed

- The audio thread loads nothing. The original read and parsed the file there when the parameter Model or Ir changed.
- After an import, the new file is chosen, and the menu, the parameter and the sound agree. In the original they only did after a restart.
- The knobs follow the host. The Presence knob shows its own value in an opened editor, not that of Treble.
- A file that can't be used is refused. In the original it could crash the plugin.
- An input that isn't a number, or infinite, no longer silences the plugin for good: it counts as 0. Input is limited to +40 dBFS.
- `Eq4Band` is written anew. The original's is based on 4BandEQ by Michael Gruhn, whose terms are no free licence. The same three
  filters and gains, and the same samples.
- With `NEURALPI_HEADLESS` there is no editor: `module.wasm` plays, `ui.wasm` holds a second processor that is only edited and shown.

xsimd's SSE code runs on WebAssembly's 128 bit SIMD through Emscripten's headers.

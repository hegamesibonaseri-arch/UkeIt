# UkeIt Step 2 & Step 3 Drop-In Upgrades

## Step 2: DAW Lifecycle Compliance & State Safety
- Add dedicated `"ukeit_bypass"` (`AudioParameterBool`, default `false`) in `createParameterLayout()`.
- Override `getBypassParameter()` to return `apvts.getParameter("ukeit_bypass")` and `processBlockBypassed()` with a 10ms `hostBypassMix` fade.
- Stamp `stateVersion = 2` and `activeChordPadIndex` in `getStateInformation()` / `setStateInformation()`.
- Track `CC64` sustain pedal latching in `UkeItCookIslandsStrummer::handleIncomingMidi()`.

## Step 3: Acoustic Realism DSP Upgrades
- Add `UkeItAssets` (`juce_add_binary_data`) in `CMakeLists.txt` for `KoaConcert.wav`, `KukiTamanu8.wav`, and `ResonatorBanjo.wav`.
- Add pluck-position comb filtering (`pluckPos = 0.16f` upstroke, `0.28f` downstroke) in `UkuleleStringVoice::triggerPluck()`.
- Cascade a 1st-order `StringDispersionAllpass` (`coeff = 0.11f`) into the waveguide loop.
- Add bounded `150 Hz` high-passed sympathetic bridge coupling (`0.0018f` 4-string / `0.0030f` 8-string Tamanu).
- Add `MicroArticulationSynth` for chord-shift fret squeaks and Bubble mute thumps.
- Blend zero-latency `juce::dsp::Convolution` body IRs in parallel with `bodyResonance`.

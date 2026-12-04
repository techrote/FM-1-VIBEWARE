# Portable user preparations

Optional additive extension of the frozen six-file SYNTH112 bank (1dc9b49b1ad4f676f72ab6ec9394c1b6338b33c5). Capture all body controls, six pair weights, host gain and strike velocity as a versioned JSON document; copy to a local text file and paste to restore. Restore uses the existing preset reset/apply contract and clears held notes and pedal. No automatic storage, active-voice state, device telemetry, or transport mapping. Invalid imports leave the instrument unchanged. Use valid UTF-8 JSON without a BOM, at most 4096 encoded bytes (not characters). Version 1 and numeric controls accept bounded integral JSON numbers, including `1.0` and `1e0` where the value is in range. Booleans, nonintegral values, out-of-range values and non-JSON constants such as `NaN` or `Infinity` are refused. The native renderer canonicalizes accepted settings to decimal integers before generating its score.

From the live adapter directory, build the existing Body Lab and preset bank, then run:

```
python3 preset_bank/build_user.py 'Body Lab Preset Bank.html' 'Body Lab User Preparations.html'
node preset_bank/test_user.mjs 'Body Lab User Preparations.html'
```

The test executes actual UI handlers in a mocked DOM with real WASM worklet callbacks at 24 kHz. It compares a custom four-body preparation's rendered PCM before/after save and restore, including terminal silence and invalid-import nonmutation. An optional third argument to the test writes a native-verifier score, raw PCM and JSON witness at the supplied prefix. Native verifier takes that score, gain 1400 and partition 113. Actual browser and Windows execution remain unqualified; this extension is not a prerequisite of #153. No engine or worklet changes.

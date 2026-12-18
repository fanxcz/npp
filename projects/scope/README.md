# Scope 02

[Open Scope 02](https://fanxcz.github.io/npp/scope/) · [Virtual Lab](https://fanxcz.github.io/npp/lab/) · [Pult](https://fanxcz.github.io/pultesp32s3/simulator.html)

Two-channel digital waveform viewer and PWM generator by fanxcz. Open index.html alongside signal.js and scope.webp. No installation, network requests for data processing, or device access. The controls and display sit over a Blender-rendered front panel. Turn the knobs with a wheel or click, use the sliders for precise changes, and click the screen for a sample. Changing frequency or duty switches back to the generator.

- A Virtual Lab NDJSON capture uses integer microseconds and binary GPIO read/write events. Channel values before their first observation are unknown. Frequency is estimated from successive rising edges across the entire capture.
- A Pult V6 JSON capture contains up to 64 hexadecimal frames. Compare opcode and payload bytes by zero-based packet index. There is no clock in this format. Signed axes are shown as unsigned wire bytes.
- CSV contains all channel events grouped by channel. The scope simulates digital signals only. It has no analogue front-end model.

Run `node test.js` for generator, importer and validation tests. From the npp repository root, `blender -b --factory-startup -P projects/scope/models.py` reproduces the scope and SuperMini images using shared Lab primitives. Copy supermini.webp into Pult site/ before running its ci/build_sim.py.

# N++ Virtual Lab

[Open in English](https://fanxcz.github.io/npp/lab/?lang=en) · [Русский](README.ru.md) · [Blender scenes and offline kit](https://github.com/fanxcz/npp/releases/tag/lab-3d-1)

Open `native/virtual_lab.html` directly or use **Embedded → Virtual Lab** in
Studio. Keep the `lab` directory next to the HTML file. The language selector
remembers your preference. Changing languages reloads the saved circuit;
import transient HAL recordings again after switching.

1. Select the board. Matching pin names survive a board change. Undo restores
   the previous wiring. Check the linked manufacturer guide before physical use.
2. Click **Example** and toggle the button. Click a wire to disconnect it,
   then drag between contacts or click both ends. Drag a module by its header.
3. Select **Cooling** to drive a fan and LED bar from the ADC slider. Choose
   **I²C · Weather station** to connect two sensors and an OLED on shared SDA
   and SCL. Disconnect either display data wire to interrupt the readout.
4. Choose **Manual GPIO** and toggle the pins below the board. Choose a probe
   for the six-second chart. Save the circuit as JSON or open an older file.
5. Use **Inspect model** or ⊕ to rotate a Blender model by dragging and zoom
   with the mouse wheel. Arrow keys and +/− work too. Without WebGL 2 or gzip
   decoding, inspection shows a still render. Lab 18 keeps the original educational pin map and includes a 3D model.

[ESP32-S3 web panel](../esp_lab.html) · [Desktop app](../esp_lab.py) · [GPIO and boot controls](../ESP-Lab.md)

[Scope 02](https://fanxcz.github.io/npp/scope/) — Open GPIO NDJSON or a Pult JSON recording. HID traces use packet order because the export contains no timestamps.

[CoreForge](https://fanxcz.github.io/npp/coreforge/) · [Windows / Linux](https://fanxcz.github.io/npp/coreforge/CoreForge.zip) — run RV32IM code, inspect registers and send GPIO traces back to the workbench. The included teaching compiler supports a small N++ subset. ESP32-S3 binaries require Xtensa.

## Pult traces

Open the [virtual controller](https://fanxcz.github.io/pultesp32s3/simulator.html), press ← and look for `06 03 00 50 00 00 00 00`. Clear the log before recording a scenario. The JSON button exports the last 64 accepted packets in chronological order.

From the N++ root, put the exported file next to the README. With npp and a C compiler on PATH and pultesp32s3 checked out alongside npp, run

```sh
python native/signal_lab.py npp ../pultesp32s3/firmware/native/main/controller.npp --trace pult-trace.json --json
```

Omit `--json` for the report viewer. This runs trusted controller code on the host. Packet order is preserved, timing is not recorded.

## Playback

With Clang installed, run a trusted program on the host from the project root:

```sh
build/npp embedded simulate --source native/simulate_demo.npp --steps 100 > demo.ndjson
```

Connect an LED to GPIO 4 and GND, then load the NDJSON on the workbench.
The signal analyzer is a separate GPIO 13/14 teaching example.

## Scope and assets

The 15 Blender boards are stylized models, not dimensioned CAD replicas.
Ten header layouts use Espressif guide tables, including the P4 J1 connector
unfolded into two rows. Other layouts are educational adapters. The N++ native
compiler profiles remain ESP32, S2, S3, C3 and C6. Board selection does not
add compiler targets. This is a behavioral simulation: generic sensors use
sliders or switches, I²C uses pin matching rather than transactions, and the
buzzer is visual. No CPU emulation, power calculations or hardware access.

To regenerate the illustrations and 3D meshes from the repository root:

```sh
export LAB_BLEND="$PWD/build/lab-scenes"
blender -b --factory-startup -P native/lab/blender/render.py
blender -b --factory-startup -P native/lab/blender/geometry.py
```

The first script writes editable scenes and WebP images. The second exports
compressed geometry loaded on demand, including when opened offline.

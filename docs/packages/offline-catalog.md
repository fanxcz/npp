# Verified offline package catalog

N++ already has native local source vendoring. This tool extends it to ZIP-formatted
.nxpkg archives without introducing a second lockfile format. Requires Python 3.11+
and an installed N++ compiler.

From a package project, run npp pkg publish. Obtain the archive SHA-256 from a
trusted independent channel. From the consuming project:

```sh
npp pkg archive inspect library-1.0.0.nxpkg
npp pkg archive install library-1.0.0.nxpkg --sha256 TRUSTED_SHA256
npp pkg verify
```

Create a local catalog by collecting archives in one directory and run:

```sh
npp pkg archive index ./packages > ./packages/index.json
npp pkg archive get ./packages/index.json library 1.0.0 --project ./app
```

The index is a local trust input, not a signature. Review or authenticate it
before installation. The local `get` command uses exact versions only; no remote fetching, version-range solver,
publisher authentication or transitive dependency resolution. Installation verifies
the archive before extraction, bounds expanded size, rejects traversal and links,
then delegates manifest/lockfile updates to npp pkg add and runs npp pkg verify.
No package code is executed. A failing post-install verification is reported; it
does not automatically revert the native add operation. Keep projects under version control.

## HTTPS registry preview

Host the reviewed index.json and the .nxpkg archives side by side on any static HTTPS server. The client does not need a special server. Publish the exact SHA-256 of index.json through an independently trusted channel. Example commands (replace URL and digest):

```sh
npp pkg archive search https://packages.example.org/index.json demo --index-sha256 TRUSTED_INDEX_SHA256
npp pkg archive fetch https://packages.example.org/index.json demo 1.0.0 --index-sha256 TRUSTED_INDEX_SHA256
```

The index digest is required for every network operation; the package digest and identity are checked again before installation. HTTPS certificate verification is enabled, redirects are refused, downloads are bounded, and archive URLs must be plain filenames on the same origin. There is no official hosted N++ registry, publisher login, signing service or automatic dependency solver yet. The user must review source code before compiling it.

## Visual builder project export

The Studio GPIO builder can export a new ESP32-S3 project with N++ source, CMake files, build script and editable JSON program. The JSON model supports up to eight distinct GPIOs, 32 write/delay steps and 100 repetitions; the GUI currently edits a single pin. Example: `python native/firmware_project.py native/gpio-project-example.json ./gpio_demo --name gpio_demo`. The example uses GPIO 13 with 50 ms high and 950 ms low. Export never writes an existing project or flashes hardware. The generated project uses ESP-IDF and the existing SDK adapters; verify the physical pinout before use.

The Embedded menu also includes Firmware sequence designer: a multi-pin editor with add/remove/reorder operations, one-cycle timing diagrams, editable JSON save/open and project export. It does not yet support arbitrary graph nodes, wiring simulation or analog devices.

## Example registry artifact

The package-registry example contains a pure N++ library and a consumer application. Build the static catalog with `python examples/package-registry/build_catalog.py --compiler build/npp --output registry-demo`. The script publishes the library, constructs index.json and its SHA-256, installs it in a temporary consumer project, then checks and runs the consumer. CI uploads the resulting archive and index as NppRegistry-demo. No public hosting is enabled by this example.

## Graph editor and Packages menu

Studio now has an experimental Firmware graph editor under Embedded. Drag Start, End, GPIO write, delay and digital-input branch blocks, connect their output ports, preview N++ and simulate chosen virtual input levels. Every reachable branch must terminate, the graph has at most 32 nodes and the repetition count is bounded. Export produces a new ESP32-S3 project with graph.json. This is a control-flow editor, not an electrical circuit simulator. Analog sensors, displays, Wi-Fi/BLE graph blocks and changing inputs over time remain future work.

The Packages menu opens a dedicated manager for the current project. Enter a reviewed registry HTTPS URL and independently trusted index digest, search, select an exact version and confirm installation. Local archives require an independently trusted archive digest. List and Verify use native pkg commands. It does not publish to a registry, resolve version ranges or run package code automatically. The GUI is a development preview pending end-to-end testing.

## Virtual Lab

Open Embedded → Virtual Lab in Studio or open native/virtual_lab.html in a browser.
Keep the lab/ directory next to the HTML file.
Click two ports or drag a wire between a module and the Blender-rendered
board. The pads represent virtual GPIO numbers, not a physical pinout.
Try a button, threshold sensor, LED, relay or digital indicator. A signal
needs ground, plus 3V3 for modules with VCC. The default logic ORs the inputs;
manual mode toggles output pins individually. Save/load exports the wiring,
positions and input settings as JSON. Import HAL NDJSON to replay recorded pin
levels on GPIO 1–14. The separate signal analyzer has GPIO13/14 traces, ADC
and PWM scenarios and event export. This is a local behavioral model, not an
Xtensa CPU, electrical circuit or radio emulator.

The UI screenshot job captures actual Tk windows under Xvfb (GPIO builder, sequence editor, graph editor and package manager) and the tested browser lab. Download the NppPlatform-UI-screenshots artifact after a successful run. No physical device or live registry is simulated as connected.

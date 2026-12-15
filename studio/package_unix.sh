#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
dest=$(mktemp -d)
trap 'rm -rf "$dest"' EXIT
base="NppStudio-preview-$(uname -s)-$(uname -m)"
pkg="$dest/$base"
mkdir -p "$pkg/bin" "$pkg/share/npp" "$pkg/examples"
cp build/npp "$pkg/bin/"
cp studio/studio*.py LICENSE "$pkg/"
python3 -m pip install --target "$pkg/vendor" --no-deps pyserial==3.5
cp -R native "$pkg/"
rm -rf "$pkg/native/build"
cp -R src/runtime stdlib "$pkg/share/npp/"
cp -R examples/templates "$pkg/share/npp/project-templates"
cp -R examples/esp32 examples/esp32-usb examples/esp32-http examples/esp32-ble "$pkg/examples/"
cp studio/README.md "$pkg/"
find "$pkg" -name __pycache__ -type d -prune -exec rm -r {} +
printf '%s\n' '#!/bin/sh' 'cd "$(dirname "$0")" || exit 1' 'exec python3 studio.py "$@"' > "$pkg/START.sh"
chmod +x "$pkg/START.sh"
python3 studio/test_lsp_live.py "$pkg/bin/npp"
python3 "$pkg/native/test_native.py" "$pkg/bin/npp"
PYTHONPATH="$pkg/vendor" python3 studio/test_serial.py
python3 studio/test_packaged_sdk.py "$pkg"
if [ "$(uname -s)" = Linux ]; then
    xvfb-run -a "$pkg/START.sh" --smoke
fi
tar -C "$dest" -czf "$base.tar.gz" "$base"

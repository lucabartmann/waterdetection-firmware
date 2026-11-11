#!/usr/bin/env bash
# Assembles the web-installer site into ./site from an already built atom-release environment.
#
#   scripts/build-site.sh <version>
#
# Output: site/{index.html,manifest.json,firmware.bin,SHA256SUMS,vendor/...}
# Used by the release workflow and runnable locally to check the page before tagging.
set -euo pipefail

VERSION="${1:?usage: build-site.sh <version>}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/.pio/build/atom-release"
SITE="$ROOT/site"

# Pinned and verified: the installer page runs with access to the user's serial port, so the
# third-party code it loads must be exactly the audited package.
EWT_VERSION="10.4.0"
EWT_INTEGRITY="sha512-3pwkeFFm5Fj7UQo8SJNYK5RXrtNCpq6X9QoI6bMT4GBZWgrJqjn0YvM9ihG74BtMoSFYXfmDtkehuxe50PTMPQ=="

ESPTOOL="${ESPTOOL:-$HOME/.platformio/packages/tool-esptool/esptool}"
BOOT_APP0="${BOOT_APP0:-$HOME/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin}"

for f in bootloader.bin partitions.bin firmware.bin; do
  [ -f "$BUILD/$f" ] || { echo "missing $BUILD/$f: run 'pio run -e atom-release' first" >&2; exit 1; }
done
[ -x "$ESPTOOL" ] || { echo "esptool not found at $ESPTOOL" >&2; exit 1; }
[ -f "$BOOT_APP0" ] || { echo "boot_app0.bin not found at $BOOT_APP0" >&2; exit 1; }

rm -rf "$SITE"
mkdir -p "$SITE/vendor"

# One merged image flashed at offset 0, so the manifest stays trivial and a partial flash is impossible.
"$ESPTOOL" --chip esp32 merge-bin -o "$SITE/firmware.bin" \
  --flash-mode dio --flash-freq 40m --flash-size 4MB \
  0x1000 "$BUILD/bootloader.bin" \
  0x8000 "$BUILD/partitions.bin" \
  0xe000 "$BOOT_APP0" \
  0x10000 "$BUILD/firmware.bin"

sed "s/__VERSION__/${VERSION}/g" "$ROOT/docs/web/manifest.template.json" > "$SITE/manifest.json"
sed "s/__VERSION__/${VERSION}/g" "$ROOT/docs/web/index.html" > "$SITE/index.html"

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
(cd "$WORK" && npm pack "esp-web-tools@${EWT_VERSION}" --silent >/dev/null)
ACTUAL="sha512-$(openssl dgst -sha512 -binary "$WORK/esp-web-tools-${EWT_VERSION}.tgz" | openssl base64 -A)"
if [ "$ACTUAL" != "$EWT_INTEGRITY" ]; then
  echo "esp-web-tools integrity mismatch" >&2
  echo "  expected $EWT_INTEGRITY" >&2
  echo "  actual   $ACTUAL" >&2
  exit 1
fi
tar -xzf "$WORK/esp-web-tools-${EWT_VERSION}.tgz" -C "$WORK"
cp -R "$WORK/package/dist/web/." "$SITE/vendor/"
cp "$WORK/package/LICENSE" "$SITE/vendor/LICENSE-esp-web-tools"

(cd "$SITE" && shasum -a 256 firmware.bin manifest.json index.html > SHA256SUMS)
echo "site built in $SITE (version $VERSION)"
cat "$SITE/SHA256SUMS"

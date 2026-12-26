#!/bin/sh
# Puts the installation page together, see .github/workflows/pages.yml.
#   web/build.sh <version> <folder with the four .bin files> <new folder for the site>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
version=$1 bins=$2 site=$3
TOOLS=esp-web-tools-10.5.2.tgz
TOOLS_SHA512=8b9aac1efd5b9eb6fff6098a10deea21a0d330e332e8e72dae01555d2b6b536b3bf5ead8d99ec82b276f78d9347838504daadfc32478797b29394205ea461ac2

mkdir "$site" "$site/firmware"
cp "$here/index.html" "$here/../docs/hero.png" "$site/"
for name in bootloader partitions boot_app0 firmware; do cp "$bins/$name.bin" "$site/firmware/"; done
# The settings are at 0x9000, so four parts and not one image: that would wipe them.
[ "$(wc -c < "$bins/bootloader.bin")" -le $((0x8000)) ] && [ "$(wc -c < "$bins/partitions.bin")" -le $((0x1000)) ]
[ "$(wc -c < "$bins/boot_app0.bin")" -eq $((0x2000)) ]
cat > "$site/manifest.json" << END
{
  "name": "T5 E-Paper Desk Organizer",
  "version": "$version",
  "new_install_prompt_erase": true,
  "new_install_improv_wait_time": 0,
  "builds": [{
    "chipFamily": "ESP32-S3",
    "parts": [
      {"path": "firmware/bootloader.bin", "offset": 0},
      {"path": "firmware/partitions.bin", "offset": 32768},
      {"path": "firmware/boot_app0.bin", "offset": 57344},
      {"path": "firmware/firmware.bin", "offset": 65536}
    ]
  }]
}
END
# A copy of our own: whoever could change the file elsewhere could install anything.
curl -fsSL "https://registry.npmjs.org/esp-web-tools/-/$TOOLS" -o "$site/$TOOLS"
echo "$TOOLS_SHA512  $site/$TOOLS" | sha512sum -c -
tar -xzf "$site/$TOOLS" -C "$site"
mv "$site/package/dist/web" "$site/esp-web-tools"
mv "$site/package/LICENSE" "$site/esp-web-tools/"
rm -r "${site:?}/package" "${site:?}/$TOOLS"

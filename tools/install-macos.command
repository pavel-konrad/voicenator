#!/bin/bash
# Installs Voicenator for the current user: copies the plugins next to this script into the system plugin
# folders (making them if they are missing) and clears the download quarantine, so macOS does not block them.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
vst3="$HOME/Library/Audio/Plug-Ins/VST3"
au="$HOME/Library/Audio/Plug-Ins/Components"

mkdir -p "$vst3" "$au"
rm -rf "$vst3/Voicenator.vst3" "$au/Voicenator.component"
cp -R "$here/Voicenator.vst3" "$vst3/"
cp -R "$here/Voicenator.component" "$au/"
xattr -dr com.apple.quarantine "$vst3/Voicenator.vst3" "$au/Voicenator.component" 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true   # Logic and GarageBand see the new AU without a restart

echo
echo "Voicenator installed:"
echo "  $vst3/Voicenator.vst3"
echo "  $au/Voicenator.component"
echo
echo "Restart your DAW. Ableton Live: Settings > Plug-Ins > Use VST3 Plug-In System Folders: On, Rescan."

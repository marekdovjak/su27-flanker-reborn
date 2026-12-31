#!/bin/sh
# Puts Su-27 Flanker Reborn into your desktop's menu of applications, with its
# icon. Run it again when you move this folder; "./add-to-menu.sh --remove"
# takes it out. It writes one file:
#   ~/.local/share/applications/su27-flanker-reborn.desktop
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
entries="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
entry="$entries/su27-flanker-reborn.desktop"
if [ "${1:-}" = --remove ]; then
    rm -f "$entry"
    echo "Removed: $entry"
    exit 0
fi
# A path within the entry's quotes: these characters mean something there.
program="$(printf '%s' "$here/su27-flanker-reborn" | sed 's/[\\"`$]/\\\\&/g; s/%/%%/g')"
mkdir -p "$entries"
cat > "$entry" <<ENTRY
[Desktop Entry]
Type=Application
Name=Su-27 Flanker Reborn
Comment=The flight simulator Su-27 Flanker, written anew
Exec="$program"
Icon=$here/icon.png
Terminal=false
Categories=Game;Simulation;
StartupWMClass=su27-flanker-reborn
ENTRY
echo "Added to the menu: $entry"

#!/usr/bin/env bash
# Hava Monitörü - Linux kaldırma
# Kullanım:  bash kaldir.sh   (ayarları da silmek için: bash kaldir.sh --ayarlar)
VERI="${XDG_DATA_HOME:-$HOME/.local/share}"
pkill -f "hava-monitor/hava-monitor.py" 2>/dev/null || true
rm -f "$HOME/.local/bin/hava-monitor" \
      "$VERI/applications/hava-monitor.desktop" \
      "$VERI/icons/hicolor/scalable/apps/hava-monitor.svg"
rm -rf "$VERI/hava-monitor"
if [ "$1" = "--ayarlar" ]; then
  rm -rf "${XDG_CONFIG_HOME:-$HOME/.config}/hava-monitor"
fi
update-desktop-database "$VERI/applications" >/dev/null 2>&1 || true
echo "Hava Monitörü kaldırıldı."

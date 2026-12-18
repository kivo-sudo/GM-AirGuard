#!/usr/bin/env bash
# GM AirGuard - Linux kurulumu (yönetici izni gerekmez)
# Kullanım:  bash kur.sh
set -e
KAYNAK="$(cd "$(dirname "$0")" && pwd)"
VERI="${XDG_DATA_HOME:-$HOME/.local/share}"
HEDEF="$VERI/hava-monitor"
BIN="$HOME/.local/bin"
APPS="$VERI/applications"
IKONLAR="$VERI/icons/hicolor/scalable/apps"

if ! command -v python3 >/dev/null 2>&1; then
  echo "Python 3 bulunamadı. Önce kurun:  sudo apt install python3   (Fedora: sudo dnf install python3)"
  exit 1
fi

mkdir -p "$HEDEF" "$BIN" "$APPS" "$IKONLAR"
install -m 755 "$KAYNAK/hava-monitor.py" "$HEDEF/hava-monitor.py"
install -m 755 "$KAYNAK/kaldir.sh" "$HEDEF/kaldir.sh"
install -m 644 "$KAYNAK/hava-monitor.svg" "$IKONLAR/hava-monitor.svg"
# Montserrat yazı tipi ve buton sesleri programın yanına
rm -rf "$HEDEF/fonts" "$HEDEF/sesler"
[ -d "$KAYNAK/fonts" ] && cp -r "$KAYNAK/fonts" "$HEDEF/fonts"
[ -d "$KAYNAK/sesler" ] && cp -r "$KAYNAK/sesler" "$HEDEF/sesler"

cat > "$BIN/hava-monitor" <<EOF
#!/bin/sh
exec python3 "$HEDEF/hava-monitor.py" "\$@"
EOF
chmod 755 "$BIN/hava-monitor"

cat > "$APPS/hava-monitor.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=GM AirGuard
GenericName=Hava kalitesi izleme
Comment=Hava kalitesi cihazını izler, tehlikede uyarır
Exec="$BIN/hava-monitor"
Icon=hava-monitor
Terminal=false
Categories=Utility;Monitor;
Keywords=hava;gaz;sensör;esp32;air;quality;gas;
EOF
chmod 644 "$APPS/hava-monitor.desktop"
update-desktop-database "$APPS" >/dev/null 2>&1 || true
gtk-update-icon-cache "$VERI/icons/hicolor" >/dev/null 2>&1 || true

echo ""
echo "GM AirGuard kuruldu."
echo "  Açmak için: uygulama menüsünde 'GM AirGuard' veya terminalde: hava-monitor"
echo "  Kaldırmak için: bash \"$HEDEF/kaldir.sh\""
if ! command -v notify-send >/dev/null 2>&1; then
  echo ""
  echo "İpucu: tehlike bildirimlerinin masaüstünde görünmesi için:  sudo apt install libnotify-bin"
fi
case ":$PATH:" in
  *":$BIN:"*) ;;
  *) echo ""; echo "Not: $BIN PATH içinde değil. Uygulamayı menüden açabilirsiniz; terminal komutu bir sonraki oturumda çalışabilir." ;;
esac

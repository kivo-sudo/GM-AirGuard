#!/usr/bin/env bash
# GM AirGuard Linux paketleme betiği:
#   1) ../0_Linux_Indir/HavaMonitor-Linux.tar.gz   (tüm mimariler)
#   2) ../0_Linux_Indir/HavaMonitor-Linux.AppImage (x86_64 taşınabilir tek dosya)
# Gerekenler: python3, tar, mksquashfs, appimagetool (APPIMAGETOOL veya PATH içinde)
set -e

HERE="$(cd "$(dirname "$0")" && pwd)"
INDIR="$(cd "$HERE/.." && pwd)/0_Linux_Indir"
mkdir -p "$INDIR"

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

# Sürümü doğrudan hava-monitor.py içinden oku
SURUM="$(python3 -c '
import re, sys
t = open(sys.argv[1], encoding="utf-8").read()
m = re.search(r"^SURUM\s*=\s*\"([^\"]+)\"", t, re.M)
print(m.group(1) if m else "1.7.0")
' "$HERE/hava-monitor.py")"

# 1) tar.gz paketi (build.ps1 ile birebir aynı yapı, LF satır sonları)
STAGE="$TMP/tar_stage/hava-monitor"
mkdir -p "$STAGE"
python3 - "$HERE" "$STAGE" <<'PY'
import os, sys
src_dir, dst_dir = sys.argv[1], sys.argv[2]
for name in ("hava-monitor.py", "kur.sh", "kaldir.sh", "hava-monitor.svg", "BENIOKU.txt"):
    data = open(os.path.join(src_dir, name), "rb").read().replace(b"\r\n", b"\n")
    out = os.path.join(dst_dir, name)
    with open(out, "wb") as f:
        f.write(data)
    os.chmod(out, 0o755 if name.endswith((".py", ".sh")) else 0o644)
# Montserrat ve buton sesleri (sesler/ yoksa uygulama sessiz çalışır)
import glob, shutil
os.makedirs(os.path.join(dst_dir, "fonts"), exist_ok=True)
for f in glob.glob(os.path.join(src_dir, "fonts", "*")):
    shutil.copy(f, os.path.join(dst_dir, "fonts"))
wav = glob.glob(os.path.join(src_dir, "..", "sesler", "*.wav"))
if wav:
    os.makedirs(os.path.join(dst_dir, "sesler"), exist_ok=True)
    for f in wav:
        shutil.copy(f, os.path.join(dst_dir, "sesler"))
PY
OUT_TAR="$INDIR/HavaMonitor-Linux.tar.gz"
tar -czf "$OUT_TAR" -C "$TMP/tar_stage" "hava-monitor"

# 2) AppImage (AppDir hazırla ve appimagetool ile paketle)
APPDIR="$TMP/HavaMonitor.AppDir"
mkdir -p "$APPDIR/usr/bin" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/256x256/apps" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps"

install -m 755 "$STAGE/hava-monitor.py" "$APPDIR/usr/bin/hava-monitor.py"
cp -r "$STAGE/fonts" "$APPDIR/usr/bin/fonts"
[ -d "$STAGE/sesler" ] && cp -r "$STAGE/sesler" "$APPDIR/usr/bin/sesler"
install -m 644 "$STAGE/hava-monitor.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/hava-monitor.svg"

# SVG içindeki gömülü 256x256 PNG verisini çıkar (AppImage simgesi + .DirIcon için)
python3 - "$STAGE/hava-monitor.svg" "$APPDIR" <<'PY'
import base64, os, re, shutil, sys
svg_path, appdir = sys.argv[1], sys.argv[2]
txt = open(svg_path, encoding="utf-8").read()
m = re.search(r'data:image/png;base64,([A-Za-z0-9+/=\s]+)', txt)
if not m:
    raise SystemExit("hava-monitor.svg içinde gömülü PNG bulunamadı")
png = base64.b64decode(re.sub(r"\s+", "", m.group(1)))
p1 = os.path.join(appdir, "hava-monitor.png")
open(p1, "wb").write(png)
shutil.copyfile(p1, os.path.join(appdir, ".DirIcon"))
shutil.copyfile(p1, os.path.join(appdir, "usr/share/icons/hicolor/256x256/apps/hava-monitor.png"))
PY

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
HERE="$(cd "$(dirname "$0")" && pwd)"
if ! command -v python3 >/dev/null 2>&1; then
  MSG="GM AirGuard için Python 3 gerekiyor (ör. sudo apt install python3)."
  echo "$MSG" >&2
  command -v notify-send >/dev/null 2>&1 && notify-send -a "GM AirGuard" -u critical "Python 3 eksik" "$MSG" || true
  exit 1
fi
exec python3 "$HERE/usr/bin/hava-monitor.py" "$@"
EOF
chmod 755 "$APPDIR/AppRun"

cat > "$APPDIR/hava-monitor.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=GM AirGuard
GenericName=Hava kalitesi izleme
Comment=Hava kalitesi cihazını izler, tehlikede uyarır
Exec=hava-monitor
Icon=hava-monitor
Terminal=false
Categories=Utility;Monitor;
Keywords=hava;gaz;sensör;esp32;air;quality;gas;
X-AppImage-Version=$SURUM
EOF
chmod 644 "$APPDIR/hava-monitor.desktop"
cp "$APPDIR/hava-monitor.desktop" "$APPDIR/usr/share/applications/hava-monitor.desktop"

TOOL="${APPIMAGETOOL:-$(command -v appimagetool || true)}"
if [ -z "$TOOL" ]; then
  echo "Hata: appimagetool bulunamadı. PATH içine ekleyin veya APPIMAGETOOL=/yol/appimagetool-x86_64.AppImage ile çalıştırın." >&2
  exit 1
fi

OUT_APP="$INDIR/HavaMonitor-Linux.AppImage"
rm -f "$OUT_APP"
case "$TOOL" in
  *.AppImage)
    ARCH=x86_64 "$TOOL" --appimage-extract-and-run --no-appstream "$APPDIR" "$OUT_APP"
    ;;
  *)
    ARCH=x86_64 "$TOOL" --no-appstream "$APPDIR" "$OUT_APP" || \
      ARCH=x86_64 "$TOOL" --appimage-extract-and-run --no-appstream "$APPDIR" "$OUT_APP"
    ;;
esac
chmod 755 "$OUT_APP"

ls -lh "$OUT_TAR" "$OUT_APP"

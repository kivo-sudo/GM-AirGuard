#!/bin/sh
# GM AirGuard - tek komutla Linux kurulumu (yönetici izni gerekmez)
#   curl -fsSL https://hava-monitor.web.app/kur.sh | sh
#   (curl yoksa)  wget -qO- https://hava-monitor.web.app/kur.sh | sh
set -e
KAYNAK="${GM_AIRGUARD_KAYNAK:-https://hava-monitor.web.app/linux}"
GECICI="$(mktemp -d)"
trap 'rm -rf "$GECICI"' EXIT

echo ""
echo "GM AirGuard indiriliyor..."
HATA=""
if command -v curl >/dev/null 2>&1; then
  curl -fsSL "$KAYNAK" -o "$GECICI/paket.tar.gz" || HATA=1
elif command -v wget >/dev/null 2>&1; then
  wget -qO "$GECICI/paket.tar.gz" "$KAYNAK" || HATA=1
else
  echo "curl veya wget bulunamadı. Önce kurun:  sudo apt install curl"
  exit 1
fi
if [ -n "$HATA" ] || ! tar -xzf "$GECICI/paket.tar.gz" -C "$GECICI" 2>/dev/null || [ ! -f "$GECICI/hava-monitor/kur.sh" ]; then
  echo "İndirilemedi. İnternet bağlantınızı kontrol edin ya da https://hava-monitor.web.app/indir adresinden indirin."
  exit 1
fi
if ! command -v bash >/dev/null 2>&1; then
  echo "bash bulunamadı. Önce kurun:  sudo apt install bash"
  exit 1
fi

echo "Kuruluyor..."
bash "$GECICI/hava-monitor/kur.sh"

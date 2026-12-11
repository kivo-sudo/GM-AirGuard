# GM AirGuard - tek komutla Windows kurulumu
# Komut istemi (cmd) veya PowerShell:
#   powershell -c "irm https://hava-monitor.web.app/kur.ps1 | iex"
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    # Eski Windows'larda HTTPS için TLS 1.2'yi aç
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor 3072

    $kaynak = 'https://hava-monitor.web.app/exe'
    if ($env:GM_AIRGUARD_KAYNAK) { $kaynak = $env:GM_AIRGUARD_KAYNAK }
    $hedef = Join-Path $env:TEMP 'GM-AirGuard-Kurulum.exe'

    Write-Host ''
    Write-Host 'GM AirGuard indiriliyor...' -ForegroundColor Cyan
    try {
        Invoke-WebRequest -Uri $kaynak -OutFile $hedef -UseBasicParsing
    } catch {
        Write-Host ('Indirilemedi: ' + $_.Exception.Message) -ForegroundColor Red
        Write-Host 'Internet baglantinizi kontrol edin ya da https://hava-monitor.web.app/indir adresinden indirin.'
        return
    }

    # İnen dosya gerçekten bir Windows programı mı (MZ imzası)?
    $bas = New-Object byte[] 2
    $fs = [IO.File]::OpenRead($hedef); [void]$fs.Read($bas, 0, 2); $fs.Close()
    if ($bas[0] -ne 0x4D -or $bas[1] -ne 0x5A) {
        Remove-Item $hedef -Force -ErrorAction SilentlyContinue
        Write-Host 'Indirilen dosya bozuk. https://hava-monitor.web.app/indir adresinden indirin.' -ForegroundColor Red
        return
    }

    Write-Host 'Kuruluyor...' -ForegroundColor Cyan
    $p = Start-Process -FilePath $hedef -ArgumentList '/sessiz' -Wait -PassThru
    Remove-Item $hedef -Force -ErrorAction SilentlyContinue
    if ($p.ExitCode -ne 0) {
        Write-Host ('Kurulum tamamlanamadi (kod ' + $p.ExitCode + ').') -ForegroundColor Red
        return
    }

    Write-Host 'GM AirGuard kuruldu. Masaustunde ve Baslat menusunde kisayolu var.' -ForegroundColor Green
    $exe = Join-Path $env:LOCALAPPDATA 'Programs\Hava Monitoru\HavaMonitor.exe'
    if (Test-Path $exe) { Start-Process -FilePath $exe }
}

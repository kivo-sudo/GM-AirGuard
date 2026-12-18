# Hava Monitörü Android APK derleme betiği (Gradle'sız: aapt2 + javac + d8 + apksigner)
# Gerekli: C:\Users\<kullanıcı>\android-build altında JDK 17 ve Android SDK (build-tools 34, android-34)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$tools = Join-Path $env:USERPROFILE 'android-build'
$env:JAVA_HOME = (Get-ChildItem "$tools\jdk" -Directory | Select-Object -First 1).FullName
$env:Path = "$env:JAVA_HOME\bin;$env:Path"
$bt = "$tools\sdk\build-tools\34.0.0"
$jar = "$tools\sdk\platforms\android-34\android.jar"
$out = Join-Path (Split-Path -Parent $here) '0_Android_Indir'
$b = Join-Path $here 'build'
$versionCode = 6; $versionName = '1.8.0'

function Invoke-Tool { param($exe) $a = $args; & $exe @a; if ($LASTEXITCODE -ne 0) { throw "$exe başarısız ($LASTEXITCODE)" } }

if (Test-Path $b) { Remove-Item -Recurse -Force $b }
New-Item -ItemType Directory -Force $b, "$b\gen", "$b\obj", "$b\dex", $out | Out-Null

# 1) Kaynaklar (buton sesleri depo kökündeki sesler\ klasöründen eklenir; yoksa uygulama sessiz çalışır)
Copy-Item -Recurse "$here\assets" "$b\assets"
$sesler = Join-Path (Split-Path -Parent $here) 'sesler'
$wav = @(Get-ChildItem $sesler -Filter *.wav -ErrorAction SilentlyContinue)
if ($wav.Count) { New-Item -ItemType Directory -Force "$b\assets\sesler" | Out-Null; $wav | Copy-Item -Destination "$b\assets\sesler" }
Write-Host "Buton sesi: $($wav.Count) dosya"
Invoke-Tool "$bt\aapt2.exe" compile --dir "$here\res" -o "$b\res.zip"
# -0: sesler ve yazı tipi sıkıştırılmadan konur (SoundPool/openFd bunu ister)
Invoke-Tool "$bt\aapt2.exe" link -I $jar --manifest "$here\AndroidManifest.xml" -A "$b\assets" -0 wav -0 ttf `
    --java "$b\gen" --min-sdk-version 21 --target-sdk-version 34 `
    --version-code $versionCode --version-name $versionName -o "$b\base.apk" "$b\res.zip"

# 2) Java -> class -> dex
$src = @(Get-ChildItem "$here\src", "$b\gen" -Recurse -Filter *.java | ForEach-Object FullName)
Invoke-Tool javac -nowarn -encoding UTF-8 -source 8 -target 8 -classpath $jar -d "$b\obj" @src
$classes = @(Get-ChildItem "$b\obj" -Recurse -Filter *.class | ForEach-Object FullName)
Invoke-Tool "$bt\d8.bat" --release --lib $jar --min-api 21 --output "$b\dex" @classes

# 3) dex'i APK'ya ekle, hizala, imzala
Push-Location "$b\dex"; try { Invoke-Tool "$bt\aapt.exe" add "$b\base.apk" classes.dex | Out-Null } finally { Pop-Location }
Invoke-Tool "$bt\zipalign.exe" -f -p 4 "$b\base.apk" "$b\aligned.apk"

$ksDir = Join-Path $here 'keystore'; $ks = "$ksDir\hava.jks"; $pwFile = "$ksDir\sifre.txt"
if (-not (Test-Path $ks)) {
    New-Item -ItemType Directory -Force $ksDir | Out-Null
    $pw = -join ((48..57) + (65..90) + (97..122) | Get-Random -Count 24 | ForEach-Object { [char]$_ })
    Set-Content $pwFile $pw -Encoding ascii -NoNewline
    Invoke-Tool keytool -genkeypair -keystore $ks -storepass $pw -keypass $pw -alias hava `
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Hava Monitoru, O=Kivo, C=TR"
}
$pw = (Get-Content $pwFile -Raw).Trim()
Invoke-Tool "$bt\apksigner.bat" sign --ks $ks --ks-pass "pass:$pw" --ks-key-alias hava --out "$out\HavaMonitor-Android.apk" "$b\aligned.apk"
Invoke-Tool "$bt\apksigner.bat" verify "$out\HavaMonitor-Android.apk"
Remove-Item "$out\HavaMonitor-Android.apk.idsig" -ErrorAction SilentlyContinue
Get-Item "$out\HavaMonitor-Android.apk" | Select-Object FullName, Length

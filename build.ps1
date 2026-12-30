param(
    [switch]$Install,
    [string]$DeviceSerial = "",
    [string]$Keystore = ""
)

$ErrorActionPreference = "Stop"

$root = $PSScriptRoot
$sdk  = if ($env:ANDROID_SDK_ROOT) { $env:ANDROID_SDK_ROOT } elseif ($env:ANDROID_HOME) { $env:ANDROID_HOME } else { "" }
$ndk  = if ($env:ANDROID_NDK_HOME) { $env:ANDROID_NDK_HOME } elseif ($env:ANDROID_NDK_ROOT) { $env:ANDROID_NDK_ROOT } else { "" }

if (-not $sdk -or -not $ndk) {
    throw "Please set ANDROID_SDK_ROOT (or ANDROID_HOME) and ANDROID_NDK_HOME environment variables."
}

$buildTools = (Get-ChildItem "$sdk\build-tools" -Directory | Sort-Object Name | Select-Object -Last 1).FullName
$androidJar = "$sdk\platforms\android-34\android.jar"
if (-not (Test-Path $androidJar)) {
    $androidJar = (Get-ChildItem "$sdk\platforms\android-*\android.jar" | Sort-Object FullName | Select-Object -Last 1).FullName
}

$javac     = if ($env:JAVA_HOME) { "$env:JAVA_HOME\bin\javac.exe" } else { "javac" }
$keytool   = if ($env:JAVA_HOME) { "$env:JAVA_HOME\bin\keytool.exe" } else { "keytool" }
$aapt2     = "$buildTools\aapt2.exe"
$d8        = "$buildTools\d8.bat"
$zipalign  = "$buildTools\zipalign.exe"
$apksigner = "$buildTools\apksigner.bat"
$ndkBin    = "$ndk\toolchains\llvm\prebuilt\windows-x86_64\bin"
$clang64   = "$ndkBin\aarch64-linux-android28-clang++.cmd"
$readelf   = "$ndkBin\llvm-readelf.exe"

$outDir     = "$root\build"
$stubObjDir = "$outDir\stub_classes"
$objDir     = "$outDir\classes"
$dexDir     = "$outDir\dex"
$resDir     = "$outDir\res_compiled"
$lib64Dir   = "$outDir\lib\arm64-v8a"
$finalApk   = "$root\A8pp_MassiveRace.apk"

if (Test-Path $outDir) { Remove-Item -Recurse -Force $outDir }
New-Item -ItemType Directory -Force -Path $stubObjDir, $objDir, $dexDir, $resDir, $lib64Dir | Out-Null

Write-Host "[1/6] Compiling liba8pp_racetweaks.so (arm64-v8a)..."
$cxxFlags = @(
    "-O2", "-shared", "-fPIC", "-std=c++17",
    "-fno-exceptions", "-fno-rtti", "-nostdlib++",
    "-Wall", "-Wextra", "-Wno-unused-function",
    "-Wl,-z,max-page-size=16384",
    "-llog", "-ldl", "-lm"
)
& $clang64 @cxxFlags "$root\jni\a8pp_racetweaks.cpp" -o "$lib64Dir\liba8pp_racetweaks.so"
if ($LASTEXITCODE -ne 0) { throw "arm64-v8a compile failed" }

Write-Host "  Verifying DT_NEEDED..."
& $readelf -d "$lib64Dir\liba8pp_racetweaks.so" | Select-String "NEEDED"

Write-Host "[2/6] Compiling Java sources..."
$stubFiles = @(Get-ChildItem "$root\java\stubs" -Recurse -Filter "*.java" | Select-Object -ExpandProperty FullName)
& $javac -encoding UTF-8 -Xlint:-options --release 8 -cp $androidJar -d $stubObjDir $stubFiles
if ($LASTEXITCODE -ne 0) { throw "javac stubs failed" }

$srcFiles = @(Get-ChildItem "$root\java\src" -Recurse -Filter "*.java" | Select-Object -ExpandProperty FullName)
& $javac -encoding UTF-8 -Xlint:-options --release 8 -cp "$androidJar;$stubObjDir" -d $objDir $srcFiles
if ($LASTEXITCODE -ne 0) { throw "javac src failed" }

Write-Host "[3/6] Converting bytecode to classes.dex..."
$appJar   = "$outDir\app.jar"
$stubsJar = "$outDir\stubs.jar"
@'
import zipfile, os, sys
def pack_dir(src_dir, out_jar):
    with zipfile.ZipFile(out_jar, 'w', zipfile.ZIP_DEFLATED) as z:
        for r, _, files in os.walk(src_dir):
            for f in files:
                full = os.path.join(r, f)
                arc = os.path.relpath(full, src_dir).replace('\\', '/')
                z.write(full, arc)
pack_dir(sys.argv[1], sys.argv[2])
pack_dir(sys.argv[3], sys.argv[4])
'@ | python - $objDir $appJar $stubObjDir $stubsJar
& $d8 --min-api 21 --no-desugaring --lib $androidJar --classpath $stubsJar --output $dexDir $appJar
if ($LASTEXITCODE -ne 0) { throw "d8 failed" }

Write-Host "[4/6] Compiling resources & linking base APK..."
& $aapt2 compile --dir "$root\res" -o "$resDir\res.zip"
if ($LASTEXITCODE -ne 0) { throw "aapt2 compile failed" }

$baseApk = "$outDir\base.apk"
& $aapt2 link -I $androidJar --manifest "$root\AndroidManifest.xml" -A "$root\assets" -o $baseApk "$resDir\res.zip"
if ($LASTEXITCODE -ne 0) { throw "aapt2 link failed" }

Write-Host "[5/6] Packaging DEX & uncompressed arm64-v8a library..."
@'
import zipfile, shutil, sys
base_apk, out_apk, dex_path, lib64 = sys.argv[1:5]
shutil.copyfile(base_apk, out_apk)
with zipfile.ZipFile(out_apk, 'a') as z:
    z.write(dex_path, 'classes.dex', compress_type=zipfile.ZIP_DEFLATED)
    z.write(lib64, 'lib/arm64-v8a/liba8pp_racetweaks.so', compress_type=zipfile.ZIP_STORED)
'@ | python - $baseApk "$outDir\unaligned.apk" "$dexDir\classes.dex" "$lib64Dir\liba8pp_racetweaks.so"
if ($LASTEXITCODE -ne 0) { throw "python packaging failed" }

Write-Host "[6/6] Aligning & signing APK..."
& $zipalign -p -f 4 "$outDir\unaligned.apk" "$outDir\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "zipalign failed" }

$ksPath  = if ($Keystore) { $Keystore } elseif ($env:KEYSTORE_PATH) { $env:KEYSTORE_PATH } else { "$outDir\debug.keystore" }
$ksPass  = if ($env:KEYSTORE_PASS) { $env:KEYSTORE_PASS } else { "android" }
$keyPass = if ($env:KEY_PASS) { $env:KEY_PASS } else { "android" }
$alias   = if ($env:KEY_ALIAS) { $env:KEY_ALIAS } else { "androiddebugkey" }

if (-not (Test-Path $ksPath)) {
    & $keytool -genkeypair -v -keystore $ksPath -storepass $ksPass -keypass $keyPass `
        -alias $alias -keyalg RSA -keysize 2048 -validity 10000 `
        -dname "CN=Android Debug,O=Android,C=US"
}

if (Test-Path "$finalApk.idsig") { Remove-Item -Force "$finalApk.idsig" }
& $apksigner sign --ks $ksPath --ks-pass "pass:$ksPass" --key-pass "pass:$keyPass" --ks-key-alias $alias --out $finalApk "$outDir\aligned.apk"
if ($LASTEXITCODE -ne 0) { throw "apksigner failed" }
if (Test-Path "$finalApk.idsig") { Remove-Item -Force "$finalApk.idsig" }

Write-Host "BUILD SUCCESS: $finalApk"
Get-Item $finalApk | Select-Object FullName, Length

if ($Install) {
    $adbArgs = @()
    if ($DeviceSerial) { $adbArgs += @("-s", $DeviceSerial) }
    $adbArgs += @("install", "--no-incremental", "-r", "-d", $finalApk)
    & adb @adbArgs
}

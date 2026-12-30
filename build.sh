#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
NDK="${ANDROID_NDK_HOME:-${ANDROID_NDK_ROOT:-}}"

if [[ -z "$SDK" || -z "$NDK" ]]; then
  echo "Please set ANDROID_SDK_ROOT and ANDROID_NDK_HOME." >&2
  exit 1
fi

BUILD_TOOLS_DIR="$(ls -d "$SDK"/build-tools/34.* "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -n 1)"
ANDROID_JAR="$SDK/platforms/android-34/android.jar"
if [[ ! -f "$ANDROID_JAR" ]]; then
  ANDROID_JAR="$(ls "$SDK"/platforms/android-*/android.jar 2>/dev/null | sort -V | tail -n 1)"
fi

HOST_TAG="linux-x86_64"
if [[ "$(uname -s)" == "Darwin" ]]; then
  HOST_TAG="darwin-x86_64"
fi
NDK_BIN="$NDK/toolchains/llvm/prebuilt/$HOST_TAG/bin"
CLANG64="$NDK_BIN/aarch64-linux-android28-clang++"
READELF="$NDK_BIN/llvm-readelf"

OUT_DIR="$ROOT/build"
STUB_OBJ="$OUT_DIR/stub_classes"
APP_OBJ="$OUT_DIR/classes"
DEX_DIR="$OUT_DIR/dex"
RES_DIR="$OUT_DIR/res_compiled"
LIB64_DIR="$OUT_DIR/lib/arm64-v8a"
FINAL_APK="$ROOT/A8pp_MassiveRace.apk"

rm -rf "$OUT_DIR"
mkdir -p "$STUB_OBJ" "$APP_OBJ" "$DEX_DIR" "$RES_DIR" "$LIB64_DIR"

echo "[1/6] Compiling liba8pp_racetweaks.so (arm64-v8a)..."
"$CLANG64" -O2 -shared -fPIC -std=c++17 \
  -fno-exceptions -fno-rtti -nostdlib++ \
  -Wall -Wextra -Wno-unused-function \
  -Wl,-z,max-page-size=16384 \
  -llog -ldl -lm \
  "$ROOT/jni/a8pp_racetweaks.cpp" -o "$LIB64_DIR/liba8pp_racetweaks.so"

"$READELF" -d "$LIB64_DIR/liba8pp_racetweaks.so" | grep NEEDED

echo "[2/6] Compiling Java sources..."
find "$ROOT/java/stubs" -name '*.java' > "$OUT_DIR/stubs.list"
javac -encoding UTF-8 -Xlint:-options --release 8 -cp "$ANDROID_JAR" -d "$STUB_OBJ" @"$OUT_DIR/stubs.list"

find "$ROOT/java/src" -name '*.java' > "$OUT_DIR/src.list"
javac -encoding UTF-8 -Xlint:-options --release 8 -cp "$ANDROID_JAR:$STUB_OBJ" -d "$APP_OBJ" @"$OUT_DIR/src.list"

echo "[3/6] Converting bytecode to classes.dex..."
python3 - "$APP_OBJ" "$OUT_DIR/app.jar" "$STUB_OBJ" "$OUT_DIR/stubs.jar" <<'PY'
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
PY

"$BUILD_TOOLS_DIR/d8" --min-api 21 --no-desugaring \
  --lib "$ANDROID_JAR" --classpath "$OUT_DIR/stubs.jar" \
  --output "$DEX_DIR" "$OUT_DIR/app.jar"

echo "[4/6] Compiling resources & linking base APK..."
"$BUILD_TOOLS_DIR/aapt2" compile --dir "$ROOT/res" -o "$RES_DIR/res.zip"
"$BUILD_TOOLS_DIR/aapt2" link -I "$ANDROID_JAR" \
  --manifest "$ROOT/AndroidManifest.xml" -A "$ROOT/assets" \
  -o "$OUT_DIR/base.apk" "$RES_DIR/res.zip"

echo "[5/6] Packaging DEX & uncompressed arm64-v8a library..."
python3 - "$OUT_DIR/base.apk" "$OUT_DIR/unaligned.apk" "$DEX_DIR/classes.dex" "$LIB64_DIR/liba8pp_racetweaks.so" <<'PY'
import zipfile, shutil, sys
base_apk, out_apk, dex_path, lib64 = sys.argv[1:5]
shutil.copyfile(base_apk, out_apk)
with zipfile.ZipFile(out_apk, 'a') as z:
    z.write(dex_path, 'classes.dex', compress_type=zipfile.ZIP_DEFLATED)
    z.write(lib64, 'lib/arm64-v8a/liba8pp_racetweaks.so', compress_type=zipfile.ZIP_STORED)
PY

echo "[6/6] Aligning & signing APK..."
"$BUILD_TOOLS_DIR/zipalign" -p -f 4 "$OUT_DIR/unaligned.apk" "$OUT_DIR/aligned.apk"

KEYSTORE="${KEYSTORE_PATH:-$OUT_DIR/debug.keystore}"
KS_PASS="${KEYSTORE_PASS:-android}"
KEY_PASS="${KEY_PASS:-android}"
KEY_ALIAS="${KEY_ALIAS:-androiddebugkey}"

if [[ ! -f "$KEYSTORE" ]]; then
  keytool -genkeypair -v -keystore "$KEYSTORE" -storepass "$KS_PASS" -keypass "$KEY_PASS" \
    -alias "$KEY_ALIAS" -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=Android Debug,O=Android,C=US"
fi

rm -f "$FINAL_APK.idsig"
"$BUILD_TOOLS_DIR/apksigner" sign --ks "$KEYSTORE" \
  --ks-pass "pass:$KS_PASS" --key-pass "pass:$KEY_PASS" --ks-key-alias "$KEY_ALIAS" \
  --out "$FINAL_APK" "$OUT_DIR/aligned.apk"
rm -f "$FINAL_APK.idsig"

echo "BUILD SUCCESS: $FINAL_APK"
ls -lh "$FINAL_APK"

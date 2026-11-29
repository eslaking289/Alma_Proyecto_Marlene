#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NATIVE_DIR="$ROOT_DIR/native"
PUBLIC_DIR="$ROOT_DIR/public"
WV2_DIR="$NATIVE_DIR/webview2"
WV2_PKG="$WV2_DIR/pkg"
SRC_HTML="$PUBLIC_DIR/assets/aistudio/Biorreactor_v8_4_Retro_6f6d3cea.html"

echo "==> [1/6] Checking Microsoft.Web.WebView2 SDK..."
if [ ! -f "$WV2_PKG/build/native/include/WebView2.h" ] || [ ! -f "$WV2_PKG/build/native/x64/WebView2Loader.dll" ]; then
  mkdir -p "$WV2_DIR"
  curl -sSL -o "$WV2_DIR/Microsoft.Web.WebView2.nupkg" "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2"
  unzip -q -o "$WV2_DIR/Microsoft.Web.WebView2.nupkg" -d "$WV2_PKG"
fi
cp -f "$WV2_PKG/build/native/x64/WebView2Loader.dll" "$NATIVE_DIR/WebView2Loader.dll"

echo "==> [2/6] Preparing standalone offline HTML..."
python3 - <<PY
from pathlib import Path
import re

src = Path("$SRC_HTML").read_text(encoding="utf-8")
# Remove external Google Fonts links so offline WebView2 / standalone HTML never stalls on DNS
offline = re.sub(r'<link rel="preconnect" href="https://fonts\\.googleapis\\.com"><link href="https://fonts\\.googleapis\\.com/[^"]+" rel="stylesheet">', '', src)

# Inject lightweight postMessage bridge for web host integration (no-op when standalone)
bridge = """<script>
window.addEventListener('message', function(ev) {
  var d = ev && ev.data;
  if (!d || typeof d !== 'object') return;
  if (d.type === 'biorreactor:setTab' && d.tab) {
    var btn = document.querySelector('.tab[data-tab="' + d.tab + '"]');
    if (btn) btn.click();
  } else if (d.type === 'biorreactor:setTheme' && d.theme) {
    document.body.dataset.theme = d.theme === 'light' ? 'light' : 'dark';
  }
});
document.addEventListener('click', function(ev) {
  var tabBtn = ev.target && ev.target.closest ? ev.target.closest('.tab[data-tab]') : null;
  if (tabBtn && window.parent && window.parent !== window) {
    window.parent.postMessage({type: 'biorreactor:tabChanged', tab: tabBtn.dataset.tab}, '*');
  }
});
</script></body>"""

Path("$NATIVE_DIR/app.html").write_text(offline, encoding="utf-8")
parts = offline.rsplit("</body>", 1)
assert len(parts) == 2, "Expected closing </body> tag"
Path("$PUBLIC_DIR/Biorreactor.html").write_text(bridge.join(parts), encoding="utf-8")
PY

echo "==> [3/6] Generating multi-resolution .ico and PWA PNG icons..."
if command -v rsvg-convert >/dev/null 2>&1; then
  rsvg-convert -w 512 -h 512 "$PUBLIC_DIR/icon.svg" -o "$NATIVE_DIR/icon-master.png"
else
  convert -size 512x512 xc:none \
    -fill "#1d1c19" -draw "roundrectangle 0,0 511,511 96,96" \
    -fill "#2b2924" -stroke "#f4ead3" -strokewidth 10 -draw "roundrectangle 24,24 487,487 76,76" \
    -fill "#1d1c19" -stroke "#f4ead3" -strokewidth 10 -draw "roundrectangle 218,68 294,112 8,8" \
    -fill "#f4ead3" -stroke none -draw "roundrectangle 132,114 380,136 6,6" \
    -fill "#1d1c19" -stroke "#f4ead3" -strokewidth 12 -draw "roundrectangle 148,136 364,406 14,14" \
    -fill "rgba(245,165,36,0.28)" -stroke none -draw "rectangle 158,208 354,398" \
    -fill none -stroke "#f5a524" -strokewidth 6 -draw "line 158,208 354,208" \
    -stroke "#f4ead3" -strokewidth 10 -draw "line 256,112 256,378" \
    -stroke "#f4ead3" -strokewidth 10 -draw "line 206,268 306,268 line 206,254 206,282 line 306,254 306,282" \
    -stroke "#f4ead3" -strokewidth 10 -draw "line 206,342 306,342 line 206,328 206,356 line 306,328 306,356" \
    -stroke "#6ec0d0" -strokewidth 11 -draw "line 180,232 332,232 line 180,256 332,256 line 180,280 332,280 line 180,304 332,304 line 180,328 332,328 line 180,352 332,352 line 180,376 332,376" \
    -stroke "#6ec0d0" -strokewidth 10 -draw "line 332,376 398,376 polyline 332,232 332,102 398,102" \
    -stroke "#f4ead3" -strokewidth 10 -draw "line 256,406 256,444" \
    -fill "#2b2924" -stroke "#f4ead3" -strokewidth 9 -draw "circle 256,446 256,460" \
    "$NATIVE_DIR/icon-master.png"
fi

for sz in 256 48 32 16; do
  convert "$NATIVE_DIR/icon-master.png" -resize "${sz}x${sz}" "$NATIVE_DIR/icon-${sz}.png"
done
icotool -c -o "$NATIVE_DIR/app.ico" \
  "$NATIVE_DIR/icon-256.png" \
  "$NATIVE_DIR/icon-48.png" \
  "$NATIVE_DIR/icon-32.png" \
  "$NATIVE_DIR/icon-16.png"
cp -f "$NATIVE_DIR/app.ico" "$PUBLIC_DIR/favicon.ico"

# PWA icons (192x192, 512x512, 180x180 apple-touch-icon, and 512x512 maskable with 12% safe padding)
convert "$NATIVE_DIR/icon-master.png" -background "#1d1c19" -flatten -resize 192x192 "$PUBLIC_DIR/pwa-192x192.png"
convert "$NATIVE_DIR/icon-master.png" -background "#1d1c19" -flatten -resize 512x512 "$PUBLIC_DIR/pwa-512x512.png"
convert "$NATIVE_DIR/icon-master.png" -background "#1d1c19" -flatten -resize 180x180 "$PUBLIC_DIR/apple-touch-icon.png"
convert "$NATIVE_DIR/icon-master.png" -background "#1d1c19" -flatten -resize 392x392 -gravity center -extent 512x512 "$PUBLIC_DIR/pwa-maskable-512x512.png"

echo "==> [4/6] Compiling Win32 resources (resource.rc)..."
x86_64-w64-mingw32-windres \
  --preprocessor=x86_64-w64-mingw32-gcc-win32 \
  --preprocessor-arg=-E \
  --preprocessor-arg=-xc \
  --preprocessor-arg=-DRC_INVOKED \
  -I "$NATIVE_DIR" \
  -i "$NATIVE_DIR/resource.rc" \
  -o "$NATIVE_DIR/resource.o" \
  -O coff

echo "==> [5/6] Cross-compiling Biorreactor.exe (Windows x64 GUI)..."
x86_64-w64-mingw32-gcc-win32 \
  -O2 -s -Wall -Wextra \
  -mwindows -municode \
  -I "$NATIVE_DIR" \
  -I "$WV2_PKG/build/native/include" \
  "$NATIVE_DIR/main.c" \
  "$NATIVE_DIR/resource.o" \
  -o "$PUBLIC_DIR/Biorreactor.exe" \
  -lole32 -luuid -lshell32 -lshlwapi -lgdi32 -luser32 -lkernel32 -ladvapi32

echo "==> [6/6] Packaging portable ZIP archive..."
TMP_ZIP_DIR="$(mktemp -d)"
cp -f "$PUBLIC_DIR/Biorreactor.exe" "$TMP_ZIP_DIR/Biorreactor.exe"
cp -f "$NATIVE_DIR/app.html" "$TMP_ZIP_DIR/Biorreactor.html"
cp -f "$ROOT_DIR/README.md" "$TMP_ZIP_DIR/README.md"
cat > "$TMP_ZIP_DIR/LEEME.txt" <<'EOF'
Biorreactor con serpentin helicoidal - Edicion Portatil Windows x64
==================================================================

1. Ejecuta "Biorreactor.exe" directamente (no requiere instalacion ni internet).
2. Usa Microsoft Edge WebView2 nativo de Windows 10/11 con fallback automatico
   a Microsoft Edge o Google Chrome en modo ventana dedicada.
3. Tambien puedes abrir "Biorreactor.html" directamente en cualquier navegador moderno.
EOF
rm -f "$PUBLIC_DIR/Biorreactor-Portable.zip"
(cd "$TMP_ZIP_DIR" && zip -q -9 "$PUBLIC_DIR/Biorreactor-Portable.zip" Biorreactor.exe Biorreactor.html README.md LEEME.txt)
rm -rf "$TMP_ZIP_DIR"

echo "Build complete:"
ls -lh "$PUBLIC_DIR/Biorreactor.exe" "$PUBLIC_DIR/Biorreactor-Portable.zip" "$PUBLIC_DIR/Biorreactor.html" "$NATIVE_DIR/app.ico"

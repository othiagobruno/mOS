#!/bin/bash
# mOS — abre um app de terceiros na VM do macOS e guarda o serial e uma captura de tela.
#   tools/abrir-app-vm.sh <id> "<Nome>.app" [segundos]
#   ex.: tools/abrir-app-vm.sh whatsapp WhatsApp.app 240
# <id> é o do MOS_APPS de tools/stage-apps-oficiais.sh (whatsapp, setapp, chatgpt...). Gera, em build/vm-<id>/:
#   apps.img (só esse app), mOS.img (a do build com um serviço que roda /usr/bin/open no app 20 s depois do boot),
#   serial.log e tela-<s>.ppm (screendump a cada 60 s e no fim). Não mexe em build/mOS.img nem em build/apps.img.
# Precisa do tools/build.sh (ou build-mac.sh) já rodado. MOS_VM_REFAZER_APPS=1 refaz o apps.img.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
ID=${1:?uso: abrir-app-vm.sh <id> <Nome.app> [segundos]}
APP=${2:?uso: abrir-app-vm.sh <id> <Nome.app> [segundos]}
SECS=${3:-240}
OUT=$ROOT/build
VM=$OUT/vm-$ID
if [ "$(uname -s)" = Darwin ]; then    # find -printf, cp -a... como no tools/build-mac.sh
    BREW=$(command -v brew >/dev/null 2>&1 && brew --prefix || echo /opt/homebrew)
    export PATH="$OUT/gnubin-mac:$BREW/opt/coreutils/libexec/gnubin:$BREW/opt/findutils/libexec/gnubin:$BREW/opt/gnu-sed/libexec/gnubin:$BREW/opt/gnu-tar/libexec/gnubin:$BREW/bin:$PATH"
fi
mkdir -p "$VM"
[ -f "$OUT/mOS.img" ] && [ -d "$OUT/esp/mOS" ] || { echo "abrir-app-vm: falta o build (build/mOS.img e build/esp)" >&2; exit 1; }

# ---- disco de apps só com este app (o build-apps-img.sh grava build/apps.img; aqui ele vai para o $VM)
if [ ! -f "$VM/apps.img" ] || [ -n "${MOS_VM_REFAZER_APPS:-}" ]; then
    rm -f "$OUT/apps.img.vm-salvo"
    [ -f "$OUT/apps.img" ] && mv "$OUT/apps.img" "$OUT/apps.img.vm-salvo"
    MOS_APPS="$ID" bash "$ROOT/tools/build-apps-img.sh" --out "$OUT"
    mv "$OUT/apps.img" "$VM/apps.img"
    [ -f "$OUT/apps.img.vm-salvo" ] && mv "$OUT/apps.img.vm-salvo" "$OUT/apps.img"
fi

# ---- imagem do sistema com o serviço que abre o app
ESP=$VM/esp
rm -rf "$ESP"
cp -a "$OUT/esp" "$ESP"
SVC=$ESP/mOS/Sistema/Biblioteca/LaunchDaemons
mkdir -p "$SVC"
printf 'Programa=/usr/bin/open\nArgumentos=/Volumes/MOS-APPS/Aplicativos/%s\nAtrasoMs=20000\n' "$APP" > "$SVC/com.mos.zz-abrir-app.servico"
# stdout/stderr dos programas na serial; MOS_VM_DIAG=1: também o despejo das threads a cada 30 s (estado, rip e quadros
# com imagem+offset), para achar onde um app ficou parado sem cair
: > "$ESP/mOS/Sistema/Biblioteca/stderr-serial"
# (e dyld-registrar: o mapa das imagens e a lista inteira dos símbolos ausentes)
if [ -n "${MOS_VM_DIAG:-}" ]; then
    : > "$ESP/mOS/Sistema/Biblioteca/despejar-threads"
    : > "$ESP/mOS/Sistema/Biblioteca/dyld-registrar"
fi
BYTES=$(find "$ESP" -type f -printf '%s\n' | awk '{s+=$1} END {print s+0}')
MIB=$(( (BYTES * 5 / 4 + 1048575) / 1048576 ))
[ "$MIB" -lt 128 ] && MIB=128
MIB=$(( (MIB + 15) / 16 * 16 ))
rm -f "$VM/mOS.img" "$VM/mOS.vars.fd"
# overlay de teste (como o stage-image.sh): sem o assistente de configuração, sessão do Visitante
OVT=$VM/overlay
rm -rf "$OVT"
mkdir -p "$OVT/mOS/Sistema/Biblioteca/Preferencias"
: > "$OVT/mOS/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente"
"$OUT/mkimg" "$VM/mOS.img" "$ESP" "$MIB" --test-overlay "$OVT" \
    --key "${MOS_CHAVE_ATUALIZACAO:-$ROOT/tools/chave-atualizacao.semente}" >/dev/null
rm -rf "$ESP" "$OVT"

# ---- boot sem janela, com monitor para screendump
SOCK=$VM/monitor.sock
rm -f "$SOCK" "$VM/mOS.serial.log" "$VM"/tela-*.ppm
MOS_QEMU_EXTRA="-monitor unix:$SOCK,server,nowait" \
    bash "$ROOT/tools/qemu-mac.sh" --img "$VM/mOS.img" --apps "$VM/apps.img" --sem-janela &
QPID=$!
trap 'kill $QPID 2>/dev/null || true' EXIT
t=0
while [ $t -lt "$SECS" ] && kill -0 $QPID 2>/dev/null; do
    sleep 10; t=$((t + 10))
    if [ $((t % 60)) -eq 0 ] && [ -S "$SOCK" ]; then
        printf 'screendump %s\n' "$VM/tela-$t.ppm" | nc -U -w 2 "$SOCK" >/dev/null 2>&1 || true
    fi
done
[ -S "$SOCK" ] && { printf 'screendump %s\n' "$VM/tela-fim.ppm" | nc -U -w 2 "$SOCK" >/dev/null 2>&1 || true; }
sleep 1
kill $QPID 2>/dev/null || true
wait $QPID 2>/dev/null || true
cp -f "$VM/mOS.serial.log" "$VM/serial.log" 2>/dev/null || true
for f in "$VM"/tela-*.ppm; do [ -f "$f" ] && sips -s format png "$f" --out "${f%.ppm}.png" >/dev/null 2>&1 && rm -f "$f"; done
echo "abrir-app-vm: $VM/serial.log ($(wc -l < "$VM/serial.log" 2>/dev/null || echo 0) linhas), capturas em $VM/tela-*.png"
grep -n -E "SIGSEGV|SIGTRAP|SIGILL|SIGBUS|SIGABRT|prote..o geral|falha de segmenta|rip=|dyld:|abort" "$VM/serial.log" | tail -40 || true

#!/bin/bash
# mOS — abre a imagem no QEMU do macOS com janela (Apple silicon ou Intel), afinado para o TCG (não há KVM no Mac).
#   tools/qemu-mac.sh [--compat] [--img build/mOS.img] [--apps build/apps.img] [--smp N] [--mem MiB] [--sem-janela]
#                     [--ctl SOCK] [--qmp SOCK] [--snapshot] [--log ARQ] [--vars ARQ] [--loadvm NOME]
# --ctl: a COM2 num socket unix (canal do harness de testes, kernel/ui/mosctl.c e tools/mosctl.py); --qmp: QMP num socket;
# --snapshot: nada grava na imagem nem no .vars.fd (várias VMs da mesma imagem ao mesmo tempo); --log: outro log serial.
# Discos e --vars terminados em .qcow2 vão como qcow2 (o savevm/loadvm do harness pede todos os graváveis em qcow2);
# --loadvm: começa do estado salvo com esse nome (tools/mosctl.py snapshot).
# Perfil padrão (rápido): -accel tcg,thread=multi (um thread do host por núcleo; o QEMU desliga por padrão porque o
# arm64 tem ordem de memória mais fraca que o x86, mas o autoteste inteiro passa) e -cpu Nehalem-v2,+fsgsbase: sem AVX o
# kernel salva a FPU com FXSAVE em vez de XSAVE a cada interrupção e nada roda AVX emulado. +rdrand: o Nehalem não tem
# RDRAND e, sem ele, o assistente não deixa criar senha nem ligar a persistência (o TCG emula a instrução). Medido no autoteste (M-series,
# 4 núcleos): desktop pronto em 1,35 s contra 4,5 s do -cpu max, autoteste em 58 s contra 79 s, os mesmos 443 ok.
# --compat: -cpu max (AVX/AVX2/AVX-512), para apps que usam AVX sem checar o CPUID. Mais lento.
# Segundo disco de apps (tools/build-apps-img.sh): /Volumes/MOS-APPS/Aplicativos no mOS. Log serial: <img>.serial.log
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
IMG=$ROOT/build/mOS.img
APPS=$ROOT/build/apps.img
CPU="Nehalem-v2,+fsgsbase,+rdrand,-spec-ctrl"
SMP=$(( $(sysctl -n hw.perflevel0.physicalcpu 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || nproc) ))
[ "$SMP" -gt 8 ] && SMP=8
[ "$SMP" -lt 2 ] && SMP=2
MEM=4096
DROP=
TB=2048      # MiB do cache de tradução do TCG; o harness usa menos (--tb)
DISPLAY_ARGS=(-display cocoa,zoom-to-fit=on)
[ "$(uname -s)" = Darwin ] || DISPLAY_ARGS=(-display gtk,zoom-to-fit=on)
CTL= QMP= SNAP= LOG= VARS= LOADVM=
while [ $# -gt 0 ]; do
    case "$1" in
        --compat) CPU=max; shift ;;
        --img) IMG=$2; shift 2 ;;
        --apps) APPS=$2; shift 2 ;;
        --smp) SMP=$2; shift 2 ;;
        --mem) MEM=$2; shift 2 ;;
        --tb) TB=$2; shift 2 ;;
        --drop) DROP=$2; shift 2 ;;   # disco de troca do harness (envio de arquivos sem reboot), só leitura
        --sem-janela) DISPLAY_ARGS=(-display none); shift ;;
        --ctl) CTL=$2; shift 2 ;;
        --qmp) QMP=$2; shift 2 ;;
        --snapshot) SNAP=1; shift ;;
        --log) LOG=$2; shift 2 ;;
        --vars) VARS=$2; shift 2 ;;
        --loadvm) LOADVM=$2; shift 2 ;;
        *) echo "uso: tools/qemu-mac.sh [--compat] [--img X] [--apps X] [--smp N] [--mem MiB] [--sem-janela] [--ctl SOCK] [--qmp SOCK] [--snapshot] [--log ARQ]" >&2; exit 2 ;;
    esac
done
[ -f "$IMG" ] || { echo "qemu-mac: falta $IMG (tools/build.sh ou tools/build-mac.sh)" >&2; exit 1; }
# firmware UEFI: no macOS o edk2 do QEMU do Homebrew; no Linux o OVMF do pacote (Ubuntu/Debian: ovmf, 4 MiB; os
# arquivos de código e de variáveis têm de ser do mesmo par). MOS_OVMF_CODE/MOS_OVMF_VARS trocam os dois.
if [ "$(uname -s)" = Darwin ]; then
    BREW=$(command -v brew >/dev/null 2>&1 && brew --prefix || echo /opt/homebrew)
    CODE=$BREW/share/qemu/edk2-x86_64-code.fd VARS0=$BREW/share/qemu/edk2-i386-vars.fd
else
    CODE= VARS0=
    for par in /usr/share/OVMF/OVMF_CODE_4M.fd:/usr/share/OVMF/OVMF_VARS_4M.fd \
               /usr/share/qemu/edk2-x86_64-code.fd:/usr/share/qemu/edk2-i386-vars.fd \
               /usr/share/edk2/ovmf/OVMF_CODE.fd:/usr/share/edk2/ovmf/OVMF_VARS.fd \
               /usr/share/OVMF/OVMF_CODE.fd:/usr/share/OVMF/OVMF_VARS.fd; do
        if [ -f "${par%%:*}" ] && [ -f "${par#*:}" ]; then CODE=${par%%:*} VARS0=${par#*:}; break; fi
    done
fi
CODE=${MOS_OVMF_CODE:-$CODE} VARS0=${MOS_OVMF_VARS:-$VARS0}
[ -f "$CODE" ] || { echo "qemu-mac: sem firmware UEFI (apt install ovmf, ou MOS_OVMF_CODE/MOS_OVMF_VARS)" >&2; exit 1; }
fmt() { case "$1" in *.qcow2) echo qcow2 ;; *) echo raw ;; esac; }
VARS=${VARS:-${IMG%.img}.vars.fd}
[ -f "$VARS" ] || cp "$VARS0" "$VARS"
# aceleração: TCG no macOS; no Linux, KVM quando /dev/kvm abre para leitura e escrita (MOS_QEMU_ACCEL=tcg força o TCG)
ACCEL=${MOS_QEMU_ACCEL:-}
if [ -z "$ACCEL" ]; then
    if [ "$(uname -s)" != Darwin ] && [ -r /dev/kvm ] && [ -w /dev/kvm ]; then ACCEL=kvm; else ACCEL=tcg; fi
fi
if [ "$ACCEL" = kvm ]; then ACCEL_ARGS=(-accel kvm); else ACCEL_ARGS=(-accel "tcg,thread=multi,tb-size=$TB"); fi
EXTRA=()
# MOS_QEMU_EXTRA: argumentos a mais para o QEMU (ex.: -monitor unix:/tmp/m.sock,server,nowait para screendump)
[ -n "${MOS_QEMU_EXTRA:-}" ] && read -r -a EXTRA <<< "$MOS_QEMU_EXTRA"
if [ -f "$APPS" ]; then
    EXTRA+=(-drive "file=$APPS,format=$(fmt "$APPS"),if=none,id=apps" -device nvme,drive=apps,serial=apps)
    echo "qemu-mac: disco de apps $APPS (/Volumes/MOS-APPS/Aplicativos)"
fi
LOG=${LOG:-${IMG%.img}.serial.log}
[ -n "$QMP" ] && EXTRA+=(-qmp "unix:$QMP,server=on,wait=off")
[ -n "$SNAP" ] && EXTRA+=(-snapshot)
[ -n "$LOADVM" ] && EXTRA+=(-loadvm "$LOADVM")
SERIAL=(-serial "file:$LOG")
[ -n "$CTL" ] && SERIAL+=(-serial "unix:$CTL,server=on,wait=off")   # depois do log: a ordem dá COM1, COM2
echo "qemu-mac: $IMG, $ACCEL, cpu $CPU, $SMP núcleos, $MEM MiB; log em $LOG"
# só leitura: o savevm do snapshot ignora discos que não gravam (um raw gravável impediria o snapshot)
# barramento: NVMe no macOS; no Linux o QEMU 10.2 recusa o savevm com NVMe ("non-migratable device"), então vai como
# pendrive no xHCI (o kernel acha o disco pelo cabeçalho MOSDROP1 em qualquer blkdev). MOS_QEMU_DROP_BUS=nvme|usb.
DROP_BUS=${MOS_QEMU_DROP_BUS:-$([ "$(uname -s)" = Darwin ] && echo nvme || echo usb)}
if [ -n "$DROP" ] && [ "$DROP_BUS" = usb ]; then
    EXTRA+=(-drive "file=$DROP,format=raw,if=none,id=drop,readonly=on" -device usb-storage,drive=drop,serial=mosdrop,bus=xhci.0)
elif [ -n "$DROP" ]; then
    EXTRA+=(-drive "file=$DROP,format=raw,if=none,id=drop,readonly=on" -device nvme,drive=drop,serial=mosdrop)
fi
exec qemu-system-x86_64 -name mOS -machine q35 "${ACCEL_ARGS[@]}" -cpu "$CPU" -smp "$SMP" -m "$MEM" \
    -drive "if=pflash,format=raw,readonly=on,file=$CODE" -drive "if=pflash,format=$(fmt "$VARS"),file=$VARS" \
    -drive "file=$IMG,format=$(fmt "$IMG"),if=ide,index=0" \
    -vga std "${DISPLAY_ARGS[@]}" -device qemu-xhci,id=xhci -device usb-tablet -device usb-kbd -nic user,model=e1000 \
    ${EXTRA[@]+"${EXTRA[@]}"} \
    "${SERIAL[@]}" -no-reboot

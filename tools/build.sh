#!/bin/bash
# mOS — build no Linux (docs/staging-linux.md). Mesma ordem do build.ps1 para o que o
# boot precisa: libSystem, kernel UEFI, programas de userland, mkimg nativo e a imagem.
# O zig é o ELF do host (MOS_ZIG, PATH ou .tools/zig-*), nunca a primeira pasta zig-*.
# pwsh ausente: este script é o caminho. Com pwsh, build.ps1 chama a mesma escolha de zig.
set -euo pipefail
# O bash lê o script aos poucos: um commit no build.sh durante um build longo (várias sessões na mesma main) quebrava a
# execução no meio. Por isso roda numa cópia. A cópia é apagada logo no início: o bash continua lendo pelo fd aberto.
if [ -z "${MOS_BUILD_COPIA:-}" ]; then
    ROOT=$(cd "$(dirname "$0")/.." && pwd)
    # raiz com espaço ("~/Área de trabalho" no Ubuntu): roda de um link sem espaço (tools/raiz-sem-espaco.sh)
    case "$ROOT" in *' '*)
        LINK=$(bash "$ROOT/tools/raiz-sem-espaco.sh" "$ROOT") || exit 1
        case "$PWD" in "$ROOT"|"$ROOT"/*) cd "$LINK${PWD#"$ROOT"}" ;; esac
        A=(); for x in "$@"; do case "$x" in "$ROOT"|"$ROOT"/*) x=$LINK${x#"$ROOT"} ;; esac; A+=("$x"); done
        exec bash "$LINK/tools/build.sh" ${A[@]+"${A[@]}"} ;;
    esac
    COPIA=$(mktemp "${TMPDIR:-/tmp}/mos-build.XXXXXX")
    cp "$0" "$COPIA"
    MOS_BUILD_COPIA=$COPIA MOS_BUILD_ROOT=$ROOT exec bash "$COPIA" "$@"
fi
rm -f "$MOS_BUILD_COPIA"
ROOT=$MOS_BUILD_ROOT
unset MOS_BUILD_COPIA MOS_BUILD_ROOT
OUT="$ROOT/build"
JOBS=$(nproc 2>/dev/null || echo 4)

while [ $# -gt 0 ]; do
    case "$1" in
        --out) OUT=$2; shift 2 ;;
        --jobs) JOBS=$2; shift 2 ;;
        *) echo "uso: tools/build.sh [--out DIR] [--jobs N]" >&2; exit 2 ;;
    esac
done
# OUT absoluto (relativo à pasta de onde se chamou): os testes de host que fazem chdir perdiam o --out relativo
# (build/frentes/<frente>), como o libarchive_mos_test, que não achava mais o ditto.zip
mkdir -p "$OUT"
OUT=$(cd "$OUT" && pwd)
case "$OUT" in *' '*) echo "build.sh: --out com espaço ($OUT); use um caminho sem espaço ou relativo à raiz" >&2; exit 2 ;; esac
# árvore Swift (runtime, overlays, Foundation, SwiftUI, frameworks) dentro do --out: os scripts Swift leem a
# variável, então dois builds com --out diferente não gravam no mesmo build/swift
export MOS_SWIFT_BUILD="${MOS_SWIFT_BUILD:-$OUT/swift}"
# binários e logs dos testes de host: numa pasta do próprio build, não no /tmp compartilhado (sessões diferentes
# rodando o build ao mesmo tempo sobrescreviam os mesmos /tmp/<teste> umas das outras)
mkdir -p "$OUT/host-tmp"
# libc++ (build-libcxx.sh) também no --out: três builds ao mesmo tempo corrompiam os .o de build/libcxx
export MOS_LIBCXX_BUILD="${MOS_LIBCXX_BUILD:-$OUT}"
HT_TMP=$(cd "$OUT/host-tmp" && pwd)   # absoluto: alguns testes rodam com outro diretório corrente
# Os scripts de tools/ rodam de uma cópia tirada agora, como o próprio build.sh. O bash lê o script aos poucos: um
# commit no build-libswift-real.sh no meio de um build fez a parte x86_64 ler metade de cada versão ("erro de
# sintaxe") e sair stub. Na cópia, a raiz do repositório vem de MOS_RAIZ (não da pasta da cópia) e as chamadas
# entre scripts vão para MOS_TOOLS, a própria cópia. Os .c e .h de tools/ continuam lidos do repositório.
# MOS_TOOLS_COPIA=0 desliga a cópia: os scripts rodam direto do repositório, como antes.
if [ "${MOS_TOOLS_COPIA:-1}" = 0 ]; then
    MOS_TOOLS="$ROOT/tools"
else
    MOS_TOOLS="$OUT/tools-copia"
    rm -rf "$MOS_TOOLS.novo"
    cp -a "$ROOT/tools" "$MOS_TOOLS.novo"
    find "$MOS_TOOLS.novo" -type f \( -name '*.sh' -o -name '*.py' \) -print0 | xargs -0 perl -pi -e '
        s{"\$\(dirname "\$0"\)/\.\."}{"\${MOS_RAIZ:-\$(dirname "\$0")/..}"}g;
        s{os\.path\.dirname\(os\.path\.dirname\(os\.path\.abspath\(__file__\)\)\)}{(os.environ.get("MOS_RAIZ") or os.path.dirname(os.path.dirname(os.path.abspath(__file__))))}g;
        s{\$\{?(?:ROOT|root)\}?/tools/([A-Za-z0-9_.-]+\.(?:sh|py))\b}{\$MOS_TOOLS/$1}g;
    '
    rm -rf "$MOS_TOOLS"
    mv "$MOS_TOOLS.novo" "$MOS_TOOLS"
fi
export MOS_RAIZ="$ROOT" MOS_TOOLS

mkdir -p "$OUT"
cd "$ROOT"
# testes de host que ligam símbolos weak indefinidos (viram NULL): o ld do Linux aceita, o do macOS precisa disto
# ht <script> [args]: roda um teste de host. No macOS, os scripts que ainda só sabem o caminho do Linux x86_64
# (objeto ELF x86_64 ligado com o cc do host) ficam de fora, com aviso; os que têm o ramo Darwin rodam.
HT_PULADOS=()
ht() {
    local sc=$1; shift
    if [ "$(uname -s)" = Darwin ] && ! grep -q Darwin "$sc"; then
        echo "  $(basename "$sc"): pulado no macOS (o script ainda só tem o caminho do Linux x86_64)"
        HT_PULADOS+=("$(basename "$sc")")
        return 0
    fi
    "$@" "$sc"
}
ht_bash() { local sc=${@: -1}; local a=("${@:1:$#-1}"); ZIG="$ZIG" bash "$sc" "${a[@]}"; }
HOSTWEAK=()
[ "$(uname -s)" = Darwin ] && HOSTWEAK=(-Wl,-undefined,dynamic_lookup)
gcc -O2 -Wall -Wextra -I kernel/include tools/cred_host.c kernel/proc/cred.c -o $HT_TMP/cred_host
$HT_TMP/cred_host
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/resto_host.c \
    kernel/proc/cred.c kernel/proc/fdshare.c kernel/proc/fileport.c kernel/mm/commpage.c kernel/mm/swap.c \
    kernel/mm/vmcomp.c -o $HT_TMP/resto_host
$HT_TMP/resto_host
# compressor de memória e swap comprimido (docs/nucleo-plano.md)
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/vmcomp_host.c kernel/mm/vmcomp.c kernel/mm/swap.c \
    -o $HT_TMP/vmcomp_host
# filas de futex e prioridade do escalonador (docs/nucleo-plano.md)
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/futexq_host.c kernel/proc/futexq.c -o $HT_TMP/futexq_host
gcc -O2 -Wall -Wextra -I kernel/include tools/vmpolicy_host.c -o $HT_TMP/vmpolicy_host
# tags de valor do os_log no libSystem (%{bool}d, %{darwin.errno}d, %{bytes}ld, %{uuid_t}.*P...)
gcc -O2 -Wall -Wextra tools/oslog_fmt_host.c -o $HT_TMP/oslog_fmt_host
$HT_TMP/oslog_fmt_host > /dev/null
$HT_TMP/vmpolicy_host
# memória Mach com página de 4 KiB (x86_64) e 16 KiB (arm64 traduzido): kernel/include/machpage.h
gcc -O2 -Wall -Wextra -Werror -I kernel/include tools/machpage_host.c -o $HT_TMP/machpage_host
$HT_TMP/machpage_host
$HT_TMP/futexq_host
gcc -O2 -Wall -Wextra -fno-builtin -DMOS_HOST_TEST -I kernel/include -I kernel/ui tools/wmlevel_host.c -o $HT_TMP/wmlevel_host
$HT_TMP/wmlevel_host
$HT_TMP/vmcomp_host
# PMM e heap do kernel (kernel/mm/memory.c): tamanho que estoura, pmm_free fora da RAM, carga. x86_64 (cli/sti):
# no Mac arm64 roda pelo Rosetta
KH_T=x86_64-macos; [ "$(uname -s)" = Linux ] && KH_T=x86_64-linux-gnu
KH_ZIG=${ZIG:-${MOS_ZIG:-$(command -v zig || true)}}   # o $ZIG do build só é escolhido mais abaixo
if [ -n "$KH_ZIG" ] && { { [ "$(uname -s)" = Darwin ] && arch -x86_64 /usr/bin/true 2>/dev/null; } || [ "$(uname -m)" = x86_64 ]; }; then
for kh in "kernel/mm/memory.c:memory" "tools/kheap_host.c -DKH_KERNEL:kglue"; do
    "$KH_ZIG" cc -target $KH_T -O1 -ffreestanding -fno-builtin -mno-red-zone -I kernel/include -std=gnu11 -w \
        -c ${kh%%:*} -o $HT_TMP/kh_${kh##*:}.o
done
"$KH_ZIG" cc -target $KH_T -O1 tools/kheap_host.c $HT_TMP/kh_memory.o $HT_TMP/kh_kglue.o -o $HT_TMP/kheap_host
$HT_TMP/kheap_host > $HT_TMP/kheap_host.log || { cat $HT_TMP/kheap_host.log; exit 1; }
tail -1 $HT_TMP/kheap_host.log
else
    echo "kheap_host: pulado (host $(uname -m) sem x86_64 ou sem zig)"
fi
# arquivo de swap no FAT: clusters reservados sem gravar, faixas sem cruzar com outros arquivos (mm/swapfile.c)
gcc -O1 -DMOS_HOST_TEST -I kernel/include -I tools tools/swapfile_fat_test.c kernel/fs/fat.c kernel/fs/blkdev.c \
    kernel/fs/dfs.c kernel/fs/inflate.c kernel/fs/lzfse.c kernel/fs/bzip2.c kernel/fs/xz.c kernel/fs/dmg.c kernel/fs/apfs.c \
    kernel/fs/hfsplus.c kernel/fs/hfsplus_wr.c -o $HT_TMP/swapfile_fat
$HT_TMP/swapfile_fat
# o que o ChatGPT desktop pedia (Spotlight, chave P-256 em PEM, inversa de CATransform3D)
gcc -std=c11 -Wall -Wextra -I userland/libsystem -DCK_PEM_HOST userland/libsystem/mdq_core.c userland/libsystem/ck_pem.c \
    userland/libsystem/catransform_inv.c tools/agentes_host.c -o $HT_TMP/agentes_host
$HT_TMP/agentes_host > $HT_TMP/agentes_host.log || { cat $HT_TMP/agentes_host.log; exit 1; }
tail -1 $HT_TMP/agentes_host.log
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/r8169_host.c kernel/dev/r8169.c \
    -o $HT_TMP/r8169_host
$HT_TMP/r8169_host
# pilha USB com o xHCI emulado (usb.c, hubs, armazenamento em massa) e o RTC CMOS emulado
gcc -O1 -w -I kernel/include tools/usb_host.c kernel/dev/usb.c kernel/dev/usb_hub.c kernel/dev/usb_msc.c -o $HT_TMP/usb_host
$HT_TMP/usb_host
gcc -O1 -w -Itools/rtc_host tools/rtc_host.c -o $HT_TMP/rtc_host
$HT_TMP/rtc_host
# HD Audio: caminhos, stream, mudo e troca pelos jacks com controlador e codec emulados (dev/hda.c)
gcc -O1 -w -DMOS_HOST_TEST -Itools/hda_host tools/hda_host.c -o $HT_TMP/hda_host
$HT_TMP/hda_host
# AC'97: mixer, caixas de DMA, mudo e repouso (s2idle e S3) com controlador emulado (dev/ac97.c)
gcc -O1 -w -DMOS_HOST_TEST -Itools/ac97_host tools/ac97_host.c -o $HT_TMP/ac97_host
$HT_TMP/ac97_host
# mixer do kernel: volume em dB, streams, duck, limitador, captura, volume por saída (dev/sound.c)
gcc -O1 -w -DMOS_HOST_TEST -Itools/sound_host tools/sound_host.c -lm -o $HT_TMP/sound_host
$HT_TMP/sound_host
# DisplayServices: brilho por DDC/CI, avisos de mudança e luz ambiente (docs/gpu-amd.md, F4b-1)
gcc -O1 -Wall -Wno-incompatible-library-redeclaration -I userland/libsystem tools/displayservices_host.c \
    userland/libsystem/displayservices.c -o $HT_TMP/displayservices_host
$HT_TMP/displayservices_host
# RTL8821CE: tabelas da Realtek contra o estado real do chip, energia, eFuse e firmware (docs/rede-hardware.md)
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_host.c \
    kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw_pwr.c kernel/wifi/rtw88/rtw8821c_table.c -o $HT_TMP/rtw88_host
$HT_TMP/rtw88_host firmware/rtw88/rtw8821c_fw.bin tools/rtw88-fixture/bb_8821ce_linux.txt | tail -1
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_chip_host.c \
    kernel/wifi/rtw88/rtw8821c.c kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw_pwr.c \
    kernel/wifi/rtw88/rtw8821c_table.c -o $HT_TMP/rtw88_chip
$HT_TMP/rtw88_chip firmware/rtw88/rtw8821c_fw.bin 2>/dev/null | tail -1
# Bluetooth: servidor SDP e AVRCP (botões do fone)
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include tools/avrcp_host.c kernel/bt/avrcp.c -o $HT_TMP/avrcp_host
$HT_TMP/avrcp_host | tail -1
# Bluetooth LE: pareamento SMP, HOGP, RPA e os canais ATT crus do CoreBluetooth contra um controlador simulado
gcc -O1 -Wall -Wextra -Wno-unused-parameter -Wno-incompatible-library-redeclaration -I kernel/include tools/ble_host.c \
    kernel/bt/ble.c kernel/bt/smp_crypto.c kernel/bt/p256.c kernel/bt/hid_parse.c kernel/wifi/wpa.c -o $HT_TMP/ble_host
$HT_TMP/ble_host | tail -1
# Bluetooth Realtek: patch do rtl8821c montado e enviado pelo 0xFC20 (docs/bluetooth-realtek.md)
gcc -O2 -Wall -Wextra -Wno-incompatible-library-redeclaration -I kernel/include tools/btrtl_host.c kernel/bt/btrtl.c \
    kernel/bt/vendor.c kernel/bt/btintel.c -o $HT_TMP/btrtl_host
$HT_TMP/btrtl_host firmware | tail -1
# WPA3-SAE: vetores do IEEE 802.11-2020 anexo J.10 (caçar-e-bicar e H2E)
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include tools/sae_host.c kernel/wifi/sae.c \
    kernel/bt/p256.c kernel/net/crypto.c kernel/bt/smp_crypto.c kernel/wifi/wpa.c -o $HT_TMP/sae_host
$HT_TMP/sae_host 2>/dev/null | tail -1
# pilha 802.11 de estação contra APs simulados: SAE/H2E, PMF/BIP/SA Query, HT/VHT, Block Ack, A-MSDU
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools/ieee80211-stub -I tools -I kernel/include tools/ieee80211_host.c \
    kernel/wifi/ieee80211.c kernel/wifi/sae.c kernel/wifi/wpa.c kernel/bt/p256.c kernel/net/crypto.c \
    kernel/bt/smp_crypto.c -o $HT_TMP/ieee80211_host
$HT_TMP/ieee80211_host 2>/dev/null | tail -1
# GPU AMD (Raven/Picasso/Raven2): EDID real do monitor do Thiago e cabeçalhos do firmware/amdgpu
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_host.c kernel/dev/amdgpu/edid.c \
    kernel/dev/amdgpu/ucode.c -o $HT_TMP/amdgpu_host
$HT_TMP/amdgpu_host > $HT_TMP/amdgpu_host.log || { cat $HT_TMP/amdgpu_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_host.log
# GPU AMD: validador dos IBs PM4 do userland (ABI revisão 3)
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_pm4_host.c kernel/dev/amdgpu/pm4check.c -o $HT_TMP/amdgpu_pm4_host
$HT_TMP/amdgpu_pm4_host > $HT_TMP/amdgpu_pm4_host.log || { cat $HT_TMP/amdgpu_pm4_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_pm4_host.log
# driver de usuário da GPU AMD (libSystem) contra o validador de PM4 do kernel
gcc -O1 -DMOS_HOST_TEST -I kernel/dev/amdgpu -c kernel/dev/amdgpu/pm4check.c -o $HT_TMP/pm4check_amdws.o
gcc -std=gnu11 -O1 -w -fno-builtin -I tools/hostinc -I userland/libsystem tools/amdws_host.c userland/libsystem/amdws.c $HT_TMP/pm4check_amdws.o -o $HT_TMP/amdws_host
$HT_TMP/amdws_host > $HT_TMP/amdws_host.log || { cat $HT_TMP/amdws_host.log; exit 1; }
tail -1 $HT_TMP/amdws_host.log
# montador GCN/GFX9 (libSystem)
gcc -std=gnu11 -O1 -w -I userland/libsystem tools/amdisa_host.c userland/libsystem/amdisa.c -o $HT_TMP/amdisa_host
$HT_TMP/amdisa_host > $HT_TMP/amdisa_host.log || { cat $HT_TMP/amdisa_host.log; exit 1; }
tail -1 $HT_TMP/amdisa_host.log
# GPU AMD: interpretador ATOM e leitura do VBIOS (VFCT, atomfirmware). Com MOS_VFCT=<cópia da VFCT> confere o VBIOS real.
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_atom_host.c kernel/dev/amdgpu/atom.c -o $HT_TMP/amdgpu_atom_host
$HT_TMP/amdgpu_atom_host > $HT_TMP/amdgpu_atom_host.log || { cat $HT_TMP/amdgpu_atom_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_atom_host.log
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu -I tools tools/amdgpu_vbios_host.c kernel/dev/amdgpu/vbios.c kernel/dev/amdgpu/atom.c -o $HT_TMP/amdgpu_vbios_host
$HT_TMP/amdgpu_vbios_host > $HT_TMP/amdgpu_vbios_host.log || { cat $HT_TMP/amdgpu_vbios_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_vbios_host.log
# GPU AMD: DML1 (parâmetros de busca do HUBP) contra o registrador vivo do Picasso
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_dml1_host.c kernel/dev/amdgpu/dml1.c -o $HT_TMP/amdgpu_dml1_host
$HT_TMP/amdgpu_dml1_host > $HT_TMP/amdgpu_dml1_host.log || { cat $HT_TMP/amdgpu_dml1_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_dml1_host.log
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_dcnbw_host.c kernel/dev/amdgpu/dcnbw.c kernel/dev/amdgpu/dcnbw_auto.c kernel/dev/amdgpu/dml1.c -o $HT_TMP/amdgpu_dcnbw_host
$HT_TMP/amdgpu_dcnbw_host > $HT_TMP/amdgpu_dcnbw_host.log || { cat $HT_TMP/amdgpu_dcnbw_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_dcnbw_host.log
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu -I tools tools/amdgpu_dcn_host.c kernel/dev/amdgpu/dcn.c kernel/dev/amdgpu/dcnbw.c kernel/dev/amdgpu/dcnbw_auto.c kernel/dev/amdgpu/dml1.c -o $HT_TMP/amdgpu_dcn_host
$HT_TMP/amdgpu_dcn_host > $HT_TMP/amdgpu_dcn_host.log || { cat $HT_TMP/amdgpu_dcn_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_dcn_host.log
# sysctl do libSystem (docs/darwin-bsd-mach.md, F1): kernel falso de SYS_DARWIN e o CPUID real do host
# o sysctl_host compara hw.optional.* com o cpuid do host: só num host x86_64 (no Mac arm64 não há cpuid)
if [ "$(uname -m)" = x86_64 ]; then
    gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/sysctl.c -o $HT_TMP/sysctl_ls.o
    gcc -O1 -Wall tools/sysctl_host.c $HT_TMP/sysctl_ls.o -o $HT_TMP/sysctl_host
    $HT_TMP/sysctl_host | tail -1
else
    echo "sysctl_host: pulado (host $(uname -m), o teste lê o cpuid do x86)"
fi
# versão do macOS que o libSystem informa (mos_versao_os.h): a comparação do #available e do NSProcessInfo
gcc -O1 -Wall tools/versao_os_host.c -o $HT_TMP/versao_os_host
$HT_TMP/versao_os_host
# libproc do libSystem (F2): proc_pidinfo/pidfdinfo/rusage/listpids/terminate contra um kernel falso
gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/procinfo.c -o $HT_TMP/procinfo_ls.o
gcc -O1 -Wall tools/procinfo_host.c $HT_TMP/procinfo_ls.o -o $HT_TMP/procinfo_host
$HT_TMP/procinfo_host | tail -1
# IPC System V do libSystem (F7): semáforos, shm e filas entre processos (fork) sobre MAP_SHARED + futex
# (os dois emulam o futex do kernel do mOS com o futex(2) do Linux: no macOS ficam de fora)
if [ "$(uname -s)" = Linux ]; then
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -Dopen=h_open -I userland/libsystem -c userland/libsystem/sysv_ipc.c -o $HT_TMP/sysv_ls.o
gcc -O1 -Wall tools/sysv_ipc_host.c $HT_TMP/sysv_ls.o -o $HT_TMP/sysv_ipc_host
timeout 60 $HT_TMP/sysv_ipc_host | tail -1
# os_unfair_lock (futex), recursivo e os_sync_wait_on_address (F7), com 4 threads disputando
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/oslock.c -o $HT_TMP/oslock_ls.o
gcc -O1 -Wall -pthread tools/oslock_host.c $HT_TMP/oslock_ls.o -o $HT_TMP/oslock_host
timeout 120 $HT_TMP/oslock_host | tail -1
else
    echo "sysv_ipc_host, oslock_host: pulados (usam o futex(2) do Linux)"
fi
# kqueue/kevent (F6): todos os filtros contra um kernel falso (journal do VFS, processos, pressão de memória)
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/kqueue.c -o $HT_TMP/kqueue_ls.o
gcc -O1 -Wall tools/kqueue_host.c $HT_TMP/kqueue_ls.o "${HOSTWEAK[@]}" -o $HT_TMP/kqueue_host
timeout 30 $HT_TMP/kqueue_host | tail -1
# API cliente do launchd (F9): launch_data_*, launch_msg CheckIn, vproc_*
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/launchdata.c -o $HT_TMP/launchdata_ls.o
gcc -O1 -Wall tools/launchdata_host.c $HT_TMP/launchdata_ls.o -o $HT_TMP/launchdata_host
$HT_TMP/launchdata_host | tail -1
# sandbox do libSystem (F10): checagens, extensões com token, contêiner e spawnattrs
gcc -O1 -w -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/darwin.c -o $HT_TMP/darwin_ls.o
if [ "$(uname -s)" = Darwin ]; then gcc -O1 -c tools/sandbox_host.c -o $HT_TMP/sandbox_host_t.o; python3 tools/mac_undef_stubs.py $HT_TMP/sandbox_undef.c $HT_TMP/darwin_ls.o $HT_TMP/sandbox_host_t.o; IGNUNDEF=(-Wl,-undefined,dynamic_lookup $HT_TMP/sandbox_undef.c); else IGNUNDEF=(-Wl,--unresolved-symbols=ignore-all); fi
gcc -O1 tools/sandbox_host.c $HT_TMP/darwin_ls.o "${IGNUNDEF[@]}" -o $HT_TMP/sandbox_host
$HT_TMP/sandbox_host | tail -1
# rotinas de portas Mach (F3): mach_port_names/space_info/get_srights/get_set_status/kobject
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/machports.c -o $HT_TMP/machports_ls.o
gcc -O1 -Wall tools/machports_host.c $HT_TMP/machports_ls.o -o $HT_TMP/machports_host
$HT_TMP/machports_host | tail -1
# aviso de nome morto das portas Mach do kernel (kernel/proc/machipc.c): o aviso leva uma referência do nome, como no XNU
if [ "$(uname -s)" = Darwin ]; then MDNW=(-Wl,-undefined,dynamic_lookup); else MDNW=(-Wl,--unresolved-symbols=ignore-all); fi
gcc -O1 -w -DMOS_HOST_TEST -I kernel/include tools/machipc_deadname_host.c "${MDNW[@]}" -o $HT_TMP/machipc_deadname_host
$HT_TMP/machipc_deadname_host | tail -1
# os_activity, bootstrap_* antigos e _dyld_bind_fully (lacunas do corpus da Renata)
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/osactivity.c -o $HT_TMP/osactivity_ls.o
gcc -O1 -w -pthread tools/osactivity_host.c $HT_TMP/osactivity_ls.o -o $HT_TMP/osactivity_host
$HT_TMP/osactivity_host | tail -1
# notify(3) do libSystem (lacunas da Renata): plain, peek, monitor_file, dump_status contra um notifyd falso
gcc -O1 -w -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/svcclient.c -o $HT_TMP/svc_ls.o
gcc -O1 -Wall -pthread tools/notify_host.c $HT_TMP/svc_ls.o -o $HT_TMP/notify_host
timeout 60 $HT_TMP/notify_host | tail -1
# SPI/introspecção do dyld e mach-o/utils.h (lacunas da Renata): o teste usa blocos, então só no macOS (clang -fblocks)
if [ "$(uname -s)" = Darwin ]; then
gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/dyld_spi.c -o $HT_TMP/dyld_spi_ls.o
gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/dyld_version.c -o $HT_TMP/dyld_version_ls.o
gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/macho_swap.c -o $HT_TMP/macho_swap_ls.o
gcc -O1 -Wall -fblocks tools/dyld_spi_host.c $HT_TMP/dyld_spi_ls.o $HT_TMP/dyld_version_ls.o $HT_TMP/macho_swap_ls.o -o $HT_TMP/dyld_spi_host
$HT_TMP/dyld_spi_host | tail -1
else
    echo "dyld_spi_host: pulado (precisa de blocos: rode no macOS)"
fi
# libxpc (frente BSD/Mach/XPC): xpc_shmem e fd no fio sobre o Mach de verdade, então só no macOS
if [ "$(uname -s)" = Darwin ]; then
gcc -O1 -w -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/xpc.c -o $HT_TMP/xpc_ls.o
gcc -O1 -Wall -fblocks -pthread tools/xpc_host.c $HT_TMP/xpc_ls.o -o $HT_TMP/xpc_host
timeout 60 $HT_TMP/xpc_host | tail -1
else
    echo "xpc_host: pulado (precisa do Mach do macOS)"
fi
# GPU AMD: display, vsync, troca no vblank, buffer duplo, VRAM, SMU, GART, SDMA e IH contra um Picasso simulado
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu -I tools tools/amdgpu_hw_host.c kernel/dev/amdgpu/amdgpu.c kernel/dev/amdgpu/engine.c kernel/dev/amdgpu/irq.c kernel/dev/amdgpu/gfx.c kernel/dev/amdgpu/compute.c kernel/dev/amdgpu/vm.c kernel/dev/amdgpu/abi.c kernel/dev/amdgpu/pm4check.c kernel/dev/amdgpu/pm.c kernel/dev/amdgpu/gfxoff.c kernel/dev/amdgpu/ddc.c kernel/dev/amdgpu/aux.c \
    kernel/dev/amdgpu/edid.c kernel/dev/amdgpu/ucode.c kernel/dev/amdgpu/dcnbw.c kernel/dev/amdgpu/dcnbw_auto.c kernel/dev/amdgpu/dml1.c kernel/dev/amdgpu/dcn.c kernel/dev/amdgpu/modeset.c kernel/dev/amdgpu/display.c kernel/dev/amdgpu/audio.c kernel/dev/amdgpu/atom.c -o $HT_TMP/amdgpu_hw_host
$HT_TMP/amdgpu_hw_host > $HT_TMP/amdgpu_hw_host.log || { cat $HT_TMP/amdgpu_hw_host.log; exit 1; }
tail -1 $HT_TMP/amdgpu_hw_host.log
# URL longa no cliente HTTP do kernel (OAuth do Google no Antigravity: invalid_scope com o scope cortado)
gcc -std=gnu11 -DMOS_HOST_TEST -I kernel/include -I tools tools/http_url_longa_host.c kernel/net/http.c kernel/net/cookies.c kernel/fs/inflate.c -o $HT_TMP/http_url_longa
$HT_TMP/http_url_longa > $HT_TMP/http_url_longa.log || { cat $HT_TMP/http_url_longa.log; exit 1; }
tail -1 $HT_TMP/http_url_longa.log
# apps do sistema: motores sem interface (Planilha, Máquina do Tempo, Podcasts) e conversões do Photo Booth
gcc -O2 -Wall -Wextra -Wno-unused-function -DMOS_HOST_TEST -o $HT_TMP/planilha_host tools/planilha_host.c
$HT_TMP/planilha_host | tail -1
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/apps -o $HT_TMP/maquinatempo_host tools/maquinatempo_host.c
$HT_TMP/maquinatempo_host | tail -1
gcc -O2 -Wall -Wextra -o $HT_TMP/podcasts_host tools/podcasts_host.c
$HT_TMP/podcasts_host | tail -1
mkdir -p $HT_TMP/photobooth
gcc -std=gnu11 -O1 -Wall -o $HT_TMP/photobooth_host tools/photobooth_host.c
$HT_TMP/photobooth_host $HT_TMP/photobooth | tail -1
gcc -O2 -Wall -Wextra -o $HT_TMP/senhas_host tools/senhas_host.c
$HT_TMP/senhas_host | tail -1
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/ui -o $HT_TMP/captura_host tools/captura_host.c
$HT_TMP/captura_host | tail -1
gcc -std=gnu11 -w -DMOS_HOST_TEST -I kernel/include -I tools tools/http_keepalive_host.c kernel/net/http.c kernel/net/cookies.c kernel/fs/inflate.c -o $HT_TMP/http_keepalive
$HT_TMP/http_keepalive > $HT_TMP/http_keepalive.log || { cat $HT_TMP/http_keepalive.log; exit 1; }
tail -1 $HT_TMP/http_keepalive.log
# pote de cookies do sistema (RFC 6265/6265bis): datas, domínio, sufixo público, Secure/HttpOnly, prefixos, limites
gcc -std=gnu11 -w -DMOS_HOST_TEST -I kernel/include tools/cookies_host.c kernel/net/cookies.c -o $HT_TMP/cookies_host
$HT_TMP/cookies_host > $HT_TMP/cookies_host.log || { cat $HT_TMP/cookies_host.log; exit 1; }
tail -1 $HT_TMP/cookies_host.log
# resolvedor DNS do kernel: vários servidores do DHCP, SERVFAIL/REFUSED no próximo, resposta falsificada ignorada
gcc -std=gnu11 -w -DMOS_HOST_TEST -I kernel/include -I tools tools/dns_host_test.c kernel/net/dns.c -o $HT_TMP/dns_host_test
$HT_TMP/dns_host_test > $HT_TMP/dns_host_test.log || { cat $HT_TMP/dns_host_test.log; exit 1; }
tail -1 $HT_TMP/dns_host_test.log
gcc -std=gnu11 -w -DMOS_HOST_TEST -I kernel/include -I kernel/net -I tools tools/tcp_host_test.c kernel/net/tcp.c -o $HT_TMP/tcp_host_test
$HT_TMP/tcp_host_test > $HT_TMP/tcp_host_test.log || { cat $HT_TMP/tcp_host_test.log; exit 1; }
tail -1 $HT_TMP/tcp_host_test.log
# computer use: AX entre processos (reserva AF_UNIX, páginas, elemento único) e CGEventPostToPid só no pid alvo
gcc -std=gnu11 -Wall -Wextra -pthread -I userland/libsystem userland/libsystem/axproto.c userland/libsystem/axtransport.c \
    userland/libsystem/axunix.c userland/libsystem/axremote.c tools/axremote_host.c -o $HT_TMP/axremote_host
$HT_TMP/axremote_host > $HT_TMP/axremote_host.log || { cat $HT_TMP/axremote_host.log; exit 1; }
tail -1 $HT_TMP/axremote_host.log
gcc -std=c11 -Wall -Wextra -I userland/libsystem userland/libsystem/cgpid.c tools/cgpid_host.c -o $HT_TMP/cgpid_host
$HT_TMP/cgpid_host > $HT_TMP/cgpid_host.log || { cat $HT_TMP/cgpid_host.log; exit 1; }
tail -1 $HT_TMP/cgpid_host.log
# Core Text: GSUB (ligaduras, contexto encadeado) e kerning GPOS/kern do ct_shape.c contra o CoreText do macOS (Inter, JetBrains Mono)
gcc -std=c11 -O1 -Wall -DCT_SHAPE_HOST -I userland/libsystem tools/ct_shape_host.c userland/libsystem/ct_shape.c -lm -o $HT_TMP/ct_shape_host
$HT_TMP/ct_shape_host assets/fonts/Inter-Regular.ttf root/mOS/Sistema/Biblioteca/Fontes/JetBrainsMono-Regular.ttf > $HT_TMP/ct_shape_host.log || { cat $HT_TMP/ct_shape_host.log; exit 1; }
tail -1 $HT_TMP/ct_shape_host.log
# DataDetectorsCore: links, e-mails e telefones achados num texto (datadetectors.c)
gcc -w -O1 -fno-builtin -DMOS_HOST_TEST -I userland/libsystem -I userland/libsystem/kshim -I kernel/include \
    tools/datadetectors_hosttest.c -o $HT_TMP/datadetectors_host
# FontServices: faces de sfnt/ttcf com o leitor que confere limites (fontservices.c)
gcc -w -O1 -fno-builtin -DMOS_HOST_TEST -I userland/libsystem -I userland/libsystem/kshim -I kernel/include \
    tools/fontservices_hosttest.c -o $HT_TMP/fontservices_host
$HT_TMP/fontservices_host "$ROOT"
$HT_TMP/datadetectors_host
# SkyLight/CGS: notificações, iterador de janelas, tags, cursores registrados, Space e tela únicos
gcc -std=gnu11 -O1 -w -ffreestanding -fno-builtin -DMOS_LIBSYS_SYSCALL -I userland/libsystem/kshim -I userland/libsystem/fsinc \
    -I kernel/include -I userland/libsystem -c userland/libsystem/cg_skylight.c -o $HT_TMP/cg_skylight.o
gcc -std=gnu11 -O1 -Wall -I kernel/include tools/cg_skylight_host.c $HT_TMP/cg_skylight.o -o $HT_TMP/cg_skylight_host
$HT_TMP/cg_skylight_host > $HT_TMP/cg_skylight_host.log || { cat $HT_TMP/cg_skylight_host.log; exit 1; }
tail -1 $HT_TMP/cg_skylight_host.log

# OpenGL por software: fixed function, GLSL (core e compat), texturas, FBO, UBO, transform feedback, imaging e GLU
L=userland/libsystem
# exp10: no libSystem do mOS e na glibc; no macOS o nome é __exp10
HOSTMATH=()
[ "$(uname -s)" = Darwin ] && HOSTMATH=(-Dexp10=__exp10 -Dexp10f=__exp10f)
gcc -std=gnu11 -O1 -w -fno-builtin "${HOSTMATH[@]}" -I tools/hostinc -I $L -o $HT_TMP/gl_host tools/gl_host.c tools/gl_host_glsl.c tools/gl_host_glu.c \
    $L/gl_ctx.c $L/gl_buf.c $L/gl_tex.c $L/gl_fbo.c $L/gl_raster.c $L/gl_tess.c $L/gl_ffp.c $L/gl_misc.c $L/gl_eval.c $L/gl_arbprog.c $L/gl_debug.c $L/gl_glsl.c $L/gl_glsl_tr.c \
    $L/gl_glsl_pre.c $L/gl_imaging.c $L/glu_mos.c $L/glu_mipmap.c $L/glu_nurbs.c $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread
$HT_TMP/gl_host > $HT_TMP/gl_host.log || { cat $HT_TMP/gl_host.log; exit 1; }
tail -1 $HT_TMP/gl_host.log

# MetalPerformanceShaders por software: Box, AreaMax/Min, Convolution, GaussianBlur (edgeMode, offset, clipRect, in place)
gcc -std=gnu11 -O1 -w -fno-builtin "${HOSTMATH[@]}" -I tools/hostinc -I $L -o $HT_TMP/mps_filters tools/mps_filters_host.c \
    $L/metalexec.c $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread
$HT_TMP/mps_filters > $HT_TMP/mps_filters.log || { cat $HT_TMP/mps_filters.log; exit 1; }
tail -1 $HT_TMP/mps_filters.log
# Metal por software: derivadas no fragmento (dfdx/dfdy/fwidth e lod implícita) por reexecução nos vizinhos
gcc -std=gnu11 -O1 -w -fno-builtin "${HOSTMATH[@]}" -I tools/hostinc -I $L -o $HT_TMP/metal_deriv tools/metal_deriv_host.c \
    $L/metalexec.c $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread
$HT_TMP/metal_deriv > $HT_TMP/metal_deriv.log || { cat $HT_TMP/metal_deriv.log; exit 1; }
tail -1 $HT_TMP/metal_deriv.log

kind_of() {
    local b
    b=$(od -An -t x1 -N 4 "$1" 2>/dev/null | tr -d ' \n')
    case "$b" in
        4d5a*|4D5A*) echo pe ;;
        7f454c46) echo elf ;;
        feedface|feedfacf|cefaedfe|cffaedfe|cafebabe|bebafeca) echo macho ;;
        *) echo other ;;
    esac
}

ver_of() {
    local v
    v=$("$1" version 2>/dev/null | head -1 || true)
    if printf '%s' "$v" | grep -Eq '^[0-9]+\.[0-9]+\.[0-9]+'; then
        printf '%s\n' "$v" | head -1
    else
        echo 0.0.0
    fi
}

# maior versão semver (a.b.c)
newer() {
    printf '%s\n%s\n' "$1" "$2" | sort -t. -k1,1n -k2,2n -k3,3n | tail -1
}

pick_zig() {
    local want=elf best="" bestv="0.0.0" c k v
    case "$(uname -s)" in
        Linux) want=elf ;;
        Darwin) want=macho ;;
        MINGW*|MSYS*|CYGWIN*) want=pe ;;
        *) want=elf ;;
    esac
    consider() {
        [ -n "$1" ] && [ -f "$1" ] || return 0
        k=$(kind_of "$1")
        if [ "$k" != "$want" ]; then
            echo "aviso: $1 é $k; este host precisa de $want" >&2
            return 0
        fi
        v=$(ver_of "$1")
        if [ -z "$best" ] || [ "$(newer "$bestv" "$v")" = "$v" ]; then
            best=$1
            bestv=$v
        fi
    }
    if [ -n "${MOS_ZIG:-}" ]; then
        consider "$MOS_ZIG"
        if [ -n "$best" ]; then
            echo "$best"
            return 0
        fi
    fi
    if command -v zig >/dev/null 2>&1; then consider "$(command -v zig)"; fi
    if [ -d "$ROOT/.tools" ]; then
        local d name cand
        for d in "$ROOT"/.tools/zig-*; do
            [ -d "$d" ] || continue
            for name in zig.exe zig; do
                cand="$d/$name"
                [ -f "$cand" ] || continue
                consider "$cand"
            done
        done
    fi
    if [ -z "$best" ]; then
        echo "zig ELF não encontrado. MOS_ZIG, PATH ou .tools/zig-* (binário ELF, não a primeira pasta)." >&2
        return 1
    fi
    echo "zig: $best (elf, $bestv)" >&2
    echo "$best"
}

ZIG=$(pick_zig)
# o zig do PATH pode ser um link (~/.local/bin/zig -> .../zig-x86_64-linux-0.17.1/zig): lib/ fica ao lado do binário real
ZIGDIR=$(dirname "$(readlink -f "$ZIG")")
if [ ! -d "$ZIGDIR/lib/libunwind" ]; then
    ZIGDIR=$(dirname "$ZIGDIR")
fi
UW="$ZIGDIR/lib/libunwind"
if [ -d "$ZIGDIR/lib/libc/include/any-darwin-any" ]; then
    SYSINC="$ZIGDIR/lib/libc/include/any-darwin-any"
elif [ -d "$ZIGDIR/lib/libc/include/any-macos-any" ]; then
    SYSINC="$ZIGDIR/lib/libc/include/any-macos-any"
else
    echo "libunwind: falta any-darwin-any e any-macos-any em $ZIGDIR" >&2
    exit 1
fi

echo "==> libc++ (LLVM, dylib Mach-O)"
export ZIG
bash "$MOS_TOOLS/build-libcxx.sh"

echo "==> libunwind ($ZIG)"
UWO="$OUT/libunwind-x86"
mkdir -p "$UWO"
APPLE=(--target=x86_64-apple-macos11-elf)
FALL=(--target=x86_64-unknown-none-elf -D__APPLE__ -D__MACH__ -D__ELF__)
COMMON=(-O2 -g0 -fPIC -mno-red-zone -fno-stack-protector -funwind-tables -D_LIBUNWIND_IS_NATIVE_ONLY -DNDEBUG -w -I"$UW/include" -isystem "$ZIGDIR/lib/include" -isystem "$SYSINC")
probe=$("$ZIG" clang "${APPLE[@]}" "${COMMON[@]}" -std=c11 -c "$UW/src/UnwindLevel1.c" -o "$UWO/probe.o" 2>&1) && probe_ok=1 || probe_ok=0
CTARGET=("${APPLE[@]}")
CDEF=()
if [ "$probe_ok" != 1 ]; then
    printf '%s\n' "$probe" | tee "$OUT/libunwind-alvo-erro.txt" >&2
    echo "libunwind: x86_64-apple-macos11-elf falhou neste zig. C/C++ usam x86_64-unknown-none-elf com -D__APPLE__ -D__MACH__ -D__ELF__." >&2
    if ! printf '%s' "$probe" | grep -Eq 'data layout|UnknownOperatingSystem|wordsize.h'; then
        echo "libunwind: erro fora do contorno conhecido" >&2
        exit 1
    fi
    CTARGET=("${FALL[@]}")
    rm -f "$UWO/probe.o"
fi
compile_uw() {
    local f=$1 x=()
    case "$f" in
        *.cpp) x=(-std=c++17 -fno-exceptions -fno-rtti -nostdinc++) ;;
        *.S) x=(-U__APPLE__ -U__MACH__) ;;
        *) x=(-std=c11) ;;
    esac
    local tgt=("${CTARGET[@]}")
    if [ "${f##*.}" = S ]; then tgt=("${APPLE[@]}"); fi
    if ! "$ZIG" clang "${tgt[@]}" "${COMMON[@]}" "${x[@]}" -c "$UW/src/$f" -o "$UWO/$f.o" 2>"$UWO/$f.err"; then
        if [ "${f##*.}" = S ]; then
            "$ZIG" clang --target=x86_64-unknown-none-elf "${COMMON[@]}" "${x[@]}" -c "$UW/src/$f" -o "$UWO/$f.o"
        else
            cat "$UWO/$f.err" >&2
            return 1
        fi
    fi
}
for f in libunwind.cpp UnwindLevel1.c UnwindLevel1-gcc-ext.c UnwindRegistersSave.S UnwindRegistersRestore.S; do
    compile_uw "$f"
done

echo "==> unw_hosttest (API pública da libunwind no host)"
# o cxx_unwind.c é o desenrolador x86_64 do libSystem (DWARF e registradores do x86): só num host x86_64
if [ "$(uname -m)" = x86_64 ]; then
cc -O1 -fno-omit-frame-pointer -funwind-tables -rdynamic \
    -I"$ROOT/userland/libsystem" \
    "$ROOT/tools/unw_hosttest.c" "$ROOT/userland/libsystem/cxx_unwind.c" "$ROOT/userland/libsystem/unw_alias.S" \
    -ldl -o "$OUT/unw_hosttest"
"$OUT/unw_hosttest"
else
    echo "unw_hosttest: pulado (host $(uname -m); o desenrolador testado é o do x86_64)"
fi

echo "==> libdispatch, runtime de blocos e Unicode do libSystem (testes de host)"
sh "$MOS_TOOLS/dispatch_hosttest.sh"
sh "$MOS_TOOLS/blocks_hosttest.sh"
sh "$MOS_TOOLS/objcrt_hosttest.sh"
cc -DMOS_HOST_TEST -O1 "$ROOT/userland/libsystem/swiftrt.c" "$ROOT/tools/swiftrt_hosttest.c" -o "$OUT/swiftrt_hosttest"
"$OUT/swiftrt_hosttest"

echo "==> runtime Swift do Grok (teste de host)"
bash "$MOS_TOOLS/swift-rt-grok-teste.sh" "$ZIG" "$OUT/swift-rt-grok"

echo "==> libSystem.mos"
# x86_64: _Unwind_* fica em cxx_unwind.c. UnwindLevel1.c repete esses nomes; o resto do libunwind fica.
LS_SRC=()
for f in "$ROOT"/userland/libsystem/*.c "$ROOT"/userland/libsystem/*.S; do
    [ -f "$f" ] || continue
    # sqlite3.c pede assert.h/stdio.h. Compila com o shim, fora do -I do resto.
    case "$f" in
        */sqlite3_mos.c) continue ;;
    esac
    LS_SRC+=("$f")
done
# audiodec.c e o SQLite usam o shim de host-audio, fora do -I do resto.
# Raise/Resume/GetIP, os seis _Unwind extras e __unw_getcontext ficam em cxx_unwind.c.
# Sem UnwindLevel1.c, sem UnwindLevel1-gcc-ext.c e sem UnwindRegistersSave.S.
"$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib \
    -fpie -mno-red-zone -Wall -Wno-unused-parameter -Wno-incompatible-library-redeclaration -Wno-builtin-requires-header \
    -I"$ROOT/userland/host-audio/shim" -I"$ROOT/userland/libsystem" \
    -c "$ROOT/userland/host-audio/audiodec.c" -o "$OUT/audiodec.o"
# Opus (libopus) e AAC (FDK AAC) com as cascas: docs/midia-plano.md
bash "$MOS_TOOLS/build-midia.sh" "$OUT" "$ZIG" "$ZIGDIR" "$(( JOBS < 2 ? JOBS : 2 ))" x86_64
mapfile -t MIDIA_OBJS < "$OUT/midia-x86_64/objs.txt"
"$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib \
    -fpie -mno-red-zone -Wall -Wno-unused-parameter -Wno-incompatible-library-redeclaration -Wno-builtin-requires-header \
    -Wno-unused-function -Wno-unused-variable -Wno-unreachable-code \
    -I"$ROOT/userland/host-audio/shim" -I"$ROOT/userland/libsystem" \
    -c "$ROOT/userland/libsystem/sqlite3_mos.c" -o "$OUT/sqlite3_mos.o"
# compression.c entra no ELF. MOS_LIBSYSTEM usa o cz_raw_* de compression_z.c
# (já na lista) em vez de incluir o .c de novo. liblzma (0BSD) e Brotli (MIT)
# compilam no mesmo link; o kshim cobre o que o freestanding não traz.
XZ="$ROOT/userland/third_party/xz"
BR="$ROOT/userland/third_party/brotli"
comp_one() {
    "$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib \
        -fpie -mno-red-zone -Wall -Wno-unused-parameter -Wno-incompatible-library-redeclaration -Wno-builtin-requires-header \
        -Wno-unused-function -Wno-unused-variable \
        -DHAVE_CONFIG_H -DTUKLIB_SYMBOL_PREFIX=lzma_ \
        -I"$ROOT/userland/libsystem/kshim" -I"$ROOT/userland/libsystem/kshim/xz-config" \
        -I"$ROOT/userland/libsystem" -I"$ROOT/userland/third_party/zlib" \
        -I"$ROOT/userland/third_party/lz4" -I"$ROOT/userland/third_party/lzfse" \
        -I"$XZ" -I"$XZ/src/liblzma/api" -I"$XZ/src/liblzma/common" -I"$XZ/src/liblzma/check" \
        -I"$XZ/src/liblzma/lz" -I"$XZ/src/liblzma/rangecoder" -I"$XZ/src/liblzma/lzma" \
        -I"$XZ/src/liblzma/delta" -I"$XZ/src/liblzma/simple" -I"$XZ/src/common" \
        -I"$BR/c/include" \
        -include "$ROOT/userland/libsystem/kshim/math.h" \
        -isystem "$ZIGDIR/lib/include" \
        "$@" || return 1
}
comp_one -DMOS_LIBSYSTEM -c "$ROOT/userland/frameworks/libcompression/compression.c" -o "$OUT/compression.o"
for pair in \
    lz4.c:lz4.o lz4hc.c:lz4hc.o lz4frame.c:lz4frame.o xxhash.c:xxhash.o
do
    src="${pair%%:*}"; obj="${pair##*:}"
    comp_one -c "$ROOT/userland/third_party/lz4/$src" -o "$OUT/$obj"
done
for pair in \
    lzfse_decode.c:lzfse_decode.o lzfse_decode_base.c:lzfse_decode_base.o \
    lzfse_encode.c:lzfse_encode.o lzfse_encode_base.c:lzfse_encode_base.o lzfse_fse.c:lzfse_fse.o \
    lzvn_decode_base.c:lzvn_decode_base.o lzvn_encode_base.c:lzvn_encode_base.o
do
    src="${pair%%:*}"; obj="${pair##*:}"
    comp_one -c "$ROOT/userland/third_party/lzfse/$src" -o "$OUT/$obj"
done
LZMA_OBJS=()
while IFS= read -r src; do
    base=$(basename "$src" .c)
    case "$base" in
        crc_clmul_consts_gen|crc32_small|crc64_small|tuklib_exit|tuklib_mbstr_fw|tuklib_mbstr_nonprint|tuklib_mbstr_width|tuklib_mbstr_wrap|tuklib_open_stdxxx|tuklib_progname|stream_decoder_mt|stream_encoder_mt) continue ;;
    esac
    comp_one -c "$src" -o "$OUT/lzma_${base}.o"
    LZMA_OBJS+=("$OUT/lzma_${base}.o")
done < <(find "$XZ/src/liblzma" "$XZ/src/common" -name '*.c' | sort)
BR_OBJS=()
while IFS= read -r src; do
    base=$(basename "$src" .c)
    comp_one -c "$src" -o "$OUT/br_${base}.o"
    BR_OBJS+=("$OUT/br_${base}.o")
done < <(find "$BR/c/common" "$BR/c/dec" "$BR/c/enc" -name '*.c' | sort)
comp_one -c "$ROOT/userland/libsystem/compression_z.c" -o "$OUT/compression_z.o"
echo "==> compression no ELF (ida e volta pelos símbolos)"
# liga os .o ELF x86_64 do próprio libSystem com o cc do host: só num Linux x86_64
if [ "$(uname -s)-$(uname -m)" = Linux-x86_64 ]; then
cc -O2 -I"$ROOT/userland/third_party/zlib" \
    "$ROOT/tools/compression_libsystem_host.c" \
    "$OUT/compression.o" "$OUT/compression_z.o" \
    "$OUT/lz4.o" "$OUT/lz4hc.o" "$OUT/lz4frame.o" "$OUT/xxhash.o" \
    "$OUT/lzfse_decode.o" "$OUT/lzfse_decode_base.o" "$OUT/lzfse_encode.o" \
    "$OUT/lzfse_encode_base.o" "$OUT/lzfse_fse.o" "$OUT/lzvn_decode_base.o" "$OUT/lzvn_encode_base.o" \
    "${LZMA_OBJS[@]}" "${BR_OBJS[@]}" \
    -lm -o "$OUT/compression_libsystem_host"
"$OUT/compression_libsystem_host"
else
    echo "compression no ELF: pulado (host $(uname -s) $(uname -m); os objetos são ELF x86_64)"
fi
echo "==> libcompression contra o /usr/lib/libcompression.dylib (teste de host, só no macOS)"
ht "$MOS_TOOLS/compression_mac_test.sh" ht_bash "$OUT/compression-mac-test"
echo "==> CoreData.framework contra o Core Data do macOS (teste de host, só no macOS)"
ht "$MOS_TOOLS/coredata_dylib_hosttest.sh" ht_bash "$OUT/coredata-dylib-hosttest"
echo "==> libm (musl 1.2.5, MIT; teste de host contra a glibc)"
bash "$MOS_TOOLS/build-libm-musl.sh" "$ZIG" x86_64 "$OUT/libm-x86" "$JOBS"
mapfile -t LIBM_OBJS < "$OUT/libm-x86/objs.txt"
ht "$MOS_TOOLS/libm_hosttest.sh" ht_bash "$OUT/libm-hosttest" "$OUT/libm-x86"
echo "==> libc_bsd (random BSD, ffs/fls, lldiv, NXArchInfo, backtrace; teste de host)"
ht "$MOS_TOOLS/libc_bsd_hosttest.sh" ht_bash "$OUT/libc-bsd-hosttest"
echo "==> compiler-rt __int128 <-> ponto flutuante, libmacho swap_*, SPI de blocos (testes de host)"
ht "$MOS_TOOLS/int128_fp_hosttest.sh" ht_bash "$OUT/int128-fp-hosttest"
ht "$MOS_TOOLS/macho_swap_hosttest.sh" ht_bash "$OUT/macho-swap-hosttest"
ht "$MOS_TOOLS/blocks_spi_hosttest.sh" ht_bash "$OUT/blocks-spi-hosttest"
ht "$MOS_TOOLS/getopt_hosttest.sh" ht_bash "$OUT/getopt-hosttest"
ht "$MOS_TOOLS/wprintf_hosttest.sh" ht_bash "$OUT/wprintf-hosttest"
ht "$MOS_TOOLS/wstdio_hosttest.sh" ht_bash "$OUT/wstdio-hosttest"
ht "$MOS_TOOLS/locale_hosttest.sh" ht_bash "$OUT/locale-hosttest"
ht "$MOS_TOOLS/numlocale_hosttest.sh" ht_bash "$OUT/numlocale-hosttest"
ht "$MOS_TOOLS/strftime_hosttest.sh" ht_bash "$OUT/strftime-hosttest"
echo "==> strtod/strtof/strtold/wcstod (floatscan do musl) e %f/%e/%g/%a (fmt_fp do musl): testes de host contra o macOS"
ht "$MOS_TOOLS/strtod_hosttest.sh" ht_bash "$OUT/strtod-hosttest"
ht "$MOS_TOOLS/printf_fp_hosttest.sh" ht_bash "$OUT/printf-fp-hosttest"
echo "==> multibyte (UTF-8 estrito, estado parcial; teste de host)"
ht "$MOS_TOOLS/multibyte_hosttest.sh" ht_bash "$OUT/multibyte-hosttest"
echo "==> wctype largo (tabelas Unicode do musl; teste de host)"
ht "$MOS_TOOLS/wctype_hosttest.sh" ht_bash "$OUT/wctype-hosttest"
echo "==> rand48 (família drand48 vs glibc; teste de host)"
ht "$MOS_TOOLS/rand48_hosttest.sh" ht_bash "$OUT/rand48-hosttest"
echo "==> libc de apps (swab/putenv/getproto/getloadavg...; teste de host)"
ht "$MOS_TOOLS/libc_apps_hosttest.sh" ht_bash "$OUT/libc-apps-hosttest"
echo "==> libc do corpus (wide wcs*/pthread attr/getsect*fromheader_64/swap_fat; teste de host)"
ht "$MOS_TOOLS/libc_corpus_hosttest.sh" ht_bash "$OUT/libc-corpus-hosttest"
# codesign ad-hoc do mOS (userland/cli-macos/codesign.c) contra o codesign do macOS, byte a byte; só no macOS
ht "$MOS_TOOLS/codesign_test.sh" env TMPDIR="$HT_TMP" sh
# lsbom/mkbom (userland/pkg/bom.c) contra o lsbom e o mkbom do macOS nos recibos do sistema; só no macOS
ht "$MOS_TOOLS/bom_test.sh" env TMPDIR="$HT_TMP" sh
# ditto (cópia, --bom, -c -k e -x -k) contra o ditto do macOS; só no macOS
ht "$MOS_TOOLS/ditto_test.sh" env TMPDIR="$HT_TMP" sh
echo "==> libc do corpus 2 (complex cexp/clog/cpow/catanh/OSAtomicEnqueue/tmpnam; teste de host)"
ht "$MOS_TOOLS/libc_corpus2_hosttest.sh" ht_bash "$OUT/libc-corpus2-hosttest"
echo "==> funopen (fluxo stdio por callbacks de cookie; teste de host)"
ht "$MOS_TOOLS/funopen_hosttest.sh" ht_bash "$OUT/funopen-hosttest"
echo "==> libc do corpus 3 (getpass/readpassphrase + wide stdio swprintf/fwprintf/fputws; teste de host)"
ht "$MOS_TOOLS/libc_corpus3_hosttest.sh" ht_bash "$OUT/libc-corpus3-hosttest"
echo "==> libc do corpus 4 (ndbm, memstream, hash, strfmon, inet_net_pton, simd, complexos; teste de host)"
ht "$MOS_TOOLS/libc_corpus4_hosttest.sh" ht_bash "$OUT/libc-corpus4-hosttest"
echo "==> readline do libedit e opções do CUPS (teste de host)"
ht "$MOS_TOOLS/readline_cups_hosttest.sh" ht_bash "$OUT/readline-cups-hosttest"
echo "==> libedit nativo: history, el_*, tok_* contra a saída do libedit do macOS (teste de host)"
ht "$MOS_TOOLS/libedit_hosttest.sh" ht_bash "$OUT/libedit-hosttest"
echo "==> serviços ausentes e libc pequena (vis, wordexp, TXT do DNS-SD, GLU; teste de host)"
ht "$MOS_TOOLS/services_corpus_hosttest.sh" ht_bash "$OUT/services-corpus-hosttest"
echo "==> libpcap: arquivos pcap/pcapng, BPF e nomes, contra o libpcap do host quando existe (teste de host)"
ht "$MOS_TOOLS/libpcap_hosttest.sh" ht_bash "$OUT/libpcap-hosttest"
echo "==> IOUSBHost: percorrer descritores USB (configuração, BOS) e campos de endpoint (teste de host)"
ht "$MOS_TOOLS/iousbhost_desc_hosttest.sh" ht_bash "$OUT/iousbhost-desc-hosttest"
echo "==> Security: hash da assinatura do certificado (SecCertificateGetSignatureHashAlgorithm; teste de host)"
ht "$MOS_TOOLS/sighashtest.sh" ht_bash "$OUT/sighash-test"
echo "==> StoreKit 2 em Swift: sem loja, payload JWS, VerificationResult (teste de host)"
ht "$MOS_TOOLS/storekit2test.sh" ht_bash "$OUT/storekit2-test"
echo "==> Security: assinatura de código (CodeDirectory, páginas, cdhash, CMS) contra o codesign (teste de host)"
ht "$MOS_TOOLS/seccodetest.sh" ht_bash "$OUT/seccode-test"
ht "$MOS_TOOLS/secreqtest.sh" ht_bash "$OUT/secreq-test"
echo "==> Foundation: NSPredicate/NSExpression e KVC de coleção (@sum, @avg...) contra o macOS (teste de host)"
ht "$MOS_TOOLS/fdn_pred_hosttest.sh" ht_bash "$OUT/fdn-pred-hosttest"
ht "$MOS_TOOLS/fdn_predconv_hosttest.sh" ht_bash "$OUT/fdn-predconv-hosttest"   # #Predicate -> NSPredicate (só no macOS)
ht "$MOS_TOOLS/kvo_hosttest.sh" ht_bash "$OUT/kvo-hosttest"   # KVO do kvo.c contra a Foundation do macOS (só no macOS)
ht "$MOS_TOOLS/fdn_kvocustom_hosttest.sh" ht_bash "$OUT/fdn-kvocustom-hosttest"   # NSKeyValueObservingCustomization do overlay Swift (só no macOS)
echo "==> Accelerate: vImage (inclui YpCbCr de tom médio), vDSP, vBigNum, posv/gels (testes de host)"
cc -O1 -w -o "$OUT/accelerate_vimage_test" "$ROOT/tools/accelerate_vimage_test.c" "$ROOT/userland/libsystem/accelerate_vimage.c" -lm
"$OUT/accelerate_vimage_test"
echo "==> Accelerate: BLAS de referência (nível 1, s/c nível 2/3, nomes x_, x e x\$NEWLAPACK; teste de host)"
cc -O1 -w -o "$OUT/accelerate_blas_ref_test" "$ROOT/tools/accelerate_blas_ref_test.c" \
    "$ROOT/userland/libsystem/accelerate_blasref.c" "$ROOT/userland/libsystem/accelerate_blas.c" -lm
"$OUT/accelerate_blas_ref_test"
echo "==> Accelerate: LinearAlgebra (la_object_t; teste de host)"
if [ "$(uname)" = Darwin ]; then   # o accelerate_linearalgebra.c cria classes ObjC: no host, as do libobjc do macOS
    cc -O1 -w -DMOS_HOST_TEST -o "$OUT/accelerate_la_test" "$ROOT/tools/accelerate_la_test.c" "$ROOT/userland/libsystem/accelerate_linearalgebra.c" "$ROOT/tools/accelerate_la_host_shim.c" -lobjc
    "$OUT/accelerate_la_test"
else
    echo "accelerate_la_test: pulado (precisa do libobjc do macOS)"
fi
echo "==> Accelerate: vImage/vDSP das lacunas (escala ARGBFFFF/16U, convolução com viés, vsort, vlint...; teste de host)"
cc -O1 -w -o "$OUT/accelerate_vimage_vdsp2_test" "$ROOT/tools/accelerate_vimage_vdsp2_test.c" \
    "$ROOT/userland/libsystem/accelerate_mais.c" "$ROOT/userland/libsystem/accelerate_corpus.c" \
    "$ROOT/userland/libsystem/accelerate_corpus2.c" "$ROOT/userland/libsystem/accelerate_wa.c" \
    "$ROOT/userland/libsystem/accelerate_vdsp_resto.c" -lm
"$OUT/accelerate_vimage_vdsp2_test"
echo "==> AudioToolbox: AudioQueue offline (SetOfflineRenderFormat/OfflineRender) e MusicDeviceSysEx; teste de host"
cc -std=gnu11 -O1 -w -fno-builtin -I"$ROOT/userland/libsystem/kshim" -I"$ROOT/userland/libsystem" -I"$ROOT/kernel/include" \
    -c "$ROOT/userland/libsystem/coreaudio.c" -o "$OUT/aqo_ca.o"
cc -O1 -w -o "$OUT/audioqueue_offline_test" "$ROOT/tools/audioqueue_offline_test.c" "$OUT/aqo_ca.o" \
    "$ROOT/tools/audioconverter_host_stubs.c" -lm -lpthread
"$OUT/audioqueue_offline_test"
echo "==> AudioToolbox: layouts de canal (ChannelLayoutForTag/Bitmap, TagForChannelLayout, ChannelMap...; teste de host)"
if [ "$(uname)" = Darwin ]; then   # no macOS, cada resposta é comparada com o AudioToolbox de verdade
    cc -O1 -w -DMOS_HOST_TEST -o "$OUT/audio_layout_test" "$ROOT/tools/audio_layout_test.c" "$ROOT/userland/libsystem/audio_layout.c" -framework AudioToolbox
else
    cc -O1 -w -DMOS_HOST_TEST -o "$OUT/audio_layout_test" "$ROOT/tools/audio_layout_test.c" "$ROOT/userland/libsystem/audio_layout.c"
fi
"$OUT/audio_layout_test"
echo "==> AVFAudio: AVAudioChannelLayout (teste de host com runtime mínimo)"
cc -std=gnu11 -O1 -w -fno-builtin -I"$ROOT/userland/libsystem/kshim" -I"$ROOT/userland/libsystem" -I"$ROOT/kernel/include" \
    -c "$ROOT/userland/libsystem/avaudio_layout.c" -o "$OUT/avaudio_layout_t.o"
cc -O1 -w -DMOS_HOST_TEST -o "$OUT/avaudio_layout_test" "$ROOT/tools/avaudio_layout_test.c" "$OUT/avaudio_layout_t.o" "$ROOT/userland/libsystem/audio_layout.c"
"$OUT/avaudio_layout_test"
echo "==> AVFoundation: rampas do AVAudioMixInputParameters e CMTimeAdd (teste de host contra o AVFoundation do macOS)"
if [ "$(uname)" = Darwin ]; then
    clang -fobjc-arc -O1 -w -I"$ROOT/userland/libsystem" -o "$OUT/avaudiomix_test" "$ROOT/tools/avaudiomix_test.m" \
        "$ROOT/userland/libsystem/avaudiomix_core.c" "$ROOT/userland/libsystem/cmtime.c" -framework AVFoundation -framework CoreMedia -framework Foundation
    "$OUT/avaudiomix_test" "$OUT"
else
    echo "avaudiomix_test: pulado (o oráculo é o AVFoundation do macOS)"
fi
ht "$MOS_TOOLS/accelerate_corpus_test.sh" ht_bash "$OUT/accelerate-corpus-test"
echo "==> Accelerate do corpus (2 apps): vImage de rotação/composição/convolução, CVPixelBuffer e FFT complexa (teste de host)"
ht "$MOS_TOOLS/accelerate_corpus2_test.sh" ht_bash "$OUT/accelerate-corpus2-test"
echo "==> libffi do mOS (teste de host; só roda em macOS arm64, o mesmo PCS do libSystem arm64)"
ht "$MOS_TOOLS/ffi_mos_test.sh" ht_bash "$OUT/ffi-mos-test"
echo "==> NaturalLanguage: NLTokenizer/NLTagger (teste de host; só no macOS, contra o Foundation de verdade)"
ht "$MOS_TOOLS/naturallanguage_host_test.sh" ht_bash "$OUT/naturallanguage-host-test"
echo "==> libresolv: ns_initparse/ns_parserr (teste de host)"
ht "$MOS_TOOLS/resolv_ns_test.sh" ht_bash "$OUT/resolv-ns-test"
echo "==> libarchive do mOS: tar/zip/cpio/ar, filtros (zstd, compress, lzip, uu...), disco e match, contra o libarchive e as ferramentas do host (teste de host)"
ht "$MOS_TOOLS/libarchive_mos_test.sh" ht_bash "$OUT/libarchive-mos-test"
echo "==> FSEvents (varredura e journal do kernel) e DiskArbitration (testes de host)"
gcc -std=c11 -O1 -DFSE_HOST "$ROOT/tools/fseventstest.c" -o "$HT_TMP/fseventstest" -pthread
(cd "$HT_TMP" && ./fseventstest)
ht "$MOS_TOOLS/fsevents_kernel_test.sh" sh
ht "$MOS_TOOLS/diskarb_test.sh" sh
echo "==> nomes NFD do HFS+ -> NFC do VFS (utf8_compose do dfs.c) contra o unicodedata do Python (teste de host)"
ht "$MOS_TOOLS/nfc_compose_test.sh" ht_bash "$OUT/nfc-compose-test"
# drivers de FS do kernel com o macOS de oráculo (fsck_hfs/fsck_msdos e hdiutil; ~2 min, anexa imagens): só com MOS_FS_ORACULO=1
if [ "${MOS_FS_ORACULO:-0}" = 1 ]; then
    bash "$MOS_TOOLS/fs_macos_oracle_test.sh" "$OUT/fs-oracle-test" > "$HT_TMP/fs_oracle.log" 2>&1 || { tail -40 "$HT_TMP/fs_oracle.log"; exit 1; }
    tail -1 "$HT_TMP/fs_oracle.log"
fi
echo "==> libbz2 do mOS: compressor (bzip2_enc.c) contra o libbz2 do host (teste de host)"
ht "$MOS_TOOLS/bzip2_enc_hosttest.sh" ht_bash "$OUT/bzip2-enc-hosttest"
echo "==> GLU do mOS: tesselador, gluProject e quádricas (teste de host)"
ht "$MOS_TOOLS/glu_mos_test.sh" ht_bash "$OUT/glu-mos-test"
echo "==> expat (parse de XML real; teste de host)"
ht "$MOS_TOOLS/expat_hosttest.sh" ht_bash "$OUT/expat-hosttest"
echo "==> gethostbyname/gethostbyname2 sobre getaddrinfo (teste de host)"
ht "$MOS_TOOLS/gethostby_hosttest.sh" ht_bash "$OUT/gethostby-hosttest"
# UnwindLevel1.c, UnwindLevel1-gcc-ext.c, UnwindRegistersSave.S e libunwind.cpp repetem cxx_unwind.c.
"$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -static -no-pie \
    -fpie -mno-red-zone -Wall -Wno-unused-parameter -Wno-incompatible-library-redeclaration -Wno-builtin-requires-header \
    -I"$ROOT/userland/libsystem/kshim" -I"$ROOT/userland/libsystem/fsinc" -I"$ROOT/kernel/include" \
    -isystem "$ZIGDIR/lib/include" \
    -Wl,--image-base=0x400000100000 -Wl,-e,cx_start -Wl,--no-gc-sections \
    "${LS_SRC[@]}" "$OUT/audiodec.o" "$OUT/sqlite3_mos.o" "${MIDIA_OBJS[@]}" \
    "$OUT/compression.o" "$OUT/lz4.o" "$OUT/lz4hc.o" "$OUT/lz4frame.o" "$OUT/xxhash.o" \
    "$OUT/lzfse_decode.o" "$OUT/lzfse_decode_base.o" "$OUT/lzfse_encode.o" \
    "$OUT/lzfse_encode_base.o" "$OUT/lzfse_fse.o" "$OUT/lzvn_decode_base.o" "$OUT/lzvn_encode_base.o" \
    "${LZMA_OBJS[@]}" "${BR_OBJS[@]}" "${LIBM_OBJS[@]}" \
    -o "$OUT/libSystem.mos"
python3 "$MOS_TOOLS/patch-ehframe.py" "$OUT/libSystem.mos"
HASH=$(sha256sum "$OUT/libSystem.mos" | cut -c1-16)
BLOB="$ROOT/kernel/compat/libsystem_blob.S"
python3 - "$BLOB" "$HASH" <<'PY'
import pathlib, re, sys
p, h = pathlib.Path(sys.argv[1]), sys.argv[2]
t = p.read_text(encoding="utf-8", errors="surrogateescape")
line = "/* libSystem.mos sha256: %s */\n" % h
t = re.sub(r"(?m)^/\* libSystem\.mos sha256: [0-9A-Fa-f]+ \*/\n?", "", t)
if not t.startswith(line):
    p.write_text(line + t, encoding="utf-8")
PY
mkdir -p "$ROOT/build"
if [ "$(readlink -f "$OUT/libSystem.mos")" != "$(readlink -f "$ROOT/build/libSystem.mos")" ]; then
    cp -f "$OUT/libSystem.mos" "$ROOT/build/libSystem.mos"
fi

echo "==> overlay Darwin (teste de host)"
bash "$MOS_TOOLS/darwin-swift-teste.sh" "$ZIG" "$OUT/darwin-swift"

echo "==> dispatch_block e swift_task (teste de host)"
bash "$MOS_TOOLS/runtime-block-task-teste.sh" "$ZIG" "$OUT/runtime-block-task"

echo "==> Foundation sobre a ICU: locale, fuso, calendário e formatters (teste de host)"
bash "$MOS_TOOLS/fdn-i18n-teste.sh" "$OUT/fdn-i18n"

echo "==> compositor: sombra em cache igual à direta e tempo por quadro (teste de host)"
# o gfx.c do kernel usa SSE (emmintrin.h): o teste só compila num host x86_64
if [ "$(uname -m)" = x86_64 ]; then
"$ZIG" cc -O2 -ffreestanding -fno-builtin -mno-red-zone -fshort-wchar -I"$ROOT/kernel/include" -I"$ROOT" -std=gnu11 -w \
    -c "$ROOT/kernel/gfx/gfx.c" -o "$OUT/gfx_host.o"
"$ZIG" cc -O2 -I"$ROOT/kernel/include" -I"$ROOT" -std=gnu11 -w "$ROOT/tools/compositor_bench_host.c" "$OUT/gfx_host.o" -lm \
    -o "$OUT/compositor_bench_host"
"$OUT/compositor_bench_host" 10
else
    echo "compositor_bench_host: pulado (host $(uname -m); o gfx.c usa SSE)"
fi

echo "==> kernel"
mapfile -t KSRC < <(find "$ROOT/kernel" -type f \( -name '*.c' -o -name '*.S' \) | sort)
"$ZIG" cc -target x86_64-uefi-msvc -O2 -g0 -ffreestanding -fno-stack-protector -fno-stack-check -mno-stack-arg-probe \
    -mno-red-zone -fshort-wchar -fno-sanitize=all -fno-strict-aliasing -nostdlib -I"$ROOT/kernel/include" -I"$ROOT" -std=gnu11 \
    -Wall -Wextra -Wno-unused-parameter -Wno-unused-function -Wno-sign-compare \
    -Wno-missing-field-initializers -Wno-unused-command-line-argument \
    "${KSRC[@]}" -o "$OUT/BOOTX64.EFI"

echo "==> mkimg (cc do host, sem .exe)"
cc -O2 "$ROOT/tools/mkimg.c" -o "$OUT/mkimg"

echo "==> programas de usuário"
ESP="$OUT/esp"
rm -rf "$ESP"
mkdir -p "$ESP/EFI/BOOT" "$ESP/mOS/Sistema/Programas" "$ESP/mOS/usr/bin"
cp -f "$OUT/BOOTX64.EFI" "$ESP/EFI/BOOT/BOOTX64.EFI"
cp -a "$ROOT/root/mOS/." "$ESP/mOS/"
# firmware de dispositivos (Intel e Realtek Wi-Fi/Bluetooth, do linux-firmware, redistribuível; licenças junto)
if [ -d "$ROOT/firmware" ]; then
    mkdir -p "$ESP/mOS/Sistema/Firmware"
    cp -a "$ROOT/firmware/." "$ESP/mOS/Sistema/Firmware/"
fi
rm -rf "$ESP/mOS/mOS"
if [ -d "$ESP/mOS/Users" ]; then
    if ! find "$ESP/mOS/Users" -type f | grep -q .; then
        rm -rf "$ESP/mOS/Users"
    fi
fi
for p in "$ROOT"/userland/*.c; do
    name=$(basename "$p" .c)
    if ! "$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -nostdlib -fno-stack-protector -fno-pic -mcmodel=large -static \
        -Wl,--image-base=0x400000000000 -Wl,-e,_start -Wno-unused-function -I"$ROOT/userland" -I"$ROOT/kernel/include" \
        "$p" -o "$ESP/mOS/Sistema/Programas/$name"; then
        echo "aviso: userland/$name.c não entrou na imagem" >&2
    fi
done
if [ -d "$ROOT/userland/cli-macos" ]; then
    for c in "$ROOT"/userland/cli-macos/*.c; do
        [ -f "$c" ] || continue
        name=$(basename "$c" .c)
        bindir=usr/bin
        case "$name" in installer|pkgutil) bindir=usr/sbin ;; esac   # como no macOS: /usr/sbin/installer
        mkdir -p "$ESP/mOS/$bindir"
        if ! "$ZIG" cc -target x86_64-macos -O2 -I"$ROOT/userland/pkg" "$c" -o "$ESP/mOS/$bindir/$name" -Wl,-undefined,dynamic_lookup; then
            echo "aviso: /$bindir/$name não compilou" >&2
        fi
    done
    # /bin/sh: os lançadores "#!/bin/sh" dos bundles e o "sh -c" do Node/Electron (userland/cli-macos/sh.c)
    if [ -f "$ESP/mOS/usr/bin/sh" ]; then mkdir -p "$ESP/mOS/bin"; cp -f "$ESP/mOS/usr/bin/sh" "$ESP/mOS/bin/sh"; fi
fi

echo "==> a64rt (tradutor dos binários darwin-arm64)"
A64SRC=()
while IFS= read -r f; do A64SRC+=("$f"); done < <(find "$ROOT/userland/a64" "$ROOT/userland/a64rt" -type f \( -name '*.c' -o -name '*.S' \) | sort)
mkdir -p "$ESP/mOS/Sistema/Biblioteca/a64"
"$ZIG" cc -target x86_64-freestanding-none -O2 -g0 -ffreestanding -fno-stack-protector -nostdlib -static -no-pie -fpie \
    -mcx16 -Wall -Wno-unused-function -Wno-unused-parameter -fno-strict-aliasing \
    -DA64_RUNTIME_MOS -DA64_HAVE_JIT -I"$ROOT/userland/a64" -I"$ROOT/userland/a64rt" \
    -Wl,--image-base=0x400041000000 -Wl,-e,_start \
    "${A64SRC[@]}" -o "$ESP/mOS/Sistema/Biblioteca/a64/a64rt.mos"
echo "==> libSystem arm64 (tools/build-libsystem-arm64.sh)"
MOS_A64_OUT="$OUT" bash "$MOS_TOOLS/build-libsystem-arm64.sh"   # pelo bash do PATH: no macOS o /bin/bash é o 3.2, sem mapfile
cp -f "$OUT/libSystem-arm64.mos" "$ESP/mOS/Sistema/Biblioteca/a64/libSystem.mos"

echo "==> /usr/lib (libc++ do LLVM, zlib 1.3.2, SQLite e libcurl 8.23.0; não são stub)"
# O mesmo do build.ps1: libsqlite3 (WhatsApp, Core Data), libz e libcurl (/usr/lib/libcurl.4.dylib, sem
# libcurl.dylib) e o bundle de CAs em /usr/share/curl/cacert.pem (CURL_CA_BUNDLE de tools/libcurl/curl_config.h).
MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-libcxx.sh"
MOS_ZIG="$ZIG" sh "$MOS_TOOLS/build-libz.sh"
MOS_ZIG="$ZIG" sh "$MOS_TOOLS/build-sqlite.sh"
MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-libcurl.sh"
mkdir -p "$ESP/mOS/usr/lib" "$ESP/mOS/usr/share/zlib" "$ESP/mOS/usr/share/curl"
cp -f "$MOS_LIBCXX_BUILD/libcxx/libc++.1.dylib" "$ESP/mOS/usr/lib/libc++.1.dylib"
cp -f "$ROOT/build/zlib-x86_64/libz.1.dylib" "$ESP/mOS/usr/lib/libz.1.dylib"
cp -f "$ROOT/build/sqlite/libsqlite3.dylib" "$ESP/mOS/usr/lib/libsqlite3.dylib"
# libxml2 2.13.8 (MIT): o WhatsApp liga htmlReadMemory, xmlReadMemory e xmlXPath* em /usr/lib/libxml2.2.dylib.
if MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-libxml2.sh" "$ROOT/build/libxml2/libxml2.2.dylib"; then
    mkdir -p "$ESP/mOS/usr/share/libxml2"
    cp -f "$ROOT/build/libxml2/libxml2.2.dylib" "$ESP/mOS/usr/lib/libxml2.2.dylib"
    cp -f "$ROOT/.tools/libxml2-2.13.8/Copyright" "$ESP/mOS/usr/share/libxml2/Copyright"
else
    echo "aviso: libxml2 não compilou; /usr/lib/libxml2.2.dylib fica de fora" >&2
fi
# expat 2.6.4 (MIT): apps do corpus ligam XML_ParserCreate/XML_Parse/XML_Set*Handler em /usr/lib/libexpat.1.dylib.
if MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-expat.sh" "$ROOT/build/expat/libexpat.1.dylib"; then
    mkdir -p "$ESP/mOS/usr/share/expat"
    cp -f "$ROOT/build/expat/libexpat.1.dylib" "$ESP/mOS/usr/lib/libexpat.1.dylib"
    cp -f "$ROOT/.tools/expat-2.6.4/COPYING" "$ESP/mOS/usr/share/expat/COPYING"
else
    echo "aviso: expat não compilou; /usr/lib/libexpat.1.dylib fica de fora" >&2
fi
cp -f "$ROOT/build/curl-x86_64/libcurl.4.dylib" "$ESP/mOS/usr/lib/libcurl.4.dylib"
cp -f "$ROOT/build/zlib-x86_64/LICENSE" "$ESP/mOS/usr/share/zlib/LICENSE"
cp -f "$ROOT/build/curl-x86_64/COPYING" "$ESP/mOS/usr/share/curl/COPYING"
cp -f "$ROOT/build/curl-x86_64/LICENSE.mbedtls" "$ESP/mOS/usr/share/curl/LICENSE.mbedtls"
cp -f "$ROOT/assets/certs/cacert.pem" "$ESP/mOS/usr/share/curl/cacert.pem"
# ICU4C 74.2 como /usr/lib/libicucore.A.dylib e os dados em /usr/share/icu (tools/build-icu.sh, porte do build-icu.ps1):
# NSLocale, NSCalendar, formatters e transformações de NSString do libSystem, e o Intl do Claude Code.
if MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-icu.sh" --jobs 2; then
    mkdir -p "$ESP/mOS/usr/share/icu"
    cp -f "$ROOT/build/icu/libicucore.A.dylib" "$ESP/mOS/usr/lib/libicucore.A.dylib"
    cp -f "$ROOT/build/icu/icudt74l.dat" "$ESP/mOS/usr/share/icu/icudt74l.dat"
    cp -f "$ROOT/build/icu/LICENSE" "$ESP/mOS/usr/share/icu/LICENSE" 2>/dev/null || true
else
    echo "build: libicucore não compilou" >&2; exit 1
fi

echo "==> git (/usr/bin/git, /usr/libexec/git-core; do fonte, com a libz e a libcurl acima)"
MOS_ZIG="$ZIG" MOS_JOBS="$(( JOBS < 2 ? JOBS : 2 ))" bash "$MOS_TOOLS/build-git.sh"
cp -a "$ROOT/build/git-x86_64/mos/." "$ESP/mOS/"

echo "==> libswift"
# Runtime real (swift-6.4.2) quando a toolchain e o fonte estão em .tools/. Sem isso, o stage completa com stub.
# Fora do CI, baixa a toolchain e o fonte (SHA-256 conferido) se faltarem: sem eles a imagem saía com as
# libswift* stub e sem Combine.framework. MOS_SWIFT_FETCH=0 desliga; no CI só com MOS_SWIFT_FETCH=1.
if [ "${MOS_SWIFT_FETCH:-}" = 1 ] || { [ -z "${MOS_SWIFT_FETCH:-}" ] && [ -z "${CI:-}" ]; }; then
    bash "$MOS_TOOLS/fetch-swift-toolchain.sh" || echo "aviso: toolchain Swift 6.4.2 não baixou; as libswift* continuam stub" >&2
fi
# Linux: o clang do swift-frontend achava o /usr/include da glibc (tgmath.h) e o módulo Darwin não compilava; o
# wrapper põe -Xcc -nostdlibinc em cada -frontend (tools/swift-fe-linux.sh). Os scripts Swift leem o SWIFTC.
if [ "$(uname -s)" != Darwin ] && [ -z "${SWIFTC:-}" ] && [ -x "$ROOT/.tools/swift-6.4.2/usr/bin/swift-frontend" ]; then
    SWIFTC=$(bash "$MOS_TOOLS/swift-fe-linux.sh" "$ROOT/.tools/swift-6.4.2/usr/bin/swift-frontend" "$OUT/swift-fe") && export SWIFTC
fi
if [ -f "$MOS_TOOLS/build-libswift-real.sh" ]; then
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-libswift-real.sh" || echo "aviso: build-libswift-real.sh falhou; o que faltar continua stub" >&2
fi
# Frameworks ObjC do mOS (UIKit do Catalyst, CoreData, ImageIO...) e o Combine (OpenCombine como módulo
# "Combine") na mesma raiz das dylibs Swift; o cp -a abaixo leva tudo para a imagem.
MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-frameworks-objc.sh" || echo "aviso: algum framework ObjC não compilou" >&2
if [ -f "$MOS_SWIFT_BUILD/objc/dylib/usr/lib/swift/libswiftCore.dylib" ]; then
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-swift-combine.sh" || echo "aviso: Combine.framework não compilou" >&2
fi
# Foundation Swift real (swift-foundation; libswiftFoundation, _StringProcessing, UniformTypeIdentifiers, Observation):
# sem ele URL, Data, Date... dos apps caem nos stubs zerados do libSystem. Depois do Combine: com o módulo Combine o
# swift-foundation conforma JSONEncoder/JSONDecoder a TopLevelEncoder/Decoder, como na Apple, e liga o Combine.framework
if [ -f "$MOS_SWIFT_BUILD/objc/dylib/usr/lib/swift/libswiftCore.dylib" ]; then
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-swift-foundation-objc.sh" || echo "aviso: Foundation Swift não compilou; continua o stub" >&2
fi
# overlays Swift dos frameworks fechados (Network, CoreMedia, CoreAudio, AVFoundation, ScreenCaptureKit...): depois do Foundation
if [ -f "$MOS_SWIFT_BUILD/objc/dylib/usr/lib/swift/libswiftCore.dylib" ]; then
    # AppleArchive importa SymmetricKey e P256 do módulo Swift de CryptoKit.
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-frameworks-objc.sh" "" "CryptoKit" || echo "aviso: CryptoKit não compilou antes do AppleArchive" >&2
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-swift-overlays-sdk.sh" || echo "aviso: overlays Swift do SDK (Network, CoreMedia, AVFoundation...) não compilaram" >&2
fi
# frameworks cujo overlay Swift importa o Foundation acima (arquivo swift-needs, ex.: CloudKit): segunda passada.
# Antes dela, o DeveloperToolsSupport sozinho: o overlay do AppKit e o SwiftUI importam o módulo dele e a passada
# segue a ordem alfabética (o AppKit viria antes e ficaria adiado)
if [ -e "$MOS_SWIFT_BUILD/objc/overlays/Foundation.swiftmodule" ]; then
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-frameworks-objc.sh" "" "DeveloperToolsSupport" || echo "aviso: DeveloperToolsSupport não compilou" >&2
    precisa=$(cd "$ROOT/userland/frameworks" && grep -l . */swift-needs 2>/dev/null | cut -d/ -f1 | paste -sd, -)
    [ -n "$precisa" ] && { MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-frameworks-objc.sh" "" "$precisa" || echo "aviso: overlay Swift de $precisa não compilou" >&2; }
fi
# overlay Swift do UIKit do Catalyst (/System/iOSSupport/usr/lib/swift/libswiftUIKit.dylib): importa o Foundation acima
if [ -e "$MOS_SWIFT_BUILD/objc/overlays/Foundation.swiftmodule" ]; then
    MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-swift-uikit-objc.sh" || echo "aviso: libswiftUIKit não compilou" >&2
fi
# SwiftUI.framework (OpenSwiftUI e dependências fixados por commit e SHA-256): depois do Foundation e do Combine acima
if [ -e "$MOS_SWIFT_BUILD/objc/overlays/Foundation.swiftmodule" ]; then
    MOS_ZIG="$ZIG" python3 "$MOS_TOOLS/build-swiftui-objc.py" || echo "aviso: SwiftUI.framework não compilou" >&2
    # frameworks que importam o SwiftUI (arquivo swiftui-needs, ex.: TipKit): terceira passada, depois dele
    precisa=$(cd "$ROOT/userland/frameworks" && ls */swiftui-needs 2>/dev/null | cut -d/ -f1 | paste -sd, -)
    [ -n "$precisa" ] && { MOS_ZIG="$ZIG" bash "$MOS_TOOLS/build-frameworks-objc.sh" "" "$precisa" || echo "aviso: $precisa não compilou" >&2; }
fi
if [ -f "$ROOT/build/universal-swift/usr/lib/swift/libswiftCore.dylib" ]; then
    cp -a "$ROOT/build/universal-swift/." "$ESP/mOS/"
elif [ -d "$MOS_SWIFT_BUILD/objc/dylib" ]; then
    # os frameworks ObjC (UIKit, WebKit, CoreData, ImageIO...) entram mesmo sem o libswiftCore real;
    # antes só iam junto com ele e, sem toolchain Swift, a imagem ficava sem nenhum
    cp -a "$MOS_SWIFT_BUILD/objc/dylib/." "$ESP/mOS/"
fi
sh "$MOS_TOOLS/stage-libswift.sh" "$ESP/mOS/usr/lib/swift"

echo "==> Virtualization.framework"
VZSRC="$ROOT/userland/frameworks/Virtualization/Virtualization.m"
VZOUT="$OUT/vz"
VZDIR="$ESP/mOS/System/Library/Frameworks/Virtualization.framework/Versions/A"
mkdir -p "$VZOUT" "$VZDIR"
vz_one() {
    "$ZIG" cc -target "$1" -O2 -shared -x objective-c -I"$ROOT/userland/sdk/include" -I"$ROOT/userland/frameworks/Virtualization" \
        -Wno-objc-root-class -Wno-objc-method-access "$VZSRC" -o "$2" \
        -Wl,-install_name,/System/Library/Frameworks/Virtualization.framework/Versions/A/Virtualization \
        -Wl,-undefined,dynamic_lookup
}
if vz_one x86_64-macos "$VZOUT/Virtualization.x86" && vz_one aarch64-macos "$VZOUT/Virtualization.arm"; then
    python3 - "$VZDIR/Virtualization" "$VZOUT/Virtualization.x86" "$VZOUT/Virtualization.arm" <<'PY'
import pathlib, struct, sys
out, *srcs = sys.argv[1:]
slices = []
for p in srcs:
    b = pathlib.Path(p).read_bytes()
    if struct.unpack_from("<I", b, 0)[0] != 0xFEEDFACF:
        raise SystemExit(p + " nao e Mach-O fino")
    cpu, sub = struct.unpack_from("<II", b, 4)
    align = 14 if cpu == 0x0100000C else 12
    slices.append((cpu, sub, align, b))
off = 8 + 20 * len(slices)
parts = []
for cpu, sub, align, b in slices:
    a = 1 << align
    if off % a:
        off += a - (off % a)
    parts.append((cpu, sub, align, off, b))
    off += len(b)
buf = bytearray()
def be(v):
    buf.extend(struct.pack(">I", v & 0xFFFFFFFF))
be(0xCAFEBABE); be(len(parts))
for cpu, sub, align, o, b in parts:
    be(cpu); be(sub); be(o); be(len(b)); be(align)
for cpu, sub, align, o, b in parts:
    if len(buf) < o:
        buf.extend(b"\0" * (o - len(buf)))
    buf.extend(b)
pathlib.Path(out).write_bytes(buf)
PY
else
    echo "aviso: Virtualization.framework não compilou" >&2
fi

echo "==> StoreKit.framework"
SKSRC="$ROOT/userland/frameworks/StoreKit/StoreKit.m"
SKOUT="$OUT/storekit"
SKDIR="$ESP/mOS/System/Library/Frameworks/StoreKit.framework/Versions/A"
mkdir -p "$SKOUT" "$SKDIR"
sk_one() {
    "$ZIG" cc -target "$1" -O2 -shared -x objective-c -I"$ROOT/userland/sdk/include" \
        -Wno-objc-root-class -Wno-objc-method-access "$SKSRC" -o "$2" \
        -Wl,-install_name,/System/Library/Frameworks/StoreKit.framework/Versions/A/StoreKit \
        -Wl,-undefined,dynamic_lookup
}
# a fatia de cada arquitetura: o binário do tools/build-swift-overlays-sdk.sh (StoreKit.m + a parte Swift do
# StoreKit 2) quando existe, senão só o StoreKit.m
sk_slice() {
    local ov="$MOS_SWIFT_BUILD/$2/dylib/System/Library/Frameworks/StoreKit.framework/Versions/A/StoreKit"
    if [ -f "$ov" ]; then cp -f "$ov" "$3"; else sk_one "$1" "$3"; fi
}
if sk_slice x86_64-macos objc "$SKOUT/StoreKit.x86" && sk_slice aarch64-macos objc-arm64 "$SKOUT/StoreKit.arm"; then
    python3 - "$SKDIR/StoreKit" "$SKOUT/StoreKit.x86" "$SKOUT/StoreKit.arm" <<'PY'
import pathlib, struct, sys
out, *srcs = sys.argv[1:]
slices = []
for p in srcs:
    b = pathlib.Path(p).read_bytes()
    if struct.unpack_from("<I", b, 0)[0] != 0xFEEDFACF:
        raise SystemExit(p + " nao e Mach-O fino")
    cpu, sub = struct.unpack_from("<II", b, 4)
    align = 14 if cpu == 0x0100000C else 12
    slices.append((cpu, sub, align, b))
off = 8 + 20 * len(slices)
parts = []
for cpu, sub, align, b in slices:
    a = 1 << align
    if off % a:
        off += a - (off % a)
    parts.append((cpu, sub, align, off, b))
    off += len(b)
buf = bytearray()
def be(v):
    buf.extend(struct.pack(">I", v & 0xFFFFFFFF))
parts_n = len(parts)
buf.extend(struct.pack(">II", 0xCAFEBABE, parts_n))
for cpu, sub, align, o, b in parts:
    buf.extend(struct.pack(">IIIII", cpu & 0xFFFFFFFF, sub & 0xFFFFFFFF, o & 0xFFFFFFFF, len(b) & 0xFFFFFFFF, align & 0xFFFFFFFF))
for cpu, sub, align, o, b in parts:
    if len(buf) < o:
        buf.extend(b"\0" * (o - len(buf)))
    buf.extend(b)
pathlib.Path(out).write_bytes(buf)
PY
    echo "StoreKit.framework ok"
else
    echo "StoreKit.framework não compilou" >&2
    exit 1
fi

echo "==> CoreImage.framework"
bash "$MOS_TOOLS/build-coreimage.sh" "$ZIG" "$ESP/mOS"

# WebKit.framework do mOS (userland/frameworks/WebKit): WKWebView sobre o motor web do sistema e o WebKit
# legado (WebView, WebPreferences, WebArchive...). O mesmo que o build.ps1 põe na imagem.
echo "==> WebKit.framework"
WKDIR="$ESP/mOS/System/Library/Frameworks/WebKit.framework/Versions/A"
mkdir -p "$WKDIR"
"$ZIG" cc -target x86_64-macos -O2 -shared -x objective-c -I"$ROOT/userland/sdk/include" \
    -Wno-objc-root-class -Wno-objc-method-access "$ROOT/userland/frameworks/WebKit/WebKit.m" -o "$WKDIR/WebKit" \
    -Wl,-install_name,/System/Library/Frameworks/WebKit.framework/Versions/A/WebKit \
    -Wl,-undefined,dynamic_lookup
echo "WebKit.framework ok"

# JavaScriptCore.framework do mOS (userland/frameworks/JavaScriptCore): o motor JS do sistema (kernel/web/js_*.c, sem o
# DOM) no processo do app, com a API C (jsc_api.c) e a ObjC (JSC.m) do JavaScriptCore por cima
echo "==> JavaScriptCore.framework"
# jsc_build <alvo do zig> <raiz>: o framework em <raiz>/System/Library/Frameworks (x86_64 na ESP, arm64 na árvore arm64)
jsc_build() {
    local zt=$1 dir="$2/System/Library/Frameworks/JavaScriptCore.framework/Versions/A" obj="$OUT/jsc-obj-$1" f
    rm -rf "$obj"; mkdir -p "$dir" "$obj"
    for f in $(ls "$ROOT"/kernel/web/js_*.c | grep -v /js_dom.c) "$ROOT/kernel/web/util.c" "$ROOT/userland/frameworks/JavaScriptCore/jsc_api.c"; do
        "$ZIG" cc -target "$zt" -O2 -std=gnu11 -w -fno-builtin -fno-stack-protector -fvisibility=hidden \
            -I"$ROOT/kernel/include" -I"$ROOT" -c "$f" -o "$obj/$(basename "$f" .c).o" || return 1
    done
    "$ZIG" cc -target "$zt" -O2 -c -x objective-c -I"$ROOT/userland/sdk/include" -Wno-objc-root-class -Wno-objc-method-access \
        "$ROOT/userland/frameworks/JavaScriptCore/JSC.m" -o "$obj/JSC.o" || return 1
    "$ZIG" cc -target "$zt" -shared "$obj"/*.o -o "$dir/JavaScriptCore" \
        -Wl,-install_name,/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore \
        -Wl,-undefined,dynamic_lookup
}
jsc_build x86_64-macos "$ESP/mOS" || { echo "JavaScriptCore.framework não compilou" >&2; exit 1; }
echo "JavaScriptCore.framework ok"

# SafariServices.framework (userland/frameworks/SafariServices): a API das extensões do Safari num sistema sem Safari
echo "==> SafariServices.framework"
SSDIR="$ESP/mOS/System/Library/Frameworks/SafariServices.framework/Versions/A"
mkdir -p "$SSDIR"
"$ZIG" cc -target x86_64-macos -O2 -shared -x objective-c -I"$ROOT/userland/sdk/include" -Wno-objc-root-class -Wno-objc-method-access \
    "$ROOT/userland/frameworks/SafariServices/SafariServices.m" -o "$SSDIR/SafariServices" \
    -Wl,-install_name,/System/Library/Frameworks/SafariServices.framework/Versions/A/SafariServices -Wl,-undefined,dynamic_lookup
echo "SafariServices.framework ok"

# CryptoKit.framework: Swift com evolução de biblioteca contra a stdlib e o Foundation reais, na segunda passada de
# tools/build-frameworks-objc.sh (swift-needs: Foundation); x86_64 e arm64 entram juntos pelo cp -a das árvores acima.
echo "==> CryptoKit.framework"
if [ -f "$ESP/mOS/System/Library/Frameworks/CryptoKit.framework/Versions/A/CryptoKit" ]; then
    echo "CryptoKit.framework na imagem"
else
    echo "aviso: CryptoKit.framework não saiu de tools/build-frameworks-objc.sh (falta o Foundation Swift real?)" >&2
fi

# Apps de terceiros (WhatsApp, ChatGPT, Claude, Cursor...) não entram na imagem do sistema: vão para o disco de dados
# build/apps.img, feito só quando pedido por tools/build-apps-img.sh (docs/disco-de-apps.md).
rm -rf "$ESP/mOS/Aplicativos"
mkdir -p "$ESP/mOS/usr/lib"
cp -f "$MOS_LIBCXX_BUILD/libcxx/libc++.1.dylib" "$ESP/mOS/usr/lib/libc++.1.dylib"

# Processo arm64 do tradutor (docs/runtime-arm64-plano.md): o processo é inteiro arm64, então cada dylib de /usr/lib
# vai universal (x86_64 + arm64) e o carregador escolhe a fatia. As fatias arm64 saem dos mesmos scripts com
# MOS_ARCH=arm64; a libc++ arm64 já sai do build-libcxx.sh (build/libcxx-arm64).
echo "==> /usr/lib universal (x86_64 + arm64)"
MOS_ZIG="$ZIG" MOS_ARCH=arm64 sh "$MOS_TOOLS/build-libz.sh"
MOS_ZIG="$ZIG" MOS_ARCH=arm64 sh "$MOS_TOOLS/build-sqlite.sh"
MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-libcurl.sh"
LIPO=(python3 -I "$MOS_TOOLS/lipo-mos.py")
"${LIPO[@]}" -o "$ESP/mOS/usr/lib/libc++.1.dylib" "$MOS_LIBCXX_BUILD/libcxx/libc++.1.dylib" "$MOS_LIBCXX_BUILD/libcxx-arm64/libc++.1.dylib"
"${LIPO[@]}" -o "$ESP/mOS/usr/lib/libz.1.dylib" "$ROOT/build/zlib-x86_64/libz.1.dylib" "$ROOT/build/zlib-arm64/libz.1.dylib"
"${LIPO[@]}" -o "$ESP/mOS/usr/lib/libsqlite3.dylib" "$ROOT/build/sqlite/libsqlite3.dylib" "$ROOT/build/sqlite-arm64/libsqlite3.dylib"
"${LIPO[@]}" -o "$ESP/mOS/usr/lib/libcurl.4.dylib" "$ROOT/build/curl-x86_64/libcurl.4.dylib" "$ROOT/build/curl-arm64/libcurl.4.dylib"
MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-icu.sh" --jobs 2
"${LIPO[@]}" -o "$ESP/mOS/usr/lib/libicucore.A.dylib" "$ROOT/build/icu/libicucore.A.dylib" "$ROOT/build/icu-arm64/libicucore.A.dylib"
if [ -f "$ESP/mOS/usr/lib/libexpat.1.dylib" ]; then
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-expat.sh" "$ROOT/build/expat-arm64/libexpat.1.dylib"
    "${LIPO[@]}" -o "$ESP/mOS/usr/lib/libexpat.1.dylib" "$ROOT/build/expat/libexpat.1.dylib" "$ROOT/build/expat-arm64/libexpat.1.dylib"
fi
if [ -f "$ESP/mOS/usr/lib/libxml2.2.dylib" ]; then
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-libxml2.sh" "$ROOT/build/libxml2-arm64/libxml2.2.dylib"
    "${LIPO[@]}" -o "$ESP/mOS/usr/lib/libxml2.2.dylib" "$ROOT/build/libxml2/libxml2.2.dylib" "$ROOT/build/libxml2-arm64/libxml2.2.dylib"
fi
# Frameworks do mOS (userland/frameworks: UIKit, CoreData, WebKit, CoreImage...) com a fatia arm64: a mesma árvore do
# x86_64, compilada com MOS_ARCH=arm64, entra arquivo por arquivo nos Mach-O que já estão na ESP.
echo "==> frameworks universais (x86_64 + arm64)"
A64FW="$MOS_SWIFT_BUILD/objc-arm64/dylib"
# runtime Swift, overlays, Foundation Swift e Combine arm64 (as mesmas etapas do x86_64 acima, MOS_ARCH=arm64)
MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-libswift-real.sh" || echo "aviso: runtime Swift arm64 falhou" >&2
rm -rf "$A64FW/System"
if [ -f "$A64FW/usr/lib/swift/libswiftCore.dylib" ]; then
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-swift-combine.sh" || echo "aviso: Combine arm64 não compilou" >&2
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-swift-foundation-objc.sh" || echo "aviso: Foundation Swift arm64 não compilou" >&2
    # AppleArchive importa SymmetricKey e P256 do módulo Swift de CryptoKit.
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-frameworks-objc.sh" "$A64FW" "CryptoKit" || echo "aviso: CryptoKit não compilou antes do AppleArchive" >&2
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-swift-overlays-sdk.sh" || echo "aviso: overlays Swift do SDK arm64 não compilaram" >&2
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-frameworks-objc.sh" "$A64FW" "DeveloperToolsSupport,Symbols,UniformTypeIdentifiers" || echo "aviso: DeveloperToolsSupport/Symbols/UniformTypeIdentifiers arm64 não compilaram" >&2
    # o SwiftUI importa o CoreTransferable (swift-needs: UniformTypeIdentifiers, logo acima): sem o módulo Swift arm64,
    # o módulo clang vazio dele faz o canImport do upstream dar certo e o Never perde o Body
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-frameworks-objc.sh" "$A64FW" "CoreTransferable" || echo "aviso: CoreTransferable arm64 não compilou" >&2
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 python3 "$MOS_TOOLS/build-swiftui-objc.py" || echo "aviso: SwiftUI.framework arm64 não compilou" >&2
fi
MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-frameworks-objc.sh" "$A64FW" || echo "aviso: algum framework arm64 não compilou" >&2
# a passada acima segue a ordem alfabética: um overlay cujo swift-needs pede outro framework desta árvore que vem
# depois dele (o _StoreKit_SwiftUI e o StoreKit 2 de userland/frameworks/StoreKit) não acha o módulo e fica sem a
# fatia arm64 (o x86_64 refaz na passada do SwiftUI). Refaz só os que ficaram sem binário, agora com a dependência pronta
tarde=$(cd "$ROOT/userland/frameworks" && for d in */swift-needs; do
    n=${d%%/*}; [ -f "$n/overlay-only" ] && continue   # overlay-only (AppKit): nunca há binário de framework
    [ -e "$A64FW/System/Library/Frameworks/$n.framework/Versions/A/$n" ] && continue
    for m in $(grep -v '^#' "$d" | tr -d '\r'); do [ -d "$m" ] && { echo "$n"; break; }; done
done | paste -sd, -)
[ -n "$tarde" ] && { MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-frameworks-objc.sh" "$A64FW" "$tarde" || echo "aviso: $tarde arm64 não compilou" >&2; }
# overlays Swift do UIKit/PhotosUI do Catalyst (/System/iOSSupport/usr/lib/swift) e o JavaScriptCore, fatia arm64
if [ -e "$MOS_SWIFT_BUILD/objc-arm64/overlays/Foundation.swiftmodule" ]; then
    MOS_ZIG="$ZIG" MOS_ARCH=arm64 bash "$MOS_TOOLS/build-swift-uikit-objc.sh" || echo "aviso: libswiftUIKit arm64 não compilou" >&2
fi
jsc_build aarch64-macos "$A64FW" || echo "aviso: JavaScriptCore.framework arm64 não compilou" >&2
bash "$MOS_TOOLS/build-coreimage.sh" "$ZIG" "$A64FW" arm64
# o que só existe no arm64 (ex.: um runtime x86_64 que caiu no stub) entra só com a fatia arm64: sem isso as dylibs
# arm64 que dependem dele ficavam sem a dependência na imagem
"${LIPO[@]}" --copiar-sem-par --arvore "$ESP/mOS" "$A64FW" || echo "aviso: fatia arm64 sem par x86_64 na ESP (verificar-imagem-arm64.py lista)" >&2
# libswift* sem nenhum símbolo exportado (AppKit, UIKit, WebKit, CoreData, Network...): só existem para o LC_LOAD_DYLIB
# do app achar o arquivo. A fatia arm64 é a mesma dylib vazia, com o mesmo install_name, feita pelo zig.
A64VAZ="$OUT/libswift-vazias-arm64"
rm -rf "$A64VAZ"; mkdir -p "$A64VAZ/usr/lib/swift"
: > "$OUT/libswift-vazia.c"
for nome in $(awk '/^libswift.*\.dylib$/{if(d!=""&&n==0)print d; d=$0; n=0; next} /^[_$]/{n++} END{if(d!=""&&n==0)print d}' \
        "$ROOT/tools/libswift-stub-exports.txt"); do
    dst="$ESP/mOS/usr/lib/swift/$nome"
    [ -f "$dst" ] || continue
    python3 -I -B -c 'import sys; sys.path.insert(0, sys.argv[2]); import importlib; L = importlib.import_module("lipo-mos")
sys.exit(0 if any(c == L.CPU_ARM64 for c, _, _, _ in L.slices(open(sys.argv[1], "rb").read())) else 1)' "$dst" "$ROOT/tools" && continue
    "$ZIG" cc -target aarch64-macos -O2 -shared "$OUT/libswift-vazia.c" -o "$A64VAZ/usr/lib/swift/$nome" \
        -Wl,-install_name,/usr/lib/swift/$nome || echo "aviso: $nome arm64 não ligou" >&2
done
"${LIPO[@]}" --arvore "$ESP/mOS" "$A64VAZ" || echo "aviso: libswift vazias arm64 não entraram" >&2

KEY=${MOS_CHAVE_ATUALIZACAO:-$ROOT/tools/chave-atualizacao.semente}
REV=$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo local)
VER="0.1-$(date +%Y%m%d.%H%M)-$REV"
# o mkimg segue os links (Versions/Current -> A dos frameworks viram cópias) e arredonda cada arquivo para o cluster:
# find -L e + 1 KiB por arquivo. Se ainda faltar espaço, cresce 50% e tenta de novo (como o mosctl.py preparar)
BYTES=$(find -L "$ESP" "$ROOT/root-live" -type f -printf '%s\n' 2>/dev/null | awk '{s+=$1+1024} END {print s+0}')
MIB=$(( (BYTES * 5 / 4 + 1048575) / 1048576 ))
if [ "$MIB" -lt 128 ]; then MIB=128; fi
for tentativa in 1 2 3 4; do
    MIB=$(( (MIB + 15) / 16 * 16 ))
    echo "==> imagem ${MIB} MiB"
    rm -f "$OUT/mOS.img"
    if "$OUT/mkimg" "$OUT/mOS.img" "$ESP" "$MIB" --live-overlay "$ROOT/root-live" --key "$KEY" \
            --manifest-out "$OUT/manifesto.txt" --versao "$VER" 2> "$OUT/mkimg.err"; then
        cat "$OUT/mkimg.err" >&2; break
    fi
    cat "$OUT/mkimg.err" >&2
    grep -q "pequena demais" "$OUT/mkimg.err" && [ "$tentativa" -lt 4 ] || exit 1
    MIB=$(( MIB * 3 / 2 ))
done
echo "OK: $OUT/mOS.img"
ls -lh "$OUT/BOOTX64.EFI" "$OUT/mOS.img"
python3 "$MOS_TOOLS/verificar-imagem-apps.py" "$ESP"
# processo arm64 (docs/runtime-arm64-plano.md): toda biblioteca do sistema com fatia arm64 e dependências arm64 resolvidas
python3 -I "$MOS_TOOLS/verificar-imagem-arm64.py" "$ESP" || { echo "imagem sem o runtime arm64 completo (lista acima)" >&2; exit 1; }

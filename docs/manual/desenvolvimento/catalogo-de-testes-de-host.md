# Catálogo dos testes de host

Lista de todos os testes de host de `tools/`, agrupados por área: 383 arquivos (programas `.c` e scripts `.sh`/`.py`), contados em 2026-12-13. A lista saiu de uma varredura de `tools/` pelos padrões `*_host.c`, `*test*.c`, `*_test.sh`, `*_hosttest.sh`, `*-teste.sh`, `test-*.sh` e scripts Python de teste. Para cada arquivo, a varredura leu a descrição do comentário do topo e procurou quem o chama. Um arquivo novo fora desses padrões não aparece aqui.

Como ler a tabela de cada grupo:

- **O que testa**: resumo do comentário do topo do arquivo.
- **Quem roda ou cita**:
  - `build.sh`: o [tools/build.sh](../../../tools/build.sh) compila e roda o teste em todo build (no macOS, alguns são pulados: [testes.md](testes.md#o-que-o-buildsh-pula-no-macos));
  - um script: outro script de `tools/` chama ou cita o arquivo (em geral, é o script que o roda);
  - `o próprio script`: é um script que se roda direto;
  - `comando no topo`: o comando de compilar e rodar está no comentário do topo do arquivo;
  - `ver o arquivo`: não há comando pronto; leia o fonte (vários são partes do harness do machotest ou do Windows).

Antes de cada tabela vem o jeito de rodar o grupo. Os comandos `gcc` são copiados do `build.sh` ou do topo dos arquivos e rodam da raiz do repositório. Para os scripts, use `ZIG=$MOS_ZIG bash tools/<script> <pasta de saída>` quando o script pede o zig ([testes.md](testes.md#rodar-um-teste-de-host-sozinho)).

Os placares de 2026-12-13 citados nesta página saíram do log de um `tools/build-mac.sh` num Mac Apple silicon. Ficam fora dele os dois testes rodados à mão nesta documentação (`bootlog_test.sh` e `instalar-dual-boot-teste.sh`). A lista completa de placares está em [testes.md](testes.md#os-testes-do-buildsh).

| Grupo | Arquivos | Rodados pelo build.sh |
|---|---:|---:|
| [Núcleo: memória, processos, escalonador e syscalls](#núcleo-memória-processos-escalonador-e-syscalls) | 15 | 5 |
| [Interface: window server, compositor e ícones](#interface-window-server-compositor-e-ícones) | 4 | 2 |
| [Drivers: rede com fio, Wi-Fi e Bluetooth](#drivers-rede-com-fio-wi-fi-e-bluetooth) | 11 | 5 |
| [Drivers: USB, entrada, áudio e câmera USB, disco, ACPI e IOMMU](#drivers-usb-entrada-áudio-e-câmera-usb-disco-acpi-e-iommu) | 9 | 0 |
| [GPU AMD](#gpu-amd) | 12 | 10 |
| [Sistemas de arquivos, VFS, imagem de disco e instalação](#sistemas-de-arquivos-vfs-imagem-de-disco-e-instalação) | 39 | 0 |
| [Rede: TLS, HTTP, mnet, DNS e curl](#rede-tls-http-mnet-dns-e-curl) | 17 | 3 |
| [libc do libSystem (libm, BSD, multibyte, compressão, arquivos)](#libc-do-libsystem-libm-bsd-multibyte-compressão-arquivos) | 37 | 18 |
| [Serviços Darwin: Mach, launchd, kqueue, sysctl, XPC e IPC](#serviços-darwin-mach-launchd-kqueue-sysctl-xpc-e-ipc) | 18 | 9 |
| [Runtimes: blocos, libdispatch, Objective-C, C++ e unwind](#runtimes-blocos-libdispatch-objective-c-c-e-unwind) | 14 | 5 |
| [Swift: runtime, overlays e frameworks em Swift](#swift-runtime-overlays-e-frameworks-em-swift) | 23 | 3 |
| [Foundation, CoreFoundation, ICU e APIs legadas](#foundation-corefoundation-icu-e-apis-legadas) | 21 | 1 |
| [Gráficos: CoreGraphics, CoreText, PDF, ColorSync e QuartzCore](#gráficos-coregraphics-coretext-pdf-colorsync-e-quartzcore) | 19 | 0 |
| [Imagem e visão: ImageIO, CoreImage, Vision e QR](#imagem-e-visão-imageio-coreimage-vision-e-qr) | 16 | 0 |
| [OpenGL e Metal por software](#opengl-e-metal-por-software) | 5 | 2 |
| [Mídia: áudio, vídeo, captura e AV*](#mídia-áudio-vídeo-captura-e-av) | 56 | 0 |
| [Accelerate, BNNS, CoreML e NaturalLanguage](#accelerate-bnns-coreml-e-naturallanguage) | 13 | 4 |
| [Segurança: CommonCrypto, Keychain, certificados, CMS, CSSM, TCC e Gatekeeper](#segurança-commoncrypto-keychain-certificados-cms-cssm-tcc-e-gatekeeper) | 20 | 0 |
| [Acessibilidade, eventos e controle do computador](#acessibilidade-eventos-e-controle-do-computador) | 5 | 3 |
| [Motor web e JavaScriptCore](#motor-web-e-javascriptcore) | 3 | 0 |
| [Outros frameworks (CoreData, StoreKit, MapKit, Virtualization, Electron)](#outros-frameworks-coredata-storekit-mapkit-virtualization-electron) | 10 | 0 |
| [Tradutor arm64](#tradutor-arm64) | 9 | 0 |
| [Carregador Mach-O, dyld e machotest](#carregador-mach-o-dyld-e-machotest) | 7 | 0 |


### Núcleo: memória, processos, escalonador e syscalls

**Como rodar o grupo.** Os cinco marcados com `build.sh` rodam no começo do [tools/build.sh](../../../tools/build.sh). Para repetir só eles, copie as linhas do script, da raiz do repositório:

```bash
gcc -O2 -Wall -Wextra -I kernel/include tools/cred_host.c kernel/proc/cred.c -o /tmp/cred_host && /tmp/cred_host
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/vmcomp_host.c kernel/mm/vmcomp.c kernel/mm/swap.c -o /tmp/vmcomp_host && /tmp/vmcomp_host
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/futexq_host.c kernel/proc/futexq.c -o /tmp/futexq_host && /tmp/futexq_host
gcc -O2 -Wall -Wextra -I kernel/include tools/vmpolicy_host.c -o /tmp/vmpolicy_host && /tmp/vmpolicy_host
```

O `resto_host` tem a lista de fontes mais longa: copie a linha dele do `build.sh`. Os testes `*_host_test.c` que incluem `tools/host_*.h` (`bootstrap`, `qos`, `id_pread`, `gs`, `unix_lock` e `unix_gpu`) exercitam o harness do [machotest](testes.md#machotest). O `ptytest.c` é do Windows (`zig cc -target x86_64-windows-gnu`, comando no topo).

| Arquivo | O que testa | Como roda |
|---|---|---|
| [bootstrap_host_test.c](../../../tools/bootstrap_host_test.c) | bootstrap_* do harness (tools/host_bootstrap.h) contra as syscalls do kernel. | ver o arquivo |
| [cred_host.c](../../../tools/cred_host.c) | Teste de host: SETSIGDEF, SETSIGMASK, RESETIDS, modo do open e seteuid. | build.sh |
| [futexq_host.c](../../../tools/futexq_host.c) | Host: filas de futex (kernel/proc/futexq.c) contra a varredura antiga, e a prioridade do escalonador (smp_perf.h). | build.sh |
| [gpu_abi_test.c](../../../tools/gpu_abi_test.c) | Teste de host da ABI de GPU. Não sobe kernel, QEMU nem KVM. | ver o arquivo |
| [gs_host_test.c](../../../tools/gs_host_test.c) | Contrato do GS de threads novas que o machotest reproduz. | ver o arquivo |
| [id_pread_host_test.c](../../../tools/id_pread_host_test.c) | pread e identidades do harness (tools/host_id.h). | ver o arquivo |
| [ptytest.c](../../../tools/ptytest.c) | Teste no Windows da disciplina de linha e das sessões de kernel/proc/pty.c, sem QEMU. | comando no topo |
| [qos_host_test.c](../../../tools/qos_host_test.c) | QoS de threads do harness (tools/host_qos.h) contra as syscalls do kernel. | ver o arquivo |
| [quitpol_test.c](../../../tools/quitpol_test.c) | Host: a política de encerrar (GEV, SIGTERM, SIGKILL) sem o kernel. | ver o arquivo |
| [resto_host.c](../../../tools/resto_host.c) | Host: fchmod, vfork (tabela compartilhada), commpage, swap e FILEPORT_DUP2. | build.sh |
| [smpperf_host.c](../../../tools/smpperf_host.c) | Teste de host do escalonador (QoS, faixas, máscara de IPI) e do cache compartilhado do JIT. | ver o arquivo |
| [unix_gpu_host_test.c](../../../tools/unix_gpu_host_test.c) | Teste de host de SYS_UNIX e SYS_GPU, sem o processo Mach-O. | ver o arquivo |
| [unix_lock_host_test.c](../../../tools/unix_lock_host_test.c) | recv bloqueante no SYS_UNIX não segura a trava das outras syscalls. | ver o arquivo |
| [vmcomp_host.c](../../../tools/vmcomp_host.c) | Host: compressor de memória (kernel/mm/vmcomp.c) e swap comprimido (kernel/mm/swap.c). | build.sh |
| [vmpolicy_host.c](../../../tools/vmpolicy_host.c) | Host: política de memória (kernel/include/vmpolicy.h): pressão, rlimit e jetsam. | build.sh |

### Interface: window server, compositor e ícones

**Como rodar o grupo.** O `wmlevel_host` roda no começo do `build.sh`:

```bash
gcc -O2 -Wall -Wextra -fno-builtin -DMOS_HOST_TEST -I kernel/include -I kernel/ui tools/wmlevel_host.c -o /tmp/wmlevel_host && /tmp/wmlevel_host
```

O `compositor_bench_host` roda na etapa `==> compositor`, só num host x86_64 (o `gfx.c` usa SSE). Os dois `test-icones-*.c` têm o comando no topo.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [compositor_bench_host.c](../../../tools/compositor_bench_host.c) | Medição de host do compositor (kernel/gfx/gfx.c real), sem VM. | build.sh |
| [test-icones-dinamicos.c](../../../tools/test-icones-dinamicos.c) | Ícones dinâmicos com o carregador real, VFS e desenho instrumentados. | ver o arquivo |
| [test-icones-png.c](../../../tools/test-icones-png.c) | Host: decodifica os PNGs com o código real do kernel, sem iniciar o mOS. | ver o arquivo |
| [wmlevel_host.c](../../../tools/wmlevel_host.c) | Teste no Linux da ordem por nível e do foco do window server (kernel/ui/wmlevel.inc). | build.sh |

### Drivers: rede com fio, Wi-Fi e Bluetooth

**Como rodar o grupo.** Os cinco marcados rodam no começo do `build.sh`. O `rtw88_host` e o `rtw88_chip_host` leem o firmware de `firmware/rtw88` e a fixture de `tools/rtw88-fixture`:

```bash
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/include -I tools tools/r8169_host.c kernel/dev/r8169.c -o /tmp/r8169_host && /tmp/r8169_host
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include -I kernel/wifi/rtw88 tools/rtw88_host.c \
    kernel/wifi/rtw88/rtw_core.c kernel/wifi/rtw88/rtw_pwr.c kernel/wifi/rtw88/rtw8821c_table.c -o /tmp/rtw88_host
/tmp/rtw88_host firmware/rtw88/rtw8821c_fw.bin tools/rtw88-fixture/bb_8821ce_linux.txt | tail -1
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include tools/avrcp_host.c kernel/bt/avrcp.c -o /tmp/avrcp_host && /tmp/avrcp_host | tail -1
gcc -O1 -Wall -Wextra -DMOS_HOST_TEST -I tools -I kernel/include tools/sae_host.c kernel/wifi/sae.c \
    kernel/bt/p256.c kernel/net/crypto.c kernel/bt/smp_crypto.c kernel/wifi/wpa.c -o /tmp/sae_host && /tmp/sae_host 2>/dev/null | tail -1
```

O `ble_host.c` e o `btrtl_host.c` têm o comando `gcc` no topo. O `iwltest.c` lê o `.ucode` real da Intel.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [avrcp_host.c](../../../tools/avrcp_host.c) | Teste de host do servidor SDP e do alvo AVRCP (kernel/bt/avrcp.c). | build.sh |
| [ble_host.c](../../../tools/ble_host.c) | Teste de host do BLE central (kernel/bt/ble.c) contra um controlador e periféricos simulados | ver o arquivo |
| [btrtl_host.c](../../../tools/btrtl_host.c) | Carregador de firmware Bluetooth Realtek (kernel/bt/btrtl.c) e despacho por fabricante (kernel/bt/vendor.c) contra um controlador simulado. | comando no topo |
| [bttest.c](../../../tools/bttest.c) | Teste no host das funções do SMP (kernel/bt/smp_crypto.c) e do interpretador HID | ver o arquivo |
| [iwltest.c](../../../tools/iwltest.c) | Confere no host a leitura do firmware Intel (kernel/wifi/iwl_fw.c) com o .ucode real | ver o arquivo |
| [r8169_host.c](../../../tools/r8169_host.c) | Teste de host do driver r8169 (kernel/dev/r8169.c) contra um RTL8168H simulado. | build.sh |
| [rtw88_chip_host.c](../../../tools/rtw88_chip_host.c) | Teste de host do driver RTL8821CE inteiro (kernel/wifi/rtw88/rtw8821c.c) contra um chip simulado. | build.sh |
| [rtw88_host.c](../../../tools/rtw88_host.c) | Teste de host do núcleo do RTL8821CE (kernel/wifi/rtw88/rtw_core.c + tabelas). | build.sh |
| [sae_host.c](../../../tools/sae_host.c) | Teste de host do WPA3-SAE (kernel/wifi/sae.c) com os vetores do IEEE 802.11-2020, anexo J.10 | build.sh |
| [sbctest.c](../../../tools/sbctest.c) | Codificador SBC do Bluetooth (kernel/bt/sbc.c) com 2 s de tons gerados no teste. | ver o arquivo |
| [wifitest.c](../../../tools/wifitest.c) | Teste no host da criptografia do WPA2 (kernel/wifi/wpa.c) contra vetores padrão. | ver o arquivo |

### Drivers: USB, entrada, áudio e câmera USB, disco, ACPI e IOMMU

**Como rodar o grupo.** Nenhum roda no `build.sh`. Os de USB, HID e IOMMU têm no topo um `gcc` com ASan e UBSan, por exemplo:

```bash
gcc -O1 -fsanitize=address,undefined -DMOS_HOST_TEST -Ikernel/include tools/usb_iso_host.c -o /tmp/usb_iso && /tmp/usb_iso
```

Os núcleos UAC e UVC têm script próprio: `bash tools/uac_core_test.sh` e `bash tools/uvc_core_test.sh`.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [aml_host.c](../../../tools/aml_host.c) | Harness de host do interpretador AML (kernel/dev/aml.c) | ver o arquivo |
| [disktest.c](../../../tools/disktest.c) | Teste de host: fila, PRP/SGL e NCQ contra um dispositivo só em RAM. Não toca disco físico. | ver o arquivo |
| [hidcc_host.c](../../../tools/hidcc_host.c) | Teste de host do parser de teclas de mídia (kernel/dev/hid_cc.c) | comando no topo |
| [iommu_host.c](../../../tools/iommu_host.c) | Teste de host da tabela de páginas do AMD-Vi (kernel/dev/iommu_pt.c) | comando no topo |
| [uac_core_test.c](../../../tools/uac_core_test.c) | Teste de host do kernel/dev/uac_core.c: descritores UAC1/UAC2, faixas, escolha e conversão para 48 kHz estéreo. | [uac_core_test.sh](../../../tools/uac_core_test.sh) |
| [uac_core_test.sh](../../../tools/uac_core_test.sh) | Teste de host do núcleo UAC (kernel/dev/uac_core.c): descritores, faixas de taxa e conversão para 48 kHz estéreo. | o próprio script |
| [usb_iso_host.c](../../../tools/usb_iso_host.c) | Teste de host das contas do TD isócrono do xHCI (kernel/include/usb_iso.h) | comando no topo |
| [uvc_core_test.c](../../../tools/uvc_core_test.c) | Núcleo UVC (kernel/dev/uvc_core.c): descritores YUY2 + MJPEG, PROBE/COMMIT, escolha da alt e remontagem de quadros. | [uvc_core_test.sh](../../../tools/uvc_core_test.sh) |
| [uvc_core_test.sh](../../../tools/uvc_core_test.sh) | Teste de host do núcleo UVC (kernel/dev/uvc_core.c): descritores, PROBE/COMMIT, alt e remontagem. | o próprio script |

### GPU AMD

**Como rodar o grupo.** Os dez marcados rodam no começo do `build.sh` e imprimem a última linha do log (`amdgpu-host: N/N ok`...). Exemplo, copiado do script:

```bash
gcc -O2 -Wall -Wextra -DMOS_HOST_TEST -I kernel/dev/amdgpu tools/amdgpu_host.c kernel/dev/amdgpu/edid.c \
    kernel/dev/amdgpu/ucode.c -o /tmp/amdgpu_host
/tmp/amdgpu_host > /tmp/amdgpu_host.log || { cat /tmp/amdgpu_host.log; exit 1; }
tail -1 /tmp/amdgpu_host.log
```

O `amdgpu_hw_host` liga quase todo o `kernel/dev/amdgpu`: copie a linha inteira do `build.sh`. O `amdgpu_atom_host` aceita `MOS_VFCT=<cópia da VFCT>` para conferir um VBIOS real. O `amdcc_host.c` (compilador Metal para GCN) tem o comando no topo.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [airlower_test.c](../../../tools/airlower_test.c) | Lowering AIR: bitcode do clang do host no interpretador, comparado com o mesmo cálculo compilado do MSL. | comando no topo |
| [amdcc_host.c](../../../tools/amdcc_host.c) | Teste de host do compilador de kernels Metal -> GCN/GFX9 (userland/libsystem/amdcc.c). | comando no topo |
| [amdgpu_atom_host.c](../../../tools/amdgpu_atom_host.c) | Teste de host do interpretador ATOM (kernel/dev/amdgpu/atom.c) com um VBIOS montado à mão. | build.sh |
| [amdgpu_dcn_host.c](../../../tools/amdgpu_dcn_host.c) | Caminho de pixels do DCN 1.0 (dcn.c): programa a tela do zero e confere os registradores lidos num hardware real. | build.sh |
| [amdgpu_dcnbw_host.c](../../../tools/amdgpu_dcnbw_host.c) | Modelo de banda do DCN 1.0 (dcnbw.c + dcnbw_auto.c) contra um Picasso real. | build.sh |
| [amdgpu_dml1_host.c](../../../tools/amdgpu_dml1_host.c) | DML1 (kernel/dev/amdgpu/dml1.c) contra registradores lidos num Picasso real. | build.sh |
| [amdgpu_host.c](../../../tools/amdgpu_host.c) | Driver AMD (kernel/dev/amdgpu): EDID/CTA/DisplayID com um EDID real e cabeçalhos de firmware. | build.sh |
| [amdgpu_hw_host.c](../../../tools/amdgpu_hw_host.c) | Teste de host de kernel/dev/amdgpu/amdgpu.c contra um Picasso simulado. | build.sh |
| [amdgpu_pm4_host.c](../../../tools/amdgpu_pm4_host.c) | Teste de host do validador de PM4 do userland (kernel/dev/amdgpu/pm4check.c). | build.sh |
| [amdgpu_vbios_host.c](../../../tools/amdgpu_vbios_host.c) | Teste de host da leitura do VBIOS (kernel/dev/amdgpu/vbios.c): VFCT e tabelas atomfirmware. | build.sh |
| [amdisa_host.c](../../../tools/amdisa_host.c) | Montador GCN/GFX9 (amdisa.c): instruções conhecidas, registradores, RSRC1/2 e um kernel de compute inteiro. | build.sh |
| [amdws_host.c](../../../tools/amdws_host.c) | Driver de usuário da GPU AMD (amdws.c) com cada IB passando pelo validador real do kernel (pm4check.c). Sem GPU. | build.sh |

### Sistemas de arquivos, VFS, imagem de disco e instalação

**Como rodar o grupo.** Nenhum roda no `build.sh`. Os scripts deste grupo montam o VFS e os drivers reais em arquivos temporários. Nenhum toca disco físico:

```bash
sh tools/bootlog_test.sh
bash tools/instalar-dual-boot-teste.sh      # precisa de mtools para os 3 casos de "imagem do mkimg"
bash tools/mkimg-nomes-teste.sh             # precisa de cc e mtools
bash tools/dmgrw_test.sh
bash tools/hfsxattr_test.sh
bash tools/persistlazy_test.sh
bash tools/vfspaged_test.sh
```

No Mac em 2026-12-13, nesta documentação: `bootlog_test.sh` ok; `instalar-dual-boot-teste.sh` 26/29 (falta de mtools). O resto não foi rodado aqui.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [acl_test.c](../../../tools/acl_test.c) | Teste de host da ACL do libSystem (userland/libsystem/acl.c) | [acl_test.sh](../../../tools/acl_test.sh) |
| [acl_test.sh](../../../tools/acl_test.sh) | ACL do libSystem (acl.c) com os shims de tools/acl_host. | o próprio script |
| [attrlist_test.c](../../../tools/attrlist_test.c) | getattrlist/setattrlist/getattrlistbulk/statfs/renamex/clonefile/exchangedata/fsgetpath do libSystem sobre o VFS real do kernel. | [attrlist_test.sh](../../../tools/attrlist_test.sh) |
| [attrlist_test.sh](../../../tools/attrlist_test.sh) | Getattrlist/setattrlist/bulk/statfs/renamex/clonefile do libSystem sobre o VFS real do kernel, no host | o próprio script |
| [bootlog_test.c](../../../tools/bootlog_test.c) | Teste de host do kernel/fs/bootlog.c (log de boot em \EFI\mOS\boot.log, docs/instalar-no-pc.md). | [bootlog_test.sh](../../../tools/bootlog_test.sh) |
| [bootlog_test.sh](../../../tools/bootlog_test.sh) | Log de boot (kernel/fs/bootlog.c): 3 boots num disco falso, lidos pelo tools/ler-boot-log.py. | o próprio script |
| [dirsnap_host.c](../../../tools/dirsnap_host.c) | Teste de host do retrato de pasta do readdir (userland/libsystem/dirsnap.inc) | comando no topo |
| [diskarb_test.c](../../../tools/diskarb_test.c) | DiskArbitration do libSystem (diskarb.c) com CF e volumes falsos. | [diskarb_test.sh](../../../tools/diskarb_test.sh) |
| [diskarb_test.sh](../../../tools/diskarb_test.sh) | DiskArbitration do libSystem no host (CF e volumes falsos; a lógica é a do diskarb.c) | o próprio script |
| [dmgrw_test.c](../../../tools/dmgrw_test.c) | .dmg gravável de ponta a ponta: VFS, ponte, dfs, UDIF (kernel/fs/dmg.c) e HFS+/FAT reais. | [dmgrw_test.sh](../../../tools/dmgrw_test.sh) |
| [dmgrw_test.sh](../../../tools/dmgrw_test.sh) | .dmg gravável no kernel: UDRW HFS+ e imagem crua FAT32 montadas pelo VFS, gravadas e relidas. | o próprio script |
| [dmgtest.c](../../../tools/dmgtest.c) | Teste no host dos drivers de imagem de disco (kernel/fs). | [stage-apps-oficiais.sh](../../../tools/stage-apps-oficiais.sh), [stage-chrome.ps1](../../../tools/stage-chrome.ps1) |
| [fattest.c](../../../tools/fattest.c) | Teste no host do driver FAT32 (kernel/fs/fat.c). | ver o arquivo |
| [fattrim_test.c](../../../tools/fattrim_test.c) | TRIM do FAT (kernel/fs/fat.c): só descarta clusters depois de gravar a FAT nova, e só os que seguem livres. | comando no topo |
| [filemgr_test.c](../../../tools/filemgr_test.c) | Teste da File Manager do Carbon (userland/libsystem/filemgr.c) sobre o VFS real do kernel | [filemgr_test.sh](../../../tools/filemgr_test.sh) |
| [filemgr_test.sh](../../../tools/filemgr_test.sh) | File Manager do Carbon (FSRef, catálogo, forks, iteradores, FSFindFolder) do libSystem sobre o VFS real do kernel, no host | o próprio script |
| [fsevents_kernel_test.c](../../../tools/fsevents_kernel_test.c) | Teste de integração do FSEvents no modo journal: o fsevents_core.inc do mOS (o ramo que roda no sistema) | [fsevents_kernel_test.sh](../../../tools/fsevents_kernel_test.sh) |
| [fsevents_kernel_test.sh](../../../tools/fsevents_kernel_test.sh) | FSEvents do mOS (modo journal) sobre o VFS e o journal reais do kernel, no host | o próprio script |
| [fseventstest.c](../../../tools/fseventstest.c) | Teste de host do FSEventStream (userland/libsystem/fsevents_core.inc). | comando no topo |
| [fwlink_test.c](../../../tools/fwlink_test.c) | Host: reconhece o texto que o Windows grava no lugar do symlink de um .framework. | ver o arquivo |
| [hdiutil_test.sh](../../../tools/hdiutil_test.sh) | hdiutil do mOS no host: create em todos os formatos, verify, imageinfo, convert e checksum corrompido. | o próprio script |
| [hfsxattr_test.c](../../../tools/hfsxattr_test.c) | Atributos estendidos no HFS+ (kernel/fs/hfsplus.c e hfsplus_wr.c, drivers reais): inline, grande (fork) | [hfsxattr_test.sh](../../../tools/hfsxattr_test.sh) |
| [hfsxattr_test.sh](../../../tools/hfsxattr_test.sh) | Xattr no HFS+ com os drivers reais e o volimg check (verificador independente) nas duas imagens | o próprio script |
| [instalar-dual-boot-teste.sh](../../../tools/instalar-dual-boot-teste.sh) | Teste de host do instalador dual boot (tools/instalar-dual-boot.py) | [instalar-dual-boot.py](../../../tools/instalar-dual-boot.py) |
| [installer_test.sh](../../../tools/installer_test.sh) | /usr/sbin/installer e /usr/sbin/pkgutil do mOS, compilados no host, instalando pacotes gerados por tools/mkpkg.py | [mkpkg.py](../../../tools/mkpkg.py) |
| [loaderpath_host.c](../../../tools/loaderpath_host.c) | Teste de host do caminho do carregador EFI (kernel/fs/loaderpath.c). | comando no topo |
| [ls_lista_host.c](../../../tools/ls_lista_host.c) | Lista os bundles que o Launch Services registraria a partir de uma imagem do mkimg. | [test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh) |
| [mkimg-nomes-teste.sh](../../../tools/mkimg-nomes-teste.sh) | Teste de host dos nomes longos do mkimg: o que entra no staging tem de sair igual pelo mtools (leitor FAT de referência). | o próprio script |
| [pcache_hosttest.c](../../../tools/pcache_hosttest.c) | Teste no host do page cache, writeback e aio. Só arquivos temporários. | ver o arquivo |
| [pcache_pread_host.c](../../../tools/pcache_pread_host.c) | Page cache (kernel/fs/pcache.c) contra pread: 200 mil leituras pelo disco e por uma partição filha. | comando no topo |
| [persistlazy_test.c](../../../tools/persistlazy_test.c) | VFS sob demanda no volume do sistema (fs/persist.c, vfs*.c e fat.c reais): vnodes sem conteúdo no boot, leitura quando usados. | [persistlazy_test.sh](../../../tools/persistlazy_test.sh) |
| [persistlazy_test.sh](../../../tools/persistlazy_test.sh) | Roda o persistlazy_test.c (VFS sob demanda no volume do sistema). | o próprio script |
| [test-mkimg-ls.sh](../../../tools/test-mkimg-ls.sh) | Host: mkimg em streaming equivale ao mkimg que fazia calloc da imagem (7b65273) | o próprio script |
| [vfsmeta_test.c](../../../tools/vfsmeta_test.c) | Teste de host dos metadados do VFS (kernel/lib/vfs.c + kernel/lib/vfsmeta.c, código real do kernel) | comando no topo |
| [vfspaged_test.c](../../../tools/vfspaged_test.c) | VFS sob demanda no host: disco FAT32 (como o MOS-APPS) montado pelo dfs e publicado em /Volumes pelo VFS | [vfspaged_test.sh](../../../tools/vfspaged_test.sh) |
| [vfspaged_test.sh](../../../tools/vfspaged_test.sh) | VFS sob demanda: arquivo grande de um volume FAT32 (como o MOS-APPS) lido aos pedaços, sem ir inteiro para a RAM | o próprio script |
| [voltest.c](../../../tools/voltest.c) | Teste no host da escrita em volumes de /Volumes (kernel/fs/fat.c e hfsplus_wr.c pelas dfs_ops). | comando no topo |
| [volxattr_test.c](../../../tools/volxattr_test.c) | Xattr de ponta a ponta num volume HFS+ de /Volumes: VFS (kernel/lib/vfs*.c) + ponte (kernel/fs/vfs_bridge.c) | [volxattr_test.sh](../../../tools/volxattr_test.sh) |
| [volxattr_test.sh](../../../tools/volxattr_test.sh) | Roda o volxattr_test.c (xattr num volume HFS+ de /Volumes). | o próprio script |

### Rede: TLS, HTTP, mnet, DNS e curl

**Como rodar o grupo.** O `http_url_longa_host` roda no `build.sh`:

```bash
gcc -std=gnu11 -DMOS_HOST_TEST -I kernel/include -I tools tools/http_url_longa_host.c kernel/net/http.c -o /tmp/http_url_longa && /tmp/http_url_longa | tail -1
```

O `resolv_ns_test.sh` e o `gethostby_hosttest.sh` rodam pelo `ht` (o segundo é pulado no macOS). O `tlstest.c` tem no topo o comando do Windows (`zig cc -target x86_64-windows-gnu`). O `mnet_client_test.c` conversa com o [tools/mnet_http_servidor.py](../../../tools/mnet_http_servidor.py). O [tools/curl-tls-host.sh](../../../tools/curl-tls-host.sh) compila a curl 8.23.0 + mbed TLS 3.6.4 com a verificação ligada, só no Linux.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [dnsutil_hosttest.c](../../../tools/dnsutil_hosttest.c) | Teste de host de res_9_mkquery, dns_parse_packet e dns_free_reply (userland/libsystem/resolv.c). | comando no topo |
| [gethostby_hosttest.c](../../../tools/gethostby_hosttest.c) | libc_resolv_compat.c (gethostbyname e afins) sobre getaddrinfo falso no layout do macOS. | [gethostby_hosttest.sh](../../../tools/gethostby_hosttest.sh) |
| [gethostby_hosttest.sh](../../../tools/gethostby_hosttest.sh) | Teste de host de userland/libsystem/libc_resolv_compat.c. | build.sh |
| [http_url_longa_host.c](../../../tools/http_url_longa_host.c) | Teste de host do cliente HTTP do kernel (kernel/net/http.c) com URLs longas. | build.sh |
| [libcurl_mnet_test.c](../../../tools/libcurl_mnet_test.c) | Teste de host da libcurl do mOS (userland/libsystem/libcurl.c) sobre o mnet e o TLS do motor do mOS. | ver o arquivo |
| [mnet_client_test.c](../../../tools/mnet_client_test.c) | Teste de host do cliente mnet (mnet_client.c) com o motor TLS do mOS (kernel/net/tls.c). | [mnet_http_servidor.py](../../../tools/mnet_http_servidor.py) |
| [mnet_h2mux_test.c](../../../tools/mnet_h2mux_test.c) | Teste de host: vários pedidos HTTP/2 numa conexão só no cliente mnet (mnet_client.c), contra o http2 do Node. | ver o arquivo |
| [mnet_host_test.c](../../../tools/mnet_host_test.c) | Teste de host do núcleo mnet (docs/rede-apps.md): HTTP/1.1, cookies, datas e HPACK. | [mnet_dec_amostras.py](../../../tools/mnet_dec_amostras.py) |
| [mnet_stream_test.c](../../../tools/mnet_stream_test.c) | Teste de host dos streams do mnet (userland/libsystem/mnet_stream.c), a base do CFStream/NSStream do mOS. | ver o arquivo |
| [nsurlrequest_host.c](../../../tools/nsurlrequest_host.c) | Prazo, política e o timeval que o NSURLSession aplica no transporte do pedido. | ver o arquivo |
| [pac_host_test.c](../../../tools/pac_host_test.c) | PAC (cfpac.c) com o motor do JavaScriptCore.framework do mOS. | [pac_host.sh](../../../tools/pac_host.sh) |
| [resolv_host.c](../../../tools/resolv_host.c) | Teste leve no host: search, ndots, um nome real e um NXDOMAIN. Sem QEMU. | ver o arquivo |
| [resolv_ns_test.c](../../../tools/resolv_ns_test.c) | Teste de host de userland/libsystem/resolv_ns.c (prefixo mos_). | [resolv_ns_test.sh](../../../tools/resolv_ns_test.sh) |
| [resolv_ns_test.sh](../../../tools/resolv_ns_test.sh) | Teste de host de userland/libsystem/resolv_ns.c. | build.sh |
| [tls_local_test.c](../../../tools/tls_local_test.c) | Handshake HTTPS no host (Linux) com a pilha TLS do mOS (kernel/net/tls.c). | [tls_x963.py](../../../tools/tls_x963.py) |
| [tlstest.c](../../../tools/tlstest.c) | Teste no host da criptografia e do cliente TLS 1.3/1.2 (kernel/net). | [gen-ocsp-testdata.ps1](../../../tools/gen-ocsp-testdata.ps1) |
| [webauthtest.c](../../../tools/webauthtest.c) | ASWebAuthenticationSession: callback simulado com URL local. | comando no topo |

### libc do libSystem (libm, BSD, multibyte, compressão, arquivos)

**Como rodar o grupo.** Todos os scripts `*_hosttest.sh` e `*_test.sh` deste grupo rodam na etapa `==> libSystem.mos` do `build.sh`, pelo helper `ht`, com uma pasta de saída:

```bash
ZIG=$MOS_ZIG bash tools/libc_corpus4_hosttest.sh /tmp/libc-corpus4
ZIG=$MOS_ZIG bash tools/libm_hosttest.sh /tmp/libm-hosttest build/libm-x86   # 2º argumento: objetos já compilados
```

No macOS, o `ht` pula os que não têm um ramo `Darwin`: libm, libc_bsd, multibyte, wctype, rand48, libc_apps, libc_corpus 1 a 3, funopen, expat e gethostby. O `ffi_mos_test.sh` só roda em macOS arm64. O `bzip2_enc_hosttest.sh` e o `libarchive_mos_test.sh` ligam com o `-lbz2` e o `-lz` do host; o segundo também com a liblzma do host quando existe (senão pula xz/lzma) e, no macOS, abre o `/usr/lib/libarchive.2.dylib` para a matriz cruzada. O `compression_mac_test.sh` só roda no macOS (compara com o `/usr/lib/libcompression.dylib`).

| Arquivo | O que testa | Como roda |
|---|---|---|
| [bzip2_enc_hosttest.sh](../../../tools/bzip2_enc_hosttest.sh) | Teste de host de userland/libsystem/bzip2_enc.c (com o leitor bzip2.c). | build.sh |
| [bzip2_enc_test.c](../../../tools/bzip2_enc_test.c) | Teste de host de userland/libsystem/bzip2_enc.c: ida e volta contra o libbz2 do host e o leitor do mOS (bzip2.c). | [bzip2_enc_hosttest.sh](../../../tools/bzip2_enc_hosttest.sh) |
| [compression_host.c](../../../tools/compression_host.c) | Teste de host: round-trip e um vetor da referência (zlib / lz4 / lzfse). | ver o arquivo |
| [compression_mac_test.c](../../../tools/compression_mac_test.c) | libcompression do mOS contra o `/usr/lib/libcompression.dylib` (dlopen), buffer e stream nos dois sentidos, todos os algoritmos. | [compression_mac_test.sh](../../../tools/compression_mac_test.sh) |
| [compression_mac_test.sh](../../../tools/compression_mac_test.sh) | Compila e roda o anterior; fora do macOS sai com 0. | build.sh |
| [compression_libsystem_host.c](../../../tools/compression_libsystem_host.c) | Ida e volta pelos símbolos que o ELF do libSystem exporta (sem o '_' do Mach-O). | build.sh |
| [expat_hosttest.c](../../../tools/expat_hosttest.c) | Teste de host da expat vendorizada (userland/third_party/expat/expat_config.h + fonte em .tools). | [expat_hosttest.sh](../../../tools/expat_hosttest.sh) |
| [expat_hosttest.sh](../../../tools/expat_hosttest.sh) | Teste de host da expat vendorizada (fonte real + userland/third_party/expat/expat_config.h). | build.sh |
| [ffi_mos_test.c](../../../tools/ffi_mos_test.c) | Teste de host de userland/libsystem/ffi_mos.c + ffi_arm64.S (prefixo mos_). | [ffi_mos_test.sh](../../../tools/ffi_mos_test.sh) |
| [ffi_mos_test.sh](../../../tools/ffi_mos_test.sh) | Teste de host da libffi do mOS (userland/libsystem/ffi_mos.c). | build.sh |
| [funopen_hosttest.c](../../../tools/funopen_hosttest.c) | funopen do stdio do libSystem: escrita e leitura por callbacks de cookie. | [funopen_hosttest.sh](../../../tools/funopen_hosttest.sh) |
| [funopen_hosttest.sh](../../../tools/funopen_hosttest.sh) | Teste de host do funopen de userland/libsystem/stdio.c. | build.sh |
| [libarchive_mos_test.c](../../../tools/libarchive_mos_test.c) | Teste de host de userland/libsystem/libarchive_mos.c (prefixo mos_): matriz de formatos e filtros contra o libarchive do macOS, ferramentas do host, write_disk, read_disk e match. | [libarchive_mos_test.sh](../../../tools/libarchive_mos_test.sh) |
| [libarchive_mos_test.sh](../../../tools/libarchive_mos_test.sh) | Teste de host de userland/libsystem/libarchive_mos.c. | build.sh |
| [libc_apps_hosttest.c](../../../tools/libc_apps_hosttest.c) | libc_apps.c do libSystem (prefixo mos_) contra a libc do host. | [libc_apps_hosttest.sh](../../../tools/libc_apps_hosttest.sh) |
| [libc_apps_hosttest.sh](../../../tools/libc_apps_hosttest.sh) | Teste de host de userland/libsystem/libc_apps.c. | build.sh |
| [libc_bsd_hosttest.c](../../../tools/libc_bsd_hosttest.c) | Teste de host de userland/libsystem/libc_bsd.c. | [libc_bsd_hosttest.sh](../../../tools/libc_bsd_hosttest.sh) |
| [libc_bsd_hosttest.sh](../../../tools/libc_bsd_hosttest.sh) | Teste de host de userland/libsystem/libc_bsd.c contra a libc do host. | build.sh |
| [libc_corpus2_hosttest.c](../../../tools/libc_corpus2_hosttest.c) | libc_corpus2.c do libSystem (prefixo mos_) contra a libc do host. | [libc_corpus2_hosttest.sh](../../../tools/libc_corpus2_hosttest.sh) |
| [libc_corpus2_hosttest.sh](../../../tools/libc_corpus2_hosttest.sh) | Teste de host de userland/libsystem/libc_corpus2.c. | build.sh |
| [libc_corpus3_hosttest.c](../../../tools/libc_corpus3_hosttest.c) | libc_corpus3.c do libSystem (prefixo mos_) contra a libc do host. | [libc_corpus3_hosttest.sh](../../../tools/libc_corpus3_hosttest.sh) |
| [libc_corpus3_hosttest.sh](../../../tools/libc_corpus3_hosttest.sh) | Teste de host de userland/libsystem/libc_corpus3.c. | build.sh |
| [libc_corpus4_hosttest.c](../../../tools/libc_corpus4_hosttest.c) | Teste de host de userland/libsystem/libc_corpus4.c (prefixo mos_). | [libc_corpus4_hosttest.sh](../../../tools/libc_corpus4_hosttest.sh) |
| [libc_corpus4_hosttest.sh](../../../tools/libc_corpus4_hosttest.sh) | Teste de host de userland/libsystem/libc_corpus4.c. | build.sh |
| [libc_corpus_hosttest.c](../../../tools/libc_corpus_hosttest.c) | libc_corpus.c do libSystem (prefixo mos_), funções largas contra a glibc. | [libc_corpus_hosttest.sh](../../../tools/libc_corpus_hosttest.sh) |
| [libc_corpus_hosttest.sh](../../../tools/libc_corpus_hosttest.sh) | Teste de host de userland/libsystem/libc_corpus.c. | build.sh |
| [libcx86test.c](../../../tools/libcx86test.c) | %Lf, NSInvocation/SysV com 16 argumentos e qsort_r/qsort_b. | ver o arquivo |
| [libm_hosttest.c](../../../tools/libm_hosttest.c) | Teste de host da libm do libSystem x86_64 (musl em userland/third_party/musl + mos/apple.c + fenv.c). | [libm_hosttest.sh](../../../tools/libm_hosttest.sh) |
| [libm_hosttest.sh](../../../tools/libm_hosttest.sh) | Teste de host da libm x86_64 do libSystem (musl + mos/apple.c + fenv.c) contra a glibc. | build.sh |
| [multibyte_hosttest.c](../../../tools/multibyte_hosttest.c) | Teste de host de userland/libsystem/multibyte.c. | [multibyte_hosttest.sh](../../../tools/multibyte_hosttest.sh) |
| [multibyte_hosttest.sh](../../../tools/multibyte_hosttest.sh) | Teste de host de userland/libsystem/multibyte.c contra a libc do host. | build.sh |
| [rand48_hosttest.c](../../../tools/rand48_hosttest.c) | Teste de host de userland/libsystem/rand48.c. | [rand48_hosttest.sh](../../../tools/rand48_hosttest.sh) |
| [rand48_hosttest.sh](../../../tools/rand48_hosttest.sh) | Teste de host de userland/libsystem/rand48.c contra a glibc. | build.sh |
| [readline_cups_hosttest.c](../../../tools/readline_cups_hosttest.c) | Teste de host de userland/libsystem/readline_mos.c e cups_corpus.c (prefixo mos_). | [readline_cups_hosttest.sh](../../../tools/readline_cups_hosttest.sh) |
| [readline_cups_hosttest.sh](../../../tools/readline_cups_hosttest.sh) | Teste de host de userland/libsystem/readline_mos.c e cups_corpus.c. | build.sh |
| [services_corpus_hosttest.c](../../../tools/services_corpus_hosttest.c) | Teste de host de userland/libsystem/services_corpus.c (prefixo mos_). | [services_corpus_hosttest.sh](../../../tools/services_corpus_hosttest.sh) |
| [services_corpus_hosttest.sh](../../../tools/services_corpus_hosttest.sh) | Teste de host de userland/libsystem/services_corpus.c. | build.sh |
| [wctype_hosttest.c](../../../tools/wctype_hosttest.c) | wctype_wide.c (ctype largo com tabelas Unicode do musl). | [wctype_hosttest.sh](../../../tools/wctype_hosttest.sh) |
| [wctype_hosttest.sh](../../../tools/wctype_hosttest.sh) | Teste de host de userland/libsystem/wctype_wide.c. | build.sh |

### Serviços Darwin: Mach, launchd, kqueue, sysctl, XPC e IPC

**Como rodar o grupo.** Os testes do libSystem com kernel falso rodam no começo do `build.sh`, com o mesmo molde (objeto do libSystem compilado com `-DMOS_LIBSYS_SYSCALL`, ligado ao teste):

```bash
gcc -O1 -Wall -Wno-builtin-declaration-mismatch -DMOS_LIBSYS_SYSCALL -I userland/libsystem -c userland/libsystem/kqueue.c -o /tmp/kqueue_ls.o
gcc -O1 -Wall tools/kqueue_host.c /tmp/kqueue_ls.o -o /tmp/kqueue_host     # no Darwin: acrescente -Wl,-undefined,dynamic_lookup
timeout 30 /tmp/kqueue_host | tail -1
```

O `sysctl_host` só roda em host x86_64; o `sysv_ipc_host` e o `oslock_host`, só no Linux. No Darwin, o `sandbox_host` gera stubs com [tools/mac_undef_stubs.py](../../../tools/mac_undef_stubs.py). Os `test-machsem.sh`, `test-machtraps.sh` e `test-posixipc.sh` precisam de `build/machotest` (Linux x86_64).

| Arquivo | O que testa | Como roda |
|---|---|---|
| [kqueue_host.c](../../../tools/kqueue_host.c) | kqueue/kevent do libSystem (kqueue.c) contra um kernel falso: todos os filtros. | build.sh |
| [launchdata_host.c](../../../tools/launchdata_host.c) | Teste de host da API cliente do launchd do libSystem (userland/libsystem/launchdata.c). | build.sh |
| [launchjobtest.c](../../../tools/launchjobtest.c) | Teste de host do launchd do mOS para os helpers do Setapp (docs/compat-setapp.md) | comando no topo |
| [loginitemtest.c](../../../tools/loginitemtest.c) | Itens de login (loginitem.inc). | comando no topo |
| [machports_host.c](../../../tools/machports_host.c) | mach_port_names, space_info, get_srights, get_set_status e kobject do libSystem. | build.sh |
| [osactivity_host.c](../../../tools/osactivity_host.c) | Teste de host do os_activity e dos bootstrap_* antigos do libSystem (userland/libsystem/osactivity.c). | build.sh |
| [oslock_host.c](../../../tools/oslock_host.c) | os_unfair_lock, os_unfair_recursive_lock e os_sync_wait_on_address do libSystem, com 4 threads. | build.sh |
| [procinfo_host.c](../../../tools/procinfo_host.c) | Teste de host do libproc do libSystem (userland/libsystem/procinfo.c) contra um kernel falso de SYS_DARWIN. | build.sh |
| [sandbox_host.c](../../../tools/sandbox_host.c) | Teste de host das funções de sandbox do libSystem (userland/libsystem/darwin.c, F10). | build.sh |
| [smjobtest.c](../../../tools/smjobtest.c) | ServiceManagement (smjob.c) contra a resposta do launchd. | comando no topo |
| [smlogintest.c](../../../tools/smlogintest.c) | SMLoginItem (smlogin_core.inc). | comando no topo |
| [sysctl_host.c](../../../tools/sysctl_host.c) | sysctl do libSystem contra um kernel falso: MIBs, KERN_PROC, KERN_PROCARGS2, kern.hostname e o CPUID real do host (só x86_64). | build.sh |
| [sysv_ipc_host.c](../../../tools/sysv_ipc_host.c) | Teste de host do IPC System V do libSystem (userland/libsystem/sysv_ipc.c), entre processos de verdade (fork) | build.sh |
| [test-iocf.c](../../../tools/test-iocf.c) | Teste de host do formato OSSerialize. Não sobe o mOS. | comando no topo |
| [test-machsem.sh](../../../tools/test-machsem.sh) | Semáforos Mach no harness do Linux (docs/testes-linux.md). | o próprio script |
| [test-machtraps.sh](../../../tools/test-machtraps.sh) | Traps Mach de tempo e de portas no harness do Linux (docs/testes-linux.md). | o próprio script |
| [test-posixipc.sh](../../../tools/test-posixipc.sh) | IPC POSIX nomeado e chamadas BSD no harness do Linux (docs/testes-linux.md). | o próprio script |
| [xpctest.c](../../../tools/xpctest.c) | Registro de bundles do XPC (bundlereg.inc). | comando no topo |

### Runtimes: blocos, libdispatch, Objective-C, C++ e unwind

**Como rodar o grupo.** Rodam no `build.sh`, nas etapas `==> unw_hosttest` e `==> libdispatch, runtime de blocos e Unicode`:

```bash
sh tools/dispatch_hosttest.sh
sh tools/blocks_hosttest.sh
sh tools/objcrt_hosttest.sh
bash tools/runtime-block-task-teste.sh "$MOS_ZIG" /tmp/runtime-block-task
```

O `unw_hosttest` só roda em host x86_64. O [tools/cxx_unwind_host.sh](../../../tools/cxx_unwind_host.sh) testa exceções C++ em `-O0`, `-O1` e `-O2` (x86_64).

| Arquivo | O que testa | Como roda |
|---|---|---|
| [block_refcount_test.c](../../../tools/block_refcount_test.c) | Espelho da aritmética de _Block_copy / _Block_release em userland/libsystem/objc.c. | ver o arquivo |
| [blocks_hosttest.c](../../../tools/blocks_hosttest.c) | Teste de host: blocos de verdade (clang -fblocks) sobre o runtime de blocos do libSystem e a libdispatch do mOS. | [blocks_hosttest.sh](../../../tools/blocks_hosttest.sh) |
| [blocks_hosttest.sh](../../../tools/blocks_hosttest.sh) | Teste de host do runtime de blocos do libSystem (objc.c, parte "blocks") com a libdispatch (dispatch*.c) | build.sh |
| [cxx_unwind_compact_host.c](../../../tools/cxx_unwind_compact_host.c) | __unwind_info x86_64: frameless, indireto, registradores na página comprimida, quadro rbp e fallback DWARF. | [cxx_unwind_host.sh](../../../tools/cxx_unwind_host.sh) |
| [dispatch_hosttest.c](../../../tools/dispatch_hosttest.c) | Teste de host da libdispatch do mOS (userland/libsystem/dispatch*.c) no Linux. | [dispatch_hosttest.sh](../../../tools/dispatch_hosttest.sh) |
| [dispatch_hosttest.sh](../../../tools/dispatch_hosttest.sh) | Teste de host da libdispatch do mOS (Linux): compila userland/libsystem/dispatch*.c com -DMOS_HOST_TEST e roda. | build.sh |
| [nsexc_forward_hosttest.c](../../../tools/nsexc_forward_hosttest.c) | +[NSException raise:format:] capturável e _objc_msgForward entregando 3 argumentos ao forwardInvocation:. | comando no topo |
| [objc_eh_hosttest.c](../../../tools/objc_eh_hosttest.c) | Reteste no host do matcher de @catch (exc_can_catch) e do caminho sem libc++abi. | comando no topo |
| [objcrt_hosttest.c](../../../tools/objcrt_hosttest.c) | Teste de host do runtime ObjC do mOS (objc.c + objcrt.c): protocolos montados em tempo de execução, ivars por nome. | [objcrt_hosttest.sh](../../../tools/objcrt_hosttest.sh) |
| [objcrt_hosttest.sh](../../../tools/objcrt_hosttest.sh) | Compila objc.c e objcrt.c para o host e roda o objcrt_hosttest.c. | build.sh |
| [objcrt_hosttest_shims.c](../../../tools/objcrt_hosttest_shims.c) | Só para o teste de host: as dependências de fora do runtime ObjC. | [objcrt_hosttest.sh](../../../tools/objcrt_hosttest.sh) |
| [runtime-block-task-teste.sh](../../../tools/runtime-block-task-teste.sh) | Compila dispatch_block.c e swift_task.c no host e confere o "_" único do Mach-O. | build.sh |
| [runtime_block_task_test.c](../../../tools/runtime_block_task_test.c) | dispatch_block (cancelar, esperar, notify) e a fatia swift_task/swift_job do runtime de concorrência. | [runtime-block-task-teste.sh](../../../tools/runtime-block-task-teste.sh) |
| [unw_hosttest.c](../../../tools/unw_hosttest.c) | libunwind do libSystem: pilha de 3 frames via unw_step, callee-saved, XMM, unw_resume e o trampolim de sinal do mOS. | build.sh |

### Swift: runtime, overlays e frameworks em Swift

**Como rodar o grupo.** Três rodam no `build.sh`:

```bash
cc -DMOS_HOST_TEST -O1 userland/libsystem/swiftrt.c tools/swiftrt_hosttest.c -o /tmp/swiftrt_hosttest && /tmp/swiftrt_hosttest
bash tools/swift-rt-grok-teste.sh "$MOS_ZIG" /tmp/swift-rt-grok
bash tools/darwin-swift-teste.sh "$MOS_ZIG" /tmp/darwin-swift
```

Os `test-*.sh` de Swift ligam um binário da Apple contra `build/swift/objc/dylib` (runtime Swift real) e rodam no `build/machotest`, ou seja, Linux x86_64 com o toolchain Swift. O [tools/libswift_check.sh](../../../tools/libswift_check.sh) confere as `libswift*` sem QEMU.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [combine_host.c](../../../tools/combine_host.c) | Runtime Combine (combine_rt.c com -DCX_HOST). | ver o arquivo |
| [combine_link_host.c](../../../tools/combine_link_host.c) | Ligação do runtime Combine (combine_rt.c) como o libSystem o exporta. | ver o arquivo |
| [darwin-swift-teste.sh](../../../tools/darwin-swift-teste.sh) | Compila o overlay Darwin com swiftcall em x86_64 e arm64 e roda o teste no host. | build.sh |
| [darwin_swift_test.c](../../../tools/darwin_swift_test.c) | Teste de host do overlay Darwin: chama os símbolos Swift com swiftcall. | [darwin-swift-teste.sh](../../../tools/darwin-swift-teste.sh) |
| [fitest.c](../../../tools/fitest.c) | Thunks do FoundationInterop (catálogo fi_*, formatos de data). | [gen_fi_thunks.py](../../../tools/gen_fi_thunks.py) |
| [libswift_image_test.c](../../../tools/libswift_image_test.c) | Leitura das imagens libswift* (tools/libswift_image.h). | [libswift_check.sh](../../../tools/libswift_check.sh) |
| [mtl_didmodify_host.c](../../../tools/mtl_didmodify_host.c) | Convenção Swift de MTLBuffer.didModifyRange chamando o símbolo do ELF. | ver o arquivo |
| [mtl_modify_test.c](../../../tools/mtl_modify_test.c) | Convenção Swift de MTLBuffer.didModifyRange(Range<Int>) → -didModifyRange:. | ver o arquivo |
| [mtl_vbufs_test.c](../../../tools/mtl_vbufs_test.c) | Convenção Swift de MTLRenderCommandEncoder.setVertexBuffers(_:offsets:range:) → -setVertexBuffers:offsets:withRange:. | comando no topo |
| [swift-rt-grok-teste.sh](../../../tools/swift-rt-grok-teste.sh) | Compila swift_rt_grok.c como o libSystem (sem wchar_t do hosted) e roda o once no host. | build.sh |
| [swift_refcount_host.c](../../../tools/swift_refcount_host.c) | Teste de host da contagem de referência Swift. Não usa QEMU. | ver o arquivo |
| [swift_rt_grok_test.c](../../../tools/swift_rt_grok_test.c) | O stdatomic do runtime do Grok compila sem wchar_t e o once só corre uma vez. | [swift-rt-grok-teste.sh](../../../tools/swift-rt-grok-teste.sh) |
| [swiftrt_hosttest.c](../../../tools/swiftrt_hosttest.c) | Tabelas Unicode do libSystem (userland/libsystem/swiftrt.c). | build.sh |
| [swiftsect_test.c](../../../tools/swiftsect_test.c) | Seções __swift5_* registradas pelo dyld de userspace. | [libswift_check.sh](../../../tools/libswift_check.sh) |
| [test-catalyst.sh](../../../tools/test-catalyst.sh) | Amostra do Catalyst (userland/tests-catalyst/main.m) no machotest; placar "catalyst: N/N ok". | o próprio script |
| [test-combine-foundation.sh](../../../tools/test-combine-foundation.sh) | Linux: teste do Combine no módulo Foundation (asserções em userland/tests-swiftobjc/combine-foundation/main.swift). | o próprio script |
| [test-frameworks-swift.sh](../../../tools/test-frameworks-swift.sh) | Linux: testes dos frameworks Swift só-Swift (ExtensionFoundation, Translation, FoundationModels, SwiftData, ...). | o próprio script |
| [test-openswiftui-deps.sh](../../../tools/test-openswiftui-deps.sh) | Linux: o mesmo teste de tools/test-openswiftui-deps.ps1. | o próprio script |
| [test-openswiftui-path.sh](../../../tools/test-openswiftui-path.sh) | Linux: o mesmo teste de tools/test-openswiftui-path.ps1. | o próprio script |
| [test-photosui.sh](../../../tools/test-photosui.sh) | Linux: teste do PhotosUI do Catalyst (asserções em userland/tests-swiftobjc/photosui/main.swift). | o próprio script |
| [test-scanner-swift.sh](../../../tools/test-scanner-swift.sh) | Linux: teste do Scanner do módulo Foundation (asserções em userland/tests-swiftobjc/scanner/main.swift). | o próprio script |
| [test-swiftui.sh](../../../tools/test-swiftui.sh) | Linux: teste do SwiftUI.framework (as asserções ficam em userland/tests-swiftobjc/swiftui/main.swift). | [build-frameworks-objc.sh](../../../tools/build-frameworks-objc.sh), [test-frameworks-swift.sh](../../../tools/test-frameworks-swift.sh) |
| [test-uikit-swift.sh](../../../tools/test-uikit-swift.sh) | Overlay Swift do UIKit do Catalyst (asserções em userland/tests-swiftobjc/uikit) no machotest; placar "uikit: N/N ok". | o próprio script |

### Foundation, CoreFoundation, ICU e APIs legadas

**Como rodar o grupo.** O [tools/fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) roda no `build.sh` e compila os `fdn_*_test.c`. As partes de ICU precisam da ICU do Linux (`libicui18n`, `libicuuc`); sem ela, avisam e saem 0:

```bash
bash tools/fdn-i18n-teste.sh /tmp/fdn-i18n
```

No Mac em 2026-12-13: `fdn_astr` 19/19 e `fdn_dec` 50/50; o resto saiu `sem ICU no host`. O [tools/cs-legacy-hosttest.sh](../../../tools/cs-legacy-hosttest.sh) dirige o `cs_legacy_host.c`, e o `carbon-legacy-hosttest.py` dirige o `carbon_legacy_host.c`. Os outros têm o comando no topo, por exemplo `gcc -std=c11 -Wall -Wextra -O1 -DCF_HOST tools/cftest.c -o /tmp/cftest && /tmp/cftest`.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [astest.c](../../../tools/astest.c) | Interpretador de AppleScript (as_interp.inc) e descritores de Apple Event (ae_core.inc, ae_capi.inc). | comando no topo |
| [carbon-legacy-hosttest.py](../../../tools/carbon-legacy-hosttest.py) | Resource Manager (resmgr.c), Component Manager (component.c) e Multiprocessing Services (mpservices.c). | o próprio script |
| [carbon_legacy_host.c](../../../tools/carbon_legacy_host.c) | Teste no host de resmgr.c, component.c e mpservices.c (rodar por tools/carbon-legacy-hosttest.py). | [carbon-legacy-hosttest.py](../../../tools/carbon-legacy-hosttest.py) |
| [cfnotifytest.c](../../../tools/cfnotifytest.c) | Teste de host da tabela do CFNotificationCenter (cfnotify_core.inc). | comando no topo |
| [cftest.c](../../../tools/cftest.c) | Núcleo de CoreFoundation (cf_public_core.inc): calendário, fuso, UUID e coleções. | comando no topo |
| [cs_legacy_host.c](../../../tools/cs_legacy_host.c) | Teste de host do núcleo do CoreServices antigo (userland/libsystem/cs_legacy_core.inc) | [cs-legacy-hosttest.sh](../../../tools/cs-legacy-hosttest.sh) |
| [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) | Testes de host da Foundation sobre a ICU: locale, fuso, calendário (fdn_i18n_test.c) e formatters (fdn_fmt_test.c). | build.sh |
| [fdn_astr_test.c](../../../tools/fdn_astr_test.c) | Teste de host do fdn_astr_core.c (trechos de atributos do NSAttributedString), com inteiros como valores. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_charset_test.c](../../../tools/fdn_charset_test.c) | Teste de host das faixas do NSCharacterSet (fdn_charset_core.c) com a ICU do Linux (FDN_ICU_HOST). | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_consts_test.c](../../../tools/fdn_consts_test.c) | Constantes da Foundation (userland/libsystem/fdn_consts.c). | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_dec_test.c](../../../tools/fdn_dec_test.c) | Teste de host do NSDecimal (fdn_decimal_core.c). Valores conferidos contra a Foundation do macOS. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_encoding_test.c](../../../tools/fdn_encoding_test.c) | Teste de host do fdn_encoding_core.c: UTF-8/16/32, ASCII, NonLossyASCII e as tabelas da ICU (Mac, Windows, ISO, CJK). | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_fmt_test.c](../../../tools/fdn_fmt_test.c) | Núcleo dos formatters (fdn_fmt_core.c) contra a ICU do Linux. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_i18n_test.c](../../../tools/fdn_i18n_test.c) | Núcleo de locale, fuso e calendário (fdn_i18n_core.c) contra a ICU do Linux. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_indexset_test.c](../../../tools/fdn_indexset_test.c) | Teste de host das faixas do NSIndexSet (fdn_indexset.c): não passa pelo objc_msgSend. Compila como fdn_set_test. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_scanner_test.c](../../../tools/fdn_scanner_test.c) | Teste de host do fdn_scanner_core.c (NSScanner): skip padrão e nil, caixa, conjuntos, números, posição UTF-16. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_set_test.c](../../../tools/fdn_set_test.c) | Teste de host da tabela hash do NSSet/CFSet (fdn_set.c), no modo CFSet com callbacks: não passa pelo objc_msgSend. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fdn_text_test.c](../../../tools/fdn_text_test.c) | Teste de host do fdn_text_core.c (busca com opções, comparação, caixa, fronteiras) com a ICU do Linux. | [fdn-i18n-teste.sh](../../../tools/fdn-i18n-teste.sh) |
| [fmttest.c](../../../tools/fmttest.c) | Núcleo de formatação (fmt_core.inc) com o stub do StoreKit. | comando no topo |
| [prefstest.c](../../../tools/prefstest.c) | Núcleo de preferências (prefs_core.inc): plist XML, ordem de busca e gravação atômica. | comando no topo |
| [wa_icu_hosttest.c](../../../tools/wa_icu_hosttest.c) | Teste de host das funções ICU do WhatsApp (userland/libsystem/wa_icu.c). | comando no topo |

### Gráficos: CoreGraphics, CoreText, PDF, ColorSync e QuartzCore

**Como rodar o grupo.** Nenhum roda no `build.sh`. Os scripts Python ([tools/pdf_host.py](../../../tools/pdf_host.py), [tools/pdf_write_host.py](../../../tools/pdf_write_host.py), [tools/pdfkit_host.py](../../../tools/pdfkit_host.py), [tools/cgpdf_draw_host.py](../../../tools/cgpdf_draw_host.py), [tools/cgpdf_write_host.py](../../../tools/cgpdf_write_host.py), [tools/colorsync_host.py](../../../tools/colorsync_host.py), [tools/ct_outline_host.py](../../../tools/ct_outline_host.py)) compilam o `.c` e conferem a saída. Os outros têm o comando no topo, por exemplo:

```bash
gcc -O1 -DPDF_HOST -Iuserland/libsystem tools/pdf_host.c userland/libsystem/pdf_core.c -lz -o /tmp/pdf_host
```

| Arquivo | O que testa | Como roda |
|---|---|---|
| [caemit_host.c](../../../tools/caemit_host.c) | Teste de host da simulação de partículas do CAEmitterLayer (userland/libsystem/caemit.c). | comando no topo |
| [cfftest.c](../../../tools/cfftest.c) | Teste de host do leitor CFF do kernel (kernel/gfx/font_cff.inc) | comando no topo |
| [cg_context_test.c](../../../tools/cg_context_test.c) | CGBitmapContext de ponta a ponta (coregraphics.c e cg_raster.c reais) sobre um runtime mínimo; confere pixels. | comando no topo |
| [cg_pathbool_host.c](../../../tools/cg_pathbool_host.c) | Booleanas de CGPath (cg_pathbool.c): a operação pixel a pixel nas máscaras tem de bater com o raster do caminho resultante. | comando no topo |
| [cg_raster_test.c](../../../tools/cg_raster_test.c) | Rasterizador do CGBitmapContext (userland/libsystem/cg_raster.c): áreas conhecidas. | comando no topo |
| [cgdict_hosttest.c](../../../tools/cgdict_hosttest.c) | Host (Linux): ida e volta, chaves, CFNumber inteiro/float e erros de CG*DictionaryRepresentation. | ver o arquivo |
| [cgimage_crop_hosttest.c](../../../tools/cgimage_crop_hosttest.c) | Host: CGImageCreateWithImageInRect via cgimage_crop (o mesmo recorte do libSystem). | ver o arquivo |
| [cgpdf_draw_host.c](../../../tools/cgpdf_draw_host.c) | CGContextDrawPDFPage num bitmap RGBA; o cgpdf_draw_host.py compara com o pdftoppm. | [cgpdf_draw_host.py](../../../tools/cgpdf_draw_host.py) |
| [cgpdf_write_host.c](../../../tools/cgpdf_write_host.c) | CGPDFContext no host: a mesma cena vai para um PDF (CGPDFContext) e para um bitmap (CGBitmapContext) | [cgpdf_write_host.py](../../../tools/cgpdf_write_host.py) |
| [colorsync_host.c](../../../tools/colorsync_host.c) | Teste de host do motor do ColorSync (userland/libsystem/colorsync.c, sem a parte CF). | [colorsync_host.py](../../../tools/colorsync_host.py) |
| [coretext_host.c](../../../tools/coretext_host.c) | Core Text (CT_HOST): framesetter, estilo de parágrafo, tabulação, truncagem, run delegate e funções de linha. | comando no topo |
| [ct_layout_host.c](../../../tools/ct_layout_host.c) | Ct_layout.c no host, com a ICU do Linux e sem ela (CT_LAYOUT_NOICU=1) | comando no topo |
| [ct_outline_host.c](../../../tools/ct_outline_host.c) | Contornos de glifo do ct_outline.c; o ct_outline_host.py compara com o FreeType (PIL). | [ct_outline_host.py](../../../tools/ct_outline_host.py) |
| [ctapps_host.c](../../../tools/ctapps_host.c) | Host: linha, run, frame e justificação do CoreText (CT_HOST). | ver o arquivo |
| [ctrun_host.c](../../../tools/ctrun_host.c) | Host: CTRunGetStatus, CTFontGetVerticalTranslationsForGlyphs e CTFontCopyFeatures (CT_HOST). | comando no topo |
| [pdf_host.c](../../../tools/pdf_host.c) | Teste de host do núcleo de PDF (userland/libsystem/pdf_core.c). | [pdf_host.py](../../../tools/pdf_host.py) |
| [pdf_write_host.c](../../../tools/pdf_write_host.c) | Pdf_write.c no host: monta PDFs novos a partir de PDFs abertos pelo pdf_core.c. | [cgpdf_write_host.py](../../../tools/cgpdf_write_host.py), [pdf_write_host.py](../../../tools/pdf_write_host.py) |
| [pdfkit_host.c](../../../tools/pdfkit_host.c) | PDFKit (pdfkit.c) sobre o Core Graphics de verdade e um runtime ObjC mínimo; dirigido pelo pdfkit_host.py. | [pdfkit_host.py](../../../tools/pdfkit_host.py) |
| [qcmap_host.c](../../../tools/qcmap_host.c) | Teste de host da matemática do QuartzCore (userland/libsystem/qcmap.h) | comando no topo |

### Imagem e visão: ImageIO, CoreImage, Vision e QR

**Como rodar o grupo.** Nenhum roda no `build.sh`.

```bash
bash tools/test-coreimage-filtros.sh
bash tools/test-qrread.sh
QR_PY=<python com o pacote qrcode> bash tools/test-qrgen.sh
bash tools/vision_core2_test.sh
python3 tools/imageio_host.py
```

O `test-coreimage-disco.sh` precisa de zig e de `build/libSystem.mos`.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [iio_xmp_host.c](../../../tools/iio_xmp_host.c) | Iio_xmp.c no host: parse de um pacote no estilo Adobe/exiftool, caminhos, ida e volta e embutir em arquivos. | [iio_xmp_host.py](../../../tools/iio_xmp_host.py) |
| [imageio_cf_host.c](../../../tools/imageio_cf_host.c) | Teste de host da casca CF do ImageIO (userland/libsystem/imageio_cf.inc) com uma CF mínima. | comando no topo |
| [imageio_exif_test.c](../../../tools/imageio_exif_test.c) | EXIF do ImageIO (userland/libsystem/iio_exif.inc): JPEG com APP1 little-endian e TIFF big-endian. | comando no topo |
| [imageio_host.c](../../../tools/imageio_host.c) | Teste de host dos codecs do ImageIO (userland/libsystem/imageio.c, só a camada iio_*). | [imageio_host.py](../../../tools/imageio_host.py) |
| [photostest.c](../../../tools/photostest.c) | Photos: índice real de uma pasta. | ver o arquivo |
| [test-coreimage-disco.sh](../../../tools/test-coreimage-disco.sh) | Confere que mos_coreimage_real não está no libSystem e resolve no Mach-O do disco. | o próprio script |
| [test-coreimage-filtros.c](../../../tools/test-coreimage-filtros.c) | Filtros novos do coreimage_cpu.c contra contas feitas no teste. | [test-coreimage-filtros.sh](../../../tools/test-coreimage-filtros.sh) |
| [test-coreimage-filtros.sh](../../../tools/test-coreimage-filtros.sh) | Teste de host dos filtros do CoreImage (coreimage_cpu.c) e do teste antigo (tools/test-coreimage.c). Leve. | o próprio script |
| [test-coreimage.c](../../../tools/test-coreimage.c) | Host: pixels do CoreImage contra valores calculados à parte. | [test-coreimage-filtros.sh](../../../tools/test-coreimage-filtros.sh) |
| [test-imageio.c](../../../tools/test-imageio.c) | Host: decodifica PNG e JPEG embutidos e confere dimensão e pixel. | ver o arquivo |
| [test-qrgen.c](../../../tools/test-qrgen.c) | Host: imprime a matriz do qrgen.c (uso: test-qrgen nível versão máscara hex_da_mensagem) para o tools/test-qrgen.sh. | [test-qrgen.sh](../../../tools/test-qrgen.sh) |
| [test-qrgen.sh](../../../tools/test-qrgen.sh) | Teste de host do qrgen.c (CIQRCodeGenerator) contra a biblioteca qrcode do Python (referência) | o próprio script |
| [test-qrread.c](../../../tools/test-qrread.c) | Teste de host do leitor de QR (userland/frameworks/CoreImage/qrread.c) com o gerador qrgen.c. | [test-qrread.sh](../../../tools/test-qrread.sh) |
| [test-qrread.sh](../../../tools/test-qrread.sh) | Teste de host do leitor de QR do CIDetector (qrread.c), com códigos gerados pelo qrgen.c. | o próprio script |
| [vision_core2_test.c](../../../tools/vision_core2_test.c) | Teste de host do userland/libsystem/vision_core2.c. | [vision_core2_test.sh](../../../tools/vision_core2_test.sh) |
| [vision_core2_test.sh](../../../tools/vision_core2_test.sh) | Teste de host dos algoritmos de Vision sem modelo (userland/libsystem/vision_core2.c). | o próprio script |

### OpenGL e Metal por software

**Como rodar o grupo.** O `gl_host` roda no começo do `build.sh` (no Darwin com `-Dexp10=__exp10 -Dexp10f=__exp10f`); copie a linha inteira de lá, porque ela lista todos os `gl_*.c`. O `glu_mos_test.sh` roda pelo `ht`:

```bash
ZIG=$MOS_ZIG bash tools/glu_mos_test.sh /tmp/glu-mos-test
```

| Arquivo | O que testa | Como roda |
|---|---|---|
| [gl_host.c](../../../tools/gl_host.c) | Teste de host do OpenGL por software do mOS (userland/libsystem/gl_*.c). Sem QEMU e sem GPU. | build.sh |
| [glu_mos_test.c](../../../tools/glu_mos_test.c) | Teste de host do tesselador e das matrizes de userland/libsystem/glu_mos.c (prefixo mos_). | [glu_mos_test.sh](../../../tools/glu_mos_test.sh) |
| [glu_mos_test.sh](../../../tools/glu_mos_test.sh) | Teste de host de userland/libsystem/glu_mos.c. | build.sh |
| [metal_msaa_host.c](../../../tools/metal_msaa_host.c) | Teste de host do MSAA do Metal por software (userland/libsystem/metalexec.c) | ver o arquivo |
| [nsopengl_host.c](../../../tools/nsopengl_host.c) | Host: CGL e NSOpenGL de userland/libsystem/appkit_nsopengl.c, com o runtime do harness do CoreText. | comando no topo |

### Mídia: áudio, vídeo, captura e AV*

**Como rodar o grupo.** Nenhum roda no `build.sh`. Os scripts comparam com o `ffmpeg`/`ffprobe` do host:

```bash
bash tools/midia_audio_test.sh      # "midia-audio: N/N ok"
bash tools/mp4demux_test.sh         # "mp4demux: N/N ok"
bash tools/mkv_test.sh
bash tools/h264_test.sh             # compila o OpenH264 inteiro: pesado
bash tools/avwriter_test.sh
bash tools/avcapture_test.sh
bash tools/sck_test.sh
```

O comentário do `h264_test.sh` pede para não rodá-lo em rotina.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [audioconverter_test.c](../../../tools/audioconverter_test.c) | Teste de host do AudioConverter decodificando (userland/libsystem/coreaudio.c, compilado de verdade). | [midia_audio_test.sh](../../../tools/midia_audio_test.sh) |
| [audiodec_tcc_test.c](../../../tools/audiodec_tcc_test.c) | Permissão de mídia: cx_media_tcc depois de um cx_tcc_request forte. | comando no topo |
| [audiodec_test.c](../../../tools/audiodec_test.c) | Teste de host dos decodificadores. Gera os arquivos com o ffmpeg e compara. | ver o arquivo |
| [audiofilestream_test.c](../../../tools/audiofilestream_test.c) | Teste de host do AudioFileStream (userland/libsystem/audiofilestream.c). | [audiofilestream_test.sh](../../../tools/audiofilestream_test.sh) |
| [audiofilestream_test.sh](../../../tools/audiofilestream_test.sh) | AudioFileStream contra o ffmpeg, com o arquivo em pedaços aleatórios; placar "audiofilestream: N/N ok". | o próprio script |
| [audiostream_host.c](../../../tools/audiostream_host.c) | Teste de host de kernel/apps/audiostream.c (MP3 progressivo dos apps do sistema) | comando no topo |
| [audiotoolbox_mais_test.c](../../../tools/audiotoolbox_mais_test.c) | Host: userland/libsystem/audiotoolbox_mais.c com o coreaudio.c de verdade. → "audiotoolbox_mais: N/N ok" | ver o arquivo |
| [augraph_test.c](../../../tools/augraph_test.c) | Teste de host do AUGraph e do AUMultiChannelMixer (userland/libsystem/coreaudio.c compilado de verdade). | [midia_audio_test.sh](../../../tools/midia_audio_test.sh) |
| [auv3_host_test.c](../../../tools/auv3_host_test.c) | Host: userland/libsystem/auv3.c com runtime mínimo e uma subclasse de AUAudioUnit feita aqui (como a do WhatsApp). | ver o arquivo |
| [avcap_conv_test.c](../../../tools/avcap_conv_test.c) | Teste de host do userland/libsystem/avcap_conv.c. | [avcapture_test.sh](../../../tools/avcapture_test.sh) |
| [avcapture_host_test.c](../../../tools/avcapture_host_test.c) | avcapture.c + avcap_conv.c com runtime mínimo e câmera UVC falsa; placar "avcapture: N/N ok". | [avcapture_test.sh](../../../tools/avcapture_test.sh) |
| [avcapture_test.sh](../../../tools/avcapture_test.sh) | Testes de host da captura: conversão de pixels (avcap_conv.c) e AVCapture com câmera UVC falsa (avcapture.c). | o próprio script |
| [avcomposition_host_test.c](../../../tools/avcomposition_host_test.c) | AVMutableComposition (avcomposition.c) exportando sobre arquivos reais; o avwriter_test.sh confere quadro a quadro. | [avwriter_test.sh](../../../tools/avwriter_test.sh) |
| [avconv_core_test.c](../../../tools/avconv_core_test.c) | Núcleo do AVAudioConverter (userland/libsystem/avconv_core.c), que o Claude desktop importa. | comando no topo |
| [avexport_test.c](../../../tools/avexport_test.c) | Teste de host de userland/libsystem/avexport.c (núcleo do AVAssetExportSession). | [avwriter_test.sh](../../../tools/avwriter_test.sh) |
| [avf_core_test.c](../../../tools/avf_core_test.c) | Comportamento de AVAudioEngine (mixer, tap, entrada), AVAudioSession (permissão) | comando no topo |
| [avkit_host_test.c](../../../tools/avkit_host_test.c) | Lógica do AVKit que AVPlayerViewController, AVPictureInPictureController e AVRoutePickerView chamam. | comando no topo |
| [avmetadata_host_test.c](../../../tools/avmetadata_host_test.c) | AVMetadataItem e AVMutableMetadataItem (avmetadata.c) com runtime mínimo. | ver o arquivo |
| [avplayer_wav_test.c](../../../tools/avplayer_wav_test.c) | AVPlayer tocando um WAV PCM gerado no teste. | comando no topo |
| [avplayervideo_test.c](../../../tools/avplayervideo_test.c) | AVPlayerItemVideoOutput e AVPlayerLayer (avplayervideo.c) com o runtime em volta substituído. | [h264_test.sh](../../../tools/h264_test.sh) |
| [avvcomp_test.c](../../../tools/avvcomp_test.c) | Teste de host do userland/libsystem/avvcomp_core.c. | [avvcomp_test.sh](../../../tools/avvcomp_test.sh) |
| [avvcomp_test.sh](../../../tools/avvcomp_test.sh) | Teste de host do núcleo do AVVideoComposition (userland/libsystem/avvcomp_core.c): rampas e composição. | o próprio script |
| [avvideo_test.c](../../../tools/avvideo_test.c) | Teste de host de userland/libsystem/avvideo.c (MP4 -> quadro no tempo t) contra o ffmpeg. Rodado por tools/h264_test.sh. | [h264_test.sh](../../../tools/h264_test.sh) |
| [avwcore_test.c](../../../tools/avwcore_test.c) | Teste de host do avwcore.c + mp4mux.c (núcleo do AVAssetWriter). | [avwriter_test.sh](../../../tools/avwriter_test.sh) |
| [avwriter_host_test.c](../../../tools/avwriter_host_test.c) | AVAssetWriter, AVAssetWriterInput e PixelBufferAdaptor (avwriter.c) com o runtime em volta substituído. | [avwriter_test.sh](../../../tools/avwriter_test.sh) |
| [avwriter_test.sh](../../../tools/avwriter_test.sh) | Teste de host do núcleo do AVAssetWriter (avwcore.c + mp4mux.c) | o próprio script |
| [cm_simplequeue_test.c](../../../tools/cm_simplequeue_test.c) | Host: CMSimpleQueue do CoreMedia (anel de ponteiros). → "cmsimplequeue ok" | ver o arquivo |
| [cmio_host_test.c](../../../tools/cmio_host_test.c) | Host: userland/libsystem/cmio.c (parte DAL) com CoreMedia de mentira e uma câmera UVC falsa (DEV_CAMERA_*). → "cmio: N/N ok" | [cmio_test.sh](../../../tools/cmio_test.sh) |
| [cmio_test.sh](../../../tools/cmio_test.sh) | Teste de host do CoreMediaIO (userland/libsystem/cmio.c), com câmera UVC falsa. | o próprio script |
| [cmtime_host_test.c](../../../tools/cmtime_host_test.c) | CMTime e gatilhos do CoreMedia (userland/libsystem/cmtime.c). | comando no topo |
| [cmvt_test.c](../../../tools/cmvt_test.c) | Contas de CMTime do libSystem. | comando no topo |
| [coreaudio_legacy_test.c](../../../tools/coreaudio_legacy_test.c) | API antiga do CoreAudio (AudioHardware, AudioDevice*Property, AudioDeviceAddIOProc) sobre o coreaudio.c. | ver o arquivo |
| [coremidi_test.c](../../../tools/coremidi_test.c) | Teste de host do CoreMIDI (userland/libsystem/coremidi.c compilado de verdade). | [midia_audio_test.sh](../../../tools/midia_audio_test.sh) |
| [h264_glue_test.c](../../../tools/h264_glue_test.c) | Teste de host da casca cx_h264_* (userland/host-audio/h264_glue.cpp), rodado por tools/h264_test.sh. | [h264_test.sh](../../../tools/h264_test.sh) |
| [h264_test.sh](../../../tools/h264_test.sh) | Decodificador H.264 (OpenH264 2.6.0 com as correções do mOS) bit-exato contra o ffmpeg; placar "h264: N/N ok". | o próprio script |
| [h264enc_test.c](../../../tools/h264enc_test.c) | Teste de host do codificador H.264 (casca cx_h264enc_*, OpenH264 2.6.0). Rodado por tools/h264_test.sh. | [h264_test.sh](../../../tools/h264_test.sh) |
| [h264sps_test.c](../../../tools/h264sps_test.c) | H264_sps_wh (userland/libsystem/h264sw.c) no primeiro SPS de um Annex B: imprime "LxA". Rodado por tools/h264_test.sh. | [h264_test.sh](../../../tools/h264_test.sh) |
| [mediaplayer_host_test.c](../../../tools/mediaplayer_host_test.c) | Host: userland/libsystem/mediaplayer.c com um runtime mínimo (trampolim do objc_msgSend). → "mediaplayer: N/N ok" | ver o arquivo |
| [midia_audio_test.sh](../../../tools/midia_audio_test.sh) | Teste de host do áudio comprimido (Opus, AAC, MP3 em MP4) contra o ffmpeg. Saída: "midia-audio: N/N ok". | o próprio script |
| [midia_pdec_test.c](../../../tools/midia_pdec_test.c) | cx_pdec (decodificação por pacote do AudioConverter) contra o cx_audiodec do arquivo inteiro. | [midia_audio_test.sh](../../../tools/midia_audio_test.sh) |
| [mkv_test.sh](../../../tools/mkv_test.sh) | Teste de host do Matroska/WebM (mkvdemux.c) e do Vorbis (vorbis_glue.c, stb_vorbis) contra o ffprobe/ffmpeg. | o próprio script |
| [mkvdemux_test.c](../../../tools/mkvdemux_test.c) | Teste de host de userland/libsystem/mkvdemux.c. | [mkv_test.sh](../../../tools/mkv_test.sh) |
| [mp4demux_test.c](../../../tools/mp4demux_test.c) | Teste de host do demuxer ISO BMFF. | [mp4demux_test.sh](../../../tools/mp4demux_test.sh) |
| [mp4demux_test.sh](../../../tools/mp4demux_test.sh) | Compara o demuxer do mOS com o ffprobe em arquivos gerados pelo ffmpeg. Saída: "mp4demux: N/N ok". | o próprio script |
| [mp4mux_test.c](../../../tools/mp4mux_test.c) | mp4mux.c: copia as faixas de um MP4 e confere que o demuxer relê as mesmas amostras. | [h264_test.sh](../../../tools/h264_test.sh) |
| [musicseq_test.c](../../../tools/musicseq_test.c) | Host: userland/libsystem/musicseq.c com o coremidi.c de verdade. | comando no topo |
| [openal_test.c](../../../tools/openal_test.c) | Host: userland/libsystem/openal.c, o mixer rodando offline (cx_openal_render). → "openal: N/N ok" | ver o arquivo |
| [sck_core_test.c](../../../tools/sck_core_test.c) | Teste de host do userland/libsystem/sck_core.c. | [sck_test.sh](../../../tools/sck_test.sh) |
| [sck_host_test.c](../../../tools/sck_host_test.c) | Host: userland/libsystem/screencapturekit.c + sck_core.c + avcap_conv.c com runtime mínimo (trampolim do objc_msgSend) | [sck_test.sh](../../../tools/sck_test.sh) |
| [sck_test.sh](../../../tools/sck_test.sh) | Testes de host do ScreenCaptureKit: núcleo (sck_core.c) e as classes (screencapturekit.c) com compositor falso. | o próprio script |
| [scstream_host.c](../../../tools/scstream_host.c) | Captura contínua: o quadro muda com a cor da janela e, sem permissão, o buffer não é escrito. | ver o arquivo |
| [vorbis_test.c](../../../tools/vorbis_test.c) | Teste de host de userland/host-audio/vorbis_glue.c contra o ffmpeg. | [mkv_test.sh](../../../tools/mkv_test.sh) |
| [vt_convert_test.c](../../../tools/vt_convert_test.c) | Teste de host da saída com escala/formatos extras do VTDecompressionSession (cx_vt_convert_frame em vscode_media.c). | [vt_convert_test.sh](../../../tools/vt_convert_test.sh) |
| [vt_convert_test.sh](../../../tools/vt_convert_test.sh) | Teste de host da saída com escala e formatos extras do VTDecompressionSession (sem OpenH264 nem ffmpeg). | o próprio script |
| [vt_test.c](../../../tools/vt_test.c) | VTDecompressionSession (vscode_media.c real, OpenH264) com amostras de um MP4 pelo mp4demux.c. | [h264_test.sh](../../../tools/h264_test.sh) |
| [vtenc_test.c](../../../tools/vtenc_test.c) | VTCompressionSession (vscode_media.c real, codificador OpenH264); o script confere com ffprobe/ffmpeg. | [h264_test.sh](../../../tools/h264_test.sh) |

### Accelerate, BNNS, CoreML e NaturalLanguage

**Como rodar o grupo.** O `accelerate_vimage_test` e os dois corpora rodam no `build.sh`; o `naturallanguage_host_test.sh` só roda no macOS, contra o Foundation de verdade:

```bash
ZIG=$MOS_ZIG bash tools/accelerate_corpus_test.sh /tmp/accelerate-corpus
ZIG=$MOS_ZIG bash tools/accelerate_corpus2_test.sh /tmp/accelerate-corpus2
ZIG=$MOS_ZIG bash tools/naturallanguage_host_test.sh /tmp/naturallanguage
```

| Arquivo | O que testa | Como roda |
|---|---|---|
| [acc_host.c](../../../tools/acc_host.c) | Accelerate: referência calculada no teste, sem chamar de novo a função sob teste. | ver o arquivo |
| [accelerate_blas_test.c](../../../tools/accelerate_blas_test.c) | Teste de host do BLAS do Accelerate (userland/libsystem/accelerate_blas.c). | comando no topo |
| [accelerate_corpus2_test.c](../../../tools/accelerate_corpus2_test.c) | Teste de host de userland/libsystem/accelerate_corpus2.c (com o resto do Accelerate do mOS, prefixo mos_). | [accelerate_corpus2_test.sh](../../../tools/accelerate_corpus2_test.sh) |
| [accelerate_corpus2_test.sh](../../../tools/accelerate_corpus2_test.sh) | Teste de host de userland/libsystem/accelerate_corpus2.c (com accelerate_lapack.c e accelerate_vimage.c). | build.sh |
| [accelerate_corpus_test.c](../../../tools/accelerate_corpus_test.c) | accelerate_corpus.c (com accelerate_lapack.c e accelerate_vimage.c, prefixo mos_). | [accelerate_corpus_test.sh](../../../tools/accelerate_corpus_test.sh) |
| [accelerate_corpus_test.sh](../../../tools/accelerate_corpus_test.sh) | Teste de host de userland/libsystem/accelerate_corpus.c (com accelerate_lapack.c e accelerate_vimage.c). | build.sh |
| [accelerate_lapack_test.c](../../../tools/accelerate_lapack_test.c) | Host: userland/libsystem/accelerate_lapack.c pelas propriedades (reconstrução, ortonormalidade, A v = lambda v). | comando no topo |
| [accelerate_mais_test.c](../../../tools/accelerate_mais_test.c) | Host: userland/libsystem/accelerate_mais.c (+ o DFT real do accelerate_wa.c) contra contas diretas feitas aqui. | comando no topo |
| [accelerate_vimage_test.c](../../../tools/accelerate_vimage_test.c) | Host: userland/libsystem/accelerate_vimage.c contra valores feitos à mão. → "accelerate_vimage: N/N ok" | build.sh |
| [bnns_test.c](../../../tools/bnns_test.c) | Teste de host do userland/libsystem/bnns_matmul.c (BroadcastMatMul). | [bnns_test.sh](../../../tools/bnns_test.sh) |
| [bnns_test.sh](../../../tools/bnns_test.sh) | Teste de host do BNNS BroadcastMatMul (userland/libsystem/bnns_matmul.c). | o próprio script |
| [coremltest.c](../../../tools/coremltest.c) | Mapa do MLDictionaryFeatureProvider (coreml_dict.inc); predictionFromFeatures continua stub. | comando no topo |
| [naturallanguage_host_test.sh](../../../tools/naturallanguage_host_test.sh) | Teste de host do NaturalLanguage.framework do mOS contra o Foundation do macOS. | build.sh |

### Segurança: CommonCrypto, Keychain, certificados, CMS, CSSM, TCC e Gatekeeper

**Como rodar o grupo.** Nenhum roda no `build.sh`. Os scripts Python conferem com o OpenSSL e com a biblioteca `cryptography` do Python, que precisam estar instalados:

```bash
python3 tools/cctest.py
python3 tools/seccerttest.py
python3 tools/seckeytest.py
python3 tools/cms-hosttest.py
python3 tools/cssm-hosttest.py
bash tools/keychain-hosttest.sh     # "keychain: N/N ok" três vezes
bash tools/secasn1-hosttest.sh
bash tools/dirservice-hosttest.sh
bash tools/security-cli-teste.sh
```

O [tools/cryptokit-hosttest.sh](../../../tools/cryptokit-hosttest.sh) compila o CryptoKit em Swift para o Linux, com o toolchain oficial.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [cctest.c](../../../tools/cctest.c) | Teste de host do CommonCrypto do libSystem (commoncrypto.c, commoncrypto2.c, commoncrypto_cryptor.inc). | [cctest.py](../../../tools/cctest.py) |
| [cctest.py](../../../tools/cctest.py) | CommonCrypto do libSystem contra o OpenSSL 3 (cryptography, hashlib e `openssl enc -provider legacy`). | o próprio script |
| [cms-hosttest.py](../../../tools/cms-hosttest.py) | Teste de host do núcleo CMS (userland/libsystem/cms_core.inc) contra o openssl e a biblioteca cryptography. | o próprio script |
| [cms_host.c](../../../tools/cms_host.c) | Teste de host do núcleo CMS (userland/libsystem/cms_core.inc) | [cms-hosttest.py](../../../tools/cms-hosttest.py) |
| [cssm-hosttest.py](../../../tools/cssm-hosttest.py) | Teste no host do CSSM (userland/libsystem/cssm.c) | o próprio script |
| [cssm_host.c](../../../tools/cssm_host.c) | Teste no host do userland/libsystem/cssm.c (rodar por tools/cssm-hosttest.py) | [cssm-hosttest.py](../../../tools/cssm-hosttest.py) |
| [dirservice_host.c](../../../tools/dirservice_host.c) | Teste no host de userland/libsystem/dirservice.c (rodar por tools/dirservice-hosttest.sh): o fluxo de autenticação do VirtualBox. | [dirservice-hosttest.sh](../../../tools/dirservice-hosttest.sh) |
| [gatekeepertest.c](../../../tools/gatekeepertest.c) | Teste de host do aviso de app baixado (kernel/compat/gatekeeper.c): leitura e aprovação do com.apple.quarantine. | comando no topo |
| [kctest.c](../../../tools/kctest.c) | Selo do Keychain (kcseal.inc). | comando no topo |
| [keychain_hosttest.c](../../../tools/keychain_hosttest.c) | Keychain do libSystem (security.c): SecItem*, SecKeychain*, buscas e constantes kSec*/CSSMOID_*. | [keychain-hosttest.sh](../../../tools/keychain-hosttest.sh) |
| [secasn1_host.c](../../../tools/secasn1_host.c) | Teste no host do userland/libsystem/secasn1.c (rodar por tools/secasn1-hosttest.sh). | [secasn1-hosttest.sh](../../../tools/secasn1-hosttest.sh) |
| [seccerttest.c](../../../tools/seccerttest.c) | Teste de host de seccert_core.inc (PKCS#12, PEM, nomes X.509) e de cx_sectrust_eval (sectrust.c). | [seccerttest.py](../../../tools/seccerttest.py) |
| [seccerttest.py](../../../tools/seccerttest.py) | PKCS#12, PEM, nomes X.509 e avaliação de cadeia do libSystem contra a biblioteca cryptography e o OpenSSL. | o próprio script |
| [seckeytest.c](../../../tools/seckeytest.c) | Teste de host do núcleo do SecKey (userland/libsystem/seckey_core.inc). | [seckeytest.py](../../../tools/seckeytest.py) |
| [seckeytest.py](../../../tools/seckeytest.py) | Conferência cruzada do núcleo do SecKey (tools/seckeytest.c) com a biblioteca cryptography (OpenSSL). | o próprio script |
| [security-cli-teste.sh](../../../tools/security-cli-teste.sh) | Teste de host do /usr/bin/security (userland/cli-macos/security.c) | o próprio script |
| [security_cli_test.c](../../../tools/security_cli_test.c) | Keychain falso em memória para o teste de host de userland/cli-macos/security.c (tools/security-cli-teste.sh). | [security-cli-teste.sh](../../../tools/security-cli-teste.sh) |
| [tccprompttest.c](../../../tools/tccprompttest.c) | Pedido do TCC: pendente, diálogo, decisão e estado no arquivo. | comando no topo |
| [tcctest.c](../../../tools/tcctest.c) | Núcleo do TCC (tcc_core.inc): concessões entre processos. | comando no topo |
| [test-security-cli.sh](../../../tools/test-security-cli.sh) | Teste de host do /usr/bin/security (userland/cli-macos/security.c) no machotest, contra o libSystem.mos. | o próprio script |

### Acessibilidade, eventos e controle do computador

**Como rodar o grupo.** O `agentes_host`, o `axremote_host` e o `cgpid_host` rodam no começo do `build.sh`:

```bash
gcc -std=gnu11 -Wall -Wextra -pthread -I userland/libsystem userland/libsystem/axproto.c userland/libsystem/axtransport.c \
    userland/libsystem/axunix.c userland/libsystem/axremote.c tools/axremote_host.c -o /tmp/axremote_host && /tmp/axremote_host | tail -1
gcc -std=c11 -Wall -Wextra -I userland/libsystem userland/libsystem/cgpid.c tools/cgpid_host.c -o /tmp/cgpid_host && /tmp/cgpid_host | tail -1
```

| Arquivo | O que testa | Como roda |
|---|---|---|
| [agentes_host.c](../../../tools/agentes_host.c) | Spotlight (mdq_core), chave P-256 em PEM e inversa de CATransform3D. | build.sh |
| [axremote_host.c](../../../tools/axremote_host.c) | Teste de host do AX entre processos (userland/libsystem/axremote.c + axunix.c reais, dois processos). | build.sh |
| [axunix_host.c](../../../tools/axunix_host.c) | Dois processos no AF_UNIX de /tmp/mos-ax/<pid>: o filho escuta, o pai pede o role. | ver o arquivo |
| [cgpid_host.c](../../../tools/cgpid_host.c) | Teste de host do CGEventPostToPid (userland/libsystem/cgpid.c real, o mesmo que o cgevent.c chama). | build.sh |
| [cgtap_host.c](../../../tools/cgtap_host.c) | Tap local engole o evento. Outro processo recebe o pacote do CGEventPost. | comando no topo |

### Motor web e JavaScriptCore

**Como rodar o grupo.** Nenhum roda no `build.sh`.

```bash
tools/web_host.sh /tmp/web          # WEB_HOST_OUT=<pasta> grava os quadros em PPM
tools/jsc_host.sh /tmp/jsc
tools/pac_host.sh /tmp/pac
XCFLAGS="-fsanitize=address,undefined" tools/web_host.sh /tmp/web-asan
```

| Arquivo | O que testa | Como roda |
|---|---|---|
| [jsc_host_test.c](../../../tools/jsc_host_test.c) | API C do JavaScriptCore.framework, pelo uso que apps reais fazem dela. | [jsc_host.sh](../../../tools/jsc_host.sh) |
| [web_host.c](../../../tools/web_host.c) | Teste de host do motor web (kernel/web): HTML → estilo → layout → pintura, JavaScript e imagens. | [web_host.sh](../../../tools/web_host.sh) |
| [webkit_api_scan_test.py](../../../tools/webkit_api_scan_test.py) | Testes do leitor de imports de WebKit (sem VM e sem os apps reais). | o próprio script |

### Outros frameworks (CoreData, StoreKit, MapKit, Virtualization, Electron)

**Como rodar o grupo.** O `test-vz.sh` roda sem QEMU. Os `test-electron-*.sh` precisam de `build/machotest` e de `build/libSystem.mos` (Linux x86_64). Os `.c` têm o comando no topo, por exemplo `gcc -std=c11 -Wall -Wextra -O1 tools/vztest.c -o /tmp/vztest && /tmp/vztest`.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [cdfw_host.c](../../../tools/cdfw_host.c) | Corpo de moscd_* para o teste de host do CoreData. | ver o arquivo |
| [cdfwtest.c](../../../tools/cdfwtest.c) | CoreData: a mesma loja que a dylib CoreData.framework abre. | comando no topo |
| [cdtest.c](../../../tools/cdtest.c) | Loja SQLite do CoreData. | comando no topo |
| [mapkit_host_test.c](../../../tools/mapkit_host_test.c) | Geometria do MapKit (mapkit_geom.c). | comando no topo |
| [sktest.c](../../../tools/sktest.c) | Fila do StoreKit (não chama a App Store nem valida recibo). | comando no topo |
| [test-electron-janela.sh](../../../tools/test-electron-janela.sh) | Leva um app Electron x86_64 até a janela no machotest (docs/testes-linux.md, "Electron até a janela"). | o próprio script |
| [test-electron-m3.sh](../../../tools/test-electron-m3.sh) | Teste de host dos seletores do marco M3 dos apps Electron (tools/testdata/electron-m3/main.c). | o próprio script |
| [test-vz.sh](../../../tools/test-vz.sh) | Teste de host do Virtualization.framework. Sem QEMU. | o próprio script |
| [vztest.c](../../../tools/vztest.c) | Comportamento do Virtualization.framework que o libSystem chama. | [test-vz.sh](../../../tools/test-vz.sh) |
| [waframeworks_hosttest.c](../../../tools/waframeworks_hosttest.c) | Frameworks auxiliares (estado local; sem rádio, GPS nem rede). | comando no topo |

### Tradutor arm64

**Como rodar o grupo.** O tradutor tem seus próprios harnesses ([tradutor/](../tradutor/README.md)):

```bash
tools/a64-linux.sh build            # build/a64l/{a64host,a64host-jit,mon.elf,tests/*.elf}
tools/a64host-testes.sh [nome-do-teste...]
tools/a64rt-testes.sh               # compila tudo e roda com MOS_A64_ENGINE=interp e =jit
tools/a64rt-teste-vm.sh <dir do build.sh> [segundos]   # o mesmo no QEMU, a partir do Linux
```

O `a64test.c` é o harness do Windows (sem QEMU, sem mOS). O `a64fuzz_host.c` tem o comando no topo: `cc -O2 -o build/a64fuzz_host tools/a64fuzz_host.c`.

| Arquivo | O que testa | Como roda |
|---|---|---|
| [a64fuzz_host.c](../../../tools/a64fuzz_host.c) | Fuzzing diferencial interpretador × JIT do tradutor arm64 no Linux, sem oráculo. | comando no topo |
| [a64host-testes.sh](../../../tools/a64host-testes.sh) | Testes ELF do tradutor arm64 (tools/a64tests) no harness Linux tools/a64host.c, interpretador × JIT. | o próprio script |
| [a64litmus_host.c](../../../tools/a64litmus_host.c) | Litmus do modelo de memória do tradutor arm64 no hospedeiro x86_64 (Linux). | [a64-linux.sh](../../../tools/a64-linux.sh) |
| [a64page_test.c](../../../tools/a64page_test.c) | Teste de host da página de 16 KiB do processo arm64 (docs/pagesize-arm64.md). | comando no topo |
| [a64rt-teste-vm.sh](../../../tools/a64rt-teste-vm.sh) | Tradutor arm64 no QEMU a partir do Linux, sobre a ESP do tools/build.sh (testes por jobs do launchd no boot). | [test-swiftui.sh](../../../tools/test-swiftui.sh), [build-jsctest.sh](../../../tools/build-jsctest.sh) |
| [a64rt-testes.sh](../../../tools/a64rt-testes.sh) | Processo arm64 de ponta a ponta no machotest, sem VM: carregador do kernel, a64rt.mos e libSystem arm64. | [carga-erros.sh](../../../tools/carga-erros.sh), [weakdef.sh](../../../tools/weakdef.sh), [dltest.sh](../../../tools/dltest.sh) |
| [a64test.c](../../../tools/a64test.c) | Harness do tradutor arm64 no Windows (sem QEMU, sem mOS). | [build-a64test.ps1](../../../tools/build-a64test.ps1) |
| [a64xmon_host.c](../../../tools/a64xmon_host.c) | Estresse do monitor exclusivo, das barreiras e do LSE no hospedeiro x86_64. | ver o arquivo |
| [arm64-imagem-teste.sh](../../../tools/arm64-imagem-teste.sh) | Teste de host de tools/lipo-mos.py e tools/verificar-imagem-arm64.py (docs/runtime-arm64-plano.md). | o próprio script |

### Carregador Mach-O, dyld e machotest

**Como rodar o grupo.** O `machotest.c` é o harness ([testes.md](testes.md#machotest)). O `machoload_host.c` é usado pelo [tools/medir-imagens.py](../../../tools/medir-imagens.py). O `test-git-image.sh` roda o git do Homebrew no machotest. Os testes de carga do carregador nos dois slices são [tools/carga-erros.sh](../../../tools/carga-erros.sh), [tools/weakdef.sh](../../../tools/weakdef.sh) e [tools/dltest.sh](../../../tools/dltest.sh).

| Arquivo | O que testa | Como roda |
|---|---|---|
| [chained_ptr_test.c](../../../tools/chained_ptr_test.c) | Teste de host de kernel/compat/chained_ptr.h (decodificação de ponteiros encadeados do carregador). | comando no topo |
| [dladdr_trie_test.c](../../../tools/dladdr_trie_test.c) | Host: a mesma export trie que swiftsupport.c/dladdr_trie.h percorre. | ver o arquivo |
| [dyld_remove_test.c](../../../tools/dyld_remove_test.c) | dlclose do libSystem chama remove_image quando cai a última referência, e não chama com seção __objc_. | ver o arquivo |
| [machoload_host.c](../../../tools/machoload_host.c) | Macho_load no Linux, nos mesmos endereços do processo (tools/host_proc.h). | [medir-imagens.py](../../../tools/medir-imagens.py) |
| [machotest.c](../../../tools/machotest.c) | Teste no host do carregador Mach-O + libSystem.mos, sem QEMU. | [carga-erros.sh](../../../tools/carga-erros.sh), [weakdef.sh](../../../tools/weakdef.sh), [dltest.sh](../../../tools/dltest.sh) |
| [test-bvplat.c](../../../tools/test-bvplat.c) | Host: a regra de plataforma do LC_BUILD_VERSION (kernel/include/macho_buildver.h). | ver o arquivo |
| [test-git-image.sh](../../../tools/test-git-image.sh) | Teste de host do git da imagem (tools/stage-git.sh) no machotest, contra o libSystem.mos. | o próprio script |

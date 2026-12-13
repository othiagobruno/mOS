# Vídeo e GPU

Como a imagem sai da memória do compositor e chega ao monitor, que placas o kernel reconhece e o que a ABI de GPU
(`SYS_GPU`) oferece ao userland. O driver nativo da AMD (Raven/Picasso/Raven2) tem página própria:
[amdgpu.md](amdgpu.md).

Resumo do estado (detalhe e evidência em cada seção):

| Peça | Arquivo | Estado | Onde rodou |
|---|---|---|---|
| Framebuffer do GOP (UEFI) + cópia pela CPU | [kernel/boot/efi_main.c](../../../kernel/boot/efi_main.c), [kernel/gfx/gfx.c](../../../kernel/gfx/gfx.c) | implementado; é o caminho padrão | todo boot no QEMU (OVMF, `-vga std`) |
| Detecção de GPU Intel (Gen7.5 a Xe2), pipes, portas, HPD | [kernel/dev/gpu.c](../../../kernel/dev/gpu.c) `intel_probe`, `intel_ports` | implementado, só leitura | sem registro: nenhuma máquina Intel foi testada |
| Vsync Intel (PIPEDSL/PIPE_FRMCOUNT) | `gpu.c` `vsync_init`, `gpu_vsync_wait` | implementado | sem registro |
| Vsync pela porta VGA `0x3DA` | `gpu.c` `vga_vsync_init` | implementado, com medição no boot | QEMU: a medição reprova (registrado no [README](../../../README.md), "Ritmo de quadro") |
| Troca de superfície Intel Gen9+ (`MOS_GPU_KMS_SET`) | `gpu.c` `gpu_kms_set` | implementado; é a única escrita na Intel | sem registro |
| Outras AMD, NVIDIA e demais | `gpu.c` `amd_probe`, `gpu_init` | só identificação por ID PCI (AMD) ou aviso "sem driver" | — |
| virtio-gpu 2D (apresentação sem cópia, vários monitores) | [kernel/dev/virtio_gpu.c](../../../kernel/dev/virtio_gpu.c) | implementado | nenhum registro de execução encontrado nos docs; `run.ps1 -Vga virtio` existe |
| virtio-gpu 3D (contextos virgl/venus, `SUBMIT_3D`) | `virtio_gpu.c` `virtio_gpu_ctx`, `virtio_gpu_bo`, `virtio_gpu_submit` | implementado; o kernel não lê shader | só teste de host da ABI (sem dispositivo) |
| ABI de GPU `SYS_GPU` (revisão 3) | [kernel/dev/gpu_abi.c](../../../kernel/dev/gpu_abi.c), [kernel/include/mos_gpu.h](../../../kernel/include/mos_gpu.h) | implementado | teste de host `tools/gpu_abi_test.c` (`gpu abi ok`) |
| Driver nativo AMD Raven | [kernel/dev/amdgpu/](../../../kernel/dev/amdgpu/) | implementado | só testes de host; ver [amdgpu.md](amdgpu.md) |

Não existe: driver de display Intel que ligue portas (PLL, treino de link, EDID), aceleração 3D em hardware real
fora da AMD, driver NVIDIA, Bochs/`bochs-display` (o `-vga std` do QEMU fica no framebuffer do UEFI).

## 1. Framebuffer do GOP

No boot, ainda dentro dos serviços da UEFI, `setup_video` em [kernel/boot/efi_main.c](../../../kernel/boot/efi_main.c)
localiza o Graphics Output Protocol e escolhe um modo:

- só modos `PixelFormat` 0 ou 1 (RGB/BGR de 32 bits diretos);
- ordem de preferência fixa: 1440×900, 1680×1050, 1280×800, 1920×1080, 1920×1200, 1366×768, 1280×1024, 1024×768;
  sem nenhum desses, o de maior área com largura até 1920;
- grava em `s_boot.fb` o endereço (`FrameBufferBase`), largura, altura, `pitch` (em pixels, `PixelsPerScanLine`),
  `bgr` e o tamanho.

Depois do `ExitBootServices` esse framebuffer é a única saída garantida. Tudo o que vem depois (Intel, AMD, virtio) é
opcional: se falhar, a tela continua nele.

O compositor desenha em `g_screen` (RAM). `fb_flush` em [kernel/gfx/gfx.c](../../../kernel/gfx/gfx.c) leva um
retângulo sujo para a tela:

```mermaid
flowchart TD
    A[wm_compose: retângulo sujo em g_screen] --> B{gpu_present}
    B -->|AMD Raven com buffer duplo| C[amdgpu_present: copia para o buffer de trás na VRAM e troca no vblank]
    B -->|virtio-gpu pronto| D[virtio_gpu_present: TRANSFER_TO_HOST_2D + RESOURCE_FLUSH, sem cópia na CPU]
    B -->|nenhum| E[gpu_vsync_wait]
    E --> F[par_rows / flush_rows: cópia pela CPU em faixas paralelas para o framebuffer do GOP]
```

- `gpu_present` ([kernel/dev/gpu.c](../../../kernel/dev/gpu.c)) tenta primeiro a AMD (só quando o tamanho da saída 0
  é o do OTG da tela) e depois o virtio-gpu. Devolvendo `true`, o `fb_flush` termina ali.
- Sem GPU que apresente, a cópia é feita pela CPU em vários núcleos (`par_rows`), convertendo para RGB quando o GOP
  não é BGR. Só a saída 0 do arranjo de monitores vai para o framebuffer do UEFI.

## 2. `gpu.c`: reconhecimento das placas

`gpu_init` (chamado em [kernel/main.c](../../../kernel/main.c) logo depois de `pci_init`) percorre os dispositivos PCI
de classe 3 (vídeo), até 4 (`MAX_GPUS`):

| Fabricante | Condição | O que faz |
|---|---|---|
| Intel `8086` | qualquer classe 3 | `intel_probe`: família pelo byte alto do device ID (tabela `intel_fams`, Haswell até Lunar Lake/Battlemage); memória roubada e GTT pelo GGC (`0x50`) e BDSM (`0x5C`, ou `0xC0` no Gen11+); com MMIO ligado, mapeia 512 KiB do BAR0 e lê `PIPE_CONF`, `PIPE_SRC`, `PLANE_CTL/STRIDE/SURF` de cada pipe para achar qual mostra o framebuffer do UEFI |
| AMD `1002` | qualquer classe 3 | `amd_probe`: nome pela tabela `amd_ids` (APUs) ou `amd_fams` (byte alto, dedicadas); só `0x15D8` e `0x15DD` seguem para `amdgpu_probe` ([amdgpu.md](amdgpu.md)) |
| virtio `1AF4:1050` | virtio-gpu moderno | `virtio_gpu_probe` |
| outros | — | log `gpu: adaptador VVVV:DDDD sem driver (só o framebuffer do UEFI)` |

Depois decide qual GPU é "dona" do framebuffer do UEFI (a que tem `surf_match`, senão a de abertura mais próxima
abaixo do endereço do GOP). Na Intel dona, liga `vsync_init` e `intel_ports`; na AMD dona com o driver pronto, chama
`amdgpu_set_main`. Por fim `vga_vsync_init`, que sai sozinho se o vsync da Intel já ligou. O texto de `gpu_summary`
aparece no app Sobre.

### Portas Intel (só leitura)

`intel_ports` lê `TRANS_DDI_FUNC_CTL` de cada transcoder (o que o firmware ligou: HDMI, DVI, DP, DP MST) e as linhas
de presença (HPD) nos registradores de cada geração (SDEISR `0xC4000`, `GEN8_DE_PORT_ISR` `0x44440` no Apollo/Gemini
Lake, `GEN11_DE_HPD_ISR` `0x44470`). Não liga porta nenhuma. O resultado vira um aviso em `gpu_display_notice`
("O firmware mostra a mesma imagem no monitor externo..." ou "Monitor detectado em ..., mas o mOS ainda não liga
portas de vídeo nesta GPU"). Gen20 (Xe2) fica de fora dessa leitura.

### Troca de superfície Intel

`gpu_kms_set` em Gen9+ com pipe ligado escreve `PIPE_SRC`, `PLANE_STRIDE`, `PLANE_SURF`, e liga `PLANE_CTL` e
`PIPE_CONF`. Não programa timing, PLL nem porta: é troca do tamanho do pipe e da superfície (deslocamento dentro da
abertura) sobre o modo que o firmware deixou. É chamado por `MOS_GPU_KMS_SET`.

## 3. Ritmo de quadro e vsync

O laço do desktop (`desktop_run`, fim de [kernel/ui/desktop.c](../../../kernel/ui/desktop.c)) compõe numa grade de
tempo contada em nanossegundos pelo HPET (`hpet_ns`):

- período = `1e9 / gpu_refresh_hz()` se o valor estiver entre 30 e 240 Hz, senão 60 Hz;
- atrasou mais de um quadro: a grade recomeça em vez de compor em rajada;
- sem HPET: compõe a cada 16 ms do PIT.

`gpu_refresh_hz` e `gpu_vsync_wait` escolhem a fonte nesta ordem:

| Fonte | Como mede no boot | Como espera | Liga quando |
|---|---|---|---|
| AMD (OTG) | `measure_refresh` em `amdgpu.c`: contador de quadros do OTG em 100 ms | `amdgpu_vblank_wait`: dorme até a interrupção VSTARTUP; sem ela, lê `OTG_STATUS`/posição | 20..250 Hz medidos |
| Intel (pipe) | `vsync_init`: `PIPE_FRMCOUNT` em 100 ms e 4000 leituras de `PIPEDSL` | `gpu_vsync_wait`: espera `PIPEDSL >= altura` ou o contador mudar, até 200 000 leituras | 20..250 Hz e linhas coerentes |
| Porta VGA `0x3DA` (bit 3) | `vga_vsync_init`: 100 ms contando bordas e a fração com o bit aceso | espera a próxima borda de subida, até 100 000 leituras | 30..240 retraços/s e bit aceso 1%..20% do tempo; 64 leituras `0xFF` = porta não decodificada |

As esperas são limitadas por número de leituras, não por relógio, para funcionar com interrupções desligadas (tela
de pânico). Duas chamadas a menos de 5 ms uma da outra contam como a mesma composição e não esperam de novo.

No QEMU o VGA padrão alterna o bit a cada leitura e, com `VGA.retrace=precise`, a porta lê `0xFF`: a medição reprova
e a cópia segue sem esperar (registro no [README](../../../README.md), "Limitações conhecidas"). Em hardware real
nenhum desses três caminhos tem registro de execução.

## 4. virtio-gpu

[kernel/dev/virtio_gpu.c](../../../kernel/dev/virtio_gpu.c) é o único driver de GPU com fila de comandos que roda
numa VM. Serve de bancada para a arquitetura que a AMD também segue.

- **Transporte**: virtio 1.x moderno sobre PCI (capacidades de fabricante `0x09`: common, notify, ISR, device), uma
  virtqueue split de até 64 descritores (`VQ_MAX`), lotes de até 4 comandos. Negocia `VIRTIO_F_VERSION_1` e, se o
  dispositivo oferecer, `VIRGL`, `RESOURCE_BLOB` e `CONTEXT_INIT`.
- **Interrupção**: `arm_msix`, senão `arm_msi`, senão INTx (`irq_install`). O tratador (`reap`) recolhe as respostas e
  sinaliza as fences 3D.
- **2D sem cópia**: `bind_screen` cria um recurso `B8G8R8X8` cuja memória de apoio é a própria `g_screen` (contígua no
  mapa identidade), aponta cada saída (`SET_SCANOUT`) para o pedaço dela que é o seu monitor e libera o recurso
  anterior. `virtio_gpu_present` manda só `TRANSFER_TO_HOST_2D` + `RESOURCE_FLUSH` do retângulo sujo. Mudou o arranjo
  (`gpu_displays_changed`), o recurso é refeito.
- **Vários monitores**: as saídas 1.. que `GET_DISPLAY_INFO` marca como ligadas viram monitores extras
  (`display_add`). Para teste sem janela, o arquivo `\mOS\Sistema\Biblioteca\monitor-extra` com `LxA` força a saída 1.
  É o único driver que registra monitores extras: a AMD não chama `display_add`.
- **3D**: `virtio_gpu_ctx` (`CTX_CREATE` com `context_init` virgl=1 ou venus=4), `virtio_gpu_bo`
  (`RESOURCE_CREATE_3D` como `PIPE_BUFFER` + `CTX_ATTACH_RESOURCE`) e `virtio_gpu_submit` (`SUBMIT_3D`, até 400 bytes,
  um em voo por vez; a fence sobe no IRQ). Venus só é anunciado com `RESOURCE_BLOB` e `CONTEXT_INIT` juntos.

Como o QEMU é chamado:

- [tools/qemu-mac.sh](../../../tools/qemu-mac.sh) usa `-vga std`: o mOS fica no framebuffer do UEFI e o `gpu: adaptador
  1234:1111 sem driver` é o esperado.
- [run.ps1](../../../run.ps1) tem `-Vga virtio` (vira `-vga virtio`) e `-Monitores N` (`virtio-vga,max_outputs=N`);
  [tools/qemu-test.ps1](../../../tools/qemu-test.ps1) tem o passo `shothead` para capturar cada monitor. Não há
  opção de virgl (`-device virtio-vga-gl`) em nenhum script.

Evidência: não achei nos docs nem nas mensagens de commit um log de boot com `gpu: virtio-gpu pronto`. Os commits
`49dc7d04` e `8db60b08` dizem só que "o teste de host cobre o contrato sem boot".

## 5. A ABI de GPU (`SYS_GPU`)

Contrato completo: [docs/gpu-abi.md](../../gpu-abi.md) e [kernel/include/mos_gpu.h](../../../kernel/include/mos_gpu.h).
Aqui fica o lado do kernel.

- **Entrada**: syscall 62 (`SYS_GPU` em [kernel/include/syscall.h](../../../kernel/include/syscall.h)), tratada em
  [kernel/proc/process.c](../../../kernel/proc/process.c), que chama `gpu_syscall(p, op, user, len, thread, &blocked)`.
  `rdi` = operação `MOS_GPU_*`, `rsi` = ponteiro da estrutura, `rdx` = bytes que o chamador preencheu. O kernel lê
  `min(rdx, sizeof)` e zera o resto, então estruturas só crescem no fim.
- **Revisão**: `MOS_GPU_ABI` = 3. A revisão 2 definiu o lote de compute; a 3 acrescentou a AMD (`MOS_GPU_CAP_AMD`,
  `MOS_GPU_CTX_AMD`, `MOS_GPU_BO_EXEC`, `gpu_va`, `MOS_GPU_SUBMIT_AMD`, `DISPLAY_INFO`, `DISPLAY_BRIGHTNESS`). Quem
  passa as estruturas da revisão 2 (`mos_gpu_info_t` de 48 bytes, `mos_gpu_bo_t` de 24) recebe só a parte antiga.

Operações (22) e o que o kernel faz:

| Grupo | Operações | Implementação em `gpu_abi.c` |
|---|---|---|
| Consulta | `INFO` | `caps_now()`: `IOSURF` sempre; `VIRGL`/`VENUS` do `virtio_gpu_caps()`; `KMS` se `gpu_kms_available()`; `AMD` se `amdgpu_abi_available()` (GFX no ar) |
| Contexto | `CTX_CREATE`, `CTX_DESTROY` | virgl/venus criam o contexto no virtio-gpu quando o cap existe; sem o cap o contexto existe só na tabela |
| Buffer | `BO_CREATE`, `BO_DESTROY`, `BO_MAP`, `BO_UNMAP`, `BO_EXPORT`, `BO_IMPORT` | RAM por `dma_alloc` (até 16 MiB) ou, com `MOS_GPU_BO_GPU` e AMD presente, VRAM por `amdgpu_vram_alloc` (até 64 MiB, mapeada WC por `gpu_user_map_io`); em contexto AMD ganha VA na VM do processo (`amdgpu_abi_bo_map`) |
| Submit | `SUBMIT` | revisão 2: `batch_ok` valida, `gpu_batch_translate` traduz e `virtio_gpu_submit` envia; sem cap, só sinaliza a fence. AMD: `amd_submit` → [amdgpu.md](amdgpu.md) |
| Fence | `FENCE_CREATE`, `FENCE_WAIT`, `FENCE_SIGNAL`, `FENCE_DESTROY` | `WAIT` bloqueia a thread (`wait_pid` -12, prazo em `wake_at` no [sched.c](../../../kernel/proc/sched.c)); `timeout_ms` 0 devolve `-MOS_EAGAIN` |
| IOSurface | `IOSURF_CREATE`, `IOSURF_LOOKUP`, `IOSURF_EXPORT`, `IOSURF_DESTROY` | superfície sobre um BO existente, sem segunda cópia; `LOOKUP` por token em outro processo importa o BO |
| Modo de vídeo | `KMS_GET`, `KMS_SET` | `gpu_kms_set` (Intel Gen9+ ou AMD) |
| Monitor (AMD) | `DISPLAY_INFO`, `DISPLAY_BRIGHTNESS` | EDID ao vivo por DDC e brilho por DDC/CI (VCP `0x10`) |

Limites de implementação: as tabelas de contextos, BOs, fences e IOSurfaces têm 64 entradas cada (`GPU_N`) **para o
sistema inteiro**, não por processo; o lote da revisão 2 tem no máximo 400 bytes (`GPU_CMD_MAX`), 8 BOs, 8 relocs e 8
comandos. Na saída e no `exec` do processo, `gpu_proc_exit` desfaz mapeações e devolve BOs, contextos, fences,
superfícies e a VM de GPU.

Observação de leitura do código: em `MOS_GPU_KMS_GET` a estrutura é sobrescrita por `kms[in.connector]` antes de
escolher o índice da resposta; pedir o conector 1 que nunca recebeu `KMS_SET` devolve os dados do conector 0.

### Quem usa no userland

- [userland/libsystem/gpucall.c](../../../userland/libsystem/gpucall.c) é o cliente da syscall (sem tabela própria:
  inclui `mos_gpu.h` e `syscall.h`).
- [userland/libsystem/metal.c](../../../userland/libsystem/metal.c) monta o lote da revisão 2 a cada dispatch de
  compute e espera a fence; com cap virgl/venus o dispositivo recebe a tradução, sem cap o interpretador `mtlexec.c`
  executa o kernel ([docs/metal-gpu-needs.md](../../metal-gpu-needs.md)). `iosurface.c` usa a IOSurface da ABI e
  `displayservices.c` usa `DISPLAY_*`.
- [userland/libsystem/amdws.c](../../../userland/libsystem/amdws.c) é o driver de usuário GFX9 (gera PM4 que o
  validador aceita). Hoje nenhum outro arquivo do userland o chama; só `tools/amdws_host.c`.

### Testes da ABI

| Teste | O que cobre | Resultado |
|---|---|---|
| [tools/gpu_abi_test.c](../../../tools/gpu_abi_test.c) | inclui `gpu_abi.c` com `MOS_GPU_HOST`: contextos, BOs, export/import entre dois processos, lote, fences, IOSurface, KMS | `gpu abi ok`, compilado com o clang do Xcode e executado nesta revisão do manual (13 dez. 2026). Não está no `tools/build.sh` |
| [tools/host-metal-gpu.c](../../../tools/host-metal-gpu.c) | `SYS_GPU` desviado para `gpu_syscall`: drawable do `CAMetalLayer` como IOSurface, bytes do lote de um dispatch | "`host-metal-gpu` ok" em [docs/opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md) |
| [tools/unix_gpu_host_test.c](../../../tools/unix_gpu_host_test.c) | `SYS_UNIX` + `SYS_GPU` sem processo Mach-O | sem placar registrado encontrado |
| `tools/amdgpu_hw_host.c` | lado AMD (revisão 3) | ver [amdgpu.md](amdgpu.md) |

Nenhum desses sobe kernel, QEMU ou GPU real.

## 6. Para quem vai mexer

- Um driver de GPU novo entra em `gpu_init` (pelo vendor/device), preenche um `gpu_info_t` e, se apresenta quadros,
  responde em `gpu_present`; se tem vsync, em `gpu_vsync_wait`/`gpu_refresh_hz`/`gpu_vsync_active`. O padrão geral de
  driver (PCI, MSI, DMA, registro) está em [escrever-um-driver.md](escrever-um-driver.md).
- Qualquer falha antes de trocar a saída tem de deixar o framebuffer do UEFI como tela. Os três drivers seguem essa
  regra (`broken`/`scr_failed` voltam à cópia direta).
- Mudança na ABI: só campos no fim e valores novos; mudar o sentido de um campo exige subir `MOS_GPU_ABI` e anotar em
  [docs/gpu-abi.md](../../gpu-abi.md).

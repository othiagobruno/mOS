# Lacunas de Thais (GPU e telas)

Símbolos que os apps do corpus importam e o mOS não exporta, na frente de Thais (GPU e telas) (`TIME.md`).
Ordenados pelo número de apps que pedem o símbolo. Gerado por `tools/corpus/harness.py donos`.

**13** símbolos distintos.

| biblioteca | símbolo | apps | exemplos |
|---|---|---:|---|
| CoreBrightness.framework | `_OBJC_CLASS_$_CBBlueLightClient` | 1 | betterdisplay |
| CoreBrightness.framework | `_OBJC_CLASS_$_CBTrueToneClient` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesAmbientLightCompensationEnabled` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesEnableAmbientLightCompensation` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesHasAmbientLightCompensation` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesRegisterForBrightnessChangeNotifications` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesResetAmbientLight` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesUnregisterForAmbientLightCompensationNotifications` | 1 | betterdisplay |
| DisplayServices.framework | `_DisplayServicesUnregisterForBrightnessChangeNotifications` | 1 | betterdisplay |
| ParavirtualizedGraphics.framework | `_OBJC_CLASS_$_PGDeviceDescriptor` | 1 | utm |
| ParavirtualizedGraphics.framework | `_OBJC_CLASS_$_PGDisplayDescriptor` | 1 | utm |
| ParavirtualizedGraphics.framework | `_OBJC_CLASS_$_PGDisplayMode` | 1 | utm |
| ParavirtualizedGraphics.framework | `_PGCopyOptionROMURL` | 1 | utm |

## Situação em 2026-12-13 (branch `claude/pend-felipe-thais`)

Conferido com `nm` no `build/libSystem.mos` de referência e no código. Nada aqui rodou num app ou na VM.

| símbolo | situação |
|---|---|
| `_OBJC_CLASS_$_CBBlueLightClient`, `_CBTrueToneClient` | eram fachadas vazias em `classes_corpus.c`; agora `corebrightness.c`, stub honesto de uma máquina sem Night Shift/True Tone (suportado = NO, setters = NO, `getBlueLightStatus:` = NO sem escrever na struct) |
| `_DisplayServices*` (7) | `displayservices.c`: avisos de brilho reais para as escritas do próprio processo; luz ambiente como máquina sem sensor. `tools/displayservices_host.c` 27/27 no Mac |
| `_OBJC_CLASS_$_PGDeviceDescriptor`, `_PGDisplayDescriptor`, `_PGDisplayMode` | eram fachadas vazias; agora `paravirtgfx.c` guarda as propriedades (blocos copiados) e `PGDisplayMode` tem tamanho e taxa |
| `_PGCopyOptionROMURL` | `paravirtgfx.c`: NULL (não há option ROM do convidado); `PGCreateDeviceWithDescriptor` = nil, `PGMaxDisplayPortCount` = 1. Um gerenciador de VMs para aí: não há GPU paravirtual da Apple no mOS |

Detalhes em [gpu-amd.md](../gpu-amd.md) (linha F4b-1).

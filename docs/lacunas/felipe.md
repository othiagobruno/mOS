# Lacunas de Felipe (Wi-Fi, Bluetooth, Ethernet)

Símbolos que os apps do corpus importam e o mOS não exporta, na frente de Felipe (Wi-Fi, Bluetooth, Ethernet) (`TIME.md`).
Ordenados pelo número de apps que pedem o símbolo. Gerado por `tools/corpus/harness.py donos`.

**16** símbolos distintos.

| biblioteca | símbolo | apps | exemplos |
|---|---|---:|---|
| IOBluetooth.framework | `_IOBluetoothNSStringToDeviceAddress` | 2 | anki, qgis |
| IOBluetooth.framework | `_OBJC_CLASS_$_IOBluetoothDevicePair` | 2 | anki, qgis |
| CoreWLAN.framework | `_CWBSSIDDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWCountryCodeDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWKeychainFindWiFiPassword` | 1 | prusaslicer |
| CoreWLAN.framework | `_CWLinkDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWLinkQualityDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWLinkQualityNotificationRSSIKey` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWLinkQualityNotificationTransmitRateKey` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWModeDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWPowerDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWSSIDDidChangeNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_CWScanCacheDidUpdateNotification` | 1 | hammerspoon |
| CoreWLAN.framework | `_OBJC_CLASS_$_CWNetwork` | 1 | bartender |
| CoreWLAN.framework | `_OBJC_CLASS_$_CWNetworkProfile` | 1 | protonvpn |
| CoreWLAN.framework | `_OBJC_METACLASS_$_CWNetworkProfile` | 1 | protonvpn |

## Situação em 2026-12-13 (branch `claude/pend-felipe-thais`)

Conferido com `nm` no `build/libSystem.mos` de referência e no código. Nada aqui rodou num app ou na VM: só compilação
(flags x86_64 e arm64 do libSystem) e os testes de host citados.

| símbolo | situação |
|---|---|
| `_IOBluetoothNSStringToDeviceAddress` | já existia (`corpus2.c`) antes desta medição ser refeita |
| `_OBJC_CLASS_$_IOBluetoothDevicePair` | era fachada vazia em `classes_corpus.c`; agora `iobluetooth.c`: `pairWithDevice:`, `device`/`delegate`, `-start` = `kIOReturnUnsupported` (stub honesto: o mOS não tem syscall de pareamento clássico para apps) |
| `_CW*DidChangeNotification`, `_CWLinkQualityNotification*Key` | exportadas em `corewlan.c` e postadas pelo monitor do `CWWiFiClient` |
| `_CWKeychainFindWiFiPassword` | `corewlan.c`, pelo Keychain de `security.c` (serviço `AirPort`) |
| `_OBJC_CLASS_$_CWNetwork`, `_CWNetworkProfile` | eram fachadas vazias; agora classes reais em `corewlan.c` |

Detalhes em [rede-hardware.md](../rede-hardware.md#corewlan-para-os-apps-userlandlibsystemcorewlanc).

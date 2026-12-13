# Placar de cobertura da API do macOS

Gerado por `tools/sdk-cobertura.py` (ver [compat-geral.md](compat-geral.md)). Não edite à mão.

- SDK: `macOS 27.2 SDK`, alvo `x86_64-macos`, 778 imagens (.tbd) com exports
- mOS: `libSystem.mos` (23331 nomes) + 1 dylibs reais do disco (0 com marcador de stub, fora)
- **Presente** = o nome está exportado no mOS. Não quer dizer que a implementação está certa nem completa.
- **Vazio** = exportado só como corpo vazio em `sys_zerados.c`/`swiftui_imports.c`: conta como ausente.
- Classes ObjC contam a classe, não os métodos.
- Medido em 2026-12-13 no Mac (build de `tools/build-mac.sh`, `main` ac9eda02). Este build não tinha a cadeia Swift real (`libswiftCore` de [swift-runtime-real.md](swift-runtime-real.md)) nem os frameworks de `userland/frameworks` em `build/esp`: o Swift e o CoreImage, por exemplo, saem mais baixos do que num build completo.
- Corpus do peso: os 3 pacotes em `build/apps-dl` (Claude, OpenBot, VS Code; todos Electron), 94 binários Mach-O distintos. Corpus pequeno e enviesado para Electron: ampliar é a etapa C1 do plano.

## Total

| Medida | Presentes | Total | % |
|---|---:|---:|---:|
| Toda a API x86_64 do SDK | 19625 | 671995 | 2.9% |
| ... só C e ObjC | 19353 | 245001 | 7.9% |
| ... só Swift | 272 | 426994 | 0.1% |
| Só o que os 94 binários do corpus importam | 4433 | 6802 | 65.2% |

Stubs vazios alcançados pela API do SDK: 519.

## Por framework

Ordenado pelo que o corpus usa e falta; depois pelo tamanho da API.

| Framework | Presentes | Total | % | C/ObjC | Swift | Classes ObjC | Corpus (presentes/usados) |
|---|---:|---:|---:|---:|---:|---:|---:|
| libswiftCore.dylib | 72 | 15017 | 0.5% | 15.1% | 0.0% | 0/23 | 39/1010 |
| SwiftUICore | 0 | 46072 | 0.0% | 0.0% | 0.0% | 0/8 | 0/425 |
| Foundation | 697 | 16261 | 4.3% | 38.4% | 0.9% | 212/398 | 134/424 |
| SwiftUI | 0 | 21337 | 0.0% | 0.0% | 0.0% | 0/2 | 0/153 |
| libswift_Concurrency.dylib | 11 | 1343 | 0.8% | 6.2% | 0.2% | 0/0 | 5/149 |
| libboringssl.dylib | 0 | 462 | 0.0% | 0.0% | — | 0/1 | 0/75 |
| libswiftDispatch.dylib | 38 | 749 | 5.1% | 0.0% | 5.1% | 0/0 | 38/105 |
| CryptoKit | 11 | 1892 | 0.6% | — | 0.6% | 0/0 | 0/40 |
| libswiftUniformTypeIdentifiers.dylib | 0 | 631 | 0.0% | 0.0% | 0.0% | 0/0 | 0/20 |
| ScreenCaptureKit | 18 | 158 | 11.4% | 17.8% | 0.0% | 9/51 | 16/36 |
| Network | 220 | 17957 | 1.2% | 4.5% | 0.0% | 5/56 | 6/24 |
| CoreGraphics | 835 | 5408 | 15.4% | 18.8% | 0.0% | 4/8 | 219/236 |
| libswiftXPC.dylib | 0 | 634 | 0.0% | 0.0% | 0.0% | 0/0 | 0/15 |
| libswiftAVFoundation.dylib | 0 | 1036 | 0.0% | 0.0% | 0.0% | 0/0 | 0/13 |
| libswiftos.dylib | 0 | 764 | 0.0% | 0.0% | 0.0% | 0/0 | 0/10 |
| libswiftCoreFoundation.dylib | 0 | 152 | 0.0% | 0.0% | 0.0% | 0/0 | 0/10 |
| libswiftObjectiveC.dylib | 0 | 81 | 0.0% | 0.0% | 0.0% | 0/0 | 0/9 |
| CoreImage | 12 | 524 | 2.3% | 2.3% | — | 4/38 | 8/15 |
| libswift_StringProcessing.dylib | 0 | 373 | 0.0% | — | 0.0% | 0/0 | 0/7 |
| CoreMedia | 267 | 9092 | 2.9% | 4.8% | 0.0% | 0/1 | 103/109 |
| VideoToolbox | 169 | 1738 | 9.7% | 11.7% | 0.0% | 0/19 | 73/79 |
| libswiftCoreAudio.dylib | 0 | 787 | 0.0% | 0.0% | 0.0% | 0/0 | 0/6 |
| CoreFoundation | 1207 | 3044 | 39.7% | 39.7% | — | 34/41 | 373/378 |
| CoreML | 10 | 1327 | 0.8% | 4.4% | 0.0% | 9/180 | 6/11 |
| vmnet | 22 | 61 | 36.1% | 36.1% | — | 0/0 | 0/4 |
| DriverKit | 2 | 1320 | 0.2% | 0.2% | — | 0/0 | 2/5 |
| Metal | 99 | 732 | 13.5% | 13.5% | — | 75/326 | 28/30 |
| AppKit | 1324 | 10566 | 12.5% | 40.9% | 0.0% | 236/701 | 339/340 |
| libswiftSpatial.dylib | 0 | 2051 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| QuartzCore | 167 | 1952 | 8.6% | 8.6% | — | 33/122 | 33/34 |
| libswiftsimd.dylib | 0 | 1550 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libsystem_c.dylib | 720 | 1330 | 54.1% | 54.1% | — | 0/0 | 280/281 |
| libswiftCoreLocation.dylib | 0 | 394 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libswiftCoreMIDI.dylib | 0 | 289 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libswiftMetal.dylib | 2 | 182 | 1.1% | 0.0% | 1.1% | 0/0 | 1/2 |
| libswiftDarwin.dylib | 20 | 154 | 13.0% | 0.0% | 13.1% | 0/0 | 12/13 |
| libswiftIOKit.dylib | 0 | 53 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libswift_Builtin_float.dylib | 0 | 23 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libswiftQuartzCore.dylib | 1 | 15 | 6.7% | 0.0% | 7.1% | 0/0 | 0/1 |
| libswiftOSLog.dylib | 0 | 13 | 0.0% | 0.0% | 0.0% | 0/0 | 0/1 |
| libswiftCoreImage.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswift_errno.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswift_math.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswift_signal.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswift_stdio.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswift_time.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswiftsys_time.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libswiftunistd.dylib | 0 | 1 | 0.0% | 0.0% | — | 0/0 | 0/1 |
| libusd_ms.dylib | 0 | 42175 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| FinanceKit | 0 | 32441 | 0.0% | 0.0% | 0.0% | 0/251 | — |
| RealityFoundation | 0 | 28327 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| AppIntents | 0 | 18945 | 0.0% | 0.0% | 0.0% | 0/17 | — |
| MusicKit | 0 | 17635 | 0.0% | 0.0% | 0.0% | 0/38 | — |
| USDKit | 0 | 16490 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/ImageIO | 244 | 12863 | 1.9% | 3.9% | 0.0% | 0/0 | 14/14 |
| /System/Library/Frameworks/Vision.framework/Versions/A/Vision | 66 | 10971 | 0.6% | 9.5% | 0.0% | 38/232 | 20/20 |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libLAPACK.dylib | 100 | 10014 | 1.0% | 1.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libLLVMContainer.dylib | 2 | 9702 | 0.0% | 0.0% | — | 0/0 | 2/2 |
| HealthKit | 0 | 9524 | 0.0% | 0.0% | 0.0% | 0/684 | — |
| libicucore.A.dylib | 10 | 8934 | 0.1% | 0.1% | — | 0/0 | — |
| PaperKit | 0 | 7889 | 0.0% | 0.0% | 0.0% | 0/12 | — |
| /System/Library/Frameworks/MediaToolbox.framework/Versions/A/MediaToolbox | 3 | 7008 | 0.0% | 0.0% | 0.0% | 0/24 | — |
| GroupActivities | 0 | 6263 | 0.0% | 0.0% | 0.0% | 0/7 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Support/libCommCenterBase.dylib | 0 | 5848 | 0.0% | 0.0% | — | 0/1 | — |
| CreateMLComponents | 0 | 5185 | 0.0% | — | 0.0% | 0/0 | — |
| WeatherKit | 0 | 4885 | 0.0% | — | 0.0% | 0/0 | — |
| WidgetKit | 0 | 4884 | 0.0% | 0.0% | 0.0% | 0/15 | — |
| Security | 1037 | 4651 | 22.3% | 22.3% | — | 1/57 | 309/309 |
| libswiftARKit.dylib | 0 | 4339 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| Intents | 47 | 4304 | 1.1% | 1.1% | — | 44/1322 | — |
| FoundationModels | 0 | 4263 | 0.0% | — | 0.0% | 0/0 | — |
| libswiftAccelerate.dylib | 0 | 4101 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| CloudKit | 3 | 4063 | 0.1% | 0.3% | 0.0% | 0/419 | — |
| CreateML | 0 | 3904 | 0.0% | — | 0.0% | 0/0 | — |
| ManagedSettings | 0 | 3780 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| CoreHID | 0 | 3728 | 0.0% | — | 0.0% | 0/0 | — |
| Speech | 8 | 3662 | 0.2% | 3.5% | 0.0% | 8/85 | — |
| TelephonyMessagingKit | 0 | 3521 | 0.0% | — | 0.0% | 0/0 | — |
| ImmersiveMediaSupport | 0 | 2672 | 0.0% | 0.0% | 0.0% | 0/7 | — |
| SoundAnalysis | 0 | 2558 | 0.0% | 0.0% | 0.0% | 0/71 | — |
| libswift_RegexParser.dylib | 0 | 2557 | 0.0% | — | 0.0% | 0/0 | — |
| ActivityKit | 0 | 2444 | 0.0% | 0.0% | 0.0% | 0/22 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Versions/A/CoreTelephony | 0 | 2436 | 0.0% | 0.0% | 0.0% | 0/275 | — |
| Ruby | 2 | 2353 | 0.1% | 0.1% | — | 0/0 | 1/1 |
| StoreKit | 17 | 2318 | 0.7% | 20.8% | 0.3% | 6/30 | 3/3 |
| CoreVideo | 175 | 2194 | 8.0% | 35.7% | 0.0% | 0/0 | 105/105 |
| IOKit | 251 | 2179 | 11.5% | 11.5% | — | 1/7 | 84/84 |
| MapKit | 53 | 2162 | 2.5% | 6.7% | 0.0% | 34/265 | — |
| FinanceKitUI | 0 | 2161 | 0.0% | 0.0% | 0.0% | 0/15 | — |
| Charts | 0 | 2156 | 0.0% | — | 0.0% | 0/0 | — |
| /System/Library/PrivateFrameworks/FontServices.framework/libFontParser.dylib | 0 | 2146 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| Combine | 50 | 2129 | 2.3% | — | 2.3% | 0/0 | 47/47 |
| CoreSpotlight | 7 | 2067 | 0.3% | 0.4% | 0.0% | 5/258 | 3/3 |
| ImagePlayground | 0 | 2043 | 0.0% | 0.0% | 0.0% | 0/12 | — |
| libc++.1.dylib | 1967 | 1968 | 99.9% | 99.9% | — | 0/0 | 407/407 |
| libswiftRuntime.dylib | 0 | 1940 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| SensitiveContentAnalysis | 0 | 1915 | 0.0% | 0.0% | 0.0% | 0/26 | — |
| CarbonCore | 246 | 1909 | 12.9% | 12.9% | — | 0/0 | 2/2 |
| Contacts | 102 | 1905 | 5.4% | 11.3% | 0.0% | 17/294 | 4/4 |
| SwiftData | 0 | 1889 | 0.0% | — | 0.0% | 0/0 | — |
| _MediaIntents_AppIntents | 0 | 1887 | 0.0% | — | 0.0% | 0/0 | — |
| MusicUnderstanding | 0 | 1850 | 0.0% | — | 0.0% | 0/0 | — |
| libaxis.dylib | 0 | 1823 | 0.0% | 0.0% | — | 0/0 | — |
| ManagedAppDistribution | 0 | 1820 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| libcoreroutine.dylib | 0 | 1797 | 0.0% | 0.0% | 0.0% | 0/682 | — |
| MediaPlayer | 33 | 1725 | 1.9% | 1.9% | 0.0% | 17/364 | 11/11 |
| ExtensionFoundation | 0 | 1724 | 0.0% | 0.0% | 0.0% | 0/41 | — |
| libxml2.2.dylib | 0 | 1683 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_kernel.dylib | 532 | 1613 | 33.0% | 33.0% | — | 0/0 | 293/293 |
| TabularData | 0 | 1568 | 0.0% | — | 0.0% | 0/0 | — |
| Matter | 0 | 1554 | 0.0% | 0.0% | — | 0/1503 | — |
| libmorphun.dylib | 0 | 1543 | 0.0% | 0.0% | — | 0/0 | — |
| NetworkExtension | 66 | 1532 | 4.3% | 6.4% | 0.0% | 56/241 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libBLAS.dylib | 91 | 1432 | 6.4% | 6.4% | — | 0/0 | — |
| libTelephonyUtilDynamic.dylib | 0 | 1400 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libMobileGestalt.dylib | 0 | 1396 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| MetricKit | 9 | 1386 | 0.6% | 15.8% | 0.0% | 9/53 | — |
| libswiftSwiftOnoneSupport.dylib | 0 | 1365 | 0.0% | — | 0.0% | 0/0 | — |
| PencilKit | 0 | 1318 | 0.0% | 0.0% | 0.0% | 0/89 | — |
| CoreData | 46 | 1317 | 3.5% | 18.5% | 0.0% | 10/97 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Support/libCommCenterCommandDrivers.dylib | 0 | 1303 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGL.dylib | 1177 | 1278 | 92.1% | 92.1% | — | 0/0 | — |
| MediaIntents | 0 | 1265 | 0.0% | — | 0.0% | 0/0 | — |
| _StoreKit_SwiftUI | 0 | 1249 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| DeviceActivity | 0 | 1245 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| HIToolbox | 172 | 1200 | 14.3% | 14.6% | 0.0% | 0/0 | 28/28 |
| libTelephonyCapabilities.dylib | 0 | 1196 | 0.0% | 0.0% | — | 0/0 | — |
| LaunchServices | 147 | 1194 | 12.3% | 12.3% | — | 5/80 | 9/9 |
| EventKit | 13 | 1187 | 1.1% | 3.6% | 0.0% | 12/181 | — |
| PhotosUI | 0 | 1187 | 0.0% | 0.0% | 0.0% | 0/80 | — |
| GameController | 74 | 1150 | 6.4% | 11.7% | 0.0% | 20/143 | 12/12 |
| Photos | 6 | 1139 | 0.5% | 0.6% | 0.0% | 4/380 | 3/3 |
| libcorecrypto.dylib | 0 | 1131 | 0.0% | 0.0% | — | 0/0 | — |
| libcorecrypto_trace.dylib | 0 | 1131 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Support/libSystemDetermination.dylib | 0 | 1130 | 0.0% | 0.0% | — | 0/0 | — |
| SystemConfiguration | 193 | 1125 | 17.2% | 17.2% | — | 0/0 | 38/38 |
| libcorecrypto_noasm.dylib | 0 | 1116 | 0.0% | 0.0% | — | 0/0 | — |
| StickerKit | 0 | 1041 | 0.0% | 0.0% | 0.0% | 0/18 | — |
| WorkoutKit | 0 | 1030 | 0.0% | — | 0.0% | 0/0 | — |
| _GroupActivities_AppKit | 0 | 1028 | 0.0% | 0.0% | 0.0% | 0/5 | — |
| libnetsnmp.25.dylib | 0 | 1024 | 0.0% | 0.0% | — | 0/0 | — |
| DiscRecording | 0 | 1022 | 0.0% | 0.0% | — | 0/16 | — |
| CoreText | 392 | 1016 | 38.6% | 42.2% | 0.0% | 2/8 | 87/87 |
| Metadata | 127 | 1009 | 12.6% | 12.6% | — | 0/4 | — |
| LiveCommunicationKit | 0 | 1004 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| libncurses.5.4.dylib | 277 | 943 | 29.4% | 29.4% | — | 0/0 | — |
| libswiftAppleArchive.dylib | 0 | 911 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| CFNetwork | 228 | 904 | 25.2% | 25.2% | — | 32/50 | 35/35 |
| libAccessibility.dylib | 0 | 891 | 0.0% | 0.0% | — | 0/1 | — |
| FileProvider | 9 | 882 | 1.0% | 1.0% | 0.0% | 4/133 | — |
| QTKit | 1 | 875 | 0.1% | 0.1% | — | 1/57 | — |
| libnetsnmpmibs.25.dylib | 1 | 849 | 0.1% | 0.1% | — | 0/0 | — |
| RealityKit | 0 | 846 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| libsystem_m.dylib | 524 | 846 | 61.9% | 61.9% | — | 0/0 | 94/94 |
| libswiftSystem.dylib | 0 | 840 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| Automator | 2 | 826 | 0.2% | 0.2% | — | 2/487 | — |
| _MapKit_SwiftUI | 0 | 820 | 0.0% | — | 0.0% | 0/0 | — |
| Tcl | 0 | 812 | 0.0% | 0.0% | — | 0/0 | — |
| libxpc.dylib | 213 | 803 | 26.5% | 26.5% | — | 0/1 | 48/48 |
| Kerberos | 56 | 799 | 7.0% | 7.0% | — | 0/0 | 36/36 |
| AudioVideoBridging | 0 | 792 | 0.0% | 0.0% | — | 0/483 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vImage.framework/Versions/A/vImage | 96 | 782 | 12.3% | 12.3% | — | 0/0 | — |
| _USDKit_RealityKit | 0 | 780 | 0.0% | — | 0.0% | 0/0 | — |
| WiFiAware | 0 | 774 | 0.0% | — | 0.0% | 0/0 | — |
| libauthinstall.dylib | 0 | 772 | 0.0% | 0.0% | — | 0/0 | — |
| libDisplayWarpSupport.dylib | 0 | 762 | 0.0% | 0.0% | — | 0/0 | — |
| SyncServices | 0 | 750 | 0.0% | 0.0% | — | 0/57 | — |
| NowPlaying | 0 | 748 | 0.0% | — | 0.0% | 0/0 | — |
| CoreBluetooth | 44 | 744 | 5.9% | 5.9% | — | 15/77 | 10/10 |
| TipKit | 0 | 743 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| libATCommandStudioDynamic.dylib | 0 | 729 | 0.0% | 0.0% | — | 0/0 | — |
| FamilyControls | 0 | 724 | 0.0% | — | 0.0% | 0/0 | — |
| CoreMotion | 2 | 709 | 0.3% | 0.3% | 0.0% | 2/160 | — |
| AddressBook | 1 | 702 | 0.1% | 0.1% | — | 1/482 | — |
| LightweightCodeRequirements | 0 | 692 | 0.0% | — | 0.0% | 0/0 | — |
| Symbols | 0 | 692 | 0.0% | 0.0% | 0.0% | 0/19 | — |
| SensorKit | 0 | 668 | 0.0% | 0.0% | 0.0% | 0/15 | — |
| VideoSubscriberAccount | 0 | 646 | 0.0% | 0.0% | 0.0% | 0/97 | — |
| libnetsnmpagent.25.dylib | 0 | 635 | 0.0% | 0.0% | — | 0/0 | — |
| HIServices | 137 | 625 | 21.9% | 21.9% | — | 0/2 | 42/42 |
| CoreAudio | 39 | 624 | 6.2% | 6.2% | — | 1/1 | 19/19 |
| libramrod.dylib | 0 | 617 | 0.0% | 0.0% | — | 0/4 | — |
| libcups.2.dylib | 166 | 606 | 27.4% | 27.4% | — | 0/0 | 51/51 |
| libodmodule.dylib | 12 | 602 | 2.0% | 2.0% | — | 0/11 | — |
| libapr-1.0.dylib | 0 | 599 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libvMisc.dylib | 20 | 590 | 3.4% | 3.4% | — | 0/0 | — |
| Tk | 0 | 586 | 0.0% | 0.0% | — | 0/0 | — |
| _RealityKit_SwiftUI | 0 | 583 | 0.0% | — | 0.0% | 0/0 | — |
| QuickLook | 38 | 562 | 6.8% | 6.8% | — | 0/16 | — |
| ColorSync | 86 | 537 | 16.0% | 21.1% | 0.0% | 0/0 | — |
| CoreDisplay | 1 | 530 | 0.2% | 0.2% | — | 0/0 | — |
| ICADevices | 0 | 529 | 0.0% | 0.0% | — | 0/0 | — |
| CFOpenDirectory | 12 | 529 | 2.3% | 2.3% | — | 0/0 | — |
| AVFAudio | 95 | 510 | 18.6% | 27.2% | 0.0% | 36/95 | 15/15 |
| libamsupport.dylib | 0 | 510 | 0.0% | 0.0% | — | 0/0 | — |
| Accounts | 0 | 494 | 0.0% | 0.0% | — | 0/35 | — |
| AppIntentsTypeSupport | 0 | 492 | 0.0% | — | 0.0% | 0/0 | — |
| libhvf.dylib | 0 | 489 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| AACClient | 0 | 481 | 0.0% | 0.0% | 0.0% | 0/6 | — |
| InputMethodKit | 3 | 470 | 0.6% | 0.6% | — | 3/219 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libvDSP.dylib | 106 | 469 | 22.6% | 22.6% | — | 0/0 | 17/17 |
| ExtensionKit | 2 | 465 | 0.4% | 15.4% | 0.0% | 2/11 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libSparse.dylib | 0 | 462 | 0.0% | 0.0% | — | 0/0 | — |
| DeveloperToolsSupport | 0 | 458 | 0.0% | — | 0.0% | 0/0 | — |
| ShazamKit | 0 | 446 | 0.0% | 0.0% | 0.0% | 0/61 | — |
| libswiftRemoteMirror.dylib | 0 | 444 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_containermanager.dylib | 0 | 443 | 0.0% | 0.0% | — | 0/0 | — |
| DataDetection | 4 | 440 | 0.9% | 44.4% | 0.0% | 4/9 | — |
| Cinematic | 0 | 435 | 0.0% | 0.0% | 0.0% | 0/19 | — |
| DockKit | 0 | 435 | 0.0% | — | 0.0% | 0/0 | — |
| libsystem_info.dylib | 81 | 431 | 18.8% | 18.8% | — | 0/0 | 26/26 |
| libarchive.2.dylib | 100 | 427 | 23.4% | 23.4% | — | 0/0 | — |
| MetalPerformanceShadersGraph | 0 | 426 | 0.0% | 0.0% | 0.0% | 0/65 | — |
| Accessibility | 3 | 423 | 0.7% | 4.4% | 0.0% | 1/32 | 3/3 |
| /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/ATS | 0 | 414 | 0.0% | 0.0% | — | 0/0 | — |
| PrintCore | 87 | 412 | 21.1% | 21.1% | — | 0/7 | 44/44 |
| libobjc.A.dylib | 175 | 409 | 42.8% | 42.8% | — | 2/3 | 99/99 |
| /System/Library/Frameworks/AudioToolbox.framework/Versions/A/AudioToolbox | 144 | 405 | 35.6% | 35.6% | — | 0/10 | — |
| MPSCore | 4 | 402 | 1.0% | 1.0% | — | 4/45 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libBNNS.dylib | 4 | 392 | 1.0% | 1.0% | — | 0/0 | — |
| IdentityLookup | 0 | 391 | 0.0% | 0.0% | 0.0% | 0/28 | — |
| _MusicKit_SwiftUI | 0 | 391 | 0.0% | — | 0.0% | 0/0 | — |
| CoreWLAN | 5 | 390 | 1.3% | 1.3% | — | 5/45 | 1/1 |
| libAudioDSPCore.dylib | 0 | 389 | 0.0% | 0.0% | — | 0/0 | — |
| libc++abi.dylib | 368 | 388 | 94.8% | 94.8% | — | 0/0 | 94/94 |
| libsqlite3.dylib | 271 | 388 | 69.8% | 69.8% | — | 0/0 | — |
| ClassKit | 0 | 386 | 0.0% | 0.0% | — | 0/97 | — |
| libdispatch.dylib | 155 | 385 | 40.3% | 40.3% | — | 14/25 | 55/55 |
| SceneKit | 13 | 384 | 3.4% | 3.4% | — | 13/99 | — |
| BackgroundAssets | 0 | 383 | 0.0% | 0.0% | 0.0% | 0/19 | — |
| IOBluetooth | 10 | 382 | 2.6% | 2.6% | — | 8/57 | 8/8 |
| SecurityUI | 0 | 382 | 0.0% | 0.0% | 0.0% | 0/7 | — |
| _ManagedAppDistribution_SwiftUI | 0 | 379 | 0.0% | — | 0.0% | 0/0 | — |
| IOSurface | 80 | 376 | 21.3% | 21.3% | — | 1/8 | 59/59 |
| CoreMediaIO | 37 | 368 | 10.1% | 10.1% | — | 8/13 | 1/1 |
| CompositorServices | 0 | 367 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| Translation | 0 | 366 | 0.0% | 0.0% | 0.0% | 0/88 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Support/libCellularDecoders.dylib | 0 | 362 | 0.0% | 0.0% | — | 0/0 | — |
| MLCompute | 0 | 360 | 0.0% | 0.0% | — | 0/159 | — |
| /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources/libFontWorkerAccess.dylib | 0 | 355 | 0.0% | 0.0% | — | 0/1 | — |
| MediaAccessibility | 12 | 354 | 3.4% | 3.5% | 0.0% | 0/3 | 1/1 |
| QuartzComposer | 0 | 343 | 0.0% | 0.0% | — | 0/117 | — |
| _FinanceKit_AppIntents | 0 | 341 | 0.0% | — | 0.0% | 0/0 | — |
| libhunspell-1.2.0.dylib | 0 | 334 | 0.0% | 0.0% | — | 0/0 | — |
| libaprutil-1.0.dylib | 0 | 325 | 0.0% | 0.0% | — | 0/0 | — |
| OSServices | 22 | 323 | 6.8% | 6.8% | — | 0/0 | — |
| AVRouting | 0 | 322 | 0.0% | 0.0% | — | 0/52 | — |
| PermissionKit | 0 | 311 | 0.0% | — | 0.0% | 0/0 | — |
| MatterSupport | 0 | 310 | 0.0% | 0.0% | 0.0% | 0/27 | — |
| libFDR.dylib | 0 | 303 | 0.0% | 0.0% | — | 0/0 | — |
| RelevanceKit | 0 | 302 | 0.0% | 0.0% | 0.0% | 0/18 | — |
| NaturalLanguage | 2 | 299 | 0.7% | 0.7% | — | 0/34 | — |
| libtidy.A.dylib | 0 | 297 | 0.0% | 0.0% | — | 0/0 | — |
| BrowserEngineKit | 0 | 294 | 0.0% | 0.0% | 0.0% | 0/12 | — |
| LDAP | 23 | 294 | 7.8% | 7.8% | — | 0/0 | — |
| libmecabra.dylib | 0 | 282 | 0.0% | 0.0% | — | 0/1 | — |
| _AppIntents_SwiftUI | 0 | 281 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| Virtualization | 41 | 280 | 14.6% | 19.8% | 0.0% | 41/203 | 41/41 |
| MPSNeuralNetwork | 0 | 278 | 0.0% | 0.0% | — | 0/276 | — |
| CoreLocation | 6 | 274 | 2.2% | 2.2% | — | 5/108 | 1/1 |
| libswiftDistributed.dylib | 0 | 274 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| MPSNDArray | 0 | 273 | 0.0% | 0.0% | — | 0/272 | — |
| PDFKit | 101 | 271 | 37.3% | 37.4% | 0.0% | 19/35 | — |
| libmdns.dylib | 0 | 271 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/CoreTelephony.framework/Support/libCommCenterAWDMetrics.dylib | 0 | 267 | 0.0% | 0.0% | — | 0/0 | — |
| GSS | 41 | 267 | 15.4% | 15.4% | — | 0/0 | 28/28 |
| SharedWithYou | 0 | 262 | 0.0% | 0.0% | 0.0% | 0/27 | — |
| /System/Library/Frameworks/AudioToolbox.framework/libValidationCapsule.dylib | 20 | 261 | 7.7% | 7.7% | — | 0/0 | 9/9 |
| VisionKit | 0 | 257 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| CoreTransferable | 0 | 256 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libhwtrace.dylib | 0 | 256 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftIntents.dylib | 0 | 255 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| UniformTypeIdentifiers | 80 | 253 | 31.6% | 31.6% | — | 1/2 | 11/11 |
| libxslt.1.dylib | 16 | 251 | 6.4% | 6.4% | — | 0/0 | — |
| AE | 80 | 248 | 32.3% | 32.3% | — | 0/0 | 8/8 |
| libcommonCrypto.dylib | 91 | 247 | 36.8% | 36.8% | — | 0/0 | 31/31 |
| /System/Library/Frameworks/LocalAuthentication.framework/Versions/A/LocalAuthentication | 6 | 245 | 2.4% | 5.6% | 0.0% | 4/49 | 1/1 |
| IdentityDocumentServices | 0 | 244 | 0.0% | — | 0.0% | 0/0 | — |
| MediaIntelligence | 0 | 239 | 0.0% | — | 0.0% | 0/0 | — |
| ImageKit | 2 | 238 | 0.8% | 0.8% | — | 2/43 | — |
| libswiftDemangle.dylib | 0 | 238 | 0.0% | 0.0% | — | 0/0 | — |
| libAppleArchive.dylib | 0 | 232 | 0.0% | 0.0% | — | 0/0 | — |
| FSKit | 12 | 228 | 5.3% | 6.8% | 0.0% | 12/111 | — |
| libdyld.dylib | 61 | 228 | 26.8% | 26.8% | — | 0/0 | 15/15 |
| CoreMIDI | 71 | 226 | 31.4% | 31.4% | — | 0/22 | 22/22 |
| libskit.dylib | 0 | 226 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftSynchronization.dylib | 0 | 226 | 0.0% | — | 0.0% | 0/0 | — |
| DVDPlayback | 0 | 223 | 0.0% | 0.0% | — | 0/0 | — |
| LinkPresentation | 2 | 223 | 0.9% | 1.5% | 0.0% | 2/115 | — |
| libcmark-gfm.dylib | 0 | 223 | 0.0% | 0.0% | — | 0/0 | — |
| CarKey | 0 | 220 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| libtailspin.dylib | 0 | 220 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_asl.dylib | 27 | 219 | 12.3% | 12.3% | — | 0/0 | 3/3 |
| libmis.dylib | 0 | 217 | 0.0% | 0.0% | 0.0% | 0/9 | — |
| ContactsUI | 2 | 216 | 0.9% | 3.0% | 0.0% | 2/54 | — |
| _PhotosUI_SwiftUI | 0 | 213 | 0.0% | — | 0.0% | 0/0 | — |
| libxar.1.dylib | 25 | 211 | 11.8% | 11.8% | — | 0/0 | — |
| libsystem_pthread.dylib | 109 | 209 | 52.2% | 52.2% | — | 0/0 | 71/71 |
| QuickLookThumbnailing | 6 | 208 | 2.9% | 6.6% | 0.0% | 6/31 | 2/2 |
| libswiftRegexBuilder.dylib | 0 | 207 | 0.0% | — | 0.0% | 0/0 | — |
| SpeechSynthesis | 36 | 206 | 17.5% | 17.5% | — | 0/0 | — |
| ExternalAccessory | 0 | 204 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| SecurityFoundation | 1 | 204 | 0.5% | 0.5% | — | 1/57 | — |
| libsystem_trace.dylib | 31 | 203 | 15.3% | 15.3% | — | 1/1 | 7/7 |
| libpcap.A.dylib | 42 | 200 | 21.0% | 21.0% | — | 0/0 | — |
| GLUT | 0 | 192 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_platform.dylib | 76 | 192 | 39.6% | 39.6% | — | 0/0 | 25/25 |
| iTunesLibrary | 1 | 187 | 0.5% | 0.6% | 0.0% | 1/30 | — |
| DiskImageKit | 0 | 185 | 0.0% | — | 0.0% | 0/0 | — |
| libapple_nghttp2.dylib | 0 | 182 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_networkextension.dylib | 0 | 181 | 0.0% | 0.0% | — | 0/0 | — |
| QuartzFilters | 0 | 180 | 0.0% | 0.0% | — | 0/3 | — |
| libbsm.0.dylib | 8 | 180 | 4.4% | 4.4% | — | 0/0 | 1/1 |
| QD | 0 | 178 | 0.0% | 0.0% | — | 0/0 | — |
| libcryptex.dylib | 0 | 173 | 0.0% | 0.0% | — | 0/15 | — |
| libsystem_sandbox.dylib | 34 | 173 | 19.7% | 19.7% | — | 0/0 | 9/9 |
| libcryptex_core.dylib | 0 | 172 | 0.0% | 0.0% | — | 0/11 | — |
| /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources/libFontRegistry.dylib | 0 | 171 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftPassKit.dylib | 0 | 167 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| SharedFileList | 20 | 166 | 12.0% | 12.0% | — | 0/7 | 9/9 |
| libimage4.dylib | 0 | 162 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/OpenCL | 76 | 160 | 47.5% | 47.5% | — | 0/0 | — |
| CryptoTokenKit | 3 | 159 | 1.9% | 2.8% | 0.0% | 3/64 | 1/1 |
| _DeviceActivity_SwiftUI | 0 | 157 | 0.0% | — | 0.0% | 0/0 | — |
| libTelephonyIOKitDynamic.dylib | 0 | 157 | 0.0% | 0.0% | — | 0/0 | — |
| libresolv.9.dylib | 36 | 155 | 23.2% | 23.2% | — | 0/0 | 5/5 |
| MediaLibrary | 0 | 153 | 0.0% | 0.0% | — | 0/4 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGLProgrammability.dylib | 0 | 153 | 0.0% | 0.0% | — | 0/0 | — |
| libCRFSuite.dylib | 0 | 152 | 0.0% | 0.0% | — | 0/0 | — |
| UserNotifications | 25 | 151 | 16.6% | 16.6% | — | 19/49 | 12/12 |
| libedit.3.dylib | 86 | 150 | 57.3% | 57.3% | — | 0/0 | — |
| libheimdalasn1.dylib | 0 | 148 | 0.0% | 0.0% | — | 0/0 | — |
| libcompiler_rt.dylib | 27 | 148 | 18.2% | 18.2% | — | 0/0 | 8/8 |
| ATSUI | 0 | 146 | 0.0% | 0.0% | — | 0/0 | — |
| QuickLookUI | 6 | 144 | 4.2% | 4.2% | — | 6/65 | 1/1 |
| libcoretls.dylib | 0 | 143 | 0.0% | 0.0% | — | 0/0 | — |
| _PassKit_SwiftUI | 0 | 142 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| libheimdal-asn1.dylib | 0 | 142 | 0.0% | 0.0% | — | 0/0 | — |
| DictionaryServices | 14 | 141 | 9.9% | 9.9% | — | 0/0 | — |
| libSMC.dylib | 0 | 141 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftMLCompute.dylib | 0 | 140 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| NearbyInteraction | 0 | 137 | 0.0% | 0.0% | 0.0% | 0/45 | — |
| ManagedApp | 0 | 132 | 0.0% | — | 0.0% | 0/0 | — |
| libNFC_HAL.dylib | 0 | 132 | 0.0% | 0.0% | — | 0/0 | — |
| libswift_DarwinFoundation1.dylib | 3 | 132 | 2.3% | 0.0% | 2.3% | 0/0 | 2/2 |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libSparseBLAS.dylib | 0 | 131 | 0.0% | 0.0% | — | 0/0 | — |
| libnfshared.dylib | 0 | 130 | 0.0% | 0.0% | — | 0/33 | — |
| GameplayKit | 5 | 128 | 3.9% | 3.9% | — | 5/59 | — |
| libIOAccessoryManager.dylib | 0 | 128 | 0.0% | 0.0% | — | 0/2 | — |
| libxo.dylib | 0 | 128 | 0.0% | 0.0% | — | 0/0 | — |
| CallKit | 14 | 127 | 11.0% | 11.0% | — | 13/111 | — |
| OpenScripting | 15 | 127 | 11.8% | 11.8% | — | 0/0 | — |
| StateReporting | 0 | 127 | 0.0% | 0.0% | 0.0% | 0/5 | — |
| ColorSyncLegacy | 0 | 125 | 0.0% | 0.0% | — | 0/0 | — |
| DiskArbitration | 79 | 125 | 63.2% | 63.2% | — | 0/0 | — |
| ModelIO | 3 | 125 | 2.4% | 2.4% | — | 3/78 | — |
| _AppIntents_AppKit | 0 | 124 | 0.0% | 0.0% | 0.0% | 0/2 | — |
| GameSave | 0 | 123 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| PHASE | 0 | 123 | 0.0% | 0.0% | — | 0/105 | — |
| SpriteKit | 12 | 121 | 9.9% | 9.9% | — | 12/69 | — |
| libPN548_API.dylib | 0 | 119 | 0.0% | 0.0% | — | 0/0 | — |
| OSAKit | 9 | 118 | 7.6% | 7.6% | — | 4/87 | — |
| _LocalAuthentication_SwiftUI | 0 | 118 | 0.0% | — | 0.0% | 0/0 | — |
| libsystem_malloc.dylib | 46 | 118 | 39.0% | 39.0% | — | 0/0 | 19/19 |
| DeclaredAgeRange | 0 | 117 | 0.0% | — | 0.0% | 0/0 | — |
| libsasl2.2.dylib | 8 | 115 | 7.0% | 7.0% | — | 0/0 | — |
| JavaNativeFoundation | 0 | 114 | 0.0% | 0.0% | — | 0/7 | — |
| DirectoryService | 41 | 112 | 36.6% | 36.6% | — | 0/0 | — |
| _GeoToolbox_AppIntents | 0 | 111 | 0.0% | — | 0.0% | 0/0 | — |
| AppleScriptKit | 0 | 110 | 0.0% | 0.0% | — | 0/95 | — |
| IdentityDocumentServicesUI | 0 | 110 | 0.0% | — | 0.0% | 0/0 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/Resources/libPng.dylib | 0 | 108 | 0.0% | 0.0% | — | 0/0 | — |
| liblzma.5.dylib | 104 | 107 | 97.2% | 97.2% | — | 0/0 | — |
| libbootpolicy.dylib | 0 | 105 | 0.0% | 0.0% | — | 0/0 | — |
| libdns_services.dylib | 0 | 105 | 0.0% | 0.0% | — | 0/0 | — |
| SearchKit | 32 | 101 | 31.7% | 31.7% | — | 0/0 | — |
| Social | 0 | 101 | 0.0% | 0.0% | — | 0/48 | — |
| libswiftObservation.dylib | 0 | 101 | 0.0% | — | 0.0% | 0/0 | — |
| libform.5.4.dylib | 0 | 100 | 0.0% | 0.0% | — | 0/0 | — |
| OpenAL | 67 | 98 | 68.4% | 68.4% | — | 0/0 | — |
| libnetworkextension.dylib | 0 | 98 | 0.0% | 0.0% | — | 0/7 | — |
| /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources/libFontValidation.dylib | 0 | 96 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/Resources/libJPEG.dylib | 0 | 96 | 0.0% | 0.0% | — | 0/0 | — |
| libNFC_Comet.dylib | 0 | 96 | 0.0% | 0.0% | — | 0/0 | — |
| SpeechRecognition | 0 | 95 | 0.0% | 0.0% | — | 0/0 | — |
| libQMIParserDynamic.dylib | 0 | 95 | 0.0% | 0.0% | — | 0/0 | — |
| libdtrace.dylib | 0 | 95 | 0.0% | 0.0% | — | 0/0 | — |
| libiconv.2.dylib | 3 | 95 | 3.2% | 3.2% | — | 0/0 | — |
| libcurl.4.dylib | 65 | 93 | 69.9% | 69.9% | — | 0/0 | 10/10 |
| GameKit | 0 | 91 | 0.0% | 0.0% | 0.0% | 0/13 | — |
| ImageCaptureCore | 16 | 91 | 17.6% | 17.6% | — | 7/19 | — |
| _Contacts_AppIntents | 0 | 91 | 0.0% | — | 0.0% | 0/0 | — |
| libmacho.dylib | 18 | 90 | 20.0% | 20.0% | — | 0/0 | 2/2 |
| libsystemstats.dylib | 0 | 88 | 0.0% | 0.0% | — | 0/0 | — |
| ReplayKit | 1 | 87 | 1.1% | 1.1% | — | 0/44 | — |
| AudioAccessoryKit | 0 | 85 | 0.0% | — | 0.0% | 0/0 | — |
| GLKit | 0 | 85 | 0.0% | 0.0% | — | 0/22 | — |
| _LinkPresentation_AppIntents | 0 | 85 | 0.0% | — | 0.0% | 0/0 | — |
| AccessoryAccess | 0 | 84 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| CoreAudioKit | 2 | 84 | 2.4% | 5.7% | 0.0% | 2/25 | — |
| CoreHaptics | 50 | 83 | 60.2% | 60.2% | — | 7/11 | 9/9 |
| libmecab.dylib | 0 | 82 | 0.0% | 0.0% | — | 0/0 | — |
| libz.1.dylib | 45 | 82 | 54.9% | 54.9% | — | 0/0 | 10/10 |
| Hypervisor | 22 | 81 | 27.2% | 27.2% | — | 0/0 | — |
| SuggestedActions | 0 | 81 | 0.0% | — | 0.0% | 0/0 | — |
| VisualIntelligence | 0 | 81 | 0.0% | — | 0.0% | 0/0 | — |
| _CoreSpotlight_FoundationModels | 0 | 81 | 0.0% | — | 0.0% | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/OpenGL | 39 | 80 | 48.8% | 48.8% | — | 0/0 | 2/2 |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGFXShared.dylib | 0 | 80 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGLU.dylib | 31 | 80 | 38.8% | 38.8% | — | 0/0 | — |
| GeoToolbox | 0 | 79 | 0.0% | — | 0.0% | 0/0 | — |
| libpcre2-8.0.dylib | 0 | 79 | 0.0% | 0.0% | — | 0/0 | — |
| IOUSBHost | 6 | 78 | 7.7% | 7.7% | — | 6/11 | — |
| InstantMessage | 0 | 78 | 0.0% | 0.0% | — | 0/15 | — |
| libquarantine.dylib | 19 | 78 | 24.4% | 24.4% | — | 0/0 | 2/2 |
| libmenu.5.4.dylib | 0 | 77 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftModelIO.dylib | 0 | 77 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| _Vision_FoundationModels | 0 | 76 | 0.0% | — | 0.0% | 0/0 | — |
| libParallelCompression.dylib | 0 | 76 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_darwin.dylib | 0 | 76 | 0.0% | 0.0% | — | 0/0 | — |
| libcsfde.dylib | 0 | 75 | 0.0% | 0.0% | — | 0/0 | — |
| CrashReportExtension | 0 | 73 | 0.0% | — | 0.0% | 0/0 | — |
| _SwiftData_SwiftUI | 0 | 72 | 0.0% | — | 0.0% | 0/0 | — |
| libcryptex_interface.dylib | 0 | 71 | 0.0% | 0.0% | — | 0/2 | — |
| libexpat.1.dylib | 0 | 71 | 0.0% | 0.0% | — | 0/0 | — |
| PCSC | 15 | 70 | 21.4% | 21.4% | — | 0/0 | — |
| libEndpointSecurity.dylib | 0 | 70 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftCompression.dylib | 0 | 70 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libCoreStorage.dylib | 0 | 68 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/LocalAuthentication.framework/Support/MechanismBase.framework/Versions/A/MechanismBase | 0 | 67 | 0.0% | 0.0% | 0.0% | 0/22 | — |
| MPSImage | 9 | 66 | 13.6% | 13.6% | — | 9/65 | — |
| libAppleEXR.dylib | 0 | 65 | 0.0% | 0.0% | — | 0/0 | — |
| libFDRDecode.dylib | 0 | 65 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_collections.dylib | 0 | 65 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_sanitizers.dylib | 0 | 64 | 0.0% | 0.0% | — | 0/0 | — |
| MediaExtension | 0 | 63 | 0.0% | 0.0% | 0.0% | 0/18 | — |
| libIOReport.dylib | 12 | 63 | 19.0% | 19.0% | — | 0/0 | — |
| libCoreEntitlements.dylib | 0 | 62 | 0.0% | 0.0% | — | 0/0 | — |
| OSLog | 3 | 61 | 4.9% | 4.9% | — | 3/9 | — |
| libsystem_dnssd.dylib | 26 | 61 | 42.6% | 42.6% | — | 0/0 | 4/4 |
| ImageCapture | 0 | 58 | 0.0% | 0.0% | — | 0/0 | — |
| libAccountPolicyTranslation.dylib | 0 | 58 | 0.0% | 0.0% | — | 0/0 | — |
| NetFS | 0 | 57 | 0.0% | 0.0% | — | 0/0 | — |
| libImage4_V2.dylib | 0 | 57 | 0.0% | 0.0% | — | 0/0 | — |
| libScreenReader.dylib | 0 | 57 | 0.0% | 0.0% | — | 0/0 | — |
| libXplugin.1.dylib | 0 | 57 | 0.0% | 0.0% | — | 0/0 | — |
| ScreenSaver | 0 | 56 | 0.0% | 0.0% | — | 0/23 | — |
| SharedWithYouCore | 0 | 56 | 0.0% | 0.0% | 0.0% | 0/34 | — |
| libpam.2.dylib | 4 | 56 | 7.1% | 7.1% | — | 0/0 | — |
| _CompositorServices_SwiftUI | 0 | 55 | 0.0% | — | 0.0% | 0/0 | — |
| libMemoryResourceException.dylib | 0 | 55 | 0.0% | 0.0% | — | 0/6 | — |
| libperfcheck.dylib | 0 | 55 | 0.0% | 0.0% | — | 0/0 | — |
| libmarisa.dylib | 0 | 55 | 0.0% | 0.0% | — | 0/0 | — |
| libmrc.dylib | 0 | 55 | 0.0% | 0.0% | — | 0/0 | — |
| ACIPCBTLib.dylib | 0 | 54 | 0.0% | 0.0% | — | 0/0 | — |
| libCoreEntitlements_V2.dylib | 0 | 54 | 0.0% | 0.0% | — | 0/0 | — |
| libFosl_dynamic.dylib | 0 | 54 | 0.0% | 0.0% | — | 0/0 | — |
| libcompression.dylib | 7 | 54 | 13.0% | 13.0% | — | 0/0 | 3/3 |
| DeviceDiscoveryExtension | 0 | 53 | 0.0% | 0.0% | 0.0% | 0/3 | — |
| LinkSecurity | 0 | 53 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| libIASAuthReboot.dylib | 0 | 51 | 0.0% | 0.0% | — | 0/1 | — |
| libmd.dylib | 0 | 51 | 0.0% | 0.0% | — | 0/0 | — |
| ClassKitUI | 0 | 50 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/Resources/libTIFF.dylib | 0 | 50 | 0.0% | 0.0% | — | 0/0 | — |
| JavaRuntimeSupport | 30 | 50 | 60.0% | 60.0% | — | 0/6 | — |
| PreferencePanes | 0 | 50 | 0.0% | 0.0% | — | 0/24 | — |
| _SpriteKit_SwiftUI | 0 | 50 | 0.0% | — | 0.0% | 0/0 | — |
| libAppleSSE.dylib | 0 | 50 | 0.0% | 0.0% | — | 0/0 | — |
| AVKit | 4 | 49 | 8.2% | 8.7% | 0.0% | 4/30 | — |
| libswiftSceneKit.dylib | 0 | 46 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| MPSRayIntersector | 0 | 45 | 0.0% | 0.0% | — | 0/19 | — |
| _Photos_AppIntents | 0 | 45 | 0.0% | — | 0.0% | 0/0 | — |
| libipsec.A.dylib | 0 | 45 | 0.0% | 0.0% | — | 0/0 | — |
| MailKit | 0 | 44 | 0.0% | 0.0% | — | 0/30 | — |
| SafetyKit | 0 | 44 | 0.0% | 0.0% | — | 0/18 | — |
| libunwind.dylib | 31 | 44 | 70.5% | 70.5% | — | 0/0 | 23/23 |
| CommonPanels | 0 | 43 | 0.0% | 0.0% | — | 0/0 | — |
| libEndpointSecuritySystem.dylib | 0 | 43 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/Accelerate.framework/Versions/A/Frameworks/vecLib.framework/Versions/A/libLinearAlgebra.dylib | 0 | 42 | 0.0% | 0.0% | — | 0/0 | — |
| LatentSemanticMapping | 0 | 42 | 0.0% | 0.0% | — | 0/0 | — |
| NotificationCenter | 0 | 42 | 0.0% | 0.0% | — | 0/4 | — |
| /System/Library/Frameworks/Vision.framework/libfaceCore.dylib | 0 | 42 | 0.0% | 0.0% | — | 0/3 | — |
| _LocationEssentials | 12 | 42 | 28.6% | 28.6% | — | 3/8 | 2/2 |
| libffi.dylib | 28 | 42 | 66.7% | 66.7% | — | 0/0 | — |
| SecurityInterface | 3 | 41 | 7.3% | 7.3% | — | 3/28 | 3/3 |
| libAudioIssueDetector.dylib | 0 | 41 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftCoreMediaIO.dylib | 0 | 41 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| _SharedWithYou_AppIntents | 0 | 40 | 0.0% | — | 0.0% | 0/0 | — |
| libnetsnmptrapd.25.dylib | 0 | 40 | 0.0% | 0.0% | — | 0/0 | — |
| libodaccesstoken.dylib | 0 | 40 | 0.0% | 0.0% | — | 0/0 | — |
| AutomaticAssessmentConfiguration | 0 | 39 | 0.0% | 0.0% | 0.0% | 0/6 | — |
| IOBluetoothUI | 0 | 39 | 0.0% | 0.0% | — | 0/17 | — |
| libcodedirectory.dylib | 0 | 39 | 0.0% | 0.0% | — | 0/0 | — |
| CalendarStore | 0 | 38 | 0.0% | 0.0% | — | 0/10 | — |
| BrowserEngineCore | 0 | 37 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| DiscRecordingUI | 0 | 36 | 0.0% | 0.0% | — | 0/11 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/Resources/libGIF.dylib | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libCoreVMClient.mono.dylib | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libCoreVMClient.dylib | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| libCoreVMClient.mono600.dylib | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| IPConfiguration | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| libsandbox.1.dylib | 6 | 36 | 16.7% | 16.7% | — | 0/0 | 6/6 |
| libsystem_configuration.dylib | 0 | 36 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/libcldcpuengine.dylib | 0 | 35 | 0.0% | 0.0% | — | 0/0 | — |
| LocalAuthenticationEmbeddedUI | 1 | 34 | 2.9% | 7.1% | 0.0% | 1/5 | — |
| libpartition2_dynamic.dylib | 0 | 34 | 0.0% | 0.0% | — | 0/10 | — |
| libcache.dylib | 0 | 34 | 0.0% | 0.0% | — | 0/0 | — |
| InstallerPlugins | 0 | 33 | 0.0% | 0.0% | — | 0/17 | — |
| MetalKit | 17 | 33 | 51.5% | 51.5% | — | 2/9 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libCVMSPluginSupport.dylib | 0 | 33 | 0.0% | 0.0% | — | 0/0 | — |
| ServiceManagement | 10 | 33 | 30.3% | 30.3% | — | 1/1 | 9/9 |
| libAudioStatistics.dylib | 0 | 32 | 0.0% | 0.0% | — | 0/2 | — |
| libBasebandServicesRestResources.dylib | 0 | 32 | 0.0% | 0.0% | — | 0/0 | — |
| libchannel.dylib | 0 | 32 | 0.0% | 0.0% | — | 0/0 | — |
| libcmph.dylib | 0 | 32 | 0.0% | 0.0% | — | 0/0 | — |
| libsysmon.dylib | 0 | 32 | 0.0% | 0.0% | — | 0/4 | — |
| _PhotosUI_WidgetKit | 0 | 31 | 0.0% | — | 0.0% | 0/0 | — |
| libpcre.0.dylib | 0 | 31 | 0.0% | 0.0% | — | 0/0 | — |
| MPSHost | 0 | 29 | 0.0% | 0.0% | — | 0/28 | — |
| _SceneKit_SwiftUI | 0 | 29 | 0.0% | — | 0.0% | 0/0 | — |
| libsbuf.dylib | 0 | 29 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftNaturalLanguage.dylib | 0 | 29 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libpam.1.dylib | 4 | 28 | 14.3% | 14.3% | — | 0/0 | — |
| libSystem.B.dylib | 0 | 27 | 0.0% | 0.0% | — | 0/0 | — |
| _PermissionKit_SwiftUI | 0 | 27 | 0.0% | — | 0.0% | 0/0 | — |
| SecurityHI | 0 | 26 | 0.0% | 0.0% | — | 0/0 | — |
| libUniversalAccess.dylib | 0 | 26 | 0.0% | 0.0% | — | 0/1 | — |
| libspindump.dylib | 0 | 26 | 0.0% | 0.0% | — | 0/0 | — |
| libbz2.1.0.dylib | 23 | 24 | 95.8% | 95.8% | — | 0/0 | 3/3 |
| Help | 2 | 23 | 8.7% | 8.7% | — | 0/0 | — |
| _AppIntents_HealthKit | 0 | 23 | 0.0% | — | 0.0% | 0/0 | — |
| _Intents_TipKit | 0 | 23 | 0.0% | — | 0.0% | 0/0 | — |
| NetworkQuality | 0 | 23 | 0.0% | 0.0% | — | 0/10 | — |
| libsystem_eligibility.dylib | 0 | 23 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_notify.dylib | 13 | 23 | 56.5% | 56.5% | — | 0/0 | 4/4 |
| Ink | 0 | 22 | 0.0% | 0.0% | — | 0/0 | — |
| FSEvents | 21 | 22 | 95.5% | 95.5% | — | 0/0 | 13/13 |
| _MediaPlayer_AppIntents | 0 | 22 | 0.0% | 0.0% | 0.0% | 0/1 | — |
| AppleConvergedTransport.dylib | 0 | 22 | 0.0% | 0.0% | — | 0/0 | — |
| libapp_launch_measurement.dylib | 0 | 22 | 0.0% | 0.0% | — | 0/0 | — |
| libpmsample.dylib | 1 | 22 | 4.5% | 4.5% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGLImage.dylib | 0 | 21 | 0.0% | 0.0% | — | 0/0 | — |
| libsysdiagnose.dylib | 0 | 21 | 0.0% | 0.0% | — | 0/1 | — |
| libutil.dylib | 0 | 21 | 0.0% | 0.0% | — | 0/0 | — |
| ForceFeedback | 20 | 20 | 100.0% | 100.0% | — | 0/0 | 9/9 |
| MetalFX | 2 | 20 | 10.0% | 10.0% | — | 2/18 | — |
| MPSMatrix | 0 | 20 | 0.0% | 0.0% | — | 0/20 | — |
| OpenDirectory | 4 | 19 | 21.1% | 21.1% | — | 4/10 | 4/4 |
| SystemExtensions | 4 | 19 | 21.1% | 21.1% | — | 3/8 | — |
| libate.dylib | 0 | 19 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_blocks.dylib | 7 | 19 | 36.8% | 36.8% | — | 0/0 | 6/6 |
| FileProviderUI | 0 | 18 | 0.0% | 0.0% | — | 0/6 | — |
| /System/Library/Frameworks/LocalAuthentication.framework/Support/SharedUtils.framework/Versions/A/SharedUtils | 0 | 18 | 0.0% | 0.0% | — | 0/10 | — |
| /System/Library/Frameworks/MediaToolbox.framework/Support/libSTS-N.dylib | 10 | 18 | 55.6% | 55.6% | — | 0/0 | 5/5 |
| MPSBenchmarkLoop | 0 | 18 | 0.0% | 0.0% | — | 0/7 | — |
| libDHCPServer.A.dylib | 0 | 18 | 0.0% | 0.0% | — | 0/0 | — |
| libauditd.0.dylib | 0 | 18 | 0.0% | 0.0% | — | 0/0 | — |
| libnfrestore.dylib | 0 | 18 | 0.0% | 0.0% | — | 0/0 | — |
| libsystem_coreservices.dylib | 3 | 18 | 16.7% | 16.7% | — | 0/0 | — |
| Collaboration | 0 | 17 | 0.0% | 0.0% | — | 0/10 | — |
| IntentsUI | 0 | 17 | 0.0% | 0.0% | — | 0/11 | — |
| libexslt.0.dylib | 1 | 17 | 5.9% | 5.9% | — | 0/0 | — |
| liblog_coreacc.dylib | 0 | 17 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftSpriteKit.dylib | 0 | 17 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| /System/Library/Frameworks/ImageIO.framework/Versions/A/Resources/libJP2.dylib | 0 | 16 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/LocalAuthentication.framework/Support/DaemonUtils.framework/Versions/A/DaemonUtils | 0 | 16 | 0.0% | 0.0% | — | 0/15 | — |
| libswiftGLKit.dylib | 0 | 16 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libswift_DarwinFoundation2.dylib | 2 | 16 | 12.5% | 0.0% | 13.3% | 0/0 | 2/2 |
| libKernelCollectionBuilder.dylib | 0 | 15 | 0.0% | 0.0% | — | 0/0 | — |
| libSoftwareUpdateSSO.dylib | 0 | 15 | 0.0% | 0.0% | — | 0/2 | — |
| libpanel.5.4.dylib | 15 | 15 | 100.0% | 100.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libCoreFSCache.dylib | 0 | 14 | 0.0% | 0.0% | — | 0/0 | — |
| _PermissionKit_AppKit | 0 | 14 | 0.0% | — | 0.0% | 0/0 | — |
| libTLE.dylib | 0 | 14 | 0.0% | 0.0% | — | 0/3 | — |
| liblangid.dylib | 0 | 14 | 0.0% | 0.0% | — | 0/0 | — |
| libremovefile.dylib | 7 | 14 | 50.0% | 50.0% | — | 0/0 | — |
| libMatch.1.dylib | 0 | 13 | 0.0% | 0.0% | — | 0/0 | — |
| libfakelink.dylib | 0 | 13 | 0.0% | 0.0% | — | 0/0 | — |
| libswift_Volatile.dylib | 0 | 13 | 0.0% | — | 0.0% | 0/0 | — |
| libkxld.dylib | 0 | 13 | 0.0% | 0.0% | — | 0/0 | — |
| _UserNotifications_AppIntents | 0 | 12 | 0.0% | — | 0.0% | 0/0 | — |
| libDiagnosticMessagesClient.dylib | 0 | 12 | 0.0% | 0.0% | — | 0/0 | — |
| libcupsimage.2.dylib | 0 | 12 | 0.0% | 0.0% | — | 0/0 | — |
| libxcselect.dylib | 0 | 12 | 0.0% | 0.0% | — | 0/0 | — |
| libAppleTconUARPUpdater.dylib | 0 | 12 | 0.0% | 0.0% | — | 0/0 | — |
| ParavirtualizedGraphics | 3 | 11 | 27.3% | 27.3% | — | 3/6 | — |
| VideoDecodeAcceleration | 0 | 11 | 0.0% | 0.0% | — | 0/0 | — |
| libBSDPClient.A.dylib | 0 | 11 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftQuickLookUI.dylib | 0 | 11 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libcopyfile.dylib | 7 | 11 | 63.6% | 63.6% | — | 0/0 | 5/5 |
| libkeymgr.dylib | 0 | 11 | 0.0% | 0.0% | — | 0/0 | — |
| PushKit | 1 | 10 | 10.0% | 10.0% | — | 1/6 | — |
| libcupolicy.dylib | 0 | 10 | 0.0% | 0.0% | — | 0/0 | — |
| libdscsym.dylib | 0 | 10 | 0.0% | 0.0% | — | 0/0 | — |
| libprequelite.dylib | 0 | 10 | 0.0% | 0.0% | — | 0/6 | — |
| libswiftGameplayKit.dylib | 0 | 10 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libsystem_symptoms.dylib | 0 | 10 | 0.0% | 0.0% | — | 0/0 | — |
| libAppleTypeCRetimerUpdater.dylib | 0 | 10 | 0.0% | 0.0% | — | 0/0 | — |
| KernelManagement | 0 | 9 | 0.0% | 0.0% | — | 0/2 | — |
| /System/Library/Frameworks/LocalAuthentication.framework/Support/ModuleBase.framework/Versions/A/ModuleBase | 0 | 9 | 0.0% | 0.0% | — | 0/8 | — |
| MultipeerConnectivity | 0 | 9 | 0.0% | 0.0% | — | 0/6 | — |
| UserNotificationsUI | 0 | 9 | 0.0% | 0.0% | — | 0/3 | — |
| libCTGreenTeaLogger.dylib | 0 | 9 | 0.0% | 0.0% | — | 0/0 | — |
| libIOGTrace.dylib | 0 | 9 | 0.0% | 0.0% | — | 0/0 | — |
| libLaunchServicesSupport.dylib | 0 | 9 | 0.0% | 0.0% | — | 0/0 | — |
| libXARSigner.dylib | 0 | 9 | 0.0% | 0.0% | — | 0/3 | — |
| libquit.dylib | 0 | 9 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/half_i.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/half_rgba.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/half_rgbx.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| ScreenTime | 1 | 8 | 12.5% | 12.5% | — | 1/7 | — |
| _AVKit_SwiftUI | 0 | 8 | 0.0% | — | 0.0% | 0/0 | — |
| _Translation_SwiftUI | 0 | 8 | 0.0% | — | 0.0% | 0/0 | — |
| libChineseTokenizer.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| libInterpreterSecurity.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/1 | — |
| libenergytrace.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| libquic.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| librealtime_safety.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| libSEUpdater.dylib | 0 | 8 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGLVMPlugin.dylib | 0 | 7 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenGL.framework/Versions/A/Libraries/libGLVMPlugin32023.dylib | 0 | 7 | 0.0% | 0.0% | — | 0/0 | — |
| _FoundationModels_AppKit | 0 | 7 | 0.0% | — | 0.0% | 0/0 | — |
| libBootCacheLib.dylib | 0 | 7 | 0.0% | 0.0% | — | 0/7 | — |
| libThaiTokenizer.dylib | 0 | 7 | 0.0% | 0.0% | — | 0/0 | — |
| libpmenergy.dylib | 1 | 7 | 14.3% | 14.3% | — | 0/0 | — |
| libswift_DarwinFoundation3.dylib | 0 | 7 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| BusinessChat | 0 | 6 | 0.0% | 0.0% | — | 0/3 | — |
| DeviceCheck | 3 | 6 | 50.0% | 50.0% | — | 2/5 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/float_i.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/float_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/float_rgbx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/float_rgx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/float_rx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/sfixed14_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/sint16_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/sint32_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/sint8_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/snorm16_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/snorm8_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/uint16_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/uint32_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/uint8_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm16_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm16_rgbx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_1rgb.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_a.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_argb.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_bgr1.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_bgra.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_i.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_rgba.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_rgbx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/OpenCL.framework/Versions/A/Libraries/ImageFormats/unorm8_rgx.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| libAXSafeCategoryBundle.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/2 | — |
| libcoretls_cfhelpers.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| libobjc-trampolines.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| libodfde.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| liblog_location.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/1 | — |
| libNVMeUpdater.dylib | 0 | 6 | 0.0% | 0.0% | — | 0/0 | — |
| /System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/ATS.framework/Versions/A/Resources/libATSServer.dylib | 0 | 5 | 0.0% | 0.0% | — | 0/0 | — |
| ExceptionHandling | 2 | 5 | 40.0% | 40.0% | — | 1/1 | — |
| ScriptingBridge | 3 | 5 | 60.0% | 60.0% | — | 3/5 | — |
| _ARKit_SwiftUI | 0 | 5 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| _CoreData_CloudKit | 0 | 5 | 0.0% | — | 0.0% | 0/0 | — |
| libnwswifttls.dylib | 0 | 5 | 0.0% | 0.0% | — | 0/0 | — |
| ssh-keychain.dylib | 0 | 5 | 0.0% | 0.0% | — | 0/0 | — |
| libswiftCallKit.dylib | 0 | 5 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| LiveExecutionResultsRuntime | 0 | 5 | 0.0% | 0.0% | 0.0% | 0/0 | — |
| libsystem_secinit.dylib | 0 | 5 | 0.0% | 0.0% | — | 0/0 | — |

## Prioridade: ausentes mais importados pelo corpus

| Símbolo | Framework | Binários que importam |
|---|---|---:|
| `__swift_FORCE_LOAD_$_swiftFoundation` | Foundation | 8 |
| `__swift_FORCE_LOAD_$_swiftCoreFoundation` | libswiftCoreFoundation.dylib | 8 |
| `__swift_FORCE_LOAD_$_swiftDispatch` | libswiftDispatch.dylib | 8 |
| `__swift_FORCE_LOAD_$_swiftObjectiveC` | libswiftObjectiveC.dylib | 8 |
| `__swift_FORCE_LOAD_$_swiftXPC` | libswiftXPC.dylib | 8 |
| `_$ss5ErrorMp` | libswiftCore.dylib | 7 |
| `__swift_FORCE_LOAD_$_swiftIOKit` | libswiftIOKit.dylib | 7 |
| `__swift_FORCE_LOAD_$_swift_Builtin_float` | libswift_Builtin_float.dylib | 7 |
| `_$s10Foundation3URLVMa` | Foundation | 6 |
| `_$s10Foundation4DataV36_unconditionallyBridgeFromObjectiveCyACSo6NSDataCSgFZ` | Foundation | 6 |
| `_$s10Foundation4DataV19_bridgeToObjectiveCSo6NSDataCyF` | Foundation | 6 |
| `_$sSS10FoundationE19_bridgeToObjectiveCSo8NSStringCyF` | Foundation | 6 |
| `_$s10Foundation22_convertNSErrorToErrorys0E0_pSo0C0CSgF` | Foundation | 6 |
| `_$sSa10FoundationE36_unconditionallyBridgeFromObjectiveCySayxGSo7NSArrayCSgFZ` | Foundation | 6 |
| `_$s10Foundation3URLV15fileURLWithPathACSSh_tcfC` | Foundation | 6 |
| `_$sSS11utf8CStrings15ContiguousArrayVys4Int8VGvg` | libswiftCore.dylib | 6 |
| `_$ss11_StringGutsV4growyySiF` | libswiftCore.dylib | 6 |
| `_$sSS6appendyySSF` | libswiftCore.dylib | 6 |
| `_$sSSN` | libswiftCore.dylib | 6 |
| `_$ss6HasherV9_finalizeSiyF` | libswiftCore.dylib | 6 |
| `_$ss6HasherV5_seedABSi_tcfC` | libswiftCore.dylib | 6 |
| `_swift_isUniquelyReferenced_nonNull_native` | libswiftCore.dylib | 6 |
| `_$ss5ErrorP5_codeSivgTq` | libswiftCore.dylib | 6 |
| `_$ss5ErrorPsE7_domainSSvg` | libswiftCore.dylib | 6 |
| `_$ss5ErrorPsE5_codeSivg` | libswiftCore.dylib | 6 |
| `_$sBOWV` | libswiftCore.dylib | 6 |
| `_$ss5ErrorPsE19_getEmbeddedNSErroryXlSgyF` | libswiftCore.dylib | 6 |
| `_$sSS4hash4intoys6HasherVz_tF` | libswiftCore.dylib | 6 |
| `_swift_getTypeByMangledNameInContext` | libswiftCore.dylib | 6 |
| `_$sypN` | libswiftCore.dylib | 6 |
| `_$ss23_ContiguousArrayStorageCMn` | libswiftCore.dylib | 6 |
| `_$ss5ErrorPsE9_userInfoyXlSgvg` | libswiftCore.dylib | 6 |
| `_$ss5ErrorP9_userInfoyXlSgvgTq` | libswiftCore.dylib | 6 |
| `__swiftEmptySetSingleton` | libswiftCore.dylib | 6 |
| `_$ss11_SetStorageCMn` | libswiftCore.dylib | 6 |
| `__swiftEmptyArrayStorage` | libswiftCore.dylib | 6 |
| `_$ss5ErrorP7_domainSSvgTq` | libswiftCore.dylib | 6 |
| `_$sSqMa` | libswiftCore.dylib | 6 |
| `_$ss5ErrorP19_getEmbeddedNSErroryXlSgyFTq` | libswiftCore.dylib | 6 |
| `_swift_arrayInitWithCopy` | libswiftCore.dylib | 6 |
| `_swift_beginAccess` | libswiftCore.dylib | 6 |
| `_swift_endAccess` | libswiftCore.dylib | 6 |
| `_$ss27_stringCompareWithSmolCheck__9expectingSbs11_StringGutsV_ADs01_G16ComparisonResultOtF` | libswiftCore.dylib | 6 |
| `_$ss018_bridgeAnyObjectToB0yypyXlSgF` | libswiftCore.dylib | 6 |
| `__kCFSystemVersionBuildVersionKey` | CoreFoundation | 5 |
| `__kCFSystemVersionProductVersionExtraKey` | CoreFoundation | 5 |
| `__kCFSystemVersionProductNameKey` | CoreFoundation | 5 |
| `__kCFSystemVersionProductVersionKey` | CoreFoundation | 5 |
| `__CFCopySystemVersionDictionary` | CoreFoundation | 5 |
| `__swift_FORCE_LOAD_$_swiftCoreMedia` | CoreMedia | 5 |
| `_$sSS10FoundationE8EncodingV4utf8ACvgZ` | Foundation | 5 |
| `_$s10Foundation3URLV4pathSSvg` | Foundation | 5 |
| `_$sSS10FoundationE8EncodingVMa` | Foundation | 5 |
| `_$sSa10FoundationE19_bridgeToObjectiveCSo7NSArrayCyF` | Foundation | 5 |
| `_$s10Foundation22_convertErrorToNSErrorySo0E0Cs0C0_pF` | Foundation | 5 |
| `_$ss5ErrorP10FoundationE20localizedDescriptionSSvg` | Foundation | 5 |
| `_$sSD10FoundationE19_bridgeToObjectiveCSo12NSDictionaryCyF` | Foundation | 5 |
| `_$s10Foundation4DataVN` | Foundation | 5 |
| `_$sSS10FoundationE36_unconditionallyBridgeFromObjectiveCySSSo8NSStringCSgFZ` | Foundation | 5 |
| `_$sSS10FoundationE34_conditionallyBridgeFromObjectiveC_6resultSbSo8NSStringC_SSSgztFZ` | Foundation | 5 |
| `_$sSS10FoundationE26_forceBridgeFromObjectiveC_6resultySo8NSStringC_SSSgztFZ` | Foundation | 5 |
| `__swift_FORCE_LOAD_$_swiftAVFoundation` | libswiftAVFoundation.dylib | 5 |
| `_swift_dynamicCastClass` | libswiftCore.dylib | 5 |
| `_$sSS7cStringSSSPys4Int8VG_tcfC` | libswiftCore.dylib | 5 |
| `_$sSHMp` | libswiftCore.dylib | 5 |
| `_$ss20_SwiftNewtypeWrapperPSYTb` | libswiftCore.dylib | 5 |
| `_$ss21_ObjectiveCBridgeableP016_forceBridgeFromA1C_6resulty01_A5CTypeQz_xSgztFZTq` | libswiftCore.dylib | 5 |
| `_$ss21_ObjectiveCBridgeableMp` | libswiftCore.dylib | 5 |
| `_swift_getErrorValue` | libswiftCore.dylib | 5 |
| `_swift_deallocClassInstance` | libswiftCore.dylib | 5 |
| `_$ss10SetAlgebraPyxqd__ncSTRd__7ElementQyd__ACRtzlufCTj` | libswiftCore.dylib | 5 |
| `_swift_setDeallocating` | libswiftCore.dylib | 5 |
| `_$sSH13_rawHashValue4seedS2i_tFTq` | libswiftCore.dylib | 5 |
| `_$ss53KEY_TYPE_OF_DICTIONARY_VIOLATES_HASHABLE_REQUIREMENTSys5NeverOypXpF` | libswiftCore.dylib | 5 |
| `_$sSa28_allocateBufferUninitialized15minimumCapacitys06_ArrayB0VyxGSi_tFZ` | libswiftCore.dylib | 5 |
| `_$ss6HasherV5_hash4seed_S2i_s6UInt64VtFZ` | libswiftCore.dylib | 5 |
| `_$ss6UInt32VN` | libswiftCore.dylib | 5 |
| `_$sSY8rawValuexSg03RawB0Qz_tcfCTq` | libswiftCore.dylib | 5 |
| `_swift_initStaticObject` | libswiftCore.dylib | 5 |
| `_$sSQMp` | libswiftCore.dylib | 5 |

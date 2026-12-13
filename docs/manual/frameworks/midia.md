# Mídia: áudio, vídeo, AVFoundation, CoreMedia e captura

Esta página cobre os frameworks de mídia que um app de macOS chama: CoreAudio e AudioToolbox, AVFAudio, AVFoundation com vídeo, CoreMedia, CoreVideo, VideoToolbox, AVKit, MediaPlayer, CoreMIDI, OpenAL, CoreMediaIO e a captura de câmera e microfone. Também cobre os contêineres e decodificadores que ficam por baixo, e as licenças de terceiros.

Tudo é C dentro do libSystem ([userland/libsystem](../../../userland/libsystem)), mais os codecs de terceiros em [userland/third_party](../../../userland/third_party) e as cascas em [userland/host-audio](../../../userland/host-audio). Não há GPU nem decodificador de hardware: decodificar, converter cor e misturar áudio é trabalho da CPU. O lado do kernel (HD Audio, AC'97, HDMI da AMD, mixer, áudio USB) está em [../drivers/audio.md](../drivers/audio.md). O carregador Mach-O, o libSystem como binário e a interface XNU estão em [../compatibilidade/README.md](../compatibilidade/README.md). O TCC em detalhe está em [rede-e-seguranca.md](rede-e-seguranca.md). A captura de tela (ScreenCaptureKit, `CGDisplayStream`) está em [computer-use.md](computer-use.md). O `CVMetalTextureCache` e o `CVPixelBuffer` como textura estão em [metal-e-opengl.md](metal-e-opengl.md).

Não há FairPlay nem outro DRM. O demuxer marca as faixas `encv`/`enca` como cifradas e não as decifra ([mp4demux.h](../../../userland/libsystem/mp4demux.h)).

## Resumo do estado

"Host" quer dizer teste de host (o fonte do libSystem compilado e rodado fora do kernel). Nenhuma linha desta tabela foi testada em hardware real. O único teste de mídia que já rodou na VM é o `AudioTest` (42/42), e esse resultado é antigo e não foi reexecutado (ver [Testes](#testes)).

| Framework | Código | Estado | Evidência |
|---|---|---|---|
| CoreAudio (HAL) e AudioUnit de saída | [coreaudio.c](../../../userland/libsystem/coreaudio.c) | Implementado. Um dispositivo de saída (id 2), IOProcs, unidades DefaultOutput/HALOutput/VoiceProcessingIO/RemoteIO, AUGraph, AUMultiChannelMixer | `AudioTest` 42/42 na VM (antigo). `augraph_test` "tudo ok" no host (rodado de novo em 2026-12-13) |
| AudioToolbox: AudioQueue, AudioConverter, AudioFile, ExtAudioFile, AudioServices | [coreaudio.c](../../../userland/libsystem/coreaudio.c), [audioread.c](../../../userland/libsystem/audioread.c), [audiotoolbox_mais.c](../../../userland/libsystem/audiotoolbox_mais.c) | Implementado. AudioQueue só LPCM. AudioConverter decodifica AAC, MP3, Opus e ALAC. AudioFile lê vários formatos e grava só WAV | Host: `audioconverter` 8/8 e `pdec` 7/7 (2026-12-13); `audiotoolbox_mais_test` 11/11 (commit `0ffae6bb`, não reexecutado) |
| AudioFileStream | [audiofilestream.c](../../../userland/libsystem/audiofilestream.c) | Implementado (MP3, ADTS, WAV, AIFF, CAF, MP4 com `moov` antes do `mdat`) | `audiofilestream_test.sh` 37/37 contra o ffmpeg (commit `18b15368`, não reexecutado) |
| AU v3 (`AUAudioUnit`, `AUParameterTree`) | [auv3.c](../../../userland/libsystem/auv3.c) | Implementado como classe base para o app estender | `auv3_host_test` 11/11 (commit `a399001c`, não reexecutado) |
| MusicSequence, MusicPlayer | [musicseq.c](../../../userland/libsystem/musicseq.c) | Implementado. Não há instrumento: `MusicDeviceMIDIEvent` no nó do AUGraph é recusado | `musicseq_test` 15/15 (commit `aaa68072`). A linha de compilação no topo do teste não liga mais (falta `AUGraphNodeInfo`) |
| AVFAudio (`AVAudioEngine`, `AVAudioPlayer`, `AVAudioFile`, `AVAudioSession`, `NSSound`) | [avfaudio.c](../../../userland/libsystem/avfaudio.c) | Implementado. Os efeitos (`AVAudioUnitEQ`, `Reverb`, `Delay`...) passam o som sem processar. `AVAudioRecorder` e `AVSpeechSynthesizer` são classes vazias | `AudioTest` 42/42 na VM (antigo) |
| AVFoundation com vídeo (`AVPlayerLayer`, `AVPlayerItemVideoOutput`, `AVSampleBufferDisplayLayer`, `AVAssetReader`, `AVAssetImageGenerator`) | [avplayervideo.c](../../../userland/libsystem/avplayervideo.c), [avvideo.c](../../../userland/libsystem/avvideo.c), [avimagegen.c](../../../userland/libsystem/avimagegen.c), [avfaudio.c](../../../userland/libsystem/avfaudio.c) | Implementado para MP4/MOV com H.264, só arquivo local | Host: `h264_test.sh` (inclui os casos `avvideo_*`), 44/44 em 2026-11-16, não reexecutado |
| AVAssetWriter, AVAssetExportSession, AVComposition, AVVideoComposition | [avwriter.c](../../../userland/libsystem/avwriter.c), [avwcore.c](../../../userland/libsystem/avwcore.c), [mp4mux.c](../../../userland/libsystem/mp4mux.c), [avexport.c](../../../userland/libsystem/avexport.c), [avexport_objc.c](../../../userland/libsystem/avexport_objc.c), [avcomposition.c](../../../userland/libsystem/avcomposition.c), [avvideocomp.c](../../../userland/libsystem/avvideocomp.c) | Implementado. Grava H.264, LPCM e AAC já comprimido. Não codifica AAC nem Opus a partir de PCM | `avwriter_test.sh` 22/22 (commits `8966316e` e `9d11b3d4`, não reexecutado) |
| AVCapture (câmera e microfone) | [avcapture.c](../../../userland/libsystem/avcapture.c), [avcap_conv.c](../../../userland/libsystem/avcap_conv.c) | Implementado atrás do TCC, sobre os drivers UVC e de captura do kernel | `avcapture_test.sh` 38/38 com câmera UVC falsa (commit `cc0ee6dc`, não reexecutado). Nenhuma câmera real nem na VM |
| CoreMedia (`CMTime`, `CMSampleBuffer`, `CMBlockBuffer`, `CMFormatDescription`, fila) | [cmtime.c](../../../userland/libsystem/cmtime.c), [openbot_cm.c](../../../userland/libsystem/openbot_cm.c) | Implementado (guardam bytes, tempo e imagem; não decodificam) | `cmtime_host_test` "PASSOU" (rodado de novo em 2026-12-13) |
| CoreVideo (`CVPixelBuffer`, `CVDisplayLink`) | [corevideo.c](../../../userland/libsystem/corevideo.c), [iosurface.c](../../../userland/libsystem/iosurface.c) | Implementado. `CVPixelBuffer` sobre IOSurface; `CVDisplayLink` é uma thread de 60 Hz | Sem teste próprio de host nesta área |
| VideoToolbox | [vscode_media.c](../../../userland/libsystem/vscode_media.c) (seção VideoToolbox), [h264sw.c](../../../userland/libsystem/h264sw.c) | Decodificação e codificação H.264 em software (OpenH264). HEVC devolve -12906/-12908. `VTIsHardwareDecodeSupported` = 0 | `h264_test.sh` 44/44 (2026-11-16, não reexecutado) |
| AVKit | [avkit.c](../../../userland/libsystem/avkit.c) | `AVPlayerView`, `AVPlayerViewController`, `AVRoutePickerView` sobre o `AVPlayer` real. Picture-in-picture falha e avisa o delegate | Sem teste |
| MediaPlayer | [mediaplayer.c](../../../userland/libsystem/mediaplayer.c) | Implementado do lado do app. Nada no sistema chama `cx_mp_remote_command()` hoje | `mediaplayer_host_test` 10/10 (commit `2c434c0b`, não reexecutado) |
| CoreMIDI | [coremidi.c](../../../userland/libsystem/coremidi.c) | Endpoints virtuais dentro do processo, MIDI 1.0 e UMP 1.0/2.0. Sem dispositivo de hardware nem endpoint de outro processo (`MIDIGetNumberOfDevices` = 0) | `coremidi_test` "tudo ok" (rodado de novo em 2026-12-13) |
| OpenAL 1.1 | [openal.c](../../../userland/libsystem/openal.c) | Saída implementada (fontes, buffers, ouvinte, 6 modelos de distância, Doppler). Sem `alcCapture*` | `openal_test` 11/11 (rodado de novo em 2026-12-13) |
| CoreMediaIO (DAL) | [cmio.c](../../../userland/libsystem/cmio.c) | Câmeras UVC como dispositivos DAL, plug-ins do próprio processo, `CMIOExtension*` | `cmio_test.sh` 19/19 (commit `fd5581d4`, não reexecutado) |

## Áudio

### O caminho do som até o driver

Todo áudio de saída de um app vira PCM de 48 kHz, 16 bits, estéreo, num stream do kernel. O app abre o stream, escreve nele e se ritma pelo quanto ainda falta tocar. A mistura de todos os streams acontece no kernel, em [kernel/dev/sound.c](../../../kernel/dev/sound.c).

```mermaid
flowchart TB
  subgraph app["Processo do app (libSystem)"]
    direction TB
    API["AVAudioPlayer / AVAudioEngine / NSSound<br/>avfaudio.c"]
    AQ["AudioQueue / AudioUnit / AUGraph / IOProc<br/>coreaudio.c"]
    AL["OpenAL<br/>openal.c"]
    SP["NSSpeechSynthesizer<br/>speech_synth.c"]
    DEC["AudioFile / AVURLAsset → cx_audio_open_path<br/>audioread.c → cx_audiodec (audiodec.c)"]
    CAE["motor de saída comum cae_*<br/>(float → i16, 48 kHz)"]
    API --> CAE
    AQ --> CAE
    AL --> CAE
    DEC --> API
    DEC --> AQ
  end
  CAE -- "GUI_DEVICE DEV_AUDIO_OPEN / WRITE / STATE<br/>(int 0x80)" --> GS["kernel/dev/gamepad.c<br/>gamepad_syscall()"]
  SP -- "DEV_AUDIO_*" --> GS
  GS --> MIX["kernel/dev/sound.c<br/>anel por stream + mix_block()"]
  MIX --> HDA["HD Audio / HDMI AMD<br/>hda.c, hda_hdmi.c"]
  MIX --> AC["AC'97<br/>ac97.c"]
  MIX --> USB["alto-falante USB<br/>uac.c"]
```

As syscalls de áudio ficam em [kernel/include/compat_gui.h](../../../kernel/include/compat_gui.h): `DEV_AUDIO_OPEN` (5), `DEV_AUDIO_WRITE` (6), `DEV_AUDIO_CLOSE` (7), `DEV_AUDIO_STATE` (17), `DEV_AUDIO_CTL` (18, ganho e pausa), `DEV_AUDIO_INFO` (19), `DEV_AUDIO_READ` (21, microfone), `DEV_AUDIO_SYSTEM` (34, a mistura do sistema, usada pelo ScreenCaptureKit) e `DEV_AUDIO_DUCK` (35, `AudioDeviceDuck`). O `DEV_AUDIO_INFO` diz se há saída de som de verdade. Sem ela, os streams andam pelo relógio e o app continua sendo ritmado. É o caso do `tools/qemu-mac.sh`, que não liga nenhum dispositivo de som. Só o `run.ps1` do Windows liga `intel-hda` e `hda-duplex`.

Como o mixer escolhe o dispositivo e o que entra na mistura está em [../drivers/audio.md](../drivers/audio.md).

### CoreAudio e AudioToolbox — [coreaudio.c](../../../userland/libsystem/coreaudio.c)

O arquivo tem 3159 linhas e cobre o HAL, as AudioUnits, o AudioQueue, o AudioConverter, o AudioFile, o ExtAudioFile e o AudioServices. O cabeçalho do arquivo lista tudo. O que importa saber antes de mexer:

- **HAL**: um dispositivo de saída, id 2 ("Saída do mOS"), com o stream 3. As propriedades que os apps leem (nome, UID, taxa, buffer, formato, latência, volume) existem. O formato anunciado é float32 estéreo a 48 kHz. `AudioDeviceCreateIOProcID[WithBlock]`, `AudioDeviceStart` e `AudioDeviceStop` funcionam. `AudioHardwareCreateProcessTap` só captura o próprio processo ([openbot_audiotap.c](../../../userland/libsystem/openbot_audiotap.c)).
- **AudioUnit**: DefaultOutput, SystemOutput, HALOutput, VoiceProcessingIO e o RemoteIO do iOS/Catalyst, com render callback e qualquer LPCM do lado do cliente. O barramento de entrada (elemento 1) lê o microfone se o TCC conceder. AUMultiChannelMixer (volume, pan e enable por barramento, com reamostragem), `kAudioUnitProperty_MakeConnection` e AUGraph também existem.
- **AudioQueue**: saída e entrada. A saída aceita só LPCM intercalado. Um formato comprimido devolve `kAudioFormatUnsupportedDataFormatError`.
- **AudioConverter**: LPCM para LPCM (formato, canais e taxa) e AAC, MP3, Opus e ALAC para LPCM, pacote a pacote, com o magic cookie (`esds`, ASC, `OpusHead` ou `alac`). Não há codificador: LPCM para AAC ou Opus não existe.
- **AudioFile e ExtAudioFile**: leem WAV, AIFF/AIFC e CAF em LPCM, e MP3, ALAC, AAC, Opus e Vorbis pelo [audiodec.c](../../../userland/host-audio/audiodec.c). `AudioFileCreateWithURL` só aceita `kAudioFileWAVEType`. Um arquivo comprimido é decodificado **inteiro** ao abrir, não em fluxo.
- **AudioServices**: sons de sistema a partir de WAV/AIFF/CAF, o alerta e a conclusão.

[audiotoolbox_mais.c](../../../userland/libsystem/audiotoolbox_mais.c) acrescenta o `CAClock`, o `AudioFileGetGlobalInfo`, o `AudioComponentInstantiate`, o `AudioConverterFillBuffer` antigo e os ouvintes de parâmetro. [audiofilestream.c](../../../userland/libsystem/audiofilestream.c) faz a análise incremental (áudio que chega em pedaços). Com o `moov` depois do `mdat`, ele devolve `'optm'`, como o macOS. [auv3.c](../../../userland/libsystem/auv3.c) é a base do AU v3. [musicseq.c](../../../userland/libsystem/musicseq.c) tem o MusicSequence e o MusicPlayer, com leitura e escrita de arquivo MIDI padrão.

Há também um `AudioToolbox.framework` Mach-O separado em [userland/frameworks/AudioToolbox](../../../userland/frameworks/AudioToolbox/AudioToolbox.c), de 2026-11-07, com 33 linhas, em que `AudioServicesPlaySystemSound` de arquivo não toca. O carregador não o usa: `AudioToolbox.framework` está na lista `libsystem_dylib_ok` de [kernel/compat/macho.c](../../../kernel/compat/macho.c) e não na `framework_has_libsystem_fallback`, então os imports vão para o libSystem.

### AVFAudio — [avfaudio.c](../../../userland/libsystem/avfaudio.c)

O `AVAudioEngine` renderiza a 48 kHz pelo mesmo motor `cae_*` do CoreAudio. Existem o `mainMixerNode`, o `AVAudioOutputNode`, o `AVAudioInputNode`, o `AVAudioPlayerNode` (buffers e arquivos agendados, laço, conclusão), o `AVAudioSourceNode` e os taps (`installTapOnBus:`). As unidades de efeito (`AVAudioUnitEQ`, `Reverb`, `Delay`, `Distortion`, `TimePitch`, `Varispeed`) existem como nós, mas **passam o som adiante sem processar**.

O `AVAudioPlayer` toca de arquivo ou `NSData`, com play/pause/stop, volume, pan, rate, laço, `currentTime`, medidores e delegate. O `AVAudioFile` lê pelos mesmos decodificadores e grava WAV. O `AVAudioSession` existe para Catalyst e iOS. O `NSSound` do AppKit também está aqui.

O que é só casca: `AVAudioRecorder` ([classes_corpus.c](../../../userland/libsystem/classes_corpus.c)) e `AVSpeechSynthesizer` ([vscode_fwclasses.c](../../../userland/libsystem/vscode_fwclasses.c)) são classes registradas sem métodos: toda mensagem devolve nil ou 0. A fala que existe é a do `NSSpeechSynthesizer` e do Speech Manager ([speech_synth.c](../../../userland/libsystem/speech_synth.c)), com um sintetizador próprio e quatro vozes (Ana, Pedro, Emma, Daniel).

### OpenAL e CoreMIDI

[openal.c](../../../userland/libsystem/openal.c) é um OpenAL 1.1 próprio sobre o motor do CoreAudio: buffers 8 e 16 bits e float32, mono e estéreo, fontes com fila, laço, pitch e ganho, ouvinte com posição, velocidade e orientação, os 6 modelos de distância, cone, Doppler e pan de potência constante para fontes mono. O mixer reamostra por interpolação linear. Não há captura (`alcCaptureOpenDevice` não existe).

[coremidi.c](../../../userland/libsystem/coremidi.c) é um servidor MIDI dentro do processo: clientes, portas, fontes e destinos virtuais, `MIDISend` e `MIDIReceived` entregando na hora, propriedades e notificações. MIDI 1.0 vai em `MIDIPacketList` e UMP em `MIDIEventList`, com a tradução padrão entre os protocolos 1.0 e 2.0. Não há MIDI USB nem endpoints de outros processos: `MIDIGetNumberOfDevices` devolve 0.

## Contêineres e decodificadores

O decodificador de áudio é um só ponto de entrada, `cx_audiodec()` em [userland/host-audio/audiodec.c](../../../userland/host-audio/audiodec.c). Ele reconhece o contêiner, chama o demuxer e o codec, e devolve PCM i16. O AudioConverter usa a versão por pacote (`cx_pdec_*`) do mesmo arquivo.

| Peça | Código | O que faz |
|---|---|---|
| Demuxer ISO BMFF | [mp4demux.c](../../../userland/libsystem/mp4demux.c) | MP4, MOV, M4A e fMP4: `stbl` completo, `ctts`, `stss`, `stz2`, `co64`, `elst`, fragmentos (`trex`/`tfhd`/`tfdt`/`trun`), `esds`, `avcC`, `hvcC`, `dOps`, `vpcC`, `av1C`, `alac`. Faixas `encv`/`enca` saem marcadas como cifradas |
| Muxer MP4/MOV | [mp4mux.c](../../../userland/libsystem/mp4mux.c) | Escreve MP4, MOV e M4A, com `faststart`. Usado pelo `AVAssetWriter` |
| Demuxer Matroska/WebM | [mkvdemux.c](../../../userland/libsystem/mkvdemux.c) | Só áudio passa daqui para o decodificador (Opus, Vorbis, AAC, MP3). Não há vídeo WebM no AVFoundation |
| MP3 | [minimp3](../../../userland/third_party/minimp3/minimp3.h) | Compilado com `MINIMP3_NO_SIMD`. Também MP3 dentro de MP4 |
| ALAC | [userland/third_party/alac](../../../userland/third_party/alac) + [alac_dec.c](../../../userland/third_party/alac/alac_dec.c) | 16, 20, 24 e 32 bits, em CAF e M4A (desde `e5d6bb8d`, 2026-11-16) |
| AAC | [FDK AAC 2.0.3](../../../userland/third_party/fdk-aac) + [aac_glue.cpp](../../../userland/host-audio/aac_glue.cpp) | Só o decodificador: AAC-LC, HE-AAC v1/v2, LD/ELD e xHE-AAC, em ADTS, M4A/MP4/MOV e CAF |
| Opus | [libopus 1.5.2](../../../userland/third_party/opus) + [opus_glue.c](../../../userland/host-audio/opus_glue.c) | Ponto fixo, sem DNN/DRED. Ogg, MP4 (`Opus`/`dOps`) e CAF, multistream com downmix para estéreo |
| Vorbis | [stb_vorbis 1.24](../../../userland/third_party/stb_vorbis) + [vorbis_glue.c](../../../userland/host-audio/vorbis_glue.c) | Ogg e Matroska (desde `c4905291`, 2026-11-16) |
| H.264 | [OpenH264 2.6.0](../../../userland/third_party/openh264) com correções do mOS + [h264_glue.cpp](../../../userland/host-audio/h264_glue.cpp), [h264enc_glue.cpp](../../../userland/host-audio/h264enc_glue.cpp) | Decodifica Baseline, Main e High; codifica. Entrelaçado (PAFF/MBAFF) não decodifica. As correções estão em `README.mos.md` e `mos.patch` |
| SPS e cópia NV12 → I420 | [h264sw.c](../../../userland/libsystem/h264sw.c) | Código próprio: largura e altura de um SPS e a conversão que o `VTCompressionSession` usa |
| HEVC, VP9, AV1 | — | O demuxer lê as caixas, mas não há decodificador. O VideoToolbox devolve -12906/-12908 para HEVC |

AAC e Opus **decodificam** hoje. A frase "AAC e Opus são reconhecidos e não viram PCM" do README da raiz é anterior ao commit `a70f280f` (2026-11-15), que ligou o FDK AAC e a libopus ao libSystem (ver [Divergências](#divergências-encontradas)).

Os codecs entram no libSystem por [tools/build-midia.sh](../../../tools/build-midia.sh), chamado pelo `tools/build.sh` (x86_64) e pelo `tools/build-libsystem-arm64.sh` (arm64). Eles compilam freestanding, C++ sem exceções, sem RTTI e sem libc++, com `-fvisibility=hidden`. Só os nomes `cx_opus_*`, `cx_aac_*`, `cx_vorbis_*`, `cx_h264_*` e `cx_h264enc_*` ficam visíveis. O `tools/build-libsystem.ps1` do Windows não cita o `audiodec.c` nem os codecs. Não verifiquei o que aquele libSystem faz sem eles.

## Vídeo: AVFoundation, CoreMedia, CoreVideo e VideoToolbox

```mermaid
flowchart LR
  subgraph app["Processo do app (libSystem)"]
    P["AVPlayer / AVPlayerItem<br/>avfaudio.c (relógio)"]
    L["AVPlayerLayer / AVPlayerItemVideoOutput<br/>avplayervideo.c"]
    G["AVAssetImageGenerator<br/>avimagegen.c"]
    V["leitor de vídeo<br/>avvideo.c"]
    DM["mp4demux.c"]
    H["cx_h264 (OpenH264)<br/>h264_glue.cpp"]
    PB["CVPixelBuffer '420v' / '420f' / 'BGRA'<br/>ou CGImage"]
    CA["CALayer.contents<br/>(timer de 1/60 s)"]
    P --> L
    L --> V
    G --> V
    V --> DM
    V --> H
    H --> PB
    PB --> CA
  end
  CA --> WS["compositor do kernel<br/>kernel/gfx, kernel/ui"]
```

### Reprodução — [avvideo.c](../../../userland/libsystem/avvideo.c), [avplayervideo.c](../../../userland/libsystem/avplayervideo.c)

O leitor de vídeo abre MP4 ou MOV, pega a faixa H.264 (`avc1`/`avc3`) e entrega o quadro exibido em qualquer tempo t (o último com pts menor ou igual a t). Ele decodifica adiante, ou recomeça no quadro-chave anterior quando o tempo volta ou salta. Converte para BGRA com a matriz e a faixa do VUI, gira pelo `preferredTransform` e reduz por média de área.

Sobre ele:

- `AVPlayerItemVideoOutput` entrega `CVPixelBuffer` em `'420v'` (padrão), `'420f'` ou `'BGRA'`, com os anexos de cor.
- `AVPlayerLayer` é uma subclasse de `CALayer`. Um timer de 1/60 s põe o `CGImage` do quadro atual em `contents`. O compositor do kernel mostra a camada como qualquer outra.
- `AVSampleBufferDisplayLayer` aceita amostras H.264 comprimidas (passam por um `VTDecompressionSession`) ou já com imagem, numa fila por pts, seguindo o `controlTimebase`.
- O relógio é o do `AVPlayer`: o áudio, quando há, senão o tempo do host.
- `AVAssetImageGenerator` usa o mesmo leitor. Sem vídeo decodificável, devolve `NULL` e `AVErrorOperationNotSupportedForAsset` (-11838).
- `AVAssetReader` lê áudio PCM e vídeo H.264 (o código está em `avfaudio.c`, a partir do comentário "AVAssetReader").

Limites: só arquivo local. Não há código de HLS nem de URL http em `avfaudio.c`, `avvideo.c` ou `avplayervideo.c`. O `AVPlayer` não toca `AVComposition` (`isPlayable` = NO). Só H.264.

### Gravação e exportação

- **`AVAssetWriter`** ([avwriter.c](../../../userland/libsystem/avwriter.c), [avwcore.c](../../../userland/libsystem/avwcore.c)): MP4, MOV, M4A e M4V pelo `mp4mux.c`, WAV pelo `avf_core.c`. O vídeo de `CVPixelBuffer` vai para um `VTCompressionSession` (OpenH264) e precisa ter o tamanho pedido (o mOS não escala aqui). Amostras H.264 já comprimidas entram direto. Áudio: LPCM 16 bits em MOV e WAV, ou AAC já comprimido. Para AAC ou Opus a partir de PCM, `canAddInput:` diz NÃO e o erro diz por quê.
- **`AVAssetExportSession`** ([avexport.c](../../../userland/libsystem/avexport.c), [avexport_objc.c](../../../userland/libsystem/avexport_objc.c)): copia as amostras sem recodificar (H.264, AAC, Opus, PCM 16 bits). Nos presets de tamanho, um vídeo maior que o preset é decodificado, reduzido e recodificado em H.264. Outro codec, `audioMix` ou um caso que não cabe nessas regras falha com `AVErrorExportFailed` (-11820) e uma mensagem com o motivo.
- **`AVMutableComposition`** ([avcomposition.c](../../../userland/libsystem/avcomposition.c)) e **`AVVideoComposition`** ([avvideocomp.c](../../../userland/libsystem/avvideocomp.c), [avvcomp_core.c](../../../userland/libsystem/avvcomp_core.c)): faixas como listas de trechos. A exportação de composição é cópia. A composição de vídeo é renderizada quadro a quadro na exportação (`9d11b3d4`), e o `AVPlayerLayer` e o `AVPlayerItemVideoOutput` aplicam `AVPlayerItem.videoComposition` (`d3027997`).
- **`AVMetadataItem`** ([avmetadata.c](../../../userland/libsystem/avmetadata.c)): só as constantes cujo valor é conhecido. As chaves iTunes, QuickTime user data e ID3 ficam de fora até serem medidas.

### VideoToolbox — [vscode_media.c](../../../userland/libsystem/vscode_media.c)

O VideoToolbox mora na seção "VideoToolbox" de `vscode_media.c`, porque nasceu do porte do VS Code.

- `VTDecompressionSessionCreate` aceita H.264. Com HEVC, ou com um codec que não seja H.264, devolve `kVTCouldNotFindVideoDecoderErr` (-12906). As saídas são `420v`, `420f`, `BGRA`, `2vuy`, `yuvs` e `y420`, com escala (`eecfe932`). A saída sai em ordem de exibição ou de decodificação.
- `VTCompressionSessionCreate` codifica H.264 (Baseline, Main e High, controle de taxa, IDR) pelo OpenH264. Outro codec devolve `kVTCouldNotFindVideoEncoderErr` (-12908). O codificador não gera quadros B (pendência registrada em [midia-plano.md](../../midia-plano.md)).
- `VTIsHardwareDecodeSupported` devolve 0 sempre.

O decodificador anterior, h264bsd, saiu em `21143ba8` (2026-11-16).

### CoreMedia e CoreVideo

- [cmtime.c](../../../userland/libsystem/cmtime.c): `CMTime`, `CMTimeRange`, relógio e `CMSimpleQueue`, sem Objective-C. O arredondamento padrão é "metade para longe de zero". Infinito, indefinido e inválido não viram número.
- [openbot_cm.c](../../../userland/libsystem/openbot_cm.c): `CMBlockBuffer`, `CMFormatDescription` e `CMSampleBuffer` guardam bytes, tempo e imagem. Não decodificam nada.
- [corevideo.c](../../../userland/libsystem/corevideo.c): `CVPixelBuffer` sobre IOSurface ([iosurface.c](../../../userland/libsystem/iosurface.c)), com conversão YCbCr → BGRA (BT.601 ou BT.709), e o `CVDisplayLink`, uma thread que chama cada link ligado a cada ~16,7 ms. O mesmo arquivo tem os stubs de CGL que fazem o Chromium cair na composição por software (ver [metal-e-opengl.md](metal-e-opengl.md)).

### AVKit e MediaPlayer

[avkit.c](../../../userland/libsystem/avkit.c) põe `AVPlayerView`, `AVPlayerViewController` e `AVRoutePickerView` sobre o `AVPlayer` real e as views do AppKit ou do UIKit do mOS. `AVPictureInPictureController` responde que picture-in-picture não é suportado e chama `pictureInPictureController:failedToStartPictureInPictureWithError:` (`08e0bc68`, 2026-11-10).

[mediaplayer.c](../../../userland/libsystem/mediaplayer.c) tem `MPNowPlayingInfoCenter`, `MPRemoteCommandCenter` com os comandos e eventos, `MPMediaItemArtwork` e `MPVolumeView`. O app registra handlers e publica o "tocando agora". As funções do lado do sistema (`cx_mp_remote_command()`, `cx_mp_now_playing()`) existem, mas nada no kernel nem no desktop as chama: a tecla de mídia não chega ao app.

## Câmera, microfone e TCC

```mermaid
flowchart LR
  subgraph app["Processo do app (libSystem)"]
    AV["AVCaptureDevice / AVCaptureSession<br/>avcapture.c"]
    AU["AudioQueueNewInput / AudioUnit entrada<br/>coreaudio.c"]
    CM["CoreMediaIO<br/>cmio.c"]
    T["cx_media_tcc() → cx_tcc_request()<br/>audiodec.c → tcc.c"]
    AV --> T
    AU --> T
  end
  T -. "concedido" .-> K1
  AV -- "DEV_CAMERA_INFO / OPEN / READ / CTRL" --> K1["kernel/dev/uvc.c<br/>câmera USB (UVC)"]
  CM -- "DEV_CAMERA_* (sem TCC)" --> K1
  AU -- "DEV_AUDIO_READ" --> K2["kernel/dev/sound.c<br/>anel de captura"]
  K2 --- HDA["HDA / AC'97 / microfone USB (uac.c)"]
```

O portão de permissão é o símbolo `cx_tcc_request()` de [tcc.c](../../../userland/libsystem/tcc.c), chamado por `cx_media_tcc()` em [audiodec.c](../../../userland/host-audio/audiodec.c). O `audiodec.c` o declara fraco (o teste de host roda sem ele e recebe -1). No libSystem ele existe, e o pedido sem registro abre o diálogo descrito em [tcc-prompt.md](../../tcc-prompt.md). Serviços: `kTCCServiceMicrophone`, `kTCCServiceCamera` e `kTCCServiceScreenCapture`.

- **Microfone**: `AudioQueueNewInput`, o barramento de entrada da AudioUnit e o `AVCaptureAudioDataOutput` leem o anel de captura do kernel (`DEV_AUDIO_READ`) só com a concessão. Sem ela, a entrada devolve erro e não captura nada. Não existe captura silenciosa.
- **Câmera** ([avcapture.c](../../../userland/libsystem/avcapture.c)): `authorizationStatusForMediaType:` e `requestAccessForMediaType:` consultam o TCC. Sem concessão, a sessão não roda e posta `AVCaptureSessionRuntimeErrorNotification`. Com ela, uma thread lê o quadro mais novo da câmera (YUY2, NV12 ou JPEG, decodificado pelo ImageIO), converte para o formato de cada `AVCaptureVideoDataOutput` ([avcap_conv.c](../../../userland/libsystem/avcap_conv.c): `2vuy`, `yuvs`, `420v`, `420f`, `y420`, `BGRA`) e entrega um `CMSampleBuffer` na fila do delegate. Também existem `AVCaptureVideoPreviewLayer`, `AVCapturePhotoOutput` (JPEG), `AVCaptureMovieFileOutput` e `AVCaptureAudioFileOutput` sobre o `AVAssetWriter` (`8d183fd3`), e os controles UVC de exposição, foco e balanço de branco (`cc0ee6dc`).
- **Drivers**: câmera USB (UVC 1.0/1.1/1.5, isócrono ou bulk) em [kernel/dev/uvc.c](../../../kernel/dev/uvc.c) e [uvc_core.c](../../../kernel/dev/uvc_core.c), desde `d112eef9` (2026-11-16). Microfone e alto-falante USB (UAC 1.0/2.0) em [kernel/dev/uac.c](../../../kernel/dev/uac.c), desde `80e9c613` e `f45292f4`. Nenhum deles rodou com um dispositivo de verdade (ver [../drivers/audio.md](../drivers/audio.md)).

Duas brechas, as duas no código de hoje:

1. **O kernel não confere o TCC.** `DEV_AUDIO_READ` em [kernel/dev/gamepad.c](../../../kernel/dev/gamepad.c) e `DEV_CAMERA_*` em [kernel/dev/uvc.c](../../../kernel/dev/uvc.c) não olham permissão. Um processo que faça a syscall direto lê o microfone ou a câmera. O portão está só no libSystem.
2. **O CoreMediaIO abre a câmera sem TCC.** `hw_start()` em [cmio.c](../../../userland/libsystem/cmio.c) chama `DEV_CAMERA_OPEN` direto, e o arquivo não tem nenhuma chamada a `cx_media_tcc`. Um app que use o DAL em vez do AVFoundation recebe quadros sem pedir `kTCCServiceCamera`.

O `README.md` da raiz ainda diz que "`AVCaptureSession` fica `isRunning` sem quadro". Isso era verdade antes do driver UVC e do `8f50c5a4` (2026-11-16).

## Licenças de terceiros

O repositório é MIT. A regra do projeto ([CLAUDE.md](../../../CLAUDE.md)) é conferir a licença antes de trazer uma dependência. O FAAD2 foi recusado por ser GPL, e o AAC veio do FDK AAC. Conferido nos arquivos de `userland/third_party` em 2026-12-13:

| Biblioteca | Arquivo de licença no repositório | Licença |
|---|---|---|
| minimp3 | cabeçalho de [minimp3.h](../../../userland/third_party/minimp3/minimp3.h) (não há arquivo `LICENSE` separado) | CC0 (domínio público) |
| ALAC (decodificador de referência) | cabeçalhos dos `.c`/`.h` e [APPLE_LICENSE.txt](../../../userland/third_party/alac/APPLE_LICENSE.txt) | Os cabeçalhos dizem Apache-2.0. O `APPLE_LICENSE.txt` que está no diretório é o texto da Apple Public Source License 2.0, não o da Apache (ver [Divergências](#divergências-encontradas)) |
| FDK AAC 2.0.3 | [NOTICE](../../../userland/third_party/fdk-aac/NOTICE) | Licença própria do Fraunhofer. Permite redistribuir em fonte e binário e **não dá licença de patente**. As patentes de AAC ficam como limitação legal registrada em [midia-licencas.md](../../midia-licencas.md) |
| libopus 1.5.2 | [COPYING](../../../userland/third_party/opus/COPYING) | BSD de 3 cláusulas |
| OpenH264 2.6.0 | [LICENSE](../../../userland/third_party/openh264/LICENSE) | BSD de 2 cláusulas (Cisco) |
| stb_vorbis 1.24 | fim de [stb_vorbis.c](../../../userland/third_party/stb_vorbis/stb_vorbis.c), [README.mos.md](../../../userland/third_party/stb_vorbis/README.mos.md) | Domínio público ou MIT, à escolha |

Não há x264, x265, libde265, libvpx, dav1d nem libavcodec no fonte. O ffmpeg só aparece nos testes de host, como referência.

## Testes

Nenhum teste desta página está no `tools/build.sh`. Todos rodam à mão.

| Teste | Onde roda | Resultado e fonte |
|---|---|---|
| `AudioTest` ([userland/tests-audio/main.m](../../../userland/tests-audio/main.m), [tools/build-audiotest.ps1](../../../tools/build-audiotest.ps1)) | VM: QEMU do `run.ps1` no Windows, com `intel-hda` + `hda-duplex` e `-WavOut` | **42/42**, mais o WAV conferido no host. O arquivo tem 42 chamadas a `check()`. Resultado antigo, **não reexecutado**, citado em [falta-compat.md](../../falta-compat.md) e no README. O script é só PowerShell, e o `qemu-mac.sh` não tem dispositivo de som. Uma das verificações espera que um MP3 de 16 bytes seja recusado ("MP3 ainda recusado"). Ela foi escrita em `80151397` (2026-11-08), antes do minimp3 |
| [tools/midia_audio_test.sh](../../../tools/midia_audio_test.sh) (Opus, AAC, MP3 em MP4, ALAC, `pdec`, AudioConverter, AUGraph, CoreMIDI) | Host, contra o ffmpeg | Os números de 2026-11-15 e 2026-11-16 estão em [midia-plano.md](../../midia-plano.md) (SNR 56–72 dB, ALAC idêntico). **O script não liga mais**: desde `c4905291` (Matroska e Vorbis), o `audiodec.c` precisa de `mkvdemux.c` e `vorbis_glue.c`, que o script não compila. Reexecutado em 2026-12-13 no macOS arm64 (x86_64 pelo Rosetta, ffmpeg 9.1 do Homebrew), numa cópia do script no scratchpad com os dois objetos acrescentados: **22/27**. As 5 falhas (MP4 Opus, M4A AAC estéreo e mono, MOV AAC, MP4 MP3) são todas de duração: a saída tem mais quadros que a do ffmpeg (144384 contra 144000, por exemplo), com SNR de 71 a 86 dB e atraso 0. Não investiguei se é o corte do fim pela edit list ou a versão do ffmpeg |
| [tools/audiodec_test.c](../../../tools/audiodec_test.c) | Host | Não é chamado por nenhum script do repositório. O comentário do topo manda ligar com os objetos do `midia_audio_test.sh`. Não reexecutado |
| [tools/mp4demux_test.sh](../../../tools/mp4demux_test.sh) | Host, contra o `ffprobe` | 11/11 em [midia-plano.md](../../midia-plano.md). Reexecutado em 2026-12-13: **10/10**. O ffmpeg do Homebrew não tem libaom, então o arquivo AV1 não foi gerado |
| [tools/mkv_test.sh](../../../tools/mkv_test.sh) | Host | 10/10 no commit `c4905291`. Reexecutado em 2026-12-13: **7/10**. Os 3 que faltam são os casos Vorbis, que não foram gerados porque esse ffmpeg não tem libvorbis |
| [tools/h264_test.sh](../../../tools/h264_test.sh) (decodificador bit-exato, `VTDecompressionSession`, `avvideo_*`, codificador) | Host | 44/44 em 2026-11-16 (comentário do script e commit `624792c3`). Não reexecutado: o próprio script diz que é pesado e não é para rotina |
| `tools/avwriter_test.sh` | Host | 22/22 (`8966316e`, `9d11b3d4`). Não reexecutado |
| [tools/avcapture_test.sh](../../../tools/avcapture_test.sh) | Host, com câmera UVC falsa | 38/38 (`cc0ee6dc`). No macOS não liga (o trampolim de `objc_msgSend` do teste espera nomes ELF). Não reexecutado |
| `tools/cmio_test.sh`, `tools/cmio_host_test.c` | Host | 19/19 (`fd5581d4`) e 9/9 (`c6bee80a`). Não reexecutados |
| `tools/audiofilestream_test.sh` | Host | 37/37 (`18b15368`). Não reexecutado |
| `tools/openal_test.c` | Host | 11/11. Reexecutado em 2026-12-13 (arm64): 11/11 |
| `tools/coremidi_test.c` | Host | "tudo ok". Reexecutado em 2026-12-13 em x86_64 pelo Rosetta. Compilado para arm64 nativo, o binário morre com SIGSEGV (não investigado) |
| `tools/cmtime_host_test.c` | Host | "PASSOU". Reexecutado em 2026-12-13 |
| `tools/musicseq_test.c` | Host | 15/15 (`aaa68072`). A linha de compilação do topo não liga mais (falta `AUGraphNodeInfo` do `coreaudio.c`). Não reexecutado |
| `auv3_host_test`, `mediaplayer_host_test`, `audiotoolbox_mais_test` | Host | 11/11, 10/10 e 11/11 nos commits citados na tabela do resumo. Não reexecutados |
| `tools/uvc_core_test.sh`, `tools/uac_core_test.sh` | Host (só o núcleo puro dos drivers) | Ver [../drivers/audio.md](../drivers/audio.md) |

O que não foi testado em lugar nenhum: câmera ou microfone de verdade (USB ou do codec), o anel de captura na VM, vídeo tocando num app na VM, e qualquer app de terceiros tocando som ou vídeo no mOS.

## Divergências encontradas

1. **README da raiz, linhas 189 e 218**: dizem que "AAC e Opus são reconhecidos e não viram PCM" e que "fdk-aac e libopus não foram incluídos". O código decodifica os dois desde `a70f280f` (2026-11-15), e o teste de host de hoje decodificou AAC e Opus com SNR de 71 a 86 dB.
2. **README da raiz, linha 169**: "`AVCaptureSession` fica `isRunning` sem quadro". Há driver UVC e entrega de quadros desde `d112eef9` e `8f50c5a4` (2026-11-16). Não há prova de câmera real, mas a frase descreve um código que não existe mais.
3. **[falta-compat.md](../../falta-compat.md) §3 (8 nov.)**: "o AVPlayer não produz quadro" e "lista de dispositivos vazia". O `AVPlayerLayer` e o `AVPlayerItemVideoOutput` existem desde `117a6659`, e a lista mostra as câmeras UVC.
4. **Comentário do topo de [avfaudio.c](../../../userland/libsystem/avfaudio.c)**: "O AVPlayer não produz quadro de vídeo". O vídeo do `AVPlayer` está em `avplayervideo.c`.
5. **[midia-licencas.md](../../midia-licencas.md)**: diz que ALAC de 20, 24 e 32 bits devolve erro. Esses formatos decodificam desde `e5d6bb8d`, e o ALAC de 24 bits saiu idêntico ao ffmpeg no teste de hoje. O documento também não lista o stb_vorbis.
6. **Licença do ALAC**: [midia-licencas.md](../../midia-licencas.md) cita `APPLE_LICENSE.txt` como Apache-2.0. Os cabeçalhos dos fontes dizem Apache-2.0, mas o arquivo `APPLE_LICENSE.txt` contém o texto da Apple Public Source License 2.0. Falta o texto da Apache no diretório. O decodificador é código publicado pela Apple, e o [CLAUDE.md](../../../CLAUDE.md) diz "sem código da Apple". Os mantenedores devem decidir se a exceção vale e registrá-la.
7. **[tools/midia_audio_test.sh](../../../tools/midia_audio_test.sh)**: não liga desde `c4905291`, porque faltam `mkvdemux.c` e `vorbis_glue.c`. Com os dois acrescentados, deu 22/27 no macOS. As falhas de duração não foram investigadas.
8. **[midia-plano.md](../../midia-plano.md)**: diz que o libSystem arm64 não liga o `audiodec.c` nem os codecs. O `tools/build-libsystem-arm64.sh` liga os dois hoje (linhas 55 e 132).
9. **`AudioToolbox.framework` separado** ([userland/frameworks/AudioToolbox](../../../userland/frameworks/AudioToolbox/AudioToolbox.c)): o arquivo diz que o som de arquivo não toca, mas o carregador manda os imports de `AudioToolbox.framework` para o libSystem, onde o som toca. O Mach-O separado é código morto para os apps.
10. **TCC**: o kernel não confere permissão para `DEV_AUDIO_READ` nem `DEV_CAMERA_*`, e o [cmio.c](../../../userland/libsystem/cmio.c) abre a câmera sem passar pelo TCC. Nenhum documento antigo registra a segunda brecha.
11. **[openbot_audiotap.c](../../../userland/libsystem/openbot_audiotap.c)**: diz que "não há syscall de mix" para o áudio de outros processos. O `DEV_AUDIO_SYSTEM` (34) existe e o ScreenCaptureKit usa. O process tap é que não usa.

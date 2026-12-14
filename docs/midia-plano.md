# Frente de mídia — plano e estado

Dona: Isabela (`isabela/*`). Escopo: AVFoundation com vídeo, VideoToolbox, CoreMedia, AAC/Opus, câmera e
microfone USB (UVC), ScreenCaptureKit e CoreImage. Cada linha diz o que está pronto **com teste**, e o que falta.
Licenças de terceiros em [midia-licencas.md](midia-licencas.md). Build completo só no fim, pela fila
`build-final.sh`; até lá, só testes de host (`tools/*_test.c`) e `zig cc -fsyntax-only`.

## Levantamento (15 nov. 2026, `main` 97c611b)

| Área | Já existia | Falta |
|---|---|---|
| Áudio PCM / MP3 / ALAC | CoreAudio, AudioQueue/Unit, AVAudioPlayer/Engine, minimp3, ALAC 16/20/24/32 bits | — |
| AAC | só reconhecido (ADTS, `mp4a`) | decodificar AAC-LC, HE-AAC v1/v2 (SBR/PS), xHE; codificar (AudioConverter, AVAssetWriter) |
| Opus | só reconhecido (Ogg, CAF) | decodificar e codificar (libopus) |
| Contêiner | `walk_mp4` mínimo (só stsz/ALAC) | demuxer ISO BMFF completo (MP4/MOV/M4A/fMP4), Matroska/WebM, Ogg, ADTS |
| H.264 | decodificador Baseline/Main/High (OpenH264 corrigido, bit-exato), codificador OpenH264 (Baseline/Main/High, controle de taxa, IDR) | entrelaçado (PAFF/MBAFF), High 10/4:2:2, quadros B no codificador |
| HEVC | stub (-12906/-12908) | decodificador Main/Main10 |
| VP9 / AV1 | nada | libvpx (BSD) e dav1d (BSD-2) |
| AVPlayer vídeo | AVPlayer só áudio | demux + decodificação em linha de tempo, AVPlayerItemVideoOutput, AVPlayerLayer, AVSampleBufferDisplayLayer, sincronismo A/V |
| AVAsset/Reader/Writer | áudio; imagem por AVAssetImageGenerator parcial | faixas de vídeo, AVAssetReader de vídeo, AVAssetWriter MP4 com H.264/AAC, AVAssetExportSession |
| Câmera/mic USB | mic do HDA no anel; câmera sem driver | classe UVC (isócrono no xHCI, com a Larissa), USB Audio Class 1/2, AVCaptureDevice/Session/VideoDataOutput |
| ScreenCaptureKit | SCStream lê DEV_SCREEN_CAPTURE | SCShareableContent completo, filtros por janela/app, SCScreenshotManager, áudio do sistema |
| CoreImage | CPU com pixels (frameworks/CoreImage) | auditar filtros que os apps usam, CIContext com CVPixelBuffer |

## Ordem de entrega

1. **Áudio comprimido**: libopus (Ogg/CAF/MP4 `Opus`) e fdk-aac (ADTS, M4A, HE-AAC). Ligados ao `audiodec`.
2. **Demuxer ISO BMFF** completo (`mp4demux.c`), base para vídeo, AAC em M4A e AVAssetReader.
3. **AVPlayer com vídeo**: relógio de áudio como mestre, fila de quadros CVPixelBuffer, AVPlayerItemVideoOutput,
   AVPlayerLayer no CALayer do compositor.
4. **H.264 completo** (Main/High) e codificador real; depois VP9 (libvpx), AV1 (dav1d), HEVC.
5. **Matroska/WebM** e Ogg demux.
6. **AVAssetWriter/ExportSession** (MP4 mux).
7. **UVC + UAC** no kernel (dependência: transferência isócrona do xHCI da Larissa) e AVCapture*.
8. **ScreenCaptureKit** completo e CoreImage.

## Estado por entrega

Atualizado a cada PR. "Host" = teste de host em Linux; VM/hardware só depois do build final.

| Entrega | Estado | Teste |
|---|---|---|
| Plano | ✅ | — |
| Demuxer ISO BMFF `userland/libsystem/mp4demux.c` (MP4/MOV/M4A/fMP4, stbl completo, ctts, stss, stz2, co64, elst, trex/tfhd/tfdt/trun, esds, avcC/hvcC/dOps/vpcC/av1C/alac, `encv`/`enca` marcados como DRM) | ✅ | `tools/mp4demux_test.sh`: **11/11** arquivos idênticos ao `ffprobe` (posição, tamanho, pts e quadro-chave de cada pacote): H.264 com B-frames, faststart, fMP4, HEVC, VP9, AV1, Opus, ALAC, AAC, PCM em MOV, MJPEG |
| Opus (libopus 1.5.2, ponto fixo) em Ogg, MP4 e CAF | ✅ host | `tools/midia_audio_test.sh`: Ogg estéreo/mono, MP4 e CAF com atraso 0 e SNR 68–72 dB contra o ffmpeg |
| AAC (FDK AAC 2.0.3, C++ freestanding) em ADTS, M4A, MOV | ✅ host | mesmo teste: atraso 0, SNR 56–69 dB; alinhado com o sinal original (o limitador e a ocultação 2 do FDK atrasavam 15 ms e 1 quadro: desligados) |
| MP3 dentro de MP4 | ✅ host | mesmo teste: SNR 101 dB |
| ALAC 16/20/24/32 bits (reconstrução int32 com bytes deslocados) | ✅ host | mesmo teste: ALAC de 16 e de 24 bits **idênticos** ao ffmpeg (SNR 200 dB) |
| AudioConverter decodificando AAC/HE-AAC/MP3/Opus/ALAC → LPCM (`cx_pdec_*`, cookie `dmgc` em esds, ASC, OpusHead ou `alac`), com reamostragem | ✅ host | mesmo teste: decodificação por pacote igual à do arquivo inteiro (7/7); `AudioConverterFillComplexBuffer` com callback pacote a pacote, float32, ±0 LSB (6/6), reamostrado 48→44,1 e 44,1→48 kHz com correlação 1,00000; o erro do callback volta ao app como no macOS |
| Codecs no libSystem x86_64 (`tools/build-midia.sh`, chamado pelo `tools/build.sh`) | ✅ objetos | 234 objetos freestanding; só dependem de libc que o libSystem já define; nenhum `.init_array`; exportações só `cx_opus_*`/`cx_aac_*`. O link completo fica para o build final |

**Pendências desta parte, registradas:** AAC em CAF não tem teste (o ffmpeg não grava; só o `afconvert`). HE-AAC
não tem teste (o ffmpeg daqui não tem codificador HE-AAC; entra junto do codificador FDK). O `tools/build-libsystem.ps1`
(Windows) e o libSystem arm64 ainda não ligam `audiodec.c` nem os codecs. A decodificação ainda é do arquivo inteiro
ao abrir; a leitura em fluxo entra com o AVPlayer de vídeo.

## H.264 Main/High: OpenH264 2.6.0 (BSD-2) corrigido

Critério: decodificação H.264 é determinística, então o decodificador tem de sair **bit-exato** ao ffmpeg.
O OpenH264 original errava em quadros B (Main/High). Corrigido e vendorizado em `userland/third_party/openh264`
(só o decodificador, sem assembly; alterações e motivo de cada uma em `README.mos.md`, patch em `mos.patch`):
16x8/8x16 bipreditos, sub-blocos 8x4/4x8/4x4, bS interno de B_Skip/B_Direct, L1 do colocalizado num quadro B,
pool de quadros pelo DPB do nível e saída em ordem de decodificação (para o VideoToolbox).

| Teste | Resultado |
|---|---|
| `tools/h264_test.sh`: 20 fluxos do x264 (Baseline, Main, High, CAVLC e CABAC, b-pyramid normal/strict, direto espacial e temporal, ponderada P e B, 6 referências, b-adapt 2 com 8 B, slices, sem deblocking, QP 10 e 45, recorte 426x238, 720p) | **20/20 bit-exatos** ao ffmpeg; na ordem de decodificação saem os mesmos quadros |
| Fora do repo (harness em Agents/isabela/h264-harness): os mesmos + 1080p e conteúdo `life`/`mandelbrot` | 24/24 bit-exatos |
| Entrelaçado (PAFF/MBAFF) | o OpenH264 não decodifica: falha limpa (0 quadros); item separado |

Integrado: `tools/build-midia.sh` compila o OpenH264 nos dois alvos (#494), o `VTDecompressionSession` usa a casca
`cx_h264_*` (#499) e o h264bsd saiu.

## Vídeo no AVFoundation: `avvideo.c`

Núcleo em C (testável no host): abre MP4/MOV (mp4demux), faixa H.264, e entrega o quadro exibido em qualquer tempo t
(o último com pts <= t), decodificando adiante ou recomeçando no quadro-chave quando o tempo volta ou salta; converte
para BGRA com a matriz e a faixa do VUI, gira pelo tkhd (preferredTransform) e reduz por média de área.
`tools/h264_test.sh` (avvideo_*): todos os quadros em sequência, entre quadros, 200 acessos aleatórios e bordas
iguais ao ffmpeg, em MP4 com B e GOP curto, MOV com áudio e 720p; BGRA contra a fórmula, rotação e redução exatas.
Usado por: `AVAssetImageGenerator` (quadro real, actualTime, appliesPreferredTrackTransform, maximumSize).
Próximo: AVAssetTrack de vídeo, AVPlayerItemVideoOutput, AVPlayerLayer e o relógio do AVPlayer sem áudio.
## Lacunas do corpus: rodada de 13 dez. 2026 (branch `claude/pend-isabela`)

Ponto de partida: a lista de [lacunas/isabela.md](lacunas/isabela.md) (2100 símbolos, medição de 17 nov.) cruzada
com os exports do `build/libSystem.mos` de referência e dos frameworks em `build/esp/mOS/System`. Já estavam
resolvidos 278. Dos 1822 que faltavam, 1569 são rotinas LAPACK `x$NEWLAPACK` de um único app e 107 são símbolos
Swift (overlays e VisionKit). O resto foi atacado aqui.

Feito, com onde foi verificado:

| Área | O que entrou | Verificação |
|---|---|---|
| BLAS | `accelerate_blasref.c`: nível 1 em s/d/c/z (axpy, swap, copy\_, nrm2, asum, i?amax), sgemm/sgemv/strsv/strsm e as versões c, nos nomes `x_`, `x` e `x$NEWLAPACK` | `tools/accelerate_blas_ref_test.c`, 22/22 no host (macOS arm64); compila nos dois alvos do libSystem |
| LinearAlgebra | `accelerate_linearalgebra.c`: `la_object_t` (matriz de buffer, produto, soma, diferença, escala, transposta, identidade, status, atributos) | `tools/accelerate_la_test.c`, 14/14 no host macOS (a regra de precisão do `la_matrix_to_*_buffer` conferida no Accelerate do macOS) |
| vImage | escala ARGBFFFF e ARGB16U, Rotate90 PlanarF, ConvolveWithBias ARGB8888, Planar8 -> Planar16F, ARGBFFFF -> RGBFFF, ARGB16U -> RGB16U | `tools/accelerate_vimage_vdsp2_test.c`, 18/18 no host (junto do vDSP); `accelerate_corpus*_test.sh` seguem 24/24 e 16/16 |
| vDSP | vsort, vlint, vintb, vfix16, vclipD, vaddi, meamgv | o mesmo teste |
| AudioToolbox | `AudioQueueSetOfflineRenderFormat` / `AudioQueueOfflineRender` (PCM na taxa da fila; outra taxa é recusada, sem reamostrar), `AudioQueueNewInputWithDispatchQueue`, `AudioHardwareServiceIsPropertySettable`, `MusicDeviceSysEx` (badComponentSelector, como o MIDIEvent). O callback e o bloco de entrada passam a receber os seis argumentos (hora, pacotes, descrições); antes recebiam só três | `tools/audioqueue_offline_test.c`, 13/13 no host. A entrada (microfone) não foi executada |
| CoreMedia | `CMSetAttachments`, `CMVideoFormatDescriptionMatchesImageBuffer`, `CMAudioFormatDescriptionCreateFromBigEndianSoundDescriptionData` (SoundDescription v0/v1/v2, PCM do QuickTime mapeado para lpcm; caixas filhas wave/esds/chan não são lidas) | só compilação nos dois alvos |
| VideoToolbox | `VTCompressionSessionBeginPass`/`EndPass` (passada única), `VTMultiPassStorageCreate`/`Close` (objeto vazio) | só compilação |
| Constantes | AVFoundation (formatos de metadado, chaves iTunes/udta, presets de saída, JPEG, notificação de log de erro), AVFAudio (bit rate strategy), CoreMedia (HEVC temporal level, PartialSync, TrimDurationAtStart, ISOFamily), VideoToolbox (11 chaves), MediaPlayer (PlaybackProgress), CoreImage (13 chaves do CIRAWFilter e afins) | valores lidos de um programa que imprime as constantes no macOS 26 do host, 13 dez. 2026; compilação |

Stubs honestos (declarados no código):
- `CIPlugIn` (CoreImage.framework): `+loadAllPlugIns` e afins não carregam nada; o mOS não executa Image Units.
- `AudioComponentRegister`: devolve nulo (falha no macOS); só as unidades da tabela interna são instanciáveis.
- `VTMultiPassStorage`: não cria arquivo; o codificador H.264 do mOS faz uma passada.

Fica pendente:
- LAPACK `$NEWLAPACK` (1569 rotinas, um app): pede uma LAPACK completa; trazer CLAPACK/reference LAPACK (BSD) é
  decisão de vendorização que não foi tomada aqui.
- `CMDerivedObjectCreate`/`CMBaseObjectGetDerivedStorage` e o registro de decodificador de terceiros
  (`VTRegisterVideoDecoder`, `VTVideoDecoderGetClassID`, `VTDecoderSession*`): SPI sem cabeçalho público; o layout das
  estruturas não foi medido, então não entrou código.
- Símbolos Swift (libswiftCoreMedia, libswiftAccelerate, libswiftAVFoundation, VisionKit, libswiftCoreMediaIO,
  libswiftCoreAudio, libswiftVision): dependem dos overlays de `userland/sdk/swift-objc`.
- Nada disso foi rodado no QEMU nem medido com o `machocheck` contra um libSystem novo (o build completo não rodou).

## Rodada de 14 dez. 2026 (`main`, sessão de mídia)

Recontagem: a lista de [lacunas/isabela.md](lacunas/isabela.md) sem LAPACK e sem libswift (428 nomes) contra os
exports do `build/libSystem.mos` de 13 dez. e de `build/esp/mOS/System`: faltavam 38. Desses, 19 são Swift
(VisionKit), 5 são SPI de decodificador/objeto derivado (sem cabeçalho, layout não medido; ficam de fora) e 12 eram
as 11 chaves do VideoToolbox e o `MPNowPlayingInfoPropertyPlaybackProgress` da rodada anterior. Elas tinham sumido
porque a limpeza de duplicatas (`edc1b4ef`) tirou as duas cópias de cada uma (`vt_chaves.c`/`openbot_vt.c` e
`mp_consts.c`).

| Área | O que entrou | Verificação |
|---|---|---|
| VideoToolbox, MediaPlayer | as 12 constantes de volta em `vt_chaves.c` e `mp_consts.c` | valores impressos pelo macOS 27.2 do host; compilação nos dois alvos |
| AudioToolbox | `audio_layout.c` + `audio_layout_tab.inc`: as propriedades de layout de canal do `AudioFormatGetProperty`/`GetPropertyInfo`: ChannelLayoutForTag, ForBitmap, BitmapForLayoutTag, NumberOfChannelsForLayout, TagForChannelLayout, TagsForNumberOfChannels, AreChannelLayoutsEquivalent, ChannelMap e ValidateChannelLayout. A tabela dos 117 layouts fixos (rótulos e coordenadas esféricas) foi gerada pelo `tools/audio_layout_gen.c` no macOS. Discrete, HOA SN3D/N3D e Unknown são calculados | `tools/audio_layout_test.c`: 2996643/2996643 no host macOS 27.2 arm64, cada resposta (erro, tamanho, bytes) comparada com o AudioToolbox do host (todas as tags hi 0..4095 × n 0..64, 3000 bitmaps, descrições em 4 variantes, rótulos 0..70000, mapas entre pares). Fora do macOS o mesmo teste confere só invariantes (298/298). `audioqueue_offline_test` segue 13/13 |
| AVFAudio | `avaudio_layout.c`: `AVAudioChannelLayout` real (initWithLayoutTag:, initWithLayout:, layoutTag, layout, channelCount, isEqual: pela equivalência do AudioToolbox, hash). Saiu da fachada do `classes_corpus.c`. O `AVAudioFormat` guarda o layout: `initStandardFormatWithSampleRate:channelLayout:` (antes forçava 2 canais), `initWithCommonFormat:sampleRate:interleaved:channelLayout:` (novo), `initWithStreamDescription:channelLayout:` (recusa número de canais diferente), `initWithSettings:` (lê o AVChannelLayoutKey), `settings` (devolve o AVChannelLayoutKey), `isEqual:` (compara os layouts quando os dois têm). Sem layout, mais de 2 canais dá nil, como no macOS | comportamento medido no AVFAudio do macOS 27.2 com um programa de sonda; `tools/avaudio_layout_test.c`: 66/66 no host (classe com runtime mínimo). A parte do `AVAudioFormat` só compilou: não há teste de host dele |

Não medido, decisão nossa: os formatos que o próprio libSystem monta (AVAudioFile, AVAudioPlayer, buffers) com mais
de 2 canais recebem um layout `DiscreteInOrder|n`, para não virarem nil. O macOS usa o layout do arquivo, que o
decodificador do mOS ainda não lê.

Fica pendente:
- `AVAudioRecorder`, `AVMutableAudioMix`/`InputParameters` (rampas de volume), `AVAssetReaderAudioMixOutput` e
  `AVPlayerItemLegibleOutput` seguem fachadas vazias no `classes_corpus.c`.
- Os 5 nomes SPI (`CMDerivedObjectCreate`, `CMBaseObjectGetDerivedStorage`, `VTRegisterVideoDecoder`,
  `VTVideoDecoderGetClassID`, `VTDecoderSession*`) e os 19 do VisionKit.
- Não rodou: build completo, QEMU, `machocheck` contra um libSystem novo, `libsystem-symcheck.sh`.

## Áudio do kernel, rodada 4 de 14 dez. 2026

O lado do kernel (drivers e mixer, abaixo do CoreAudio) ganhou a troca de saída e de entrada pelos jacks do HD Audio,
um volume por saída no mixer e a volta do S3 no AC'97, com três testes de host novos no `tools/build.sh`
(`hda: ok (102 verificações)`, `ac97: ok (29 verificações)`, `sound: ok (35 verificações)`, macOS 27.2 arm64). O que
entrou, onde foi medido (host e QEMU/TCG com `intel-hda`) e o que não rodou está em
[plataforma-amd.md](plataforma-amd.md#rodada-4-de-2026-12-14-áudio-do-kernel-o-que-entrou-onde-foi-medido-o-que-ficou-de-fora)
e em [manual/drivers/audio.md](manual/drivers/audio.md). O CoreAudio do libSystem ainda não pergunta a saída ativa
(`kAudioDevicePropertyDataSource`): a função do kernel existe (`audio_output_port_name()`), sem syscall.

## Mídia, segunda parte: rodada 4 de 14 dez. 2026 (`main`, `d08db174`)

As quatro classes de mistura de áudio do AVFoundation saíram da fachada do `classes_corpus.c` (7 apps cada no
[levantamento](lacunas/isabela.md)), e o `CMTimeAdd` passou a dar o mesmo resultado do CoreMedia.

| Área | O que entrou | Verificação |
|---|---|---|
| AVFoundation | `avaudiomix.c`: `AVAudioMix`, `AVMutableAudioMix`, `AVAudioMixInputParameters` e `AVMutableAudioMixInputParameters` reais (inputParameters, copy/mutableCopy, trackID, audioTimePitchAlgorithm, audioTapProcessor, `audioMixInputParametersWithTrack:`, `setVolume:atTime:`, `setVolumeRampFromStartVolume:toEndVolume:timeRange:`, `getVolumeRampForTime:...`, isEqual: pelo conteúdo). As regras das rampas ficam em C puro no `avaudiomix_core.c`: substituição no mesmo início, exceção `NSInvalidArgumentException` nos cruzamentos e nos tempos não numéricos, a rampa aberta que vai até a entrada seguinte | `tools/avaudiomix_test.m`, host macOS 27.2 arm64: 3000 sequências aleatórias de operações aplicadas ao `AVMutableAudioMixInputParameters` do macOS e ao núcleo, com `getVolumeRampForTime:` comparado em 53 instantes de cada uma. A camada ObjC só compilou (x86_64 e arm64) |
| AVFoundation | `AVAssetReaderAudioMixOutput` (`avfaudio.c`): os dois inits (nenhuma faixa e formato comprimido lançam exceção, como no macOS), audioTracks, audioSettings, audioMix (guarda uma cópia imutável, mudar a mistura depois não muda a leitura), audioTimePitchAlgorithm (Spectral), mediaType, alwaysCopiesSampleData, supportsRandomAccess. A leitura aplica, quadro a quadro, o ganho do parâmetro com o trackID da primeira faixa: a curva das rampas, com o ganho andando no máximo 40 por segundo atrás dela (o macOS suaviza os saltos assim) | a curva (`amx_gains`) foi comparada no mesmo teste com o AVAssetReaderAudioMixOutput do macOS lendo um WAV de nível constante: 7 misturas de 10 s, diferença máxima 0,0082 de ganho (tolerância 0,02). A leitura no mOS só compilou |
| CoreMedia | `cmtime.c`: `CMTimeAdd`/`CMTimeSubtract` com escalas diferentes dão o mínimo múltiplo comum sem reduzir (1736/600 + 1/1 = 2336/600), zero mantém a escala do outro, acima de `kCMTimeMaxTimescale` vai para 1/1000000000 com o bit de arredondado, e esse bit passa adiante | o mesmo teste chama o `CMTimeAdd`/`CMTimeSubtract` do CoreMedia por `dlsym` e compara bit a bit 20000 pares de 13 escalas |

Placar do `avaudiomix_test`: 191026/191026 em 25 execuções seguidas. O teste entrou no `tools/build.sh` e só roda no
macOS (o oráculo é o AVFoundation do host). Fora dele, imprime que pulou.

O que fica diferente do macOS, medido:
- O macOS suaviza o ganho por blocos e muda de uma execução para outra quando um salto é seguido de uma rampa no
  sentido contrário (1,0 -> 0,5 e depois subindo a 10/s: 0,02 a 0,13 de diferença entre execuções do próprio macOS).
  Uma rampa mais íngreme que 40/s logo depois de um salto também diverge (0 -> 1 em 5 ms partindo de 1,0: o macOS
  desce só até 0,999, o mOS até 0,83). Esses casos ficaram fora das curvas do teste.

Não medido, decisão nossa:
- O mOS decodifica uma faixa de áudio por arquivo. O `AVAssetReaderAudioMixOutput` lê essa faixa e usa a mistura do
  trackID da primeira faixa pedida. Não soma faixas.
- A saída sai em PCM 16 bits estéreo na taxa do arquivo, como a `AVAssetReaderTrackOutput` daqui. As audioSettings
  são guardadas e não convertem (o macOS entrega float32 sem settings e aceita taxa e canais).
- O `AVPlayerItem.audioMix` não é aplicado na reprodução. O `audioTapProcessor` é guardado e não roda.

Fica pendente:
- `AVAudioRecorder` (8 apps) e `AVPlayerItemLegibleOutput` seguem fachadas no `classes_corpus.c`. A entrada de
  microfone existe (`AudioQueueNewInput` com TCC), mas a gravação não foi feita nesta rodada.
- O `tools/cmtime_host_test.c` cai com SIGSEGV no host macOS arm64, tanto com o `cmtime.c` do `HEAD` anterior quanto
  com o novo. A falha não vem desta rodada e não foi investigada.
- Não rodou: build completo, QEMU, `machocheck` contra um libSystem novo, `libsystem-symcheck.sh`. O
  `libsystem-dupcheck.sh` só acusou os nomes que os próprios arquivos novos usam entre si.

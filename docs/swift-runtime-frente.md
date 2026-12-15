# Frente Swift runtime, stdlib, Concurrency e Dispatch (Fernanda)

**14 dez. 2026** — A imagem incremental x86_64 cobre todos os nomes do [SDK macOS 27.2](compat-cobertura.md)
para `libswiftCore` (15.017), `libswiftRuntime` (1.940), `libswift_Concurrency` (1.343) e `libswiftDispatch` (749).
Esses totais medem exportações. Em 15 dez., os [138 testes de SwiftUI por arquitetura](frente-swiftui-uikit.md#estado) exercitaram
parte do runtime em x86_64 e arm64 pelo tradutor. A validação de cada API continua pendente.

Dona: Fernanda (`fernanda/*`). Líder de Swift: Rodrigo. Este arquivo diz o que está pronto, com qual teste, e o que falta.

## Levantamento (main `97c611b`, 2026-11-15)

Medição: `llvm-nm` do toolchain 6.4.2 nas dylibs reais de `build/swift/objc/dylib/usr/lib/swift`
(saída de `tools/build-libswift-real.sh`) contra os `void nome(void) {}` de `userland/libsystem/sys_zerados.c`.

| Grupo em `sys_zerados.c` | Stubs | Já exportados por libswift real |
|---|---:|---:|
| stdlib (`$ss…`, `$sS…`) | 2840 | 2712 (`libswiftCore`, `libswift_Concurrency`) |
| `swift_*` (runtime C) | 117 | 117 |
| Dispatch | 52 | 48 |
| ObjectiveC, Darwin, CoreFoundation | 23 | 23 |
| `$sSo…` (extensões de tipos ObjC) | 467 | 75 |

As 19 libswift reais importam só nomes que o `libSystem.mos` define com corpo (nenhum cai em `sys_zerados.c`);
`libswiftDispatch` importa ainda os 17 nomes de `Combine` (frente do Ricardo).

### Por que o stub coberto é bug, não só sobra
`resolve()` em `kernel/compat/macho.c`: com ordinal de dylib, a dylib real ganha; na busca plana (`-2`) e
quando o nome não está na dylib do ordinal, o `libSystem` vem antes das outras imagens. O stub vazio escondia
o runtime de verdade e o app chamava um `ret`.

## Plano (um PR por item, merge na main a cada turno)

1. ✅ **Tirar de `sys_zerados.c` os 3044 nomes que a libswift real exporta.** Fica `$ss5ErrorMp`
   (referência de dados em `fdn_meta.S` e `ck_p256_swift.c`; ver Pendências de outros).
   Teste: `gcc -fsyntax-only` do arquivo; recontagem por `tools/gerar-stubs-md.py` (5009 → 1929 linhas de stub).
2. **Observation, `_StringProcessing`, `RegexBuilder`.** Observation (OpenObservation) e `_StringProcessing` já saem de
   `tools/build-swift-foundation-objc.sh` (PR #232, Rodrigo); os 53 stubs que essas dylibs e o `libswiftos` cobrem saíram de
   `sys_zerados.c`. `RegexBuilder` (swift-experimental-string-processing 6.4.2, mesma fonte) entrou no mesmo script
   como `libswiftRegexBuilder.dylib`. Teste: os 23 nomes RegexBuilder/_StringProcessing que eram stub saem de
   `RegexBuilder.o` (`llvm-nm`).
3. **`os`** (`userland/sdk/swift-objc/os/os.swift`): `Logger` guarda o `OSLog` do subsistema/categoria e escreve no log
   unificado pelo `_os_log_impl` (antes descartava info/debug/padrão e ignorava a categoria); `OSSignposter`,
   `OSSignpostIntervalState`, `OSSignpostError`, `checkForErrorAndConsumeState`, `os_signpost` e
   `os_signpost_type_t.event/begin/end`; em C, `os_signpost_id_generate` e `os_signpost_id_make_with_pointer` (`oslog.c`).
   Sem Instruments, `os_signpost_enabled` é falso (como o macOS fora de um trace).
   Teste: overlay compilado com o swift-frontend 6.4.2; os 16 nomes da ABI conferidos no `os.o` (`llvm-nm`).
   Depois (2026-12-13): `OSSignposter.init()` (log `.default`), `beginAnimationInterval` (com e sem mensagem, que
   acrescenta `isAnimation=YES` como o macOS), `os_signpost(.animationBegin, ...)`, `OSLog.signpostsEnabled`,
   `OSSignpostError.none` e `OSSignpostIntervalState` como classe não final com `_hasValue(id:isOpen:)` e
   `init(from:)` required, como no SDK. Teste: `os.o` compilado (swift-frontend 6.4.2 do Xcode, só compilação) e
   comparado com o `libswiftos.tbd` do MacOSX.sdk: de 764 para 585 nomes ausentes; nenhum ausente de
   `OSSignposter`/`OSSignpostIntervalState`. O resto é a máquina de `OSLogInterpolation`/`OSMetric`, que nenhum app do
   corpus pede. Não rodou na VM.
4. **System**: o swift-system 1.9.0 (Apache 2.0, SHA-256 fixado) compilado com o nome `System`, em
   `/System/Library/Frameworks/System.framework/Versions/A/System`, e `_System_Foundation`
   (`userland/sdk/swift-objc/System/SystemFoundation.swift`: `FilePath(URL)`, `URL(FilePath)`) em
   `libswift_System_Foundation.dylib`. O `_read(into:retryOnInterrupt:)` com `throws` da ABI do macOS 11-14 sai de
   `userland/sdk/swift-objc/System/SystemABI.swift` (o swift-system novo tirou o `throws`).
   Teste: os 31 nomes que eram stub saem de `System.o`/`_System_Foundation.o` (`llvm-nm`), com o swift-frontend 6.4.2.
   Não conferido: em qual dylib o macOS põe o `_System_Foundation` (não há app no
   corpus local que o importe); o carregador procura o nome em todas as imagens carregadas.
   Depois (2026-12-13), pelos `.tbd` do MacOSX.sdk: o módulo sai em `/usr/lib/swift/libswiftSystem.dylib` (o install
   name do `libswiftSystem.tbd`, que é o que os apps gravam no LC_LOAD_DYLIB) e o `System.framework` virou uma casca
   que reexporta essa dylib (LC_REEXPORT_DYLIB, aplicado por `tools/macho-reexport.py` depois do link, porque o
   linker do zig não aceita `-reexport_library`). O `_System_Foundation` sai como `libswiftSystem_Foundation.dylib`
   com `-module-link-name swiftSystem_Foundation`, os nomes do SDK. Entraram também o `_duplicate(as:retryOnInterrupt:)`
   com `throws` (ABI antiga, em `SystemABI.swift`) e o `SensitiveRawBuffer` (SPI do macOS 27, implementação própria em
   `SensitiveRawBuffer.swift`: memória zerada com `memset_s` no deinit). Teste: `System.o` compilado (swift-frontend
   6.4.2 do Xcode) e comparado com o `libswiftSystem.tbd` (840 nomes): falta só `$s6System13MachPortRightTL`, o
   descritor de um protocolo sem requisitos que nenhum app pede; os 50 nomes de `docs/lacunas/fernanda.md` estão no
   `.o`. Links feitos com o zig fora da árvore (`otool -l` mostra o LC_REEXPORT_DYLIB). Não rodou na VM.
5. ✅ **libdispatch reescrita** (`userland/libsystem/dispatch.c`, `dispatch_source.c`, `dispatch_data.c`, `dispatch_io.c`,
   `dispatch_plat.h`). Antes, todo `dispatch_async` rodava na hora, na thread de quem chamava. Agora:
   pool de threads por QoS (6 classes, normal e overcommit, cresce quando o trabalho bloqueia), filas serial,
   concorrente e workloop com barreira, hierarquia de destinos, suspend/resume/activate (filas inativas), `dispatch_sync`
   com caminho rápido e entrega na thread principal para filas presas a ela, `dispatch_async_and_wait`, `dispatch_after`
   e timers numa thread de prazos, `dispatch_apply` paralelo, grupos com prazo e notify, semáforos no futex, `dispatch_once`
   no futex, specifics pela cadeia de destinos, `dispatch_assert_queue*` de verdade (aborta como o macOS), finalizador na
   fila de destino, relógio de parede em `dispatch_time`/`dispatch_walltime`, `dispatch_async_swift_job`.
   Fontes: timer (com contagem de disparos perdidos), DATA_ADD/OR/REPLACE, READ, WRITE, PROC (saída), SIGNAL, VNODE
   (delete, write, extend, attrib, link, rename, revoke), MACH_RECV; MACH_SEND e MEMORYPRESSURE são aceitas e nunca disparam
   (o kernel não gera esses eventos). Dados: create/map/concat/subrange/apply/copy_region e `dispatch_data_empty`.
   `dispatch_io`: canal com fila serial, marca alta, barreira, `close` com STOP, cleanup no fim.
   Teste: `sh tools/dispatch_hosttest.sh` (Linux, 41 de 41, cinco rodadas seguidas) e `tools/runtime-block-task-teste.sh`.
   `userland/tests-dispatch` (Mach-O) não rodou: precisa da imagem (build proibido até o fim da frente).
6. **Overlay Dispatch**: `DispatchDataIterator` e `DispatchData.makeIterator()`; `dispatchPrecondition` e
   `_dispatchPreconditionTest` passam a chamar `dispatch_assert_queue*` (antes devolviam sempre verdadeiro).
   Teste: overlay compilado; os 3 nomes do iterador no `Dispatch.o`.
   Também: fonte MEMORYPRESSURE lê `SYS_VMCTL`/`MOS_VM_STATS` (nível do kernel, a cada ~1 s); QoS por thread
   (`pthread_get_qos_class_np`, `qos_class_self`) e workers do pool com a QoS da raiz; `pthread_introspection_hook_install`
   chamado na criação, início e fim da thread.
7. **Concurrency sobre o Dispatch**: conferir que o executor global do `libswift_Concurrency` real usa
   `dispatch_async_swift_job`/fila global com QoS, `Task.sleep` (`dispatch_after`), `MainActor` na fila principal.
8. ✅ **Unicode** de `swiftrt.c` (a stdlib Embedded e o caminho sem ObjC; a libswiftCore real tem a cópia interna dela):
   NFC/NFD, maiúscula/minúscula/título, mapeamentos especiais, quebra de grafema e de palavra e emoji estendido com
   as tabelas do próprio Swift 6.4.2 (`userland/third_party/swift-unicode`, Apache 2.0). Antes só ASCII/Latin-1 e
   nenhuma normalização. Teste: `tools/swiftrt_hosttest.c` 15/15 (é = e + U+0301, ç, α, armênio, ß -> SS, 😀).
9. ✅ **Runtime de blocos** (`objc.c`): a variável `__block` já no heap ganha referência em vez de nova cópia (o
   dispatch_async aninhado lia valor velho; 2 falhas do dispatchteste na VM). Teste: `tools/blocks_hosttest.sh` 3/3
   com blocos reais (2/3 com o código antigo). Os três testes de host entram no `tools/build.sh`.

10. **Compression** (`userland/sdk/swift-objc/Compression/Compression.swift`, `libswiftCompression.dylib`, compilado
    por `tools/build-swift-foundation-objc.sh` depois do Foundation): `Algorithm` (com `.lzbitmap`, `.brotli` e
    `CaseIterable`), `FilterOperation`, `FilterError`, `OutputFilter` e `InputFilter<D: DataProtocol>`. O corpo segue o
    overlay Compression do Swift 5.2.5 (Apache 2.0) sobre o `compression_stream_*` do libcompression do mOS
    (`userland/frameworks/libcompression/compression.c`, que entra no libSystem). O módulo clang `Compression` é um
    cabeçalho próprio (`userland/sdk/swift-objc/sdk/Compression/compression.h`, escrito pela API pública).
    No C, duas correções que o overlay expôs: (a) LZ4, LZFSE, LZMA e Brotli acumulam a entrada e só codificam no
    FINALIZE, e a saída inteira tinha de caber no `dst` de uma chamada (o filtro usa 64 KiB); agora a saída fica num
    buffer interno e sai em pedaços a cada `process`. (b) A decodificação de `.xz` e Brotli usa os decodificadores de
    fluxo do liblzma e do Brotli (antes, um buffer pequeno demais virava erro). LZBITMAP continua sem codec: o init do
    filtro lança `FilterError.invalidState`.
    Teste: `tools/compression_stream_hosttest.c` no host macOS (dst de 4 KiB, ida e volta dos 5 algoritmos com 300 KB
    mistos e 1 MiB de zeros, `.xz` corrompido dá erro, fluxo vazio): tudo ok; o código antigo falhava em LZ4, LZFSE,
    LZMA e Brotli. `compression_host.c` e `compression_libsystem_host.c` continuam passando (host macOS, com o
    liblzma do host). O overlay compilado no host contra o código do mOS (`swiftc` do Xcode, módulo com outro nome)
    fez ida e volta com `OutputFilter`/`InputFilter` nos 5 algoritmos. `Compression.o` (swift-frontend 6.4.2, flags do
    script) contra o `libswiftCompression.tbd`: os 70 nomes presentes. `compression.c` compila no alvo freestanding do
    libSystem. Não rodou na VM.
11. **XPC: API de sessões** (`userland/sdk/swift-objc/XPC/XPCSession.swift` e `XPCCoding.swift`, no
    `libswiftXPC.dylib`): `XPCSession` (inits por `xpcService:`/`machService:` com e sem `requirement:`, mensagens
    `XPCReceivedMessage` ou Decodable, `send`, `send` com resposta assíncrona, `sendSync`, `activate`, `cancel`,
    `setTargetQueue`, `setPeerRequirement`, `rejectPeer`, `auditToken`), `XPCListener` (por serviço, anônimo, com
    `requirement:`), `IncomingSessionRequest.accept`/`reject`, `XPCReceivedMessage` (`decode`, `reply`,
    `expectsReply`), `XPCRichError` e `XPCPeerRequirement`. Implementação própria sobre `xpc_session_*`,
    `xpc_listener_*`, `xpc_rich_error_*` e `xpc_peer_requirement_*` do `xpc.c`, por `@_silgen_name` (não há módulo C
    do XPC no include). As mensagens Codable usam uma codificação própria (contêiner com chaves -> dicionário XPC,
    sem chaves -> array; valor de topo sem chaves na chave `root`); o formato do macOS não é documentado.
    O overlay XPC passou a compilar depois do Dispatch em `tools/build-libswift-real.sh` (as assinaturas usam
    `DispatchQueue`) e liga no `libswiftDispatch`.
    Teste: `XPC.o` (swift-frontend 6.4.2, flags do `ov()`) contra o `libswiftXPC.tbd`: os 36 nomes de
    `docs/lacunas/fernanda.md` presentes (faltam 453 dos 634 do `.tbd`: `XPCDictionary`, `XPCEndpoint`,
    `XPCPeerHandler` e as variantes com eles). No host macOS, os mesmos fontes compilados como outro módulo e ligados
    à libxpc da Apple: ida e volta Codable (struct, enum com valores associados, `superEncoder`, erros de tipo e de
    intervalo) e uma sessão real com ouvinte anônimo no mesmo processo (`sendSync`, `send` com resposta, envio sem
    resposta, par recusado). Não rodou no mOS: o par sessão/ouvinte do `xpc.c` não foi exercitado por este overlay.
    Fora: `XPCDictionary` e as variantes com ele, `XPCEndpoint`, `XPCPeerHandler`, `handoffReply`, `isSync`,
    `senderSatisfies`, `XPCSession(fromConnection:)`/`extractConnection()` (pedem o tipo `xpc_object_t`).
12. **simd**: `simd_float3x3.init(simd_quatf)`, o único nome de `libswiftsimd` nas lacunas, já existe em
    `Quaternion.swift.gyb` do fonte. O overlay vazio da build antiga vinha do `module.modulemap` sem o módulo `simd`;
    o da árvore tem. Não conferido aqui: compilar o simd fora do `build-libswift-real.sh` pede o include que ele monta
    (`Darwin.C.tgmath`).

## Decisão: os `swift_*` do libSystem
O libSystem exporta ~209 `swift_*` de um runtime próprio (o caminho sem ObjC, usado pelo código C de SwiftUI/OpenBot do
próprio libSystem, que é ELF estático e não alcança a dylib). Ficam exportados: os binários da Apple ligam em dois
níveis e acham o `libswiftCore` pelo ordinal, e desde o PR #232 toda dylib Swift do mOS também. Só a busca plana cai neles.

## Fora da frente (avisado ao dono)
- Extensões Foundation sobre tipos da stdlib (`$sSS10FoundationE…`, bridging `NSNumber`, `Duration.TimeFormatStyle`):
  Eduardo. `$ss5ErrorMp` apontado por `fdn_meta.S` é o endereço do stub do libSystem, não o descritor do `libswiftCore`;
  a conformidade a `Error` registrada ali nunca casa com o protocolo real.
- `DispatchData: DataProtocol` (`$s8Dispatch0A4DataV10Foundation0B8ProtocolADMc`) é definido no módulo Foundation: Eduardo.
- CloudKit sobre stdlib (`CKErrorCode`, `CKRecordValueProtocol`): Natalia. Network/`nw_*`: Patricia. libc/libm `*l`: Leonardo.

## Testes
Sem `tools/build.sh` até a frente fechar (REGRAS.md). Cada item tem teste de host próprio, citado acima quando pronto.

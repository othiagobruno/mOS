# Bootstrap, launchd, XPC e Launch Services

No macOS, os serviços se acham pelo nome: um processo registra uma porta Mach no bootstrap, e outro a procura (`bootstrap_look_up`). O launchd é o dono do bootstrap e inicia os serviços sob demanda. O XPC é um protocolo de mensagens por cima disso. O mOS reproduz as três peças, com uma diferença: **o bootstrap mora no kernel**, não no launchd.

```mermaid
sequenceDiagram
    participant L as launchd do mOS (userland/init.c)
    participant K as bootstrap no kernel (machipc.c)
    participant S as serviço (xpc_main)
    participant C as cliente (xpc_connection_create_mach_service)
    L->>K: MACH_BS_RESERVE "com.exemplo.svc"
    C->>K: bootstrap_look_up
    K-->>C: direito de envio
    C->>K: mach_msg (1ª mensagem)
    K-->>L: chega mensagem no nome reservado
    L->>S: inicia o job
    S->>K: bootstrap_check_in (leva o direito com a fila)
    S-->>C: resposta (dicionário XPC)
```

## Bootstrap

- Fica em `bootstrap_op` ([kernel/proc/machipc.c](../../../kernel/proc/machipc.c)), syscall `SYS_MACH_BOOTSTRAP` (82). É **global**: um namespace só para o sistema todo, sem subsets por sessão ou por usuário.
- Até 256 nomes, de até 128 bytes (`bs_reg`).
- Operações: `register`, `look_up`, `check_in` e `MACH_BS_RESERVE` (reserva do launchd). A porta de bootstrap em userland é 0x303.
- `bootstrap_parent` existe no libSystem.

## launchd

O launchd do mOS é o `init` ([userland/init.c](../../../userland/init.c)). Ele lê:

1. arquivos `.servico` do mOS em `/Sistema/Biblioteca/LaunchDaemons` (formato `chave=valor`);
2. plists XML do launchd em `/System/Library/LaunchDaemons`, `/Library/LaunchDaemons`, `/Library/LaunchAgents`, `~/Library/LaunchAgents` e `Contents/Library/LaunchAgents|LaunchDaemons` dentro dos apps em `/Aplicativos`.

Chaves aceitas: `Label`, `Program`, `ProgramArguments`, `MachServices`, `RunAtLoad`, `KeepAlive` (inclusive o dicionário com `SuccessfulExit` e `Crashed`), `EnvironmentVariables`, `WorkingDirectory`, `StandardInPath` (padrão `/dev/null`), `StandardOutPath`, `StandardErrorPath`, `Disabled`, `StartInterval` e `ThrottleInterval`.

Chaves que não existem: `StartCalendarInterval`, `WatchPaths`, `QueueDirectories` e `Sockets`. Por isso `launch_activate_socket` ([launchdata.c](../../../userland/libsystem/launchdata.c)) nunca devolve descritores, e `launch_get_fd` dá −1.

Ativação sob demanda: cada nome de `MachServices` é reservado no bootstrap com `MACH_BS_RESERVE`. O launchd guarda o direito de recepção e inicia o job na primeira mensagem. O `check_in` do daemon leva o direito com a fila. Quando o daemon termina, o kernel devolve o direito ao launchd, e a próxima mensagem o inicia de novo. Os clientes não percebem nada.

O controle (`launchctl`, `SMAppService`, os XPC services de dentro dos bundles) é um serviço Mach do próprio launchd, com o protocolo em `svcproto.h`. Do lado do app: [launchdata.c](../../../userland/libsystem/launchdata.c) (`launch_msg`, `launch_data_*`, `vproc_transaction_*`), [smjob.c](../../../userland/libsystem/smjob.c) e [smlogin.c](../../../userland/libsystem/smlogin.c). O guia de serviços do sistema está em [../../servicos.md](../../servicos.md).

## XPC

[xpc.c](../../../userland/libsystem/xpc.c) (2069 linhas em 13/12/2026) implementa a libxpc:

- **Objetos:** null, bool, int64, uint64, double, date, data, string, uuid, array, dictionary, error. Criar, ler, copiar, comparar, hash, descrição, `apply` com blocos, retain/release. São objetos ObjC da classe `OS_xpc_object`, então ARC e Swift funcionam neles.
- **Conexões:** o ouvinte (`XPC_CONNECTION_MACH_SERVICE_LISTENER`) faz `bootstrap_check_in`; o cliente faz `bootstrap_look_up`. Achando o serviço, os dois lados trocam dicionários por `mach_msg`.
- **O formato no fio é próprio do mOS**, não o binário da libxpc da Apple. Os dois extremos têm de usar a libxpc do mOS. Na prática é sempre assim, porque todo processo Mach-O no mOS usa este libSystem.
- Serviço inexistente: depois do `resume`, o handler recebe `XPC_ERROR_CONNECTION_INVALID` uma vez, como no macOS. Serviço que morre: o cliente recebe `INTERRUPTED`, e o próximo envio reconecta.
- `xpc_main` faz `check_in` de `XPC_SERVICE_NAME` (ou do `CFBundleIdentifier`). Os XPC services de um bundle (`Contents/XPCServices`) são registrados no launchd na hora da abertura.
- Direitos de porta no dicionário (`xpc_dictionary_set_mach_send`) viajam como descritor `COPY_SEND`.
- `xpc_pipe_*` e event streams (`xpc_set_event_stream_handler`) existem, no fio do mOS. Não há o launchd de eventos da Apple.
- `NSXPCConnection` faz proxy remoto por cima dessas conexões: o seletor e os argumentos atravessam o processo, e o objeto exportado responde.
- `xpc_shmem_create`/`xpc_shmem_map` ([corpus2.c](../../../userland/libsystem/corpus2.c)) fazem **cópia**, não memória compartilhada.
- Não existem a API nova de macOS 14 (`xpc_session_*`, `xpc_listener_*`) nem `xpc_activity_*`.

## Launch Services e Gatekeeper

- [kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c) instala e registra apps: lê o Info.plist com [plist.c](../../../kernel/compat/plist.c), guarda bundle id, tipos de documento e esquemas de URL.
- [kernel/compat/bundlereg.c](../../../kernel/compat/bundlereg.c) (`br_vfs_announce`) registra os XPC services e o plugin de autorização de um `.app`. O plugin **não é carregado** e não recebe privilégio.
- [kernel/compat/gatekeeper.c](../../../kernel/compat/gatekeeper.c): um app com o xattr `com.apple.quarantine` sem a marca de aprovado (0x0040) abre o alerta "“X” é um app baixado da Internet. Tem certeza de que deseja abri-lo?", com quem baixou e quando. Abrir grava a marca; Cancelar não abre. **Não há conferência de assinatura nem de notarização**: o aviso é só o da origem.
- `ls_install_app` recusa pacotes com `SC_Info` (apps da App Store com FairPlay): devolve −2 e registra `traz SC_Info (App Store / FairPlay); o mOS não copia nem contorna`. Veja [versoes-e-retrocompatibilidade.md](versoes-e-retrocompatibilidade.md).

## Testado onde

| Teste | Onde | Resultado registrado |
|---|---|---|
| `xpctest` (conexões entre processos) | `machotest` | 24/24 ([../../compat-apps.md](../../compat-apps.md)) |
| `tools/xpctest.c` (registro do `bundlereg`) | host | 34/34 ([../../instalacao-runtime.md](../../instalacao-runtime.md)) |
| `launchdata` | host | 14/14 ([../../darwin-bsd-mach.md](../../darwin-bsd-mach.md)) |
| Gatekeeper | host | [tools/gatekeepertest.c](../../../tools/gatekeepertest.c): 11/11 ok (13/12/2026) |
| `launchdteste` | VM | existe, sem placar registrado |

## O que não existe

- Bootstrap por sessão ou por usuário (subsets).
- Chaves de launchd `StartCalendarInterval`, `WatchPaths`, `QueueDirectories` e `Sockets`.
- Compatibilidade de fio com a libxpc da Apple.
- `xpc_session`, `xpc_listener`, `xpc_activity`; `xpc_shmem` de verdade.
- Verificação de assinatura, notarização e plugins de autorização.

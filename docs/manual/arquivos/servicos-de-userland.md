# Serviços de userland: launchd, notifyd, logd, configd e itens de início

O primeiro processo de usuário é `/Sistema/Programas/init` ([userland/init.c](../../../userland/init.c)), iniciado pelo
kernel com `proc_spawn` depois do `vfs_init`. Ele faz o papel do `launchd`. Os daemons são programas nativos do mOS
([userland/*.c](../../../userland/), ELF freestanding em `/Sistema/Programas`) e falam com os processos por mensagens Mach.
O documento antigo [../../servicos.md](../../servicos.md) traz a parte de XPC e a lista de APIs da libSystem. Esta página
resume e corrige o que mudou.

## launchd (`userland/init.c`)

| Limite | Valor |
|---|---|
| Jobs | 64 (`MAX_JOBS`) |
| Argumentos por job | 16 (`MAX_ARGS`) |
| Variáveis de ambiente por job | 16 (`MAX_ENV`) |
| Serviços Mach por job | 16 (`MAX_SVC`) |
| Revarredura das pastas | a cada 5 s |
| Desistir de reiniciar | 5 reinícios com menos de 10 s de vida cada (`init.c`, no `reaper`) |
| Sob demanda que morre logo | espera 1 s × número de quedas antes de tentar de novo; com 10 quedas seguidas, não sobe mais |

### Onde procura jobs

Na subida, nesta ordem:

1. `/Sistema/Biblioteca/LaunchDaemons` (formato `.servico` e plist);
2. `/System/Library/LaunchDaemons`, `/Library/LaunchDaemons`, `/Library/LaunchAgents`;
3. `/Users/<cada usuário>/Library/LaunchAgents`;
4. `Contents/Library/LaunchAgents` e `Contents/Library/LaunchDaemons` de cada `.app` em `/Aplicativos`;
5. os serviços XPC de cada `.app` em `/Aplicativos` ([kernel/include/bundlereg.inc](../../../kernel/include/bundlereg.inc)),
   registrados como jobs sob demanda com o nome Mach igual ao `CFBundleIdentifier`. Os plugins de autorização
   (`SecurityAgentPlugins`) só vão para o log;
6. os itens de início, em `/Users/<cada usuário>/Library/Preferences/com.mos.loginitems`.

Do passo 2 em diante, a varredura se repete a cada 5 s e acrescenta o que apareceu.

Não há separação entre daemon e agente, nem entre usuários: **todo job roda como o uid 501**, como qualquer processo
([contas-e-seguranca.md](contas-e-seguranca.md)).

### Formato `.servico`

Linhas `chave=valor`, só em `/Sistema/Biblioteca/LaunchDaemons`:

```
Programa=relogiod        # nome em /Sistema/Programas ou caminho absoluto (obrigatório)
Argumentos=10            # opcional
ManterVivo=sim           # reinicia ao terminar, com o limite acima
AtrasoMs=2500            # espera antes de iniciar (apps que precisam do desktop)
Entrada=/dev/null        # stdin; sem ela, o terminal do console
```

O `.servico` do repositório ([root/mOS/Sistema/Biblioteca/LaunchDaemons/](../../../root/mOS/Sistema/Biblioteca/LaunchDaemons/)):
`com.mos.relogio.servico` (`relogiod 10`, mantido vivo). O app de exemplo `statusbar-demo` e o `com.mos.statusbar.servico`
saíram em 2026-12-14: a janela "Status" abria em todo boot e tomava o foco.

### Plist do launchd

Formatos XML e binário (`bplist00`), pelo leitor [userland/plistmini.h](../../../userland/plistmini.h). Chaves lidas:
`Label`, `Program`, `ProgramArguments`, `BundleProgram` (relativo ao `.app` que contém o plist, para o `SMAppService`),
`MachServices`, `RunAtLoad`, `KeepAlive`, `EnvironmentVariables`,
`WorkingDirectory`, `StandardInPath` (padrão `/dev/null`, como no launchd), `StandardOutPath`, `StandardErrorPath`,
`Disabled`, `StartInterval` e `ThrottleInterval`.

Regras de [kernel/include/launchjob.inc](../../../kernel/include/launchjob.inc), testadas no host por
[tools/launchjobtest.c](../../../tools/launchjobtest.c):

| Chave | Comportamento |
|---|---|
| `KeepAlive = true` | reinicia sempre (`LJ_KEEP_ALWAYS`) |
| `KeepAlive.SuccessfulExit = true` / `false` | reinicia enquanto sair com 0 / com status diferente de 0. Implica `RunAtLoad` |
| `KeepAlive.Crashed = true` | reinicia quando morre por sinal. Sozinho, não inicia o job |
| `ThrottleInterval` | espera entre o último início e o próximo. **Ausente: 1 s** (o launchd da Apple usa 10 s) |
| `StartInterval` | dispara a cada N s. Se o job ainda roda no disparo, aquele disparo é pulado |
| `MachServices` | cada nome é reservado no bootstrap do kernel (`MACH_BS_RESERVE`). A primeira mensagem inicia o job; o `bootstrap_check_in` do daemon leva o direito com a fila. Quando o daemon termina, o kernel devolve o direito ao launchd |

### Controle

Serviço Mach `com.apple.launchd.mos` (`LAUNCHD_SERVICE`, [userland/svcproto.h](../../../userland/svcproto.h)), operações
`LC_LIST`, `LC_LOAD`, `LC_UNLOAD`, `LC_START`, `LC_STOP`, `LC_SUBMIT` (serviço sob demanda, usado pelo XPC dentro de bundles),
`LC_PRINT`, `LC_REMOVE`. Quem usa: `/usr/bin/launchctl` ([userland/cli-macos/launchctl.c](../../../userland/cli-macos/launchctl.c):
`list`, `load [-w]`, `unload`, `start`, `stop`, `remove`, `print`, `bootstrap`, `bootout`, `kickstart`, `enable`,
`disable`), o `SMAppService` e a libxpc da libSystem.

## Itens de início ([kernel/include/loginitem.inc](../../../kernel/include/loginitem.inc))

- Arquivo `~/Library/Preferences/com.mos.loginitems`: um caminho absoluto por linha, sem `..` e sem quebra de linha. Até 64
  itens (`LI_MAX`).
- Quem grava: a libSystem ([userland/libsystem/loginitems.c](../../../userland/libsystem/loginitems.c)), chamada por
  `LSSharedFileList*` e `SMAppService`, e Ajustes > Geral > Itens de Início.
- O launchd reconcilia a lista com jobs de rótulo `mos.login.<app>`: um item novo vira job, um removido é descarregado, e
  um app que já está rodando não sobe de novo.
- Testes de host: [tools/loginitemtest.c](../../../tools/loginitemtest.c) e [tools/smlogintest.c](../../../tools/smlogintest.c).

## Daemons

Os três têm plist em [root/mOS/Sistema/Biblioteca/LaunchDaemons/](../../../root/mOS/Sistema/Biblioteca/LaunchDaemons/), com
`ProgramArguments` e `MachServices` e sem `RunAtLoad` nem `KeepAlive`. Ou seja, **sobem sob demanda**, na primeira mensagem.

| Daemon | Linhas | Nome Mach | O que faz |
|---|---|---|---|
| [notifyd](../../../userland/notifyd.c) | 109 | `com.apple.system.notification_center` | `notify(3)`: estado de 64 bits e geração por nome (até 512 nomes, 1024 registros); avisos por porta e por sinal |
| [logd](../../../userland/logd.c) | 110 | `com.apple.system.logger` | recebe `os_log`, `syslog` e `asl`. Store `/private/var/db/diagnostics/mos-log.txt` (uma linha por evento, campos separados por tab), girando em 2 MiB para `mos-log.0.txt`. O que vem de syslog/asl também vai para `/private/var/log/system.log` no formato BSD. Lido por `/usr/bin/log show` |
| [configd](../../../userland/configd.c) | 324 | `com.apple.SystemConfiguration.configd` | `SCDynamicStore`: até 256 chaves. A cada 3 s lê a rede do kernel (`MOS_NET_INFO`) e publica as chaves do macOS (`State:/Network/Global/IPv4`, `.../DNS`, `.../Proxies`, interface `en0`, `Setup:/System`). Proxies de `/Library/Preferences/SystemConfiguration/preferences.plist`. Avisa quem observa (chaves ou regex) e posta `com.apple.system.config.network_change` no notifyd |

O `os_log` do mOS **não esconde valores `%{private}`** ([../../servicos.md](../../servicos.md)). O store é texto legível por
qualquer processo.

`/private`, `/private/var/db` e `/private/var/log` são criados pelo próprio launchd na subida. Eles persistem como qualquer
pasta do sistema quando a gravação está ligada.

## Testes

| Teste | Estado nesta revisão (Mac arm64, Apple clang 21, 13 dez. 2026) |
|---|---|
| [tools/launchjobtest.c](../../../tools/launchjobtest.c) (regras de `KeepAlive`, `StartInterval`, `ThrottleInterval`, `launchctl list`) | **51 checagens, 0 falhas** |
| [tools/loginitemtest.c](../../../tools/loginitemtest.c) | **25/25 PASS** |
| [tools/smlogintest.c](../../../tools/smlogintest.c), [tools/launchdata_host.c](../../../tools/launchdata_host.c) | não rodados |
| `LaunchdTeste.app` ([userland/tests-launchd/cliente.c](../../../userland/tests-launchd/cliente.c), `tools/build-launchdtest.ps1`): XPC sob demanda, reinício, XPC de bundle, notify, `os_log` e `log show`, configd, `launchctl list` | teste de ponta a ponta em QEMU descrito em [../../servicos.md](../../servicos.md); sem registro de resultado nesta revisão |

Comandos usados:

```sh
gcc -std=c11 -Wall -Wextra -O1 -Iuserland -Ikernel/include tools/launchjobtest.c -o /tmp/launchjobtest && /tmp/launchjobtest
gcc -std=c11 -Wall -Wextra -O1 -D_GNU_SOURCE -Ikernel/include tools/loginitemtest.c -o /tmp/loginitemtest && /tmp/loginitemtest
```

## O que não existe

- Domínios por usuário de verdade (`gui/501` e `system` são aceitos pelo `launchctl` como nomes, mas tudo roda no mesmo uid).
- `UserName`, `GroupName`, `Sockets`, `WatchPaths`, `QueueDirectories`, `StartCalendarInterval`: não estão na lista de chaves
  lidas pelo `init.c`.
- Isolamento de logs por processo ou ocultação de dados privados no `os_log`.

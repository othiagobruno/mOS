# Contas, senhas, credenciais, Keychain e preferências

Esta página diz o que cada mecanismo protege e, com a mesma ênfase, o que ele **não** protege. Resumo dos limites:

- **A senha não cifra o disco.** Nada no mOS é cifrado em repouso de forma que resista a quem lê o disco.
- **Todo processo roda como o uid 501.** Bits de permissão e ACL separam o usuário do `root`, mas não um app de outro.
- **O Keychain é cifrado com uma chave que fica no mesmo disco, ao lado do arquivo.**
- **Não há assinatura de código, notarização, sandbox nem elevação de privilégio.**

## Contas ([kernel/lib/account.c](../../../kernel/lib/account.c), [account.h](../../../kernel/include/account.h))

Cada conta é um arquivo de texto `/Sistema/Biblioteca/Usuarios/<nome>.conta`:

```
NomeCompleto=Ana Souza
Admin=1
Formato=2
Algoritmo=PBKDF2-HMAC-SHA256
Sal=<16 bytes em hex>
Hash=<32 bytes em hex>
Iteracoes=<n>
```

| Formato | Derivação | Uso |
|---|---|---|
| 2 | PBKDF2-HMAC-SHA256, sal de 16 bytes do CSPRNG, iterações calibradas no hardware para cerca de 250 ms, entre 100 000 e 2 000 000 | toda conta nova |
| 1 | SHA-256 iterado 20 000 vezes (H0 = SHA256(sal‖senha), Hi = SHA256(Hi−1‖sal‖senha)) | só verificação; a conta é migrada para o formato 2 ao entrar |

- A comparação do hash é em tempo constante. Um arquivo com `Iteracoes` adulterado abaixo do piso nunca verifica
  (`test_accounts` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c)).
- Nome: 1 a 31 caracteres de `[A-Za-z0-9._-]`, sem começar por `.` ou `-`. `root`, `Shared` e `Visitante` são reservados
  (sem distinguir maiúsculas).
- Senha: 8 a 60 caracteres (o assistente aplica `account_password_ok`).
- `Visitante` existe só no Live efêmero (`sysstate_guest_allowed`), sem senha.
- Sem gerador aleatório de hardware (`crypto_rng_hw`: RDSEED/RDRAND), nenhuma senha é criada. O Live efêmero entra sem
  senha. Persistência e primeiro boot instalado bloqueiam a criação (`test_no_hw_rng`).
- A verificação pela syscall `SYS_ACCOUNT` (`MOS_ACCT_VERIFY`, usada por CSIdentity, DirectoryService e pelo app de
  scripts) bloqueia por 30 s depois de 5 erros seguidos ([kernel/proc/process.c](../../../kernel/proc/process.c)).
- As contas não são copiadas pelo instalador nem pela atualização, e o `mkimg` recusa `.conta` no staging.

**Limite:** o `.conta` é legível por qualquer processo (todos são 501). Ele guarda o hash, não a senha, mas permite ataque
de dicionário offline contra o PBKDF2. O comentário do próprio código diz que as iterações são "decisão de engenharia, não
uma garantia de segurança contra ataque offline".

## Credenciais de processo ([kernel/proc/cred.c](../../../kernel/proc/cred.c), [process.c](../../../kernel/proc/process.c))

- Todo processo nasce com `uid = euid = suid = 501`, gid 20 (`proc_spawn_in`).
- `cred_seteid` só aceita trocar o uid efetivo para o real, o salvo ou o atual. Não há `setuid` para 0, binário setuid
  nem `sudo`.
- Arquivos sem modo próprio aparecem como 0644 e pastas como 0755, dono 501:20 (`mode_stat`).
- O VFS aplica bits POSIX, sticky bit e ACL `kauth_filesec` ([kernel/lib/vfsperm.c](../../../kernel/lib/vfsperm.c)). Testado no
  host pelo [tools/vfsmeta_test.c](../../../tools/vfsmeta_test.c) (147/0 nesta revisão). O teste
  [tools/cred_host.c](../../../tools/cred_host.c) roda dentro do `tools/build.sh`.

Como todo processo do usuário tem o mesmo uid, as permissões só fazem diferença para arquivos de `root` (como `/tmp`,
1777) e para o que um app marca explicitamente com ACL.

## Keychain ([userland/libsystem/security.c](../../../userland/libsystem/security.c))

O que funciona: `SecItemAdd/CopyMatching/Update/Delete` para `kSecClassGenericPassword` e `kSecClassInternetPassword`, a
API antiga `SecKeychain*Password*`, e o `/usr/bin/security` ([userland/cli-macos/security.c](../../../userland/cli-macos/security.c)).

| Arquivo | Conteúdo |
|---|---|
| `~/Library/Keychains/mos-keychain.txt` | versão 2: cabeçalho `mOS-keychain 2\n` + ciphertext (HMAC-SHA256 em modo contador + MAC) |
| `~/Library/Keychains/mos-keychain.key` | 32 bytes de RDSEED/RDRAND, arquivo 0600, pasta 0700 |

Migrações: um arquivo versão 2 antigo, cifrado com uma chave derivada do nome de login, é aberto uma vez e regravado com a
chave nova. Um arquivo versão 1 (texto puro) é lido e vira versão 2 na gravação seguinte.

**Limites:**

- A chave fica no mesmo disco, na pasta ao lado. Quem lê o disco, ou qualquer processo do usuário, lê a chave e o arquivo.
  A cifra só impede que o arquivo seja lido sozinho, sem a pasta.
- `SecKeychainLock` retorna sucesso e não tranca nada. A senha de login não participa da cifra.
- Não há `kSecClassKey` persistente nem grupos de acesso: qualquer app lê os itens de qualquer outro.

## Assinatura de código e Authorization

- `SecCodeCheckValidity` e afins devolvem `errSecCSUnsigned`: o mOS trata todo código como não assinado e não lê
  `LC_CODE_SIGNATURE`.
- `AuthorizationCreate` funciona, mas pedir direitos (`AuthorizationCopyRights`, ou `kAuthorizationFlagExtendRights` na
  criação) devolve `errAuthorizationDenied`. Nenhum app ganha privilégio.
- O aviso de app baixado olha só o xattr de quarentena ([launch-services.md](launch-services.md#aviso-de-app-baixado-o-gatekeeper)).

## Preferências

| O quê | Onde | Formato |
|---|---|---|
| Idioma e teclado do sistema | `/Sistema/Biblioteca/Preferencias/com.mos.sistema.cfg` (`idioma=pt\|en`, `teclado=abnt2\|us`) | texto |
| Dock, tags, atualização, argumentos | `/Sistema/Biblioteca/Preferencias/com.mos.*.cfg` | texto |
| Apps de macOS (`NSUserDefaults`, `CFPreferences`) | `~/Library/Preferences/<domínio>.plist` | plist XML, sem cifra ([../../userspace-sistemas.md](../../userspace-sistemas.md)) |
| Escolhas do Launch Services | `~/Library/Preferences/com.apple.LaunchServices/com.apple.launchservices.secure.plist` | plist |
| Itens de início | `~/Library/Preferences/com.mos.loginitems` | ver [servicos-de-userland.md](servicos-de-userland.md) |

`Preferencias` não entra no payload de instalação. O instalador grava só o `com.mos.sistema.cfg` com o idioma e o teclado
escolhidos (fase PREFS).

## Gravação em disco

A barreira mais forte do sistema não é de conta, é de armazenamento: **nenhum disco físico grava sem uma faixa liberada**,
e as liberações são poucas e estreitas (partição de origem com estado certo, volume com consentimento, destino da
instalação confirmado por digitação). Ver [live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md#política-de-escrita)
e [../drivers/armazenamento.md](../drivers/armazenamento.md).

## Testes

| Teste | Estado |
|---|---|
| `test_accounts`, `test_no_hw_rng`, `test_crypto`, `test_entropy` em [kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c) | só com `-DMOS_UNIT_TESTS`; não rodados nesta revisão |
| autoteste de `account.c` (bloco com `T(...)`: visitante sem senha, senha certa/errada, troca de senha) | idem, dentro do kernel |
| [tools/keychain-hosttest.sh](../../../tools/keychain-hosttest.sh) | não linka no Mac arm64 nesta revisão (os símbolos `kSecAttrAccessible*_cs` do teste não resolvem com o Apple clang); escrito para Linux/gcc |
| [tools/cred_host.c](../../../tools/cred_host.c) | roda no `tools/build.sh` |

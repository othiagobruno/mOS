# Hierarquia do sistema

A raiz `/` do mOS é a pasta `\mOS\` do volume FAT de onde o sistema subiu. `\EFI\` fica fora da árvore. Os nomes das
pastas do próprio mOS são em português (`/Sistema`, `/Aplicativos`, `/Users/<nome>/Documentos`), e convivem com os
caminhos que os apps de macOS esperam (`/System/Library/Frameworks`, `/usr/lib`, `~/Library`). Os dois conjuntos são pastas
diferentes: não há alias entre `/Aplicativos` e `/Applications`, nem entre `/Sistema/Biblioteca` e `/System/Library`. A
libSystem não traduz caminhos (`cx_path`, [userland/libsystem/libc.c](../../../userland/libsystem/libc.c)). O Launch Services
procura apps nas duas ([launch-services.md](launch-services.md)).

## Árvore

```
/                                   = \mOS\ no volume FAT de origem
├── Aplicativos/                    apps instalados pelo usuário (no build, vazio: ver "apps.img")
├── Sistema/
│   ├── Programas/                  ELF do próprio mOS: init (launchd), configd, logd, notifyd, relogiod, sh, wc, testes
│   ├── Firmware/                   firmware de dispositivos (amdgpu, intel, rtl_bt, rtl_nic, rtw88), com licenças
│   ├── Biblioteca/
│   │   ├── Fontes/                 JetBrains Mono, Noto Sans Arabic/Hebrew/JP/KR/SC (licenças OFL junto)
│   │   ├── Icones/                 250 itens
│   │   ├── LaunchDaemons/          serviços do sistema (.plist e .servico)
│   │   ├── a64/                    a64rt.mos (tradutor ARM64) e libSystem.mos arm64
│   │   ├── Horizonte/Chromium.app  motor do navegador Horizonte, quando presente
│   │   ├── Usuarios/<nome>.conta   contas (não entram no payload)
│   │   ├── Preferencias/           com.mos.sistema.cfg (idioma, teclado), dock, tags, atualizacao... (não entram no payload)
│   │   ├── Logs/kernel.log         log do kernel, regravado a cada 5 s (não entra no payload)
│   │   ├── estado-sistema          LIVE | LIVE_PERSISTENTE | PRIMEIRO_BOOT | INSTALADO | INSTALANDO
│   │   ├── chave-atualizacao.pub   chave Ed25519 das atualizações (posta pelo mkimg)
│   │   └── versao.txt              gravado pelo vfs_init em todo boot
│   ├── Instalacao/manifesto.txt    manifesto do payload (só na imagem do mkimg)
│   └── Atualizacao/                área de trabalho do atualizador (fora do VFS)
├── System/Library/Frameworks/      frameworks em arquivo: Virtualization, StoreKit, WebKit, SafariServices, CryptoKit, CoreImage...
├── usr/
│   ├── bin/                        ferramentas Mach-O de userland/cli-macos
│   ├── sbin/                       installer, pkgutil
│   ├── lib/                        libc++.1, libz.1, libsqlite3, libcurl.4, libxml2.2, libexpat.1, libicucore.A, swift/
│   └── share/                      zlib, curl (cacert.pem), icu (icudt74l.dat), libxml2, expat
├── etc/resolv.conf                 nameserver 10.0.2.3 (o DNS do QEMU)
├── Users/
│   └── <nome>/                     Mesa, Documentos, Downloads, Imagens, Música, .Lixeira, Library/...
├── Volumes/<rótulo>/               discos e imagens montados (não persistem)
├── tmp/                            1777, não persiste; /tmp/.orfaos guarda arquivos apagados com fd aberto
└── .vfsmeta                        metadados (xattrs, ACL, flags, inodes, id de FSEvents)
```

Fonte de cada parte:

| Parte | Vem de |
|---|---|
| `Sistema/Biblioteca/{Fontes,Icones,LaunchDaemons}`, `etc/` | [root/mOS/](../../../root/mOS/) no repositório |
| `Sistema/Programas/*` | cada [userland/*.c](../../../userland/), compilado como ELF freestanding, base `0x400000000000` ([tools/build.sh](../../../tools/build.sh)) |
| `usr/bin`, `usr/sbin` | [userland/cli-macos/*.c](../../../userland/cli-macos/), compilados como Mach-O x86_64 |
| `usr/lib/*.dylib` | scripts `tools/build-lib*.sh`, `build-sqlite.sh`, `build-libcurl.sh`; universais x86_64 + arm64 (`tools/lipo-mos.py`) |
| `System/Library/Frameworks/*` | `tools/build-frameworks-objc.sh`, `build-coreimage.sh` e outros |
| `Sistema/Firmware` | [firmware/](../../../firmware/) |
| `Users/Visitante/{Documentos,Imagens}` | [root-live/mOS/](../../../root-live/mOS/), só como overlay Live da imagem (10 arquivos de exemplo) |
| pastas vazias de `/Users/Visitante`, `/tmp`, `/Aplicativos` | `vfs_init` ([kernel/lib/vfs.c](../../../kernel/lib/vfs.c)), em todo boot |

`Foundation`, `AppKit` e os demais frameworks que o carregador resolve por nome não existem como arquivo: o
[macho.c](../../../kernel/compat/macho.c) liga `/System/Library/Frameworks/{Foundation,AppKit,...}` à libSystem embutida no
kernel. Só os frameworks da tabela acima estão em disco.

## Pasta pessoal

`account_ensure_dirs` ([kernel/lib/account.c](../../../kernel/lib/account.c)) cria, para cada conta:

```
~/Mesa  ~/Documentos  ~/Downloads  ~/Imagens  ~/Música  ~/.Lixeira
~/Library/Preferences  ~/Library/Application Support  ~/Library/Logs
~/Library/Saved Application State  ~/Library/Caches  ~/Library/LaunchAgents
```

A conta do Live efêmero é `Visitante` (`/Users/Visitante`, constante `HOME` em `vfs.c`). Outras contas usam
`/Users/<nome>` por `account_home()`.

## O que persiste e o que não

`tracked_path` ([kernel/fs/persist.c](../../../kernel/fs/persist.c)) decide o que o `persist` grava no disco, quando a gravação
está ligada ([live-persistencia-e-instalacao.md](live-persistencia-e-instalacao.md)):

| Caminho | Persiste? |
|---|---|
| `/Volumes/...` | não (o disco é do volume, ver [volumes-externos.md](volumes-externos.md)) |
| `/tmp/...` | não |
| `/Sistema/Atualizacao/...` | não pelo `persist`: o atualizador grava direto ([atualizacao.md](atualizacao.md)) |
| `.vfsmeta` | não pelo laço normal: tem gravação própria |
| todo o resto | sim |

## O que o payload de instalação pode conter

O instalador e o `mkimg` recusam no payload as áreas pessoais e de estado (`install_path_allowed` em
[kernel/fs/install.c](../../../kernel/fs/install.c), `validate_staging` em [tools/mkimg.c](../../../tools/mkimg.c)):

- `/mOS/Users`
- `/mOS/Sistema/Biblioteca/Usuarios`, `Logs`, `Preferencias` e `estado-sistema`
- `/mOS/Sistema/Instalacao` e `/mOS/Sistema/Atualizacao`
- `/mOS/tmp`, `/mOS/Volumes`
- arquivos `.conta`, `.log` e pastas `.Lixeira`
- caminhos com `..`, `\` ou `//`
- só no `mkimg`: `.DS_Store` e `Thumbs.db`

## Apps de terceiros: `apps.img`

O `build.sh` apaga `$ESP/mOS/Aplicativos` antes de gerar a imagem. Os apps de terceiros usados nos testes vão para um disco
de dados à parte, `build/apps.img`, gerado por `tools/build-apps-img.sh` com `mkimg --dados MOS-APPS`. Esse disco aparece
em `/Volumes/MOS-APPS/Aplicativos` ([../../disco-de-apps.md](../../disco-de-apps.md)). Os apps nativos do mOS (Arquivos,
Ajustes, Terminal, Horizonte) são código do kernel ([kernel/apps/](../../../kernel/apps/)), não arquivos.

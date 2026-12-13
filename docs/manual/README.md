# Manual do mOS

Documentação técnica do mOS, organizada por camada do sistema. O manual é para quem quer entender como o sistema funciona por dentro e contribuir com ele. Quem só quer gravar o pendrive e instalar pode começar por [arquivos/live-persistencia-e-instalacao.md](arquivos/live-persistencia-e-instalacao.md).

A página [site/index.html](site/index.html) é a versão visual da visão geral, com capturas de tela do sistema rodando no QEMU. Abra o arquivo direto no navegador.

## Como ler

Todas as áreas seguem a regra do projeto: só se afirma o que o código ou um registro de teste sustenta. Cada recurso diz se está **implementado e testado** (e onde: teste de host, QEMU, hardware real), se é **stub ou parcial**, ou se **não existe**. Quando um documento antigo de `docs/` discorda do código, vale o código, e cada área lista as divergências no fim do próprio README.

Os documentos soltos em `docs/` (planos, pendências, registros de sessão) continuam valendo como histórico e como a fonte de cada número. O manual liga para eles em vez de repetir o que dizem.

## Mapa

| Área | O que cobre |
|---|---|
| [Visão geral](visao-geral.md) | O sistema em uma página: as camadas, o caminho do boot ao app, o que roda hoje |
| [desenvolvimento/](desenvolvimento/README.md) | Compilar no macOS, no Linux e no Windows, rodar no QEMU, testes, depuração, contribuir |
| [nucleo/](nucleo/README.md) | Boot UEFI, CPU e SMP, memória, processos e escalonador, syscalls, IPC Mach e sinais |
| [drivers/](drivers/README.md) | PCI e ACPI, discos, vídeo e GPU, USB e entrada, áudio, rede e TLS, Wi-Fi, Bluetooth, firmware |
| [interface/](interface/README.md) | Compositor, window server, desktop, Dock e menus, temas, apps do sistema, navegador Horizonte |
| [arquivos/](arquivos/README.md) | VFS e sistemas de arquivos, page cache, Launch Services, volumes, Live e instalação, contas, atualização |
| [compatibilidade/](compatibilidade/README.md) | Carregador Mach-O, libSystem, interface XNU (Mach/BSD), runtimes C/C++/ObjC/Swift, versões de macOS |
| [frameworks/](frameworks/README.md) | AppKit, Foundation, gráficos, rede e segurança, mídia, Metal, WebKit, Electron, SwiftUI, APIs legadas, estado dos apps |
| [tradutor/](tradutor/README.md) | O tradutor ARM64 → x86_64: interpretador, JIT, página de 16 KiB, atômicos, SIMD, testes contra o QEMU |

## Por onde começar

- **Primeira vez no código:** [visao-geral.md](visao-geral.md), depois [desenvolvimento/primeiros-passos.md](desenvolvimento/primeiros-passos.md).
- **Quer fazer um app de macOS abrir:** [frameworks/como-testar-um-app.md](frameworks/como-testar-um-app.md) e [compatibilidade/como-adicionar-um-simbolo.md](compatibilidade/como-adicionar-um-simbolo.md).
- **Quer escrever um app do próprio desktop:** [interface/como-escrever-um-app-nativo.md](interface/como-escrever-um-app-nativo.md).
- **Quer escrever um driver:** [drivers/README.md](drivers/README.md).

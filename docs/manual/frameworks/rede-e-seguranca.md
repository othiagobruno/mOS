# Rede e segurança para apps

Este capítulo cobre o que um app de macOS encontra no mOS quando abre um socket, faz um pedido HTTPS, guarda uma senha, assina um dado ou pede uma permissão. É a visão do app: sockets BSD, CFNetwork, NSURLSession, Network.framework, SystemConfiguration, libcurl, Security, CommonCrypto, CryptoKit, TCC, ServiceManagement, XPC e AuthenticationServices.

Fora daqui:

- Carregador Mach-O, libSystem como binário, runtimes ObjC/Swift, libdispatch, syscalls e portas Mach: [../compatibilidade/README.md](../compatibilidade/README.md).
- A pilha TCP/IP, o DHCP, o Wi-Fi e o motor TLS vistos por dentro do kernel: [../drivers/README.md](../drivers/README.md).
- `NSURL`, `NSFileManager`, Launch Services do lado do app, `UserNotifications`, a gravação do xattr de quarentena: [foundation.md](foundation.md).
- CSSM, Carbon e o CoreServices antigo (`cs_legacy.c`): [retrocompatibilidade.md](retrocompatibilidade.md).
- Como cada app real se comporta: [estado-dos-apps.md](estado-dos-apps.md), [electron.md](electron.md), [webkit.md](webkit.md).

Convenção de estado usada abaixo: **implementado** (com o arquivo), **testado** (onde, com placar, fonte e data), **stub** (o que devolve), **não testado** (escrito e compilado, sem execução registrada). Os placares com data de 13 dez. 2026 foram rodados para este capítulo no Mac (clang do Xcode, sem ASan). Os demais vêm do documento ou commit citado.

## Mapa rápido

| Framework / API | Código | Estado em uma frase |
|---|---|---|
| Sockets BSD (TCP, UDP, IPv6), `getaddrinfo` | [sockets.c](../../../userland/libsystem/sockets.c), [sockets_inet.inc](../../../userland/libsystem/sockets_inet.inc), [sockets_udp.inc](../../../userland/libsystem/sockets_udp.inc), [kernel/net/usersock.c](../../../kernel/net/usersock.c), [kernel/net/userudp.c](../../../kernel/net/userudp.c) | Real sobre a pilha do kernel; TCP 16/16, IPv6 11/11 e UDP 34/34 no QEMU (nov. 2026) |
| Resolvedor (`libresolv`, `gethostbyname`, `dns_sd`) | [resolv.c](../../../userland/libsystem/resolv.c), [resolv_ns.c](../../../userland/libsystem/resolv_ns.c), [libc_resolv_compat.c](../../../userland/libsystem/libc_resolv_compat.c) | DNS real (UDP e TCP, `/etc/resolv.conf`); `gethostbyname` real desde o PR #692; Bonjour é stub |
| TLS para apps (SecureTransport) | [securetransport.c](../../../userland/libsystem/securetransport.c) → [kernel/net/tls.c](../../../kernel/net/tls.c) | Cliente TLS 1.3/1.2 do kernel, com ALPN e certificado de cliente; sem lado servidor e sem retomada |
| CFNetwork | [cfhttp.c](../../../userland/libsystem/cfhttp.c), [cfhost.c](../../../userland/libsystem/cfhost.c), [cfnetstream.c](../../../userland/libsystem/cfnetstream.c), [cfproxy.c](../../../userland/libsystem/cfproxy.c), [cfpac.c](../../../userland/libsystem/cfpac.c) | Real sobre o núcleo `mnet` (testado no host); as classes ObjC só compiladas |
| NSURLSession / URLSession | [nsurlsession.c](../../../userland/libsystem/nsurlsession.c), [urlsession_io.c](../../../userland/libsystem/urlsession_io.c) | HTTP/1.1, HTTP/2, WebSocket, cookies, cache, proxy; motor testado no host, classes sem execução registrada |
| Network.framework (C) | [nwnet.c](../../../userland/libsystem/nwnet.c) | 177 `nw_*` e 27 `sec_protocol_*`; sem `nw_browser`, `nw_framer` e TLS de servidor; o módulo Swift `Network` são 154 stubs vazios |
| SystemConfiguration | [sysconfig.c](../../../userland/libsystem/sysconfig.c), [scnetwork.c](../../../userland/libsystem/scnetwork.c), [wa_net.c](../../../userland/libsystem/wa_net.c) | `SCDynamicStore` sobre o configd, interfaces reais; reachability sempre "alcançável" |
| libcurl | [libcurl.c](../../../userland/libsystem/libcurl.c) e `/usr/lib/libcurl.4.dylib` ([tools/build-libcurl.sh](../../../tools/build-libcurl.sh)) | Duas implementações: a curl 8.23.0 com mbed TLS no disco ganha; sem ela, a do libSystem sobre o `mnet` |
| Security (Keychain, SecKey, SecCertificate, SecTrust, PKCS#12, CMS, SecTransform, SecAsn1) | [security.c](../../../userland/libsystem/security.c), [seckey.c](../../../userland/libsystem/seckey.c), [seccert.c](../../../userland/libsystem/seccert.c), [sectrust.c](../../../userland/libsystem/sectrust.c), [cms.c](../../../userland/libsystem/cms.c), [sectransform.c](../../../userland/libsystem/sectransform.c), [secasn1.c](../../../userland/libsystem/secasn1.c) | Real e testado no host contra o OpenSSL; assinatura de código e Authorization respondem "não" |
| CommonCrypto | [commoncrypto.c](../../../userland/libsystem/commoncrypto.c), [commoncrypto2.c](../../../userland/libsystem/commoncrypto2.c), [commoncrypto_cryptor.inc](../../../userland/libsystem/commoncrypto_cryptor.inc), [commoncrypto_asym.c](../../../userland/libsystem/commoncrypto_asym.c) | Simétrico 512/512 contra OpenSSL (15 nov.); `CCRSA*`/`CCEC*`/HKDF (13 dez.) sem teste |
| CryptoKit | [userland/frameworks/CryptoKit](../../../userland/frameworks/CryptoKit/CryptoKit.swift), [cryptokit.c](../../../userland/libsystem/cryptokit.c), [ck_p256_swift.c](../../../userland/libsystem/ck_p256_swift.c) | API e ABI da Apple em Swift sobre o cripto do kernel; 38/38 no host (17 nov.); sem Secure Enclave |
| TCC | [tcc.c](../../../userland/libsystem/tcc.c), [tcc_core.inc](../../../userland/libsystem/tcc_core.inc), [kernel/ui/tcc_prompt.c](../../../kernel/ui/tcc_prompt.c) | Arquivo de decisões e diálogo da Interface para 26 serviços mais notificações; host 18/18 e 134/134 (13 dez.) |
| Assinatura de código, sandbox | [security.c](../../../userland/libsystem/security.c), [darwin.c](../../../userland/libsystem/darwin.c), [extra.c](../../../userland/libsystem/extra.c) | Tudo "não assinado" (`errSecCSUnsigned`); `sandbox_*` respondem sucesso e não confinam |
| Gatekeeper, FairPlay | [kernel/compat/gatekeeper.c](../../../kernel/compat/gatekeeper.c), [kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c) | Aviso de app baixado pelo xattr de quarentena (11/11, 13 dez.); bundle com `SC_Info` é recusado |
| ServiceManagement, login items | [smjob.c](../../../userland/libsystem/smjob.c), [smlogin.c](../../../userland/libsystem/smlogin.c), [loginitems.c](../../../userland/libsystem/loginitems.c) | `SMJobSubmit`, `SMAppService` e login items sobre o launchd do mOS; host 26/0, 16/16, 25/25 (13 dez.); `SMJobBless` falha |
| XPC | [xpc.c](../../../userland/libsystem/xpc.c) | Objetos e conexões Mach com o launchd do mOS, `NSXPCConnection`; fio próprio, não o da Apple |
| AuthenticationServices, LocalAuthentication | [webauth.c](../../../userland/libsystem/webauth.c), [fw_intents_auth.c](../../../userland/libsystem/fw_intents_auth.c), [la_fw.c](../../../userland/libsystem/la_fw.c) | `ASWebAuthenticationSession` real pelo navegador externo; passkeys, Sign in with Apple e biometria respondem "indisponível" |

## O caminho de um pedido HTTPS

Toda API de alto nível do mOS (NSURLSession, CFNetwork, Network.framework e a libcurl do libSystem) passa pelo mesmo transporte, [urlsession_io.c](../../../userland/libsystem/urlsession_io.c): `getaddrinfo` + `socket`/`connect` com `O_NONBLOCK` e `poll`, e TLS pelo SecureTransport do próprio libSystem. O SecureTransport não cifra nada: ele lê um registro TLS por vez do socket e entrega ao motor do kernel por um "socket de memória" (`MOS_NET_TLS_FEED`/`DRAIN`).

```mermaid
flowchart TD
  app[App] --> urls[NSURLSession / URLSession<br/>nsurlsession.c]
  app --> cfn[CFNetwork<br/>cfhttp.c, cfnetstream.c]
  app --> nw[Network.framework<br/>nwnet.c]
  app --> curl[libcurl do libSystem<br/>libcurl.c]
  app --> st[SecureTransport direto<br/>securetransport.c]
  urls --> mnet[mnet: HTTP/1.1, HTTP/2, WebSocket,<br/>cookies, cache, proxy]
  cfn --> mnet
  curl --> mnet
  mnet --> io[urlsession_io.c]
  nw --> io
  io -->|getaddrinfo, socket, connect, send, recv| sock[sockets_inet.inc]
  io -->|SSLHandshake, SSLRead, SSLWrite| st
  sock -->|SYS_NET 43: MOS_NET_CONNECT, SEND, RECV...| us[kernel/net/usersock.c]
  st -->|SYS_NET: MOS_NET_TLS_NEW, FEED, DRAIN,<br/>HANDSHAKE, ALPN, IDENTITY, CERTS| us
  us --> tcp[kernel/net/tcp.c, ipv6.c, dns.c]
  us --> tls[kernel/net/tls.c + x509.c + crypto.c + pk.c<br/>118 raízes da Mozilla]
  tcp --> nic[placa de rede]
```

Quem **não** passa por esse motor:

- Apps Chromium/Electron e o Bun (Claude Code) trazem o BoringSSL e só usam os sockets TCP do mOS ([kernel/net/usersock.c](../../../kernel/net/usersock.c), comentário do topo; [compat-apps.md](../../compat-apps.md), seção do Claude Code).
- A `/usr/lib/libcurl.4.dylib` do disco é a curl 8.23.0 com mbed TLS 3.6.4 dentro do processo ([tools/build-libcurl.sh](../../../tools/build-libcurl.sh)). Ver [libcurl](#libcurl).

O motor do kernel ([kernel/net/tls.c](../../../kernel/net/tls.c)) é o mesmo do navegador Horizonte:

| Recurso | Estado |
|---|---|
| Versões | TLS 1.3 e 1.2 (só ECDHE no 1.2; sem RSA estático nem DHE) |
| Cifras e grupos | AES-128/256-GCM, ChaCha20-Poly1305; X25519, P-256, P-384 |
| Verificação | Cadeia até as 118 raízes de [assets/certs/cacert.pem](../../../assets/certs/cacert.pem) (lista da Mozilla de 5 nov. 2026), nome pelo subjectAltName, datas, OCSP grampeado (soft-fail sem grampo). Sem CRL, sem OCSP ativo, sem Certificate Transparency |
| ALPN | Configurável e lido de volta (`tls_set_alpn`/`tls_get_alpn`, syscalls `MOS_NET_TLS_ALPN`/`INFO`) |
| Certificado de cliente | `tls_set_client_identity` (RSA e EC P-256/P-384; syscall `MOS_NET_TLS_IDENTITY`). A exponenciação RSA privada não é de tempo constante ([rede-apps.md](../../rede-apps.md), etapa 2b) |
| Retomada de sessão | Não há: `NewSessionTicket` é ignorado |
| Lado servidor | Não há |

## Sockets BSD e resolução de nomes

**Implementado.**

- `AF_INET`/`AF_INET6` TCP e UDP: [sockets_inet.inc](../../../userland/libsystem/sockets_inet.inc) e [sockets_udp.inc](../../../userland/libsystem/sockets_udp.inc), syscall `SYS_NET` (43) em [kernel/net/usersock.c](../../../kernel/net/usersock.c) e [kernel/net/userudp.c](../../../kernel/net/userudp.c). Os descritores ficam a partir de 768 (`SOCK_FD_BASE`, [sockets.c](../../../userland/libsystem/sockets.c)), no máximo 64 por libSystem, e respondem a `read`/`write`/`fcntl`/`poll`/`kqueue`. Cada conexão pertence ao pid que a abriu e fecha quando o processo sai.
- Dual-stack como no macOS (`IPV6_V6ONLY` desliga), servidor TCP (`bind`/`listen`/`accept`), laço local `127.0.0.1`/`::1`, ping sem root por `SOCK_DGRAM` + ICMP. Detalhes em [ipv6.md](../../ipv6.md).
- `AF_UNIX` é outro caminho (syscall `SYS_UNIX`, [af-unix.md](../../af-unix.md)).
- `getaddrinfo`: primeiro o resolvedor de usuário ([resolv.c](../../../userland/libsystem/resolv.c): `/etc/resolv.conf`, UDP e TCP; sem o arquivo, o DNS do DHCP ou `10.0.2.3`), e só se ele não responder, o DNS do kernel (`MOS_NET_RESOLVE`/`RESOLVE6`, até 10 s). Em `AF_UNSPEC` o A vem antes do AAAA, e o AAAA só é pedido com IPv6 global e roteador.
- `gethostbyname`/`gethostbyname2`: reais sobre `getaddrinfo`, `hostent` estático e não reentrante como no macOS ([libc_resolv_compat.c](../../../userland/libsystem/libc_resolv_compat.c), PR #692, commit `f1ecec37`, 18 nov. 2026).
- `res_9_*` (`nmkquery`, `nsend`, `ns_initparse`/`ns_parserr`...) em [resolv.c](../../../userland/libsystem/resolv.c) e [resolv_ns.c](../../../userland/libsystem/resolv_ns.c). `getifaddrs` com as placas reais em `netif.c`.
- `DNSServiceGetAddrInfo` resolve de verdade, pelo mesmo resolvedor ([resolv.c](../../../userland/libsystem/resolv.c)).

**Stub.**

- `gethostbyaddr` devolve `NULL` ([posixmore.c](../../../userland/libsystem/posixmore.c)).
- Bonjour: `DNSServiceRegister`, `Browse`, `Resolve`, `QueryRecord`, `CreateConnection` e os demais devolvem `kDNSServiceErr_ServiceNotRunning` ([bunsys.c](../../../userland/libsystem/bunsys.c), [services_corpus.c](../../../userland/libsystem/services_corpus.c)). `NSNetService` falha com `-72000` ("sem mDNS", [foundation_more.c](../../../userland/libsystem/foundation_more.c)).
- Multicast: `IP_ADD_MEMBERSHIP` e `IP_MULTICAST_*` são aceitos e ignorados ([sockets_udp.inc](../../../userland/libsystem/sockets_udp.inc)). O multicast de saída passa; o de entrada só chega se a placa entregar o grupo ([kernel/net/userudp.c](../../../kernel/net/userudp.c)). Não há IGMP nem MLD.
- `sin6_scope_id` é ignorado (uma interface só, [ipv6.md](../../ipv6.md)).

**Testado.**

| Teste | Onde | Placar | Fonte |
|---|---|---|---|
| [userland/tests-net](../../../userland/tests-net/main.c) (`tools/build-nettest.ps1`): `getaddrinfo`, connect bloqueante, `O_NONBLOCK` + poll, kqueue, `ECONNREFUSED` | QEMU (Windows, `run.ps1`) | 16/16 | [compat-apps.md](../../compat-apps.md), 6 nov. 2026 |
| [userland/tests-net6](../../../userland/tests-net6/main.c) (`tools/build-nettest6.ps1`): SLAAC, AAAA, dual-stack, ping6, GET em `[fec0::2]` | QEMU user-net | 11/11 | [ipv6.md](../../ipv6.md), 7 nov. 2026 |
| [userland/tests-udp](../../../userland/tests-udp/main.c) (`tools/build-udptest.ps1`) | QEMU | 34/34 | [falta-compat.md](../../falta-compat.md), estado de 8 nov. 2026 |
| `tools/gethostby_hosttest.sh` (`getaddrinfo` falso no layout do macOS) | host | 12/12 | mensagem do commit `f1ecec37`, 18 nov. 2026 |
| `tools/resolv_ns_test.sh` | host, dentro do `tools/build.sh` | imprime o placar a cada build | [tools/build.sh](../../../tools/build.sh) |

Nenhum desses testes de VM foi reexecutado depois de novembro. Os registros não dizem o acelerador; o `run.ps1` usa TCG quando não recebe `-Accel`.

## TLS no app: SecureTransport

[securetransport.c](../../../userland/libsystem/securetransport.c) implementa o SecureTransport cliente do jeito que o crate `security-framework` (o `native-tls` do Rust) espera: o app é dono do socket e passa `SSLSetIOFuncs`; `errSSLWouldBlock` é retomável; `kSSLSessionOptionBreakOnServerAuth` para uma vez com `errSSLPeerAuthCompleted`.

| Função | O que faz no mOS |
|---|---|
| `SSLSetALPNProtocols` / `SSLCopyALPNProtocols` | A lista vai ao motor; volta o protocolo escolhido |
| `SSLGetNegotiatedProtocolVersion` / `SSLGetNegotiatedCipher` | Valores reais (`MOS_NET_TLS_INFO`) |
| `SSLSetCertificate` | Certificado de cliente: identidade (`SecIdentity` com `SecKey`) + intermediários, enviados com `MOS_NET_TLS_IDENTITY` |
| `SSLSetEnableCertVerify(false)`, `SSLSetAllowsAnyRoot`, `SSLSetAllowsExpiredCerts/Roots`, `SSLSetTrustedRoots`, `BreakOnServerAuth` | O kernel deixa de validar (`MOS_NET_TLS_NOVERIFY`, desde `83b25378`, 17 nov. 2026) e a cadeia é conferida no libSystem com o mesmo `x509.c`, aplicando as exceções pedidas |
| `SSLCopyPeerTrust` | `SecTrust` da cadeia (`MOS_NET_TLS_CERTS`), marcado como já validado quando o kernel validou |
| `SSLSetSessionTicketsEnabled` | Guarda o pedido; o motor não retoma sessão |
| `SSLCreateContext(kSSLServerSide)` | `NULL`: não há lado servidor |
| `SecTrustSettingsCopyCertificates(kSecTrustSettingsDomainSystem)` | As 118 raízes do kernel (`MOS_NET_TLS_ROOTS`); é o caminho do `rustls-native-certs` |

**Testado.**

- [userland/tests-tls](../../../userland/tests-tls/main.c) (`tools/build-tlstest-app.ps1`): 16/16 no QEMU contra `example.com` (TLS 1.3, bloqueante e não-bloqueante, nome errado recusado). Fonte: [compat-apps.md](../../compat-apps.md), 6 nov. 2026. Esse placar é anterior ao ALPN, ao certificado de cliente e ao `SecTrust` real. O caso 5 espera que um `SecTrust` criado pelo próprio app dê "não confiável"; com o avaliador de [sectrust.c](../../../userland/libsystem/sectrust.c) isso pode ter mudado. Não reexecutado.
- `tools/tls_local_test.c` (motor do kernel compilado no host): 31/31 contra `openssl s_server -Verify`, com certificado de cliente EC P-256/P-384 e RSA 2048 em TLS 1.3 e 1.2 ([rede-apps.md](../../rede-apps.md), etapa 2b, 16 nov. 2026). Antes, 14/14 de ALPN (etapa 2).
- O Codex CLI negociou TLS 1.3 com `auth.openai.com` pelo SecureTransport no QEMU ([compat-apps.md](../../compat-apps.md)).

## O núcleo `mnet`

[mnet.h](../../../userland/libsystem/mnet.h) e `mnet_*.c` são C portátil, sem ObjC, compilado igual no libSystem e no host. Fazem HTTP/1.1 ([mnet_h1.c](../../../userland/libsystem/mnet_h1.c)), HTTP/2 com HPACK e multiplexação ([mnet_h2.c](../../../userland/libsystem/mnet_h2.c), [mnet_hpack.c](../../../userland/libsystem/mnet_hpack.c)), WebSocket com permessage-deflate ([mnet_ws.c](../../../userland/libsystem/mnet_ws.c)), cookies RFC 6265 com a Public Suffix List inteira ([mnet_cookie.c](../../../userland/libsystem/mnet_cookie.c), `mnet_psl.inc`), cache RFC 9111 ([mnet_cache.c](../../../userland/libsystem/mnet_cache.c)), proxy HTTP/CONNECT/SOCKS5 ([mnet_proxy.c](../../../userland/libsystem/mnet_proxy.c)), Basic/Digest ([mnet_auth.c](../../../userland/libsystem/mnet_auth.c)), gzip/deflate/br e streams no modelo do CFStream ([mnet_stream.c](../../../userland/libsystem/mnet_stream.c)). O plano e cada etapa estão em [rede-apps.md](../../rede-apps.md).

**Testado (host).**

| Teste | Placar | Fonte |
|---|---|---|
| `tools/mnet_host_test.c` | 820/821 no Mac. A falha é o script auxiliar `tools/mnet_dec_amostras.py`, que procura `libbrotlienc.so.1` (nome do Linux) | rodado em 13 dez. 2026 |
| `tools/mnet_host_test.c` | 824/824 no Linux com ASan/UBSan | [rede-apps.md](../../rede-apps.md), etapa 9b, 16 nov. 2026 |
| `tools/mnet_client_test.c` (contra `tools/mnet_http_servidor.py`; com `rede`, HTTP/2 por ALPN sobre o TLS do mOS em google, cloudflare, github, example.com) | 22/22; com `rede`, 38/38 | [rede-apps.md](../../rede-apps.md), 16 nov. 2026 |
| `tools/mnet_h2mux_test.c` (contra o `http2` do Node) | 19/19 | idem |
| `tools/mnet_stream_test.c` | 162/162 | idem |
| `tools/pac_host.sh` | 28/28 | idem |

Nenhum desses testes está ligado ao `tools/build.sh`: rode à mão com a linha de `gcc` do topo de cada arquivo.

## NSURLSession e URLSession

[nsurlsession.c](../../../userland/libsystem/nsurlsession.c) (com [nsurlsession_stream.inc](../../../userland/libsystem/nsurlsession_stream.inc)) é a casca ObjC sobre o `mnet`.

**Implementado:** configurações default/ephemeral/background (background roda em primeiro plano: não há daemon de transferência); tarefas de dados, envio, download com `resumeData`, stream (`streamTaskWithHostName:port:`, STARTTLS) e WebSocket (`webSocketTaskWithURL:`); delegate na fila da sessão; redirect com delegate; Basic e Digest com `NSURLCredentialStorage` (a permanente vai ao Keychain como senha de internet); `NSHTTPCookieStorage` em `~/Library/Cookies/mos-cookies.txt` (formato Netscape); `NSURLCache` em memória e em `~/Library/Caches/<bundle>/mos-urlcache`; `NSURLProtocol`; `NSURLConnection` síncrono, assíncrono e com delegate; métricas com o protocolo negociado. A lista completa está em [rede-apps.md](../../rede-apps.md), etapas 4b, 5 e 9c.

**Limites no código:**

- Desafio `NSURLAuthenticationMethodServerTrust`: o delegate recebe o `SecTrust`, mas o kernel já validou. Usar a credencial ou o padrão seguem, cancelar para ([nsurlsession.c](../../../userland/libsystem/nsurlsession.c), `j_tls`). Um app não consegue aceitar certificado autoassinado pelo NSURLSession (o SecureTransport direto consegue, com `SSLSetEnableCertVerify`).
- Não há desafio `NSURLAuthenticationMethodClientCertificate` no NSURLSession: o `NSURLCredential` guarda a identidade, mas o transporte não a passa ao `SSLSetCertificate`.
- NTLM e Negotiate não existem: o 401 é entregue ao app.
- WebSocket sobre HTTP/2 (RFC 8441) não é oferecido.

**Testado:** o motor por baixo (tabela do `mnet`). As classes ObjC não têm execução registrada: [rede-apps.md](../../rede-apps.md) diz "escritas e compiladas", e não há harness de host com o runtime ObjC.

**URLSession (Swift)**: o overlay Swift do Foundation põe `URLRequest` e `NSURLSession.data(for:delegate:)` async sobre estas classes ([swift-objc-runtime.md](../../swift-objc-runtime.md)). `URLSession.DataTaskPublisher` e `bytes`/`download` async ainda faltavam na última medição desse documento. A Foundation Swift está em [foundation.md](foundation.md).

## CFNetwork

| Parte | Arquivo | Estado |
|---|---|---|
| `CFHTTPMessage*`, `CFHTTPAuthentication*` (Basic, Digest MD5/SHA-256) | [cfhttp.c](../../../userland/libsystem/cfhttp.c), [mnet_msg.c](../../../userland/libsystem/mnet_msg.c) | Implementado; mensagens testadas no `mnet_host_test` |
| `CFReadStreamCreateForHTTPRequest` | [cfhttp.c](../../../userland/libsystem/cfhttp.c) | Implementado; sem redirect automático, cookies ou proxy do sistema por padrão, como no CFNetwork |
| `CFReadStream`/`CFWriteStream`, `NSStream`, pares de socket com TLS e SOCKS | [cfnetstream.c](../../../userland/libsystem/cfnetstream.c), [mnet_stream.c](../../../userland/libsystem/mnet_stream.c) | Núcleo 162/162 no host; classes ObjC só compiladas |
| `CFHost` (assíncrono, PTR, reachability), `NSHost` | [cfhost.c](../../../userland/libsystem/cfhost.c) | Implementado; PTR real de 8.8.8.8 no `mnet_stream_test rede` |
| `kCFProxy*`, `kCFNetworkProxies*`, `CFNetworkCopyProxiesForURL` | [cfproxy.c](../../../userland/libsystem/cfproxy.c) | Implementado |
| `CFNetworkCopySystemProxySettings` | [sysconfig.c](../../../userland/libsystem/sysconfig.c) | Lê `State:/Network/Global/Proxies` do configd |
| PAC (`CFNetworkExecuteProxyAutoConfigurationScript`/`URL`) | [cfpac.c](../../../userland/libsystem/cfpac.c) | Avaliado pelo JavaScriptCore do mOS (dlopen); 28/28 no host. WPAD não existe |

Limite: `kCFStreamSSLValidatesCertificateChain = false` não desliga a verificação nos streams (o caminho é o do transporte do `mnet`, que não pede `NOVERIFY`).

## Network.framework

[nwnet.c](../../../userland/libsystem/nwnet.c): objetos ObjC (como os `OS_object` do macOS), um fio por conexão e por listener, blocos na fila do app. Contagem de 13 dez. 2026 no arquivo: 177 funções `nw_*` e 27 `sec_protocol_*`.

**Implementado:** endpoints, parâmetros (TCP/UDP/TLS, pilha, interface exigida/proibida), opções TCP/UDP/TLS/WebSocket, conexão com `send`/`receive`/`receive_message` e contexto, listener TCP/UDP/WS, monitor de caminho com as interfaces do kernel. O `sec_protocol_options_set_verify_block` é chamado depois da validação do kernel: serve para *pinning* (o app pode recusar), não para aceitar uma cadeia inválida.

**Stub ou limite:**

- `nw_browser_create` devolve `NULL` ([chrome.c](../../../userland/libsystem/chrome.c)); `nw_framer_create_definition`/`_options` devolvem `NULL` ([services_corpus.c](../../../userland/libsystem/services_corpus.c)).
- Listener com TLS falha com erro TLS: o motor não tem lado servidor.
- `sec_protocol_options_set_local_identity`, `add_pre_shared_key`, `append_tls_ciphersuite(_group)` não fazem nada.
- `sec_protocol_metadata_get_negotiated_tls_protocol_version` devolve sempre `0x0304` (TLS 1.3), porque a versão é gravada fixa ao abrir a conexão (`nwnet.c`, `SM(m)->version = 0x0304`), mesmo se o servidor negociou 1.2. A cifra negociada (`..._tls_ciphersuite`) não é preenchida e volta 0.
- O módulo Swift `Network` (`NWConnection`, `NWListener`, `NWPathMonitor`...) são 154 funções vazias em [sys_zerados.c](../../../userland/libsystem/sys_zerados.c): o app Swift resolve o símbolo e nada acontece.

**Testado:** nada executado. [rede-apps.md](../../rede-apps.md), etapa 7: "só compilado (x86_64/arm64)".

## SystemConfiguration

- `SCDynamicStore*` ([sysconfig.c](../../../userland/libsystem/sysconfig.c)): cliente do configd (`userland/configd.c`, [servicos.md](../../servicos.md)). Chaves de rede e proxies publicadas a partir do kernel; notificações por porta Mach para run loop ou fila.
- `SCNetworkInterface*`, `SCNetworkService*`, `SCPreferences*` ([scnetwork.c](../../../userland/libsystem/scnetwork.c)): placas reais (`lo0`, `en0`...), um serviço por placa com ID tirado do MAC, preferências em `/Library/Preferences/SystemConfiguration/preferences.plist`.
- `SCNetworkReachability*` ([wa_net.c](../../../userland/libsystem/wa_net.c)): guarda alvo, callback e fila, e chama a callback **uma vez** com "alcançável". O estado não muda durante a sessão, então um app que espera a rede cair ou voltar não recebe aviso.

**Testado:** `tools/resolv_host.c` (partes de libresolv). O `SCDynamicStore` é exercitado pelo `LaunchdTeste.app` ([servicos.md](../../servicos.md)), sem placar registrado.

## libcurl

Há duas, e o carregador escolhe ([kernel/compat/macho.c](../../../kernel/compat/macho.c), `usrlib_alias` e `link_abs_dep`):

1. **`/usr/lib/libcurl.4.dylib` no disco**, quando existe na imagem: curl 8.23.0 compilada do fonte com mbed TLS 3.6.4, zlib, HTTP e arquivo local, verificação de certificado ligada e o bundle `/usr/share/curl/cacert.pem` ([tools/build-libcurl.sh](../../../tools/build-libcurl.sh)). Sem HTTP/2, HTTP/3, SSH, brotli, zstd, LDAP. O TLS é o mbed TLS no processo, não o motor do kernel. É a que o `git` da imagem usa. Os dois builds (`tools/build.sh` e `build.ps1`) a põem na imagem; o `tools/build.sh` também gera a fatia arm64.
2. **[libcurl.c](../../../userland/libsystem/libcurl.c) no libSystem**, quando o arquivo não existe: easy, multi, share, URL API, MIME sobre o `mnet`, com HTTP/2 por ALPN e o TLS do kernel. `CURLOPT_SSL_VERIFYPEER = 0` é aceito e ignorado. Só HTTP(S): outros protocolos dão `CURLE_UNSUPPORTED_PROTOCOL`. Teste: `tools/libcurl_mnet_test.c` 42/42 ([rede-apps.md](../../rede-apps.md), 16 nov. 2026).

`tools/curl-tls-host.sh` monta a curl + mbed TLS no Linux para conferir a verificação. O placar de cobertura de 13 dez. ([compat-cobertura.md](../../compat-cobertura.md), arquivo ainda fora do git) mede 65 de 93 nomes da `libcurl.4.dylib` do SDK presentes no mOS (10/10 dos usados pelo corpus de 3 apps Electron).

## Security.framework

### Keychain

[security.c](../../../userland/libsystem/security.c) implementa `SecItem*` (senha genérica, senha de internet, `kSecClassKey`, `kSecClassCertificate`, identidade) e a API antiga `SecKeychain*`, que o OSCrypt do Chromium e o crate `keyring` usam.

- **Onde grava:** `$HOME/Library/Keychains/mos-keychain.txt`, por arquivo temporário + `rename`. Sem `HOME`, o caminho de reserva é `/Usuarios/visitante` (o `NSHomeDirectory()` do [foundation.c](../../../userland/libsystem/foundation.c) é `/Users/Visitante`).
- **Cifra:** o arquivo é gravado na versão 2: `"mOS-keychain 2\n"` + nonce de 16 bytes + texto cifrado + MAC de 32 bytes ([kcseal.inc](../../../userland/libsystem/kcseal.inc)). A chave são 32 bytes de RDSEED/RDRAND, guardada ao lado, em `mos-keychain.key` (modo 0600, pasta 0700, recusa symlink e dono diferente). Não há senha de sessão nem trava do Keychain: qualquer processo do mesmo usuário que leia a chave lê os itens. A versão 1 (texto) ainda é lida e regravada como 2; a versão 2 antiga, com chave derivada do nome de login, é aberta uma vez e migrada.
- Não há grupos de acesso, ACL por app nem Keychain do sistema separado. `SecKeychainCopyDefault`/`GetStatus` dizem "um Keychain, destrancado".
- `/usr/bin/security` ([userland/cli-macos/security.c](../../../userland/cli-macos/security.c)) usa a mesma API.

**Testado:** [userland/tests-security](../../../userland/tests-security/main.c) (`tools/build-sectest.ps1`) deu 26/26 no `machotest`, e a segunda execução (`reler`) leu o item da primeira, 1/1 ([compat-apps.md](../../compat-apps.md), 6 nov. 2026, antes da cifra v2 com chave aleatória). Há `tools/keychain-hosttest.sh` e `tools/kctest.c` (selo), sem placar registrado em doc; no Mac, os dois não compilam com o clang do Xcode (conflito de declarações com os cabeçalhos do sistema), então rodam no Linux.

### Chaves, certificados e confiança

| Parte | Arquivo | Estado |
|---|---|---|
| `SecKey` RSA 1024–8192 e EC P-256/384/521: gerar, importar/exportar (PKCS#1, X9.63, PKCS#8, SPKI, SEC1), assinar (PKCS#1 v1.5, PSS, ECDSA), cifrar (PKCS#1, OAEP, raw), ECDH | [seckey.c](../../../userland/libsystem/seckey.c), [seckey_core.inc](../../../userland/libsystem/seckey_core.inc) | 231/231 contra o OpenSSL 3.5.5 (`tools/seckeytest.c` + `seckeytest.py`, [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md), 15 nov. 2026). Sem Secure Enclave (`errSecUnimplemented`, -4), sem ECIES e OAEP+AES-GCM |
| `SecCertificate` (nomes, série, datas, `CopyValues`), `SecItemImport`/`Export`, `SecPKCS12Import` | [seccert.c](../../../userland/libsystem/seccert.c), [seccert_core.inc](../../../userland/libsystem/seccert_core.inc) | 59/59 (`tools/seccerttest.py`, 15 nov. 2026). Sem exportar PKCS#12/PKCS#7 |
| `SecPolicy`, `SecTrust` (âncoras, só âncoras, data, SSL servidor/cliente, ajustes do usuário, `EvaluateAsync*`, `CopyResult`) | [security.c](../../../userland/libsystem/security.c), [sectrust.c](../../../userland/libsystem/sectrust.c) | Implementado com o `x509.c` do kernel e as raízes dele. Sem busca de intermediários pela rede (AIA) nem OCSP |
| `SecTrustSettings*` | [seccert.c](../../../userland/libsystem/seccert.c), [securetransport.c](../../../userland/libsystem/securetransport.c) | Sistema = as 118 raízes; usuário/admin em `mos-trust-user.txt`/`mos-trust-admin.txt` |
| `SecTransform` (codificar, digest, assinar, cifrar, grupos) e chaves simétricas | [sectransform.c](../../../userland/libsystem/sectransform.c) | Implementado; sem teste registrado |
| `SecAsn1` (templates no modelo do NSS, BER/DER) | [secasn1.c](../../../userland/libsystem/secasn1.c) | `tools/secasn1-hosttest.sh`, sem placar registrado em doc |
| `CMSDecoder`/`CMSEncoder` (SignedData, carimbo de tempo) | [cms.c](../../../userland/libsystem/cms.c), [cms_core.inc](../../../userland/libsystem/cms_core.inc) | Implementado; `EnvelopedData` só é reconhecido, `CMSEncoderAddRecipients` = `errSecUnimplemented`. Sem teste registrado |
| OIDs | [secoids.inc](../../../userland/libsystem/secoids.inc) | Tabela |
| Authorization | [security.c](../../../userland/libsystem/security.c) | Criar e liberar funcionam; pedir direito com interação (`flags & 2`) = `errAuthorizationDenied`, sem diálogo |
| `SecurityInterface` (`SFCertificateTrustPanel`) | [userland/frameworks/SecurityInterface](../../../userland/frameworks/SecurityInterface/SecurityInterface.m), [vscode_fwclasses.c](../../../userland/libsystem/vscode_fwclasses.c) | Não mostra o painel: a confirmação volta "cancelado" |

## CommonCrypto

- Hashes MD2/MD4/MD5/SHA-1/SHA-2, HMAC, PBKDF2, `CCCalibratePBKDF` ([commoncrypto.c](../../../userland/libsystem/commoncrypto.c), [commoncrypto2.c](../../../userland/libsystem/commoncrypto2.c)).
- `CCCryptor` genérico ([commoncrypto_cryptor.inc](../../../userland/libsystem/commoncrypto_cryptor.inc)): AES, DES, 3DES, RC2, RC4, Blowfish; ECB, CBC, CFB, CFB8, CTR, OFB, XTS e GCM (`CCCryptorGCM*`). CAST5 e os modos F8/LRW/CCM devolvem `kCCUnimplemented`.
- Assimétrico e KDF novo ([commoncrypto_asym.c](../../../userland/libsystem/commoncrypto_asym.c), commit `657e3b07`, 13 dez. 2026): `CCRSACryptor*` (gerar, importar/exportar, PKCS#1 v1.5/OAEP/raw, PSS, componentes e CRT), `CCECCryptor*` (gerar, X9.63 e DER, ECDH) e `CCDeriveKey` com HKDF e PBKDF2. O `CCRSACryptorRef`/`CCECCryptorRef` é a própria `SecKeyRef`.

**Testado:** `tools/cctest.py` 512/512 contra OpenSSL/hashlib (AES em todos os modos, DES, 3DES, RC2, RC4, Blowfish, hashes, HMAC, PBKDF2), [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md), 15 nov. 2026. O `commoncrypto_asym.c` não tem teste; o que ele chama (`SecKey`) é o dos 231/231.

## CryptoKit

- [userland/frameworks/CryptoKit/CryptoKit.swift](../../../userland/frameworks/CryptoKit/CryptoKit.swift) (1361 linhas): a API pública e os nomes *mangled* da Apple, compilado com evolução de biblioteca contra a stdlib e o Foundation Swift reais do mOS. Vira `/System/Library/Frameworks/CryptoKit.framework` pelo `tools/build-frameworks-objc.sh` (precisa do Foundation Swift, arquivo `swift-needs`).
- As primitivas vêm de [cryptokit.c](../../../userland/libsystem/cryptokit.c), que compila no libSystem o mesmo `crypto.c`/`pk.c`/`ed25519.c` do TLS do kernel: SHA-2, HMAC, HKDF, AES-GCM, AES-KW, ChaCha20-Poly1305, X25519, Ed25519, ECDSA/ECDH P-256/384/521, HPKE (modos base e auth). MD5/SHA-1 (`Insecure`) usam o CommonCrypto.
- `SecureEnclave.isAvailable` é `false` e criar chave lá lança erro, como num Mac sem o chip.
- O carregador procura cada import primeiro no framework do disco e depois no libSystem. [ck_p256_swift.c](../../../userland/libsystem/ck_p256_swift.c) põe `P256.Signing` no libSystem para valer mesmo sem o framework na imagem.

**Testado:** `tools/cryptokit-hosttest.sh` 38/38 (vetores das RFCs e os 36 do CFRG para HPKE) e interoperação P-256/384/521 com o `cryptography` do Python 3/3, no host Linux com a toolchain Swift oficial (commit `c6da94c9`, 17 nov. 2026). O mesmo commit diz que os 316 símbolos de CryptoKit pedidos pelo corpus resolvem. [userland/tests-cryptokit](../../../userland/tests-cryptokit/main.c) confere o `mos_ck_selftest()` no harness, sem placar registrado.

## AuthenticationServices e LocalAuthentication

- `ASWebAuthenticationSession` ([webauth.c](../../../userland/libsystem/webauth.c), [webauth_core.inc](../../../userland/libsystem/webauth_core.inc)): abre a URL de login no navegador externo (`NSWorkspace openURL:`), completa quando a URL de callback volta ao app (`kAEGetURL`) e guarda o token no Keychain (serviço `mos.oauth.<esquema>`). Teste `tools/webauthtest.c` com uma URL local, sem rede, sem placar registrado; no Mac não compila com o clang do Xcode (mesmo conflito de declarações do Keychain).
- `ASAuthorizationController` (Sign in with Apple, passkeys, chaves de segurança): o delegate recebe `didCompleteWithError:` com `ASAuthorizationErrorNotHandled` ([fw_intents_auth.c](../../../userland/libsystem/fw_intents_auth.c)).
- `LAContext` ([la_fw.c](../../../userland/libsystem/la_fw.c), [la_eval.h](../../../userland/libsystem/la_eval.h)): as quatro políticas devolvem "não" com `LAErrorBiometryNotAvailable` (-6) ou `LAErrorPasscodeNotSet` (-5). Não há sensor nem senha.

## TCC (privacidade)

- [tcc.c](../../../userland/libsystem/tcc.c) + [tcc_core.inc](../../../userland/libsystem/tcc_core.inc): as decisões ficam em `NSHomeDirectory()/Library/Application Support/com.mos.tcc/decisions.txt` (hoje `/Users/Visitante/...`), uma linha `bundle serviço granted|denied|pending`.
- Um pedido grava `pending`. O window server relê o arquivo umas quatro vezes por segundo e abre o diálogo da Interface ([kernel/ui/tcc_prompt.c](../../../kernel/ui/tcc_prompt.c)), que regrava a escolha. A tabela [kernel/ui/tcc_prompt_core.inc](../../../kernel/ui/tcc_prompt_core.inc) tem 26 serviços `kTCCService*` e as notificações (`userNotifications`). Apple Events levam o alvo no nome (`kTCCServiceAppleEvents+<bundle>`). Serviço fora da tabela não abre diálogo e fica negado.
- `cx_tcc_request_async` atende `AVCaptureDevice requestAccessForMediaType:`, `CNContactStore requestAccess…`, `PHPhotoLibrary requestAuthorization:` e `UNUserNotificationCenter requestAuthorization…`: o bloco volta depois da escolha.
- `CGPreflightScreenCaptureAccess` e `AXIsProcessTrusted` só dão 1 com `granted`. Sem isso a captura não devolve pixels e `CGEventTapCreate` devolve nulo.
- `/usr/bin/tccutil reset` ([userland/cli-macos/tccutil.c](../../../userland/cli-macos/tccutil.c)).
- O arquivo é texto do usuário: qualquer processo dele pode editar as decisões. O TCC do mOS organiza o consentimento, não é uma barreira contra código malicioso.

**Testado (host):** `tools/tcctest.c` 18/18 e `tools/tccprompttest.c` 134/134, rodados em 13 dez. 2026 no Mac (com `-D_DARWIN_C_SOURCE`, que o `mkdtemp` pede no macOS); `tools/tccutiltest.sh` 8/8 ([servicos-seguranca-plano.md](../../servicos-seguranca-plano.md), 16 nov. 2026). O desenho do diálogo não tem teste registrado ([tcc-prompt.md](../../tcc-prompt.md)).

## Assinatura de código, sandbox, Gatekeeper e FairPlay

**Assinatura de código** ([security.c](../../../userland/libsystem/security.c)): o mOS não lê `LC_CODE_SIGNATURE`. `SecCodeCheckValidity`, `SecStaticCodeCheckValidity(WithErrors)` e `SecTaskValidateForRequirement` devolvem `errSecCSUnsigned` (-67062). `SecCodeCopySelf`, `SecStaticCodeCreateWithPath` e `SecRequirementCreateWithString` criam os objetos; `SecCodeCopySigningInformation` devolve um dicionário só com o identificador, como o macOS faz para código não assinado. `SecTaskCopyValueForEntitlement` ([mach.c](../../../userland/libsystem/mach.c)) responde `true` para `com.apple.security.cs.*`, `get-task-allow` e `network.client`/`server`, e nada para o resto. `SecTaskCopyTeamIdentifier` e `SecTaskCreateWithAuditToken` são stubs vazios em [sys_zerados.c](../../../userland/libsystem/sys_zerados.c). As APIs de assinatura antigas estão em [retrocompatibilidade.md](retrocompatibilidade.md).

**Sandbox** ([darwin.c](../../../userland/libsystem/darwin.c)): `sandbox_init`, `sandbox_init_with_parameters`, `sandbox_compile_string` e `sandbox_apply` devolvem sucesso e só marcam o processo, para `sandbox_check(pid, NULL, 0)` responder "sim" depois. Nada é confinado. `sandbox_extension_*` emitem e consomem tokens. `/usr/bin/sandbox-exec` não existe como arquivo: o `execve` ([extra.c](../../../userland/libsystem/extra.c)) reconhece o nome, descarta `-p`/`-f`/`-n`/`-D` e roda o comando. Teste `tools/sandbox_host.c`: roda dentro do `tools/build.sh`; 11/11 em [darwin-bsd-mach.md](../../darwin-bsd-mach.md) (15 nov. 2026).

**Gatekeeper** ([kernel/compat/gatekeeper.c](../../../kernel/compat/gatekeeper.c), chamado por `macos_run_args` em [kernel/apps/registry.c](../../../kernel/apps/registry.c)): um `.app` com `com.apple.quarantine` sem a marca de aprovado (0x0040) abre o aviso "“X” é um app baixado da Internet…" com o agente e a data. Abrir grava a marca; Cancelar não abre. Não há conferência de assinatura nem de notarização. A gravação do xattr pelo lado do app (libquarantine) está em [foundation.md](foundation.md). Teste `tools/gatekeepertest.c`: 11/11 em 13 dez. 2026 no Mac.

**FairPlay**: fora do escopo do projeto. `ls_install_app` ([kernel/compat/launchsvc.c](../../../kernel/compat/launchsvc.c)) devolve -2 e não copia um bundle com `Contents/SC_Info` (apps da App Store cifrados). Não há descriptografia nem contorno. O caso está nos testes de unidade do kernel ([kernel/fs/unit_tests.c](../../../kernel/fs/unit_tests.c), "app com SC_Info não é copiado").

## ServiceManagement e login items

- `SMJobSubmit`/`SMJobRemove`/`SMJobCopyDictionary`/`SMCopyAllJobDictionaries` ([smjob.c](../../../userland/libsystem/smjob.c)): gravam em `~/Library/Application Support/com.mos.smjob/<rótulo>.plist` e pedem `LC_LOAD`/`LC_REMOVE` ao launchd do mOS (`userland/init.c`). Usuário e sistema caem no mesmo launchd (uma sessão só). O job some no próximo boot, como no macOS.
- `SMLoginItemSetEnabled` acha o ajudante em `Contents/Library/LoginItems` e o põe na lista de login items ([loginitems.c](../../../userland/libsystem/loginitems.c), `~/Library/Preferences/com.mos.loginitems`), que o launchd lê no boot e a cada 5 s.
- `SMAppService` ([smlogin.c](../../../userland/libsystem/smlogin.c)): status persistido e o plist copiado para `~/Library/LaunchAgents` ou `/Library/LaunchDaemons`; `openSystemSettingsLoginItems` abre o painel de Ajustes.
- `SMJobBless` devolve `false` ([chrome.c](../../../userland/libsystem/chrome.c)): instalar ferramenta privilegiada exige o fluxo de Authorization, que nega.

**Testado (host, 13 dez. 2026 no Mac):** `tools/smjobtest.c` "26 checagens, 0 falhas", `tools/smlogintest.c` 16/16, `tools/loginitemtest.c` 25/25. A subida real no login não tem registro de VM.

## XPC (do lado do app)

[xpc.c](../../../userland/libsystem/xpc.c) tem o modelo de objetos inteiro (objetos ObjC `OS_xpc_object`, então ARC e Swift funcionam) e conexões de verdade:

- Cliente: `bootstrap_look_up` no launchd do mOS. Ouvinte e `xpc_main`: `bootstrap_check_in`. Os XPC services do bundle (`Contents/XPCServices`) são registrados como jobs sob demanda. Detalhes em [servicos.md](../../servicos.md).
- Serviço inexistente: depois de `resume`, o handler recebe `XPC_ERROR_CONNECTION_INVALID` uma vez, como num Mac sem o serviço. Serviço que morre: `INTERRUPTED`, e o próximo envio reconecta.
- O fio é próprio do mOS: os dois lados precisam ser esta libxpc. Um daemon da Apple não conversa com ela. Não há `fd` no dicionário; `xpc_dictionary_set_mach_send` vai com descritor `COPY_SEND`.
- `NSXPCConnection`/`NSXPCListener` fazem proxy com até 4 argumentos objeto; não filtram protocolo. `anonymousListener` não publica endpoint.
- `xpc_dictionary_get_audit_token` e `xpc_pipe_simpleroutine` são stubs vazios em [sys_zerados.c](../../../userland/libsystem/sys_zerados.c).

**Testado:** [userland/tests-xpc](../../../userland/tests-xpc/main.c) deu 24/24 no `machotest` (host) em 6 nov. 2026 ([compat-apps.md](../../compat-apps.md)), quando as conexões só davam `INVALID`. Depois vieram as conexões reais; [checklist-compat.md](../../checklist-compat.md) registra que a contagem não foi reexecutada. O `LaunchdTeste.app` ([servicos.md](../../servicos.md)) cobre daemon sob demanda, `INTERRUPTED` e XPC service do bundle no QEMU, sem placar registrado. O `tools/xpctest.c` de [instalacao-runtime.md](../../instalacao-runtime.md) (34/34) testa o registro de bundles, não a libxpc.

## Como testar

| O que mudou | Teste | Como rodar |
|---|---|---|
| `mnet_*`, NSURLSession por baixo | `tools/mnet_host_test.c`, `mnet_client_test.c`, `mnet_stream_test.c`, `mnet_h2mux_test.c` | Linha de `gcc` do topo de cada arquivo. No Mac: `-D_DARWIN_C_SOURCE` e `-I/-L` do brotli do Homebrew |
| Motor TLS do kernel | `tools/tls_local_test.c` (+ `tools/tls_local_certs.sh`) | Contra `openssl s_server`; no Linux |
| SecureTransport no app | [userland/tests-tls](../../../userland/tests-tls/main.c) | `tools/build-tlstest-app.ps1` + `run.ps1` (Windows); saída `tlstest:` no serial |
| Sockets, IPv6, UDP | `userland/tests-net`, `tests-net6`, `tests-udp` | `tools/build-nettest.ps1`, `build-nettest6.ps1`, `build-udptest.ps1` |
| SecKey, CommonCrypto, certificados | `tools/seckeytest.py`, `tools/cctest.py`, `tools/seccerttest.py` | `python3 -I tools/<x>.py`; precisam do OpenSSL |
| CryptoKit | `tools/cryptokit-hosttest.sh` | `SWIFTC=... sh tools/cryptokit-hosttest.sh` (toolchain Swift do Linux) |
| TCC | `tools/tcctest.c`, `tools/tccprompttest.c`, `tools/tccutiltest.sh` | Linha do topo do arquivo |
| Login items, SMJob, Gatekeeper, sandbox | `tools/loginitemtest.c`, `smlogintest.c`, `smjobtest.c`, `gatekeepertest.c`, `sandbox_host.c` | Linha do topo; o `sandbox_host` já roda no `tools/build.sh` |
| XPC | [userland/tests-xpc](../../../userland/tests-xpc/main.c) | `tools/build-xpctest.ps1` + `machotest` ([testes-linux.md](../../testes-linux.md)) |

O que um teste de host não cobre: as classes ObjC (NSURLSession, CFStream, `nw_*`) só rodam com o runtime ObjC do mOS, isto é, no `machotest` ou na VM.

## Divergências encontradas

Doc × código (vale o código):

1. **Keychain.** [compat-apps.md](../../compat-apps.md) diz que a chave do arquivo "sai do nome de login". O código ([kcseal.inc](../../../userland/libsystem/kcseal.inc)) usa 32 bytes de RDSEED/RDRAND em `mos-keychain.key`; a chave do login só abre arquivos antigos para migrar. O pedido deste capítulo falava em Keychain "sem cifra": o arquivo é cifrado e autenticado, mas a chave fica no disco ao lado, sem senha.
2. **SecTrust.** [compat-apps.md](../../compat-apps.md) e o comentário do topo de [security.c](../../../userland/libsystem/security.c) dizem que a avaliação do app devolve "não confiável" e que SecKey/PKCS#12/SecureTransport devolvem erros. O código tem avaliador real (`cx_sectrust_eval`, [sectrust.c](../../../userland/libsystem/sectrust.c)), SecKey e PKCS#12 reais ([servicos-seguranca-plano.md](../../servicos-seguranca-plano.md), fases 1 e 2).
3. **SecureTransport.** [compat-apps.md](../../compat-apps.md) e o comentário do topo de [securetransport.c](../../../userland/libsystem/securetransport.c) dizem "sem certificado de cliente, sem ALPN". O código tem `SSLSetCertificate` → `MOS_NET_TLS_IDENTITY` e ALPN pelo motor. O comentário do topo de [kernel/net/tls.c](../../../kernel/net/tls.c) ainda diz que o `CertificateRequest` é respondido com Certificate vazio, mas `tls_set_client_identity` existe no mesmo arquivo.
4. **Verificação desligável.** [rede-apps.md](../../rede-apps.md) (etapa 9a) diz que "o motor TLS do kernel sempre verifica". Desde `83b25378` (17 nov.) o SecureTransport pede `MOS_NET_TLS_NOVERIFY` quando o app usa `SSLSetEnableCertVerify(false)`, `AllowsAnyRoot`, `AllowsExpired*`, `SSLSetTrustedRoots` ou `BreakOnServerAuth`, e confere a cadeia no libSystem. Continua verdade para NSURLSession, CFStream e Network.framework, que não pedem `NOVERIFY`.
5. **PAC.** [compat-apps.md](../../compat-apps.md) lista `CFNetworkExecuteProxyAutoConfiguration*` como stub que devolve nulo. Existe [cfpac.c](../../../userland/libsystem/cfpac.c) com o JavaScriptCore.
6. **libcurl.** [rede-apps.md](../../rede-apps.md) (etapa 8) e o comentário de `/usr/lib/libcurl.4.dylib` em [macho.c](../../../kernel/compat/macho.c) (`libsystem_dylib_ok`) descrevem a libcurl sobre o `mnet`. A imagem de hoje traz a curl 8.23.0 + mbed TLS em `/usr/lib/libcurl.4.dylib`, e o disco ganha (`link_abs_dep`). A do `mnet` só atende quando o arquivo não existe.
7. **XPC.** [compat-apps.md](../../compat-apps.md) diz que toda conexão XPC recebe `CONNECTION_INVALID`. O [xpc.c](../../../userland/libsystem/xpc.c) atual faz conexões Mach reais com o launchd ([servicos.md](../../servicos.md)); só o serviço inexistente dá `INVALID`.
8. **ServiceManagement.framework.** O comentário de [userland/frameworks/ServiceManagement/ServiceManagement.c](../../../userland/frameworks/ServiceManagement/ServiceManagement.c) diz que "o mOS ainda não tem launchd de serviços" e que `SMJobSubmit` falha. O carregador resolve esse framework no libSystem (`libsystem_dylib_ok`, sem o fallback de disco), onde [smjob.c](../../../userland/libsystem/smjob.c) fala com o launchd. A dylib separada não está nesse caminho.
9. **AF_UNIX.** [compat-apps.md](../../compat-apps.md) diz que o `connect` de `AF_UNIX` dentro do processo devolve `ECONNREFUSED` (`sockets.c`). Hoje `AF_UNIX` é a syscall `SYS_UNIX` do kernel ([af-unix.md](../../af-unix.md)).
10. **Network.framework, metadados TLS.** [rede-apps.md](../../rede-apps.md) (etapa 7) fala em "metadados TLS". A versão gravada é fixa em 1.3 e a cifra não é preenchida (`nwnet.c`).
11. **`mnet_host_test`.** [rede-apps.md](../../rede-apps.md) registra 824/824 (etapa 9b). O total atual do arquivo é 821 (820/821 no Mac em 13 dez., a falha é ambiental). A diferença de 3 não foi investigada.

Doc × doc:

12. [compat-apps.md](../../compat-apps.md) (seção TLS) lista "só cliente, sem certificado de cliente, sem ALPN"; [rede-apps.md](../../rede-apps.md) e [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md) registram ALPN (16 nov.) e certificado de cliente (16 nov.). [checklist-compat.md](../../checklist-compat.md) ainda diz "Falta UDP para os apps" na linha de rede, enquanto [falta-compat.md](../../falta-compat.md) dá UDP 34/34.
13. Caminho de reserva do `HOME`: o Keychain usa `/Usuarios/visitante` ([security.c](../../../userland/libsystem/security.c), `keychain_path`), o TCC e o Foundation usam `/Users/Visitante` ([tcc.c](../../../userland/libsystem/tcc.c), [foundation.c](../../../userland/libsystem/foundation.c)). Código × código; só importa num processo sem `HOME`.
14. [servicos-seguranca-plano.md](../../servicos-seguranca-plano.md) (levantamento de 15 nov.) diz que o CommonCrypto não tem `CCRSA*`/`CCEC*`/`CCKDF*`. Vieram em [commoncrypto_asym.c](../../../userland/libsystem/commoncrypto_asym.c) (13 dez.).

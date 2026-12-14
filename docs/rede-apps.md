# Rede de alto nível para apps (frente da Patricia)

Dona: Patricia (`patricia/*`). Escopo: CFNetwork e NSURLSession completos (HTTP/1.1, HTTP/2, WebSocket,
cookies, cache, proxy, background), Network.framework (C `nw_*` e o módulo Swift `Network`), libcurl, TLS 1.3
completo, Bonjour/mDNS (`dns_sd.h`) e multicast UDP.

Fora do escopo (outros donos): drivers de placa (Felipe), `NSURL`/`NSURLComponents`/`NSData` (Eduardo),
runtime Swift (Fernanda), Keychain/SecTrust além do que o TLS precisa (Natalia).

## Levantamento (main `97c611b`, 15 nov. 2026)

| Peça | Onde estava | Estado encontrado |
|---|---|---|
| Motor TLS | `kernel/net/tls.c` + `crypto.c` + `x509.c`, syscalls `MOS_NET_TLS_*` | Cliente TLS 1.3/1.2, ALPN fixo `http/1.1`, sem servidor, sem retomada (ticket ignorado), sem certificado de cliente, sem ALPN negociável |
| SecureTransport | `userland/libsystem/securetransport.c` | Cliente sobre o motor do kernel; `SSLSetALPNProtocols` ignorado; lado servidor devolve NULL |
| NSURLSession | `userland/libsystem/foundation_more.c` (`http_do`) | Um pedido `Connection: close`, lê até o fim; **sem chunked**, sem redirect, sem keep-alive, sem cookies, sem cache, sem proxy, sem gzip, sem HTTP/2, sem WebSocket, configuração única compartilhada |
| libcurl | `userland/libsystem/libcurl_easy.c` (substituído por `libcurl.c`) | easy + URL parser, HTTP/1.1 com chunked e redirect; sem multi, sem share, sem cookies, sem HTTP/2, sem proxy |
| CFStream | `cfstream.c` (saiu) | Era só arquivo/memória sobre `NSInputStream`; hoje `cfnetstream.c` + `mnet_stream.c` (etapa 9) |
| CFHost / reachability | `cfhost.c`, `wa_net.c` | Resolução real; reachability com estado fixo |
| Network.framework C | `sys_zerados.c` | 25 `nw_*` vazios |
| Network Swift | `sys_zerados.c` | 154 símbolos vazios (`NWConnection`, `NWListener`, `NWBrowser`, `NWPathMonitor`...) |
| Bonjour | — | `DNSService*` inexistente |
| Multicast UDP | `kernel/net/userudp.c`, `sockets_udp.inc` | Saída passa; `IP_ADD_MEMBERSHIP` aceito e ignorado; entrada depende da placa; sem IGMP |
| Proxy | `sys_zerados.c` | `kCFNetworkProxies*` são ponteiros nulos; sem `CFNetworkCopySystemProxySettings` real, PAC devolve nulo |

## Arquitetura

Um núcleo C portátil, `mnet` (`userland/libsystem/mnet_*.c` + `mnet.h`), sem dependência de ObjC, compilado
igual no libSystem (freestanding) e no host (gcc) para os testes. Todas as APIs públicas (NSURLSession, CFNetwork,
libcurl, `nw_*`, `dns_sd`) são cascas finas sobre ele.

```mermaid
flowchart TD
  NSURLSession --> core[mnet: pedido/resposta, pool, redirect, auth]
  CFNetwork[CFHTTPMessage / CFReadStream HTTP] --> core
  libcurl --> core
  core --> h1[HTTP/1.1]
  core --> h2[HTTP/2 + HPACK]
  core --> ws[WebSocket]
  core --> jar[cookies RFC 6265]
  core --> cache[cache RFC 9111]
  core --> proxy[proxy HTTP/HTTPS/SOCKS5 + PAC]
  h1 --> tr[transporte: TCP + TLS]
  h2 --> tr
  ws --> tr
  nw[Network.framework nw_* e Swift] --> tr
  tr --> tls[motor TLS do kernel, ALPN h2/http1.1]
  dnssd[dns_sd / NWBrowser] --> mdns[mDNS/DNS-SD multicast 224.0.0.251:5353]
```

## Plano (ordem de entrega, um PR por etapa)

1. **Núcleo HTTP portátil** — parser incremental de resposta HTTP/1.1 (status, cabeçalhos dobrados, chunked com
   trailers, Content-Length, fim por fechamento, 1xx/100-continue), serialização de pedido, cookies RFC 6265
   (Set-Cookie, domínio/caminho, Expires/Max-Age, Secure, HttpOnly, SameSite, sufixo público básico, arquivo
   persistente), HPACK RFC 7541 (tabelas estática e dinâmica, Huffman). Testes de host.
2. **TLS 1.3 completo no motor** — ALPN configurável e lido de volta (`h2`, `http/1.1`), retomada por ticket
   (PSK, `psk_dhe_ke`), certificado de cliente, lado servidor (TLS 1.3, para `NWListener`/SecureTransport servidor),
   novas syscalls `MOS_NET_TLS_CONFIG`/`MOS_NET_TLS_INFO`; SecureTransport com ALPN real.
3. **HTTP/2** — quadros, fluxos, controle de fluxo, SETTINGS/PING/GOAWAY/RST, multiplexação no pool.
4. **NSURLSession novo** (sai de `foundation_more.c`, combinado com o Eduardo) — configurações reais
   (default/ephemeral/background), fila de delegate, data/upload/download/stream/WebSocket tasks, redirect com
   delegate, autenticação (Basic, Digest, servidor, cliente), cookies (`NSHTTPCookieStorage`/`NSHTTPCookie`),
   cache (`NSURLCache`), métricas, progresso, cancel/suspend/resume com resumeData, gzip/deflate/br, async Swift.
5. **WebSocket** — RFC 6455 (handshake, máscara, fragmentação, ping/pong, close), `permessage-deflate`,
   `NSURLSessionWebSocketTask`, `nw_ws_*`.
6. **Proxy** — `CFNetworkCopySystemProxySettings`, `kCFNetworkProxies*` reais, CONNECT, SOCKS5, PAC.
7. **Network.framework** — `nw_*` C completo (connection, listener, browser, path monitor, parameters,
   protocol options TCP/UDP/TLS/WS, framer) sobre o transporte; depois o módulo Swift (154) com a Fernanda.
8. **libcurl** — easy/multi/share sobre o núcleo (HTTP/2, cookies, proxy).
9. **CFNetwork restante** — `CFHTTPMessage`, `CFReadStreamCreateForHTTPRequest`, par de socket com TLS
   (`kCFStreamPropertySSLSettings`), `CFHost` assíncrono.
10. **Multicast e Bonjour** — `IP_ADD_MEMBERSHIP`/IGMPv2 no kernel (filtro da placa com o Felipe), mDNS
    (RFC 6762) e DNS-SD (RFC 6763): `DNSServiceRegister/Browse/Resolve/GetAddrInfo/QueryRecord`, `NSNetService`,
    `NWBrowser`.

## Estado

| Etapa | Estado | Teste |
|---|---|---|
| 1. Núcleo HTTP portátil | pronto (PR desta etapa): `mnet_util.c`, `mnet_h1.c`, `mnet_cookie.c`, `mnet_hpack.c` | `tools/mnet_host_test.c`: 638/638 no gcc com ASan/UBSan; os 12 blocos do Apêndice C da RFC 7541 decodificam e o codificador gera os mesmos bytes; `zig cc` freestanding x86_64 e arm64 compila sem aviso |
| 2. TLS (ALPN) | ALPN configurável e lido de volta; versão e cifra reais no SecureTransport. Retomada por ticket no 1.3 (`psk_key_exchange_modes` + `pre_shared_key` em psk_dhe_ke, cache de 32 tickets no kernel por SNI, uso único, cadeia original guardada junto para o SecTrust; ticket de sessão que o kernel não validou só serve a quem também deixa a validação para o app). Falta: lado servidor, 0-RTT, retomada no 1.2 | `tools/tls_local_test.c`: 44/44 contra `openssl s_server` (h2 em 1.3 e 1.2, queda para http/1.1, servidor sem ALPN; retomada em 3 conexões seguidas, ticket recusado por outro servidor, depois de HelloRetryRequest, com SHA-384, e o ticket não validado que não pula a validação). Contra servidores reais (13 dez.): google, cloudflare, example.com, wikipedia e api.anthropic.com retomam e o handshake gasta de 2 a 4 vezes menos CPU no host; o github.com recusa o ticket e o handshake completo segue |
| 3. HTTP/2 | codec pronto (`mnet_h2.c`); ainda não ligado a API pública | `tools/mnet_host_test.c`: 9 MiB por janelas, 103 + 200 + trailers, CONTINUATION, PING, RST, GOAWAY, erros; servidor h2c do mnet contra o `curl --http2-prior-knowledge` do host (nghttp2): 201 e 64 KB de corpo |
| 4a. Motor do cliente | pronto (`mnet_client.c`, `mnet_decode.c`, `mnet_url.c`); ainda não ligado ao NSURLSession | `tools/mnet_client_test.c`: 22/22 contra `tools/mnet_http_servidor.py` (keep-alive, 5 redirects, laço, 303, 307 com corpo, delegate recusando redirect, gzip, chunked, cookies no redirect, tempo esgotado, erros); com `rede`: 35/35, HTTP/2 real por ALPN sobre o TLS do mOS em google, cloudflare, github e example.com, reuso de conexão, certificado vencido recusado |
| 4b. NSURLSession novo | escrito e compilado (`nsurlsession.c`, `urlsession_io.c`, `mnet_cache.c`); o antigo saiu de `foundation_more.c` (combinado com o Eduardo, que acrescentou a API de `NSURLRequest`/`NSHTTPURLResponse` no PR #316) | regras de cache: `mnet_host_test` 736/736; motor por baixo: `mnet_client_test` 35/35. As classes ObjC **não** rodaram: não há harness de host com o runtime ObjC; o primeiro teste delas é o build final |
| 5. WebSocket | núcleo (`mnet_ws.c`) e cliente sobre o transporte (`mnet_ws_open`) testados; `NSURLSessionWebSocketTask`/`NSURLSessionWebSocketMessage` escritos e compilados (não executados) | `mnet_host_test` 761/761: SHA-1, Sec-WebSocket-Accept e quadros da RFC 6455 §5.7, exemplos da RFC 7692 §7.2.3, erros 1002/1007, ida e volta com deflate e 3 × 1 MiB, close; servidor do mnet contra o cliente WebSocket do Node. `mnet_client_test rede` 38/38: `wss://echo.websocket.org` sobre o TLS do mOS |
| 6. Proxy | regras e constantes prontas (`mnet_proxy.c`, `cfproxy.c`); NSURLSession usa o proxy do sistema quando a configuração não tem um. PAC avaliado com o JavaScriptCore do mOS (`cfpac.c`, PR seguinte) | `mnet_host_test` 778/778: exceções (curinga, domínio, CIDR, prefixo, nomes simples, loopback), ordem PAC → HTTP/HTTPS → SOCKS → direto, leitura de resultado PAC |
| 6b. Interfaces, SystemConfiguration de rede, libresolv | syscall `MOS_NET_IFLIST` (placas reais do kernel), `netif.c` (`getifaddrs` com AF_INET/AF_INET6/AF_LINK e if_data, `if_nametoindex`/`if_indextoname`/`if_nameindex`), `scnetwork.c` (`SCNetworkInterface*`, `SCNetworkService*`, `SCPreferences*`, chaves kSC*), `res_9_nmkquery`/`nsend`/`setservers`/`getservers` | `tools/resolv_host.c`: consulta real montada por `res_9_nmkquery` e mandada por `res_9_nsend` (9.9.9.9). As partes que dependem da syscall nova só rodam no build final |
| 7. Network.framework C | `nwnet.c`: ~290 funções `nw_*`/`sec_protocol_*` (endpoints, parâmetros, pilha, opções TCP/UDP/TLS/WS/IP, conexão TCP/UDP/TLS/WS com send/receive/receive_message e metadados, listener TCP/UDP, monitor de caminho com interfaces reais, contextos, erros); saem os 26 stubs de `sys_zerados.c`, `vscode_network.c` e os de `chrome.c`/`security.c`. Em 13 dez.: `nw_framer` de verdade (o framer da pilha roda no fio da conexão por cima do transporte, com o TLS por baixo; start/input/output/wakeup/stop/cleanup, parse/deliver/write com e sem cópia, pass-through, mensagens com chave/valor), `nw_resolver_*` (getaddrinfo num fio), `nw_path_create_evaluator_for_endpoint`, `nw_array_*`, `nw_context_*` (um contexto só no mOS; o objeto guarda o pedido), `nw_ip_create_metadata`, `nw_ws_response_*` com a resposta 101 da conexão cliente; saem os stubs de framer de `services_corpus.c`. Falta `nw_browser` (Bonjour), TLS de servidor no listener, `nw_ws_request` no listener WS e a `prepend_application_protocol` depois de pronto | só compilado (x86_64 e arm64, zig cc freestanding): objetos ObjC com blocos, sem harness de host; os 19 símbolos C do Network que o corpus pedia e faltavam saem definidos no `nwnet.o`. Nada rodou no QEMU |
| 7b. Network Swift | overlay `userland/sdk/swift-objc/Network` (vai no binário do Network.framework; a `libswiftNetwork.dylib` sai vazia com o LC_LOAD_DYLIB do framework, porque o linker do zig não tem `-reexport_library`): `NWConnection` (estados, receive/send, `ContentContext`, relatórios só com tempo total e bytes da API), `NWListener` (o `Service` é guardado, sem anúncio mDNS), `NWEndpoint`, `IPv4Address`/`IPv6Address`, `NWError`, `NWTXTRecord`, `NWParameters` (`ProtocolStack`, `PrivacyContext` com DNS cifrado guardado e não aplicado, `ProxyConfiguration` que vira o dicionário de proxy do CFNetwork), `NWProtocol{TCP,UDP,IP,TLS,WebSocket}`, `NWProtocolFramer` (roda no Swift sobre os bytes da conexão do C; `prependApplicationProtocol` lança ENOTSUP), `NWPathMonitor` como `AsyncSequence`, `NWBrowser` (fica pronto e sem resultados: o mOS não tem mDNS). Saem os 154 stubs `$s7Network` de `sys_zerados.c`, que vinham antes da busca plana do carregador e esconderiam o overlay | compilado com o swift-frontend 6.4.2 do Xcode para x86_64 e arm64 contra os módulos do build da main; dos 405 símbolos Swift do Network no corpus, o `Network.o` exporta 397 (os 8 que faltam são da extensão do NetworkExtension); ligado com o zig numa pasta de rascunho. Não rodou no QEMU nem passou pelo build completo |
| 8. libcurl | `libcurl.c` sobre o mnet (substitui `libcurl_easy.c`): easy, multi (callbacks no fio do chamador), share de cookies, URL API, MIME, `curl_easy_header`, escape, versão; Basic/Digest (`mnet_auth.c`), proxy por opção e por ambiente | `tools/libcurl_mnet_test.c`: 42/42 (GET/POST/PUT por READFUNCTION, redirects e limite, gzip com e sem ACCEPT_ENCODING, cookies em arquivo Netscape, FAILONERROR, Basic, Digest conferido pelo servidor, tempo, HEAD, MIME, multi com 3 transferências, URL API, escape; com `rede`: HTTP/2 em example.com e recusa de certificado vencido) |
| 9a. Streams (CFStream/NSStream) | `mnet_stream.c` (núcleo) + `cfnetstream.c`: `NSStream`/`NSInputStream`/`NSOutputStream` (memória, arquivo, buffer, URL), `CFReadStream*`/`CFWriteStream*` com cliente, run loop e fila reais, `CFStreamCreateBoundPair`, pares de socket (host, `CFHost`, fd nativo, assinatura) com TLS antes ou depois do open e SOCKS4a/5, `+getStreamsToHostWithName:`, constantes reais (saem os nulos de `sys_zerados.c`, `cfstream.c`, o par de `cf_public.c` e o `NSInputStream` de `slack_frameworks.c`, combinado com o Eduardo) | `tools/mnet_stream_test.c` 150/150 com ASan/UBSan: regras de evento do CFStream, arquivo com append e offset, 1 MiB por par de 4 KiB entre fios, EPIPE, socket com eco local (com e sem `wait`), ECONNREFUSED, NetDB, fd nativo, SOCKS4a/5 com senha e recusas; com `rede`: TLS no example.com no open e por STARTTLS. Classes ObjC só compiladas |
| 9b. CFHTTPMessage, stream HTTP, CFHost | `mnet_msg.c` (mensagem solta: montar, ler aos pedaços com obs-fold e LF puro, serializar na forma de origem) + `cfhttp.c`: `CFHTTPMessage*` completo, `CFHTTPAuthentication*` (Basic, Digest MD5/SHA-256, domínios, realm), `CFHTTPMessageApplyCredentials`/`AddAuthentication`, `CFReadStreamCreateForHTTPRequest`/`ForStreamedHTTPRequest` (fio com `mnet_fetch` escrevendo num par; `kCFStreamPropertyHTTPResponseHeader`, `FinalURL`, `FinalRequest`, `ShouldAutoredirect`, `HTTPProxy`, `RequestBytesWrittenCount`); `cfhost.c` reescrito: resolução assíncrona num fio com callback pelo run loop, cancelamento, `kCFHostNames` por PTR, `kCFHostReachability`, `CreateWithAddress`/`CreateCopy`, NSHost com IPv6 e nomes reversos | `mnet_host_test` 824/824 (mensagens, desafios, PTR com compressão, laço de ponteiros, NXDOMAIN); `mnet_stream_test` 162/162: 600 KiB por fetch → par de 256 KiB → leitor, 404 com cabeçalho, app largando no meio (fetch cancelado), conexão recusada chegando ao leitor; com `rede`, PTR real de 8.8.8.8 = dns.google. Classes ObjC só compiladas |
| 9c. NSURLSessionStreamTask | `nsurlsession_stream.inc`: `streamTaskWithHostName:port:`/`WithNetService:`, leitura com mínimo/máximo/prazo, escrita, `closeRead`/`closeWrite` (SHUT_WR), `startSecureConnection` (STARTTLS do núcleo), `captureStreams`, delegate `readClosed`/`writeClosed`/`didBecomeInputStream:outputStream:`, cancelamento | núcleo: `mnet_stream_test` (socket, STARTTLS, `mnet_stream_read_wait` com prazo). A tarefa ObjC só compilada. Limites: `stopSecureConnection` não volta para texto claro; `closeWrite` com TLS não manda close_notify |
| 3b. HTTP/2 multiplexado | `mnet_client.c`: pedidos simultâneos à mesma origem dividem uma conexão h2 (um fluxo cada) até o `SETTINGS_MAX_CONCURRENT_STREAMS`; sem fio próprio (o pedido que precisa de dados vira o leitor da vez e enche a caixa de cada fluxo); janela por fluxo devolvida só quando o pedido consome (`manual_win` + `mnet_h2_consumed`); quem chega junto a uma origem nova espera o ALPN do primeiro (coalescência); `REFUSED_STREAM` e GOAWAY repetem numa conexão nova; `tls_pending` no motor TLS | `tools/mnet_h2mux_test.c` 19/19 com ASan/UBSan contra o `http2` do Node (`tools/mnet_h2_servidor.js`): 10 pedidos em ~0,5 s numa conexão, servidor com 4 fluxos (2 conexões), leitor lento de 6 MiB sem atrasar os outros (1,5 s contra 15 s), upload de 3 MiB junto com GETs, cancelamento no meio, GOAWAY. `mnet_client_test rede` 38/38 e `libcurl_mnet_test rede` 42/42 |
| 2b. TLS: certificado de cliente | `kernel/net/tls.c`: `tls_set_client_identity` (cadeia + chave DER PKCS#1/SEC1/PKCS#8 ou X9.63, conferida contra a folha), resposta ao `CertificateRequest` no 1.3 (`signature_algorithms` do pedido, CertificateVerify de cliente) e no 1.2 (Certificate, CertificateVerify depois do ClientKeyExchange); `pk.c`: `rsa_sign_pss`/`rsa_sign_pkcs1`; syscall `MOS_NET_TLS_IDENTITY`; `SSLSetCertificate` (identidade + intermediários) | `tools/tls_local_test.c` 31/31 contra `openssl s_server -Verify`: EC P-256 (PKCS#8 e SEC1), EC P-384 (PKCS#8 e X9.63 do SecKey), RSA 2048 (PKCS#8 e PKCS#1), em TLS 1.3 e 1.2; chave de outro certificado recusada; sem certificado o servidor recusa. Limite: a exponenciação RSA privada não é de tempo constante |
| 9d. CFURLRequest/CFURLResponse/CFHTTPCookieStorage/CFURLCache | `cfnet_urlrequest.c` (13 dez.): os tipos CF são os próprios objetos NS do sistema de URL e as funções mandam a mensagem equivalente; `CFURLResponseGetHTTPResponse` monta o CFHTTPMessage; SPI `_CFURLStorageSession*` (depósito privado + cache em memória), `_CFHostIsDomainTopLevel` (Public Suffix List), contexto ATS guardado sem política, limites do cache de conexões; `_CFHTTPMessageSetResponseURL` em `cfhttp.c`. Limites: `CFHTTPCookieStorageCreateFromFile` não lê o arquivo (depósito privado em memória), sem lista HSTS, sem contexto SSL na resposta, prioridade e MIME trocado ficam em objeto associado | só compilado (x86_64 e arm64); os 44 símbolos do CFNetwork que o corpus pedia e não tinham definição saem definidos |
| 9e. NetworkStatistics, vmnet, SC | `services_corpus.c`: `NStatManager*` sem fontes (o kernel não tem o ntstat; os blocos de término rodam na fila do gerente), chaves `vmnet_host_*`; `scnetwork.c`: `SCPreferencesCreateWithOptions` | só compilado |
| 10 | não iniciado | — |

### Etapa 1 — o que está no código

- **HTTP/1.1** (`mnet_h1.c`): parser incremental em qualquer fatiamento (testado de 1 em 1 byte), 1xx descartado com
  evento, 101 marca upgrade, HEAD/204/304 sem corpo, chunked com extensões e trailers, Content-Length repetido igual
  aceito e diferente recusado, fim por fechamento, linha dobrada (obs-fold), CR solto e nome com espaço recusados,
  limite de 256 KiB na cabeça, keep-alive por versão e `Connection`, bytes da próxima resposta devolvidos (pipeline).
  O pedido corta CR/LF dentro de campos (sem injeção) e não manda `Content-Length: 0` em GET/HEAD.
- **Cookies** (`mnet_cookie.c`): RFC 6265 com as regras de 6265bis (SameSite, `__Secure-`/`__Host-`, Secure só de
  origem segura e não sobrescrito por origem insegura, CTL recusa o cookie, nome vazio). Public Suffix List inteira
  embutida (`mnet_psl.inc`, 10119 regras, MPL-2.0, IDN em punycode, curinga e exceção). Limites 3000 no total e 180
  por domínio, com despejo do menos usado. Arquivo Netscape do curl com `#HttpOnly_`.
- **Datas**: o algoritmo do RFC 6265 §5.1.1 (IMF-fixdate, RFC 850, asctime e variações) e a formatação IMF.
- **HPACK** (`mnet_hpack.c`): tabelas geradas do texto da RFC (`mnet_hpack_tab.inc`), Huffman canônico com checagem
  de EOS e de enchimento, tabela dinâmica em anel, atualização de tamanho (menor e final, §4.2), campos sensíveis como
  "nunca indexar".

Ainda não ligado a nenhuma API pública: isso entra nas etapas 2–4.

### Etapas 2 e 3 — o que está no código

- **ALPN** (`kernel/net/tls.c`): `tls_set_alpn` (lista no formato do fio, antes do handshake), `tls_get_alpn`,
  `tls_get_version`, `tls_get_suite`. A escolha do servidor é lida do EncryptedExtensions (1.3) ou do ServerHello (1.2)
  e recusada se não estiver na oferta ou se vier no ServerHello do 1.3. Syscalls novas `MOS_NET_TLS_ALPN` e
  `MOS_NET_TLS_INFO` (`mos_net_tls_info_t`). O SecureTransport passa a mandar a lista de `SSLSetALPNProtocols`,
  `SSLCopyALPNProtocols` devolve o escolhido e `SSLGetNegotiatedProtocolVersion`/`SSLGetNegotiatedCipher` dizem a
  verdade (antes: 1.2 e 0x1301 fixos).
- **HTTP/2** (`mnet_h2.c`): prefácio, SETTINGS (push desligado, 256 fluxos, janela 4 MiB por fluxo e 16 MiB na
  conexão), HEADERS/CONTINUATION com HPACK, DATA com enchimento, controle de fluxo nos dois sentidos com
  WINDOW_UPDATE, mudança de INITIAL_WINDOW_SIZE aplicada aos fluxos abertos, PING, RST_STREAM, GOAWAY (fluxos acima
  do último viram REFUSED_STREAM para serem refeitos), validação de campos (minúsculas, pseudo-cabeçalhos primeiro,
  campos de conexão proibidos), 1xx e trailers. Servidor também, para `NWListener` e testes.

### Etapa 4a — motor do cliente

- `mnet_fetch`: um pedido por chamada, bloqueante, transporte trocável (`mnet_io_t`: conectar, TLS com ALPN, ler e
  escrever com tempo, relógios, trava do pool). Pool por origem (até 32 ociosas, 90 s), segunda tentativa quando a
  conexão reaproveitada cai antes da resposta. HTTPS oferece `h2,http/1.1` e segue o que o servidor escolher.
- Redirect: 301/302 com POST e 303 viram GET sem corpo; 307/308 repetem método e corpo (corpo em fluxo só com
  `body_rewind`); limite de 16 (`NSURLErrorHTTPTooManyRedirects`); delegate pode trocar a URL ou receber o 3xx.
- Cookies do jar em todo salto (Set-Cookie de redirect vale no seguinte), `Accept-Encoding: gzip, deflate, br`
  com descompressão em fluxo, cabeçalhos de conexão do app descartados, `User-Agent`/`Accept`/`Accept-Language` padrão.
- Proxy HTTP (forma absoluta), túnel CONNECT para HTTPS (com `Proxy-Authorization`), SOCKS5 com usuário e senha e
  nome resolvido pelo proxy. Proxy HTTPS com destino HTTPS (TLS dentro de TLS) devolve `MNET_E_UNSUPPORTED`.
- Erros com os códigos de `NSURLErrorDomain` (-1001 tempo, -1003 nome, -1004 conexão, -1005 perdida, -1007, -1015,
  -1200 TLS...). Cancelamento por flag, conferida a cada 250 ms.
- Limite conhecido: pedidos simultâneos para a mesma origem em HTTP/2 usam conexões separadas (sem multiplexar).

### Etapa 4b — NSURLSession e companhia (`userland/libsystem/nsurlsession.c`)

- **Configuração**: default, ephemeral (jar e cache próprios, em memória), background (identificador guardado; roda em
  primeiro plano, não há daemon de transferência). Todos os campos públicos, cabeçalhos adicionais, proxy
  (`connectionProxyDictionary` HTTP/HTTPS/SOCKS), tempos de pedido e de recurso, política de cache e de cookies.
- **Tarefas**: dados, envio (dados, arquivo, fluxo com `needNewBodyStream:`), download (arquivo temporário entregue a
  `didFinishDownloadingToURL:` e apagado depois, progresso, `cancelByProducingResumeData:` e retomada por `Range` +
  `If-Range`). `resume`/`suspend` (suspender segura a entrega)/`cancel` (-999), estado, contadores, prioridade,
  `earliestBeginDate`, delegate por tarefa, métricas (`NSURLSessionTaskMetrics` com protocolo h2/http1.1 e reuso).
- **Delegate**: fila serial da sessão, ou a principal quando o app passou `mainQueue`; resposta (permitir, cancelar,
  virar download), dados, redirect (trocar ou recusar o pedido), desafios, envio, cache (`willCacheResponse:`),
  conclusão, `didBecomeInvalidWithError:` em `finishTasksAndInvalidate`/`invalidateAndCancel`, `getTasks`/`getAllTasks`,
  `reset`/`flush`.
- **Autenticação**: Basic e Digest (MD5, SHA-256, `-sess`, `qop=auth`), usuário da URL, `NSURLCredentialStorage`
  (sessão em memória, permanente no Keychain como senha de internet), desafio ao delegate com contagem de falhas,
  407 de proxy. Confiança do servidor: desafio `ServerTrust` com o `SecTrust` da cadeia em toda conexão TLS nova;
  como o kernel já recusa cadeia inválida, um app não consegue aceitar certificado autoassinado. NTLM/Negotiate: não
  há; o 401 é entregue.
- **Cookies**: `NSHTTPCookie` (propriedades, `cookiesWithResponseHeaderFields:forURL:` separando Set-Cookie juntados
  por vírgula, `requestHeaderFieldsWithCookies:`) e `NSHTTPCookieStorage` sobre o jar do mnet, persistido em
  `~/Library/Cookies/mos-cookies.txt` (formato Netscape), com as três políticas e as notificações de mudança.
- **Cache**: `NSURLCache` em memória e em disco (`~/Library/Caches/<bundle>/mos-urlcache`), chave URL + Vary, frescor e
  revalidação pelas regras de `mnet_cache.c`, 304 mesclado, políticas de pedido 0–5, `NSCachedURLResponse` completo.
- **NSURLProtocol**: classes registradas (globais e `protocolClasses`) interceptam pedidos; o cliente entrega resposta,
  dados, redirect, falha e resposta do cache para a tarefa. Propriedades por pedido (`setProperty:forKey:inRequest:`).
- **NSURLConnection**: síncrono, assíncrono com `NSOperationQueue`, e com delegate (resposta, dados, redirect, envio,
  cache, desafio com `sender`), em cima de uma sessão própria.
- **Fora (por enquanto)**: `NSURLSessionWebSocketTask` e `NSURLSessionStreamTask` (etapa 5), multiplexação HTTP/2 de
  vários pedidos numa conexão, APIs Swift `async` (`URLSession.data(for:)` etc.) que ficam na ponte Swift.

### Etapa 5 — WebSocket

- `mnet_ws.c`: handshake (chave, `Sec-WebSocket-Accept` com SHA-1 próprio, subprotocolo, validação do 101), quadros com
  máscara do cliente, fragmentação, ping/pong automático, close com eco e códigos válidos, UTF-8 do texto e do motivo,
  limite de mensagem (1009), permessage-deflate com janelas e `no_context_takeover` nos dois sentidos. Também o lado
  servidor (para `NWListener` e testes).
- `mnet_ws_open` (em `mnet_client.c`): `ws://`/`wss://` pelo mesmo transporte do HTTP (TLS com ALPN http/1.1, proxy
  CONNECT/SOCKS, cookies, Origin), quadros que chegam junto do 101.
- `NSURLSessionWebSocketTask`: `webSocketTaskWithURL:`/`:protocols:`/`WithRequest:` (http(s) vira ws(s)), `sendMessage`,
  `receiveMessage` (fila nos dois sentidos), `sendPing` com o pong, `cancelWithCloseCode:reason:` esperando o eco,
  `closeCode`/`closeReason`, `maximumMessageSize` (1 MiB), delegate `didOpenWithProtocol:` e `didCloseWithCode:reason:`,
  erro POSIX 57 para leituras pendentes depois do fechamento. WebSocket sobre HTTP/2 (RFC 8441) não é oferecido.
- Falta: os símbolos Swift de `URLSessionWebSocketTask.Message` (`sys_zerados.c`), com a ponte Swift.

### Etapa 6 — proxy

- `cfproxy.c`: todas as chaves `kCFProxy*`, `kCFNetworkProxies*` (antes ponteiros nulos em `sys_zerados.c`) e
  `kCFStreamNetworkServiceType*` como CFString; `CFNetworkCopyProxiesForURL` real; `cx_proxy_for` para NSURLSession e
  libcurl. As definições soltas em `cli.c` e `chrome.c` vieram para cá.
- Fonte do sistema: `CFNetworkCopySystemProxySettings` (`sysconfig.c`, `State:/Network/Global/Proxies` do configd).
- PAC (`cfpac.c`): `FindProxyForURL`/`FindProxyForURLEx` avaliados pelo JavaScriptCore.framework do mOS (dlopen; motor do
  Fabio), com as funções do PAC escritas aqui (isPlainHostName, dnsDomainIs, localHostOrDomainIs, isInNet/isInNetEx,
  shExpMatch, dnsDomainLevels, weekdayRange, dateRange, timeRange, as "Ex"...) e `dnsResolve`/`myIpAddress` nativas.
  `CFNetworkCopyProxiesForAutoConfigurationScript`, `CFNetworkExecuteProxyAutoConfigurationScript`/`URL` (CFRunLoopSource,
  callback no run loop), arquivo PAC baixado com cache de 5 min. NSURLSession e libcurl usam o resultado. Teste:
  `tools/pac_host.sh` 28/28. WPAD (descoberta automática por DHCP/DNS) não é feito: `ProxyAutoDiscoveryEnable` é ignorado.

### Etapa 9a — streams

- `mnet_stream.c` (C portátil, testado no host): estado e eventos no modelo do CFStream (OpenCompleted, HasBytes/CanAccept
  uma vez por read/write, End e Error uma vez), memória, arquivo (append, `FileCurrentOffset` antes e depois do open),
  buffer do app, par ligado com espera entre fios, socket com um fio por conexão (conecta, SOCKS, TLS e lê para um
  buffer de até 256 KiB). TLS pedido depois do open vira STARTTLS: o fio leitor faz o handshake e as escritas esperam.
- `cfnetstream.c`: classes e API C. Eventos: o núcleo avisa, aqui sinaliza a `CFRunLoopSource` do stream (em cada run loop
  agendado) ou posta na fila; a entrega chama o cliente CF e o `stream:handleEvent:` do delegate. Subclasses do app
  recebem `_scheduleInCFRunLoop:forMode:`/`_setCFClientFlags:callback:context:` como no macOS.
- Erros: `CFStreamError` com os domínios do CFNetwork (POSIX 1, SSL 3, SOCKS 5 com subdomínio nos 16 bits altos, NetDB
  12); `streamError` vira `NSError` em NSPOSIXErrorDomain/NSOSStatusErrorDomain/kCFErrorDomainCFNetwork.
  `kCFStreamErrorDomainNetDB`/`NetServices` agora são SInt32 (eram CFString em `postico_cf.c`).
- Limite: `kCFStreamSSLValidatesCertificateChain = false` e `kCFStreamSSLPeerName = kCFNull` não desligam a verificação
  (o motor TLS do kernel sempre verifica; item TLS da frente).

### Etapa 9b — CFHTTPMessage, stream HTTP e CFHost

- `CFHTTPMessageCopyAllHeaderFields` junta repetidos com ", " e mantém a caixa do primeiro nome; `CopyBody` devolve NULL
  sem corpo; resposta sem frase usa a da RFC 9110. `AppendBytes` não tira o chunked do corpo (igual ao CFNetwork).
- Stream HTTP: sem redirect automático, sem cookies e sem proxy do sistema por padrão, como no CFNetwork; gzip/deflate/br
  decodificados. Erros: `kCFStreamErrorDomainHTTP` (-1 resposta inválida, -2 laço de redirect, -3 URL inválida), POSIX,
  NetDB e SSL. Corpo em fluxo não volta: redirect 307/308 com corpo em fluxo falha.
- `CFHost`: sem cliente, resolve na hora; com cliente, num fio, e o callback chega no run loop agendado.

### Resolvedor DNS do kernel (13 dez.)

`kernel/net/dns.c` guarda até 3 servidores da opção 6 do DHCP (antes só o primeiro). Cada nova tentativa de uma consulta
vai ao servidor seguinte: um primário fora do ar resolve pelo secundário na 2ª tentativa (1,5 s), e SERVFAIL/REFUSED
mandam a consulta ao próximo na hora, em vez de deixar o nome em falha por 10 s. Só o NXDOMAIN encerra na primeira
resposta. A resposta só vale se vier do servidor consultado e ecoar o nome e o tipo da pergunta (antes bastava o id de
16 bits). Teste: `tools/dns_host_test.c` (33/33, no `tools/build.sh`), o `dns.c` real contra servidores falsos.

Cada falha guarda o motivo, e `dns_error(host)` o devolve em texto. O `http_get` (Terminal, navegador e apps) e o
`ping`/`nslookup` do Terminal mostram "o nome não existe (confira se está escrito certo)", "o nome existe, mas não tem
endereço IPv4", "os servidores DNS não conseguiram resolver o nome" ou "os servidores DNS não responderam", em vez de só
"não foi possível resolver". O cache negativo é de 10 s para o que é do nome (NXDOMAIN, sem dados, nome inválido) e de
2 s para falha do servidor ou tempo esgotado: quando a rede volta, a nova tentativa sai na hora.


### TCP do kernel: janela grande, fora de ordem e SACK (13 dez.)

`kernel/net/tcp.c` anunciava no máximo 64 KiB sem escala (RFC 7323) e descartava tudo o que chegava depois de um
segmento perdido, forçando o servidor a reenviar a janela inteira. Agora:

- O SYN leva MSS, escala de janela 4 e SACK-permitted; no SYN+ACK (abertura passiva) só o que o cliente ofereceu. A
  janela de recepção vai a 512 KiB (buffer de 512 KiB, envio 256 KiB), que é o que um download longo precisa com RTT
  de 50–100 ms.
- Os dados fora de ordem ficam no próprio anel de recepção (até 16 trechos, juntando os vizinhos; se encher, sai o
  mais distante do `rcv_nxt`), e o FIN que chega antes de um buraco é guardado. Quando o buraco fecha, o ACK salta
  tudo o que já estava lá.
- Os ACKs puros levam até 4 blocos SACK (RFC 2018), o mais recente primeiro, e o servidor só reenvia o que faltou.

Teste: `tools/tcp_host_test.c` (23/23, no `tools/build.sh`), o `tcp.c` real com IP falso. Ele inclui uma transferência
de 4 MiB com 2,7% de perda e troca de ordem contra um emissor com placar SACK: chega íntegra e só os 113 880 bytes
perdidos são reenviados. O `tcp.c` anterior passa em 8/23 e, no mesmo cenário, não termina em 20 000 rodadas.

### HTTP do kernel: keep-alive (13 dez.)

`kernel/net/http.c` mandava `Connection: close` em toda requisição, então cada imagem, CSS ou `fetch()` da mesma
página pagava DNS, TCP e (no https) o handshake TLS de novo. Agora:

- GET, HEAD e OPTIONS saem sem `Connection: close`. Os outros métodos (POST, PUT, PATCH, DELETE...) continuam pedindo
  para fechar e nunca pegam conexão do pool, porque não podem ser reenviados se a conexão cair.
- Uma resposta HTTP/1.1 lida até o fim (Content-Length, chunked, 204, 304 ou HEAD) e sem `Connection: close` devolve a
  conexão a um pool de 8 ociosas, com a sessão TLS já negociada. Não volta ao pool: HTTP/1.0, corpo lido até o
  fechamento, bytes a mais depois do corpo, ou conexão que o servidor já fechou.
- A próxima requisição idempotente ao mesmo esquema, host (sem diferença de maiúsculas) e porta usa a ociosa e pula DNS,
  TCP e TLS. Ociosa há mais de 20 s, ou com FIN do servidor, é fechada na hora de procurar. Com o pool cheio sai a mais
  antiga. `http_pool_flush()` fecha todas.
- Se a conexão reaproveitada cair antes de qualquer byte da resposta (o servidor fechou a ociosa sem o FIN ter chegado),
  a requisição sai de novo, uma vez, numa conexão nova.

Teste: `tools/http_keepalive_host.c` (37/37, no `tools/build.sh`), o `http.c` real contra um servidor falso que atende
várias respostas por conexão. O `tools/http_url_longa_host.c` continua em 12/12.

No QEMU/TCG do Mac (build completo em `build/frentes/rede`, modo Live, rede do usuário do QEMU), dois `curl
https://example.com/` seguidos no Terminal trazem a página inteira e o serial registra um handshake TLS só: o segundo
pedido usou a conexão do pool. Depois de 25 s parado, o próximo `curl` abre conexão nova (TLS retomado por ticket) e o
seguinte volta a reaproveitar. Não foi medido o ganho de tempo numa página com muitos recursos no Horizonte, nem o caso
de o servidor fechar a conexão ociosa antes dos 20 s (esse caminho só tem o teste de host).

### HTTP do kernel: gzip (13 dez.)

O cliente pede `Accept-Encoding: gzip` (ou `identity` quando a requisição tem `Range`). Um corpo com
`Content-Encoding: gzip` é descomprimido no fim pelo `zlib_decompress` (`kernel/fs/inflate.c`), conferindo o tamanho do
trailer ISIZE. Um gzip inválido falha com "resposta gzip inválida". Quem chamou recebe o corpo descomprimido, e os
cabeçalhos ficam como o servidor mandou. Teste: `tools/http_keepalive_host.c` (43/43, com 6 casos de gzip, também com
ASan). Não rodou no QEMU: o build completo caiu numa corrida em `build/libcxx`, pasta compartilhada entre builds
simultâneos de outras sessões.

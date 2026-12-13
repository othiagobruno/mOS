# TLS e certificados

O mOS tem **um motor TLS só**, no kernel: [kernel/net/tls.c](../../../kernel/net/tls.c), com
[kernel/net/x509.c](../../../kernel/net/x509.c) (certificados e cadeia), [kernel/net/pk.c](../../../kernel/net/pk.c)
(RSA e curvas elípticas), [kernel/net/crypto.c](../../../kernel/net/crypto.c) (hashes, AEAD, X25519, CSPRNG) e
[kernel/net/ed25519.c](../../../kernel/net/ed25519.c). Os headers são [crypto.h](../../../kernel/include/crypto.h),
[x509.h](../../../kernel/include/x509.h) e [p256.h](../../../kernel/include/p256.h). Tudo foi escrito do zero, sem libc
e sem biblioteca de terceiros. Quem usa o motor:

- o cliente HTTP do kernel ([http.c](../../../kernel/net/http.c)), isto é, o navegador Horizonte, o motor web, a
  atualização e os apps do desktop ([rede.md](rede.md));
- os apps de macOS, pelo SecureTransport do libSystem
  ([userland/libsystem/securetransport.c](../../../userland/libsystem/securetransport.c)), que manda os registros TLS
  ao kernel pela syscall `SYS_NET` (operações `MOS_NET_TLS_*` em [usersock.c](../../../kernel/net/usersock.c)).

Apps que trazem o próprio TLS (BoringSSL no Chromium/Electron, rustls) não passam por aqui: recebem só o fluxo TCP.
O rustls pega as **raízes** do sistema pelo kernel (`MOS_NET_TLS_ROOTS`). O `curl` do libSystem
(`tools/curl-tls-host.sh`) é outro caso: curl 8.23.0 com mbed TLS 3.6.4, build parcial no Linux, sem relação com o
`tls.c`.

## Fluxo

```mermaid
sequenceDiagram
    participant App as app (SecureTransport)
    participant LS as securetransport.c
    participant K as usersock.c (MOS_NET_TLS_*)
    participant T as tls.c sobre memsock
    App->>LS: SSLHandshake
    LS->>K: TLS_NEW(sni), [ALPN], [IDENTITY], [NOVERIFY]
    loop até HANDSHAKE = 1
        LS->>K: DRAIN → bytes a mandar
        LS->>App: callback de escrita (o socket é do app)
        App->>LS: callback de leitura: 1 registro (5 bytes + corpo)
        LS->>K: FEED(registro)
        K->>T: tls_handshake() lê do "socket" TCP_MEM_BASE+i
    end
    T->>T: x509_verify_chain (raízes da Mozilla, datas, SAN), OCSP grampeado
    LS-->>App: errSSLPeerAuthCompleted (BreakOnServerAuth), depois noErr
```

Para o motor, a sessão de um app é um "socket" de id `TCP_MEM_BASE + i`: `tcp_state/send/recv` desviam esses ids para
`memsock_*`. Até 32 sessões simultâneas (`UTLS`), presas ao pid. A trava `g_tls_lock` serializa o motor, porque
`crypto_random` e as contas de chave pública não são reentrantes.

## O que o cliente negocia

| | TLS 1.3 (RFC 8446) | TLS 1.2 (RFC 5246) |
|---|---|---|
| Versões | `supported_versions` = 1.3, 1.2 (`tls_versions`); 1.2 se o ServerHello vier sem a extensão | |
| Cifras (ordem de `tls_cipher_prefs` / `tls12_cipher_prefs`) | CHACHA20_POLY1305_SHA256, AES_128_GCM_SHA256, AES_256_GCM_SHA384 | ECDHE_{ECDSA,RSA} com CHACHA20_POLY1305, AES_128_GCM, AES_256_GCM |
| Troca de chaves (`tls_group_prefs`) | x25519, secp256r1, secp384r1 (key_share inicial = o primeiro) | os mesmos três, só ECDHE |
| Assinatura do servidor | CertificateVerify: rsa_pss_rsae_sha256/384/512, ecdsa_secp256r1_sha256, ecdsa_secp384r1_sha384 | ServerKeyExchange: rsa_pkcs1_sha256/384/512, rsa_pss_rsae_*, ecdsa_sha256/384 |
| Extensões | SNI, ALPN (`tls_set_alpn`, padrão `http/1.1`), status_request, modo de compatibilidade com middleboxes, HelloRetryRequest (cookie e/ou grupo), KeyUpdate | extended_master_secret (RFC 7627), renegotiation_info (RFC 5746, nunca renegocia), sentinela de downgrade |

A preferência por ChaCha20 é deliberada: o AES de `crypto.c` é por bytes com S-box em tabela, sem AES-NI, e o
comentário do arquivo diz que ele não é de tempo constante.

### Certificado de cliente

`tls_set_client_identity()` recebe a cadeia (folha primeiro) e a chave privada DER (PKCS#1, SEC1, PKCS#8 ou X9.63;
RSA ou EC P-256/P-384), confere que a chave é a da folha e responde ao `CertificateRequest` no 1.3 e no 1.2
(`pick_client_sigalg`: RSA-PSS ou PKCS#1 no 1.2, ECDSA na curva da chave). Sem identidade, ou sem esquema que o
servidor aceite, manda `Certificate` vazio. Assinatura com `rsa_sign_pss`/`rsa_sign_pkcs1` de `pk.c`; o registro do
teste diz que a exponenciação RSA privada **não é de tempo constante** ([docs/rede-apps.md](../../rede-apps.md),
etapa 2b). Para os apps: `SSLSetCertificate` → `MOS_NET_TLS_IDENTITY`.

## Validação do servidor — [x509.c](../../../kernel/net/x509.c)

- **Raízes**: o bundle PEM da Mozilla em [assets/certs/cacert.pem](../../../assets/certs/cacert.pem) (118
  certificados, "Certificate data from Mozilla as of: Thu Nov 5 04:12:01 2026 GMT", extraído pelo curl), embutido no
  kernel por `.incbin` em [kernel/arch/certs.S](../../../kernel/arch/certs.S) e indexado por hash do sujeito no
  primeiro uso. Atualizar a lista é trocar esse arquivo e recompilar o kernel.
- **Cadeia** (`x509_verify_chain`): busca em profundidade folha → intermediários (em qualquer ordem) → raiz; até 10
  certificados e profundidade 8. Confere assinaturas, datas (pelo relógio do RTC, `rtc_now`), basicConstraints/CA,
  keyUsage, pathLen e extKeyUsage.
- **Chaves e assinaturas de certificado**: RSA (PKCS#1 v1.5 com SHA-256/384/512 e PSS; módulo até 8192 bits) e ECDSA
  P-256/P-384 com SHA-256/384/512. Certificado assinado com SHA-1 não tem OID reconhecido.
- **Nome**: SAN `dNSName` e `iPAddress` (RFC 6125), sem recorrer ao CN; curinga só como rótulo inteiro mais à
  esquerda.
- **Revogação**: só OCSP **grampeado** (`tls_check_ocsp` + `x509_ocsp_check`): revoked, assinatura inválida ou
  resposta vencida abortam; sem grampo ou status unknown = aceita e registra no log (soft-fail).
- **Fora**: CRL, consulta OCSP ativa, Certificate Transparency, nameConstraints e políticas (reconhecidas e
  ignoradas), normalização de nomes (comparação por bytes). Extensão crítica desconhecida reprova.
- **Escapes**: `g_tls_insecure = true` desliga as verificações (só depuração; o teste de host confere que fica
  `false`). `tls_set_skip_chain` (`MOS_NET_TLS_NOVERIFY`) deixa a cadeia para o app validar — o SecureTransport usa
  isso para `SSLSetEnableCertVerify(false)`, `AllowsAnyRoot` e similares; a cadeia volta por `tls_copy_peer_chain`
  (`MOS_NET_TLS_CERTS`).

Uma data errada no RTC derruba toda validação ("expirado"). O relógio é descrito em
[barramentos-e-acpi.md](barramentos-e-acpi.md).

## Primitivas — [crypto.c](../../../kernel/net/crypto.c), [pk.c](../../../kernel/net/pk.c), [ed25519.c](../../../kernel/net/ed25519.c)

| Primitiva | Onde | Observação do próprio código |
|---|---|---|
| SHA-1, SHA-256, SHA-384/512, HMAC, HKDF, PBKDF2-HMAC-SHA256, PRF do TLS 1.2 | crypto.c | |
| X25519 | crypto.c | escada de Montgomery em tempo constante |
| ChaCha20-Poly1305 | crypto.c | |
| AES-128/256-GCM | crypto.c | S-box em tabela, não é tempo constante |
| RSA (verificação e assinatura), ECDSA P-256/P-384 (verificação), ECDH P-256/P-384 | pk.c | Montgomery CIOS com limbs de 32 bits (sem `__int128`, por causa do alvo UEFI). ECDH com escada de Montgomery, mas "não é rigorosamente tempo constante; suficiente para chaves efêmeras" |
| Ed25519 | `ed25519_check` em ed25519.c (só verificação) sobre `kernel/include/ed25519_impl.h` | **não entra no TLS**: `ed25519_check` serve ao manifesto de atualização (`kernel/fs/update.c`; o `mkimg` assina no host com a mesma implementação). O header também é incluído pelo WebCrypto do motor web (`kernel/web/web_crypto.c`) e pelo CryptoKit do libSystem (`userland/libsystem/cryptokit.c`), que assinam e verificam por conta própria |

### Entropia

`crypto_random` é um DRBG ChaCha20 com apagamento de chave ("fast key erasure"), semeado com jitter de `rdtsc`, o
timer e RDRAND/RDSEED quando a CPU tem (`crypto_rng_*`). O boot loga `rng: semeado (RDRAND n/8, RDSEED n/4, jitter n
amostras)`. `crypto_rng_hw()` diz só se as instruções entregaram valores; o próprio header avisa que não é validação
de entropia. A persistência do Live recusa ativar sem RDRAND/RDSEED
([docs/roteiro-hardware-thiago.md](../../roteiro-hardware-thiago.md) §3). Atenção: o `rand32()` do kernel
(`kernel/lib/string.c`, xorshift semeado por `rdtsc`) é outro gerador, **não criptográfico**; é ele que sorteia o ISS
do TCP, o id do DNS e a porta efêmera.

## API

Kernel ([net.h](../../../kernel/include/net.h)):
`tls_new(tcp_sock, sni)`, `tls_handshake` (1 pronto, 0 pendente, -1 erro), `tls_send`, `tls_recv`, `tls_pending`,
`tls_free`, `tls_error` (texto em pt-BR), `tls_set_alpn`/`tls_get_alpn`, `tls_get_version`, `tls_get_suite`,
`tls_set_client_identity`, `tls_set_skip_chain`, `tls_copy_peer_chain`. Não-bloqueante, como o TCP.

Syscall (`kernel/include/syscall.h`): `MOS_NET_TLS_NEW`, `FEED`, `DRAIN`, `HANDSHAKE`, `SEND`, `RECV`, `ERROR`,
`FREE`, `ROOTS`, `CERTS`, `ALPN`, `INFO`, `IDENTITY`, `NOVERIFY`.

libSystem: `SSLCreateContext` (só cliente; lado servidor devolve `NULL`), `SSLSetIOFuncs`, `SSLHandshake` com
`errSSLWouldBlock` retomável e `kSSLSessionOptionBreakOnServerAuth`, `SSLRead`/`SSLWrite`, `SSLSetALPNProtocols`/
`SSLCopyALPNProtocols`, `SSLSetCertificate`, `SSLGetNegotiatedProtocolVersion`/`Cipher` (valores reais),
`SecTrustSettingsCopyCertificates` (as 118 raízes).

## O que não existe

- Lado servidor (nem no kernel, nem no SecureTransport, nem no listener do Network.framework).
- Retomada de sessão: `NewSessionTicket` é lido e ignorado; sem PSK, sem 0-RTT. `SSLSetSessionTicketsEnabled` só
  guarda o pedido.
- Suítes CBC, RSA estático, DHE, TLS 1.0/1.1, compressão, renegociação.
- Assinatura Ed25519/Ed448 e ECDSA P-521 no handshake (não estão na lista `signature_algorithms`).
- CRL, OCSP ativo, Certificate Transparency.
- AES-NI/PCLMUL.

## Testes

| Teste | Onde rodou | Resultado registrado |
|---|---|---|
| [tools/tlstest.c](../../../tools/tlstest.c) + [tools/tlstest_vectors.h](../../../tools/tlstest_vectors.h): vetores (SHA-2, HMAC, HKDF, X25519, ChaCha20-Poly1305, AES-GCM, RFC 8448, PRF 1.2, ECDH, RSA, ECDSA, X.509, nomes, cadeias, ServerHello forjado), modos `live`, `live12`, `neg` | Host **Windows** (Winsock; comando no topo do arquivo). Não está no `tools/build.sh` | Nenhum placar registrado em doc |
| [tools/tls_local_test.c](../../../tools/tls_local_test.c): handshake contra `openssl s_server` com AC efêmera (expirado, nome errado, AC desconhecida, NOVERIFY, ALPN h2/http1.1/sem ALPN, certificado de cliente EC P-256/P-384 e RSA 2048 em 1.3 e 1.2) | Host Linux, manual (não está no `tools/build.sh`) | 14/14 na etapa do ALPN e **31/31** com o certificado de cliente ([docs/rede-apps.md](../../rede-apps.md)) |
| `tools/build-tlstest-app.ps1` + `userland/tests-tls` (SecureTransport do jeito do crate security-framework) | QEMU, e1000 + user-net, example.com | **16/16** ([docs/compat-apps.md](../../compat-apps.md)): TLS 1.3, HTTP/1.1 200 bloqueante e não-bloqueante, nome errado recusado |
| Codex CLI `codex login --device-auth` | QEMU | TLS 1.3 com `auth.openai.com`, cadeia até ISRG Root X2 ([docs/compat-apps.md](../../compat-apps.md)) |
| `mnet_client_test rede`, `libcurl_mnet_test rede` | Host | 38/38 e 42/42, HTTP/2 por ALPN sobre o TLS do mOS em google, cloudflare, github, example.com ([docs/rede-apps.md](../../rede-apps.md)) |

Nada aqui rodou em hardware real.

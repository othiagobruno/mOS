# Frente 19 — Serviços e segurança do sistema (Natalia)

Plano e placar da frente: Security/Keychain/CryptoKit/CommonCrypto, TCC com prompts, UserNotifications,
Launch Services, Spotlight (`mdfind`/`mdls`), Apple Events/AppleScript (`osascript`), Sparkle e auto-update,
login items, CloudKit/iCloud sem crash. Cada item só vira ✅ com teste de host registrado aqui.

## Levantamento (main `1f2fe93`, 15 nov. 2026)

| Área | Onde | Estado encontrado |
|---|---|---|
| Keychain de senhas | `userland/libsystem/security.c` | Real: SecItem* e SecKeychain* de senha, arquivo cifrado (v2). Sem `kSecClassKey`, sem grupos de acesso |
| SecKey | `security.c` | **Tudo stub** (`errSecUnimplemented`/NULL): criar, importar, exportar, assinar, verificar, cifrar, ECDH |
| SecCertificate | `security.c` | Só criar/copiar o DER. CN, resumo, serial, chave, emissor: stub |
| SecPolicy / SecTrust | `security.c`, `sectrust.c` | Cadeia real com as raízes da Mozilla, mas só quando o host vem do SecureTransport. `SecPolicyCreateSSL` perde o nome; âncoras, data, política básica, `CopyKey`, `CopyResult`, `EvaluateAsync*`: stub |
| PKCS#12, `SecItemImport`, transforms de digest/assinatura | `security.c` | Stub |
| Assinatura de código | `security.c` | Tudo "não assinado"; não lê `LC_CODE_SIGNATURE` |
| Authorization | `security.c` | Pedir direito = negado, sem prompt |
| CommonCrypto | `commoncrypto.c`, `commoncrypto2.c` | MD5/SHA/HMAC/PBKDF2/AES ECB-CBC-CTR. `CCCalibratePBKDF` stub; sem GCM/3DES/RC4/Blowfish/CAST, sem `CCRSA*`/`CCEC*`, `CCKDF*`, `CCRandom*` parcial |
| CryptoKit | `cryptokit.c`, `ck_*.c`, `frameworks/CryptoKit` | Real (SHA, HMAC, HKDF, AES-GCM, ChaChaPoly, P-256/384/521, X25519, Ed25519). Falta `_RSA` e `SecureEnclave` (indisponível, sem crash) |
| TCC | `tcc.c`, `tcc_core.inc`, `kernel/ui/tcc_prompt.c` | Arquivo de decisões; prompt só para tela e acessibilidade. Câmera, microfone, contatos, calendário, fotos, automação (Apple Events), pastas, disco total: sem prompt. Sem `tccutil` |
| UserNotifications | `usernotifications.c`, `un_center.c` | Banner, clique, autorização. Conferir gatilhos agendados, categorias/ações, anexos, entregues, badge |
| Launch Services | `kernel/compat/launchsvc.c`, `openurl.c` | Forte (doc `launch-services.md`). Falta `lsregister` e auditoria de símbolos |
| Spotlight | `mdquery.c`, `mdq_core.c` | Varredura sem índice; sem atualização ao vivo; **sem `mdfind`, `mdls`, `mdutil`**; `NSMetadataQuery` a conferir |
| Apple Events / AppleScript | `openurl.c` (só recebe `odoc`/`GURL`) | **Não há** `AESend` entre processos, `NSAppleScript`, `OSAScript`, nem `osascript` |
| Sparkle | apps trazem o framework | Depende de assinatura de código, `ditto`, `hdiutil`, XPC do instalador, `NSTask`. Sem teste de ponta a ponta |
| Login items | `loginitems.c`, `smlogin.c`, `smjob.c`, `ServiceManagement` | Registro em arquivo; conferir subida no login pelo init |
| CloudKit / iCloud | `frameworks/CloudKit/CloudKit.c` (vazio) + 41 stubs Swift em `sys_zerados.c` | Sem classes: um app que chame `CKContainer` cai em seletor inexistente |

## Fases (ordem de entrega)

1. **SecKey e criptografia assimétrica** — RSA (geração, PKCS#1 v1.5, PSS, OAEP, raw), EC P-256/384/521
   (ECDSA X9.62 e RFC 4754, ECDH padrão e cofator), formatos externos do macOS (PKCS#1 para RSA, X9.63 para EC),
   `SecKeyCopyAttributes`, `SecKeyCopyPublicKey`, `SecKeyIsAlgorithmSupported`, `SecKeyRaw*`, `SecKeyEncrypt/Decrypt`.
2. **Certificados e confiança** — acessores de `SecCertificate`, `SecPolicy` com nome e tipo, `SecTrust` completo
   (âncoras, só âncoras, data, política básica, `CopyKey`, `CopyResult`, assíncrono), `SecPKCS12Import`, `SecItemImport`
   (PEM/DER/PKCS#8), chaves no Keychain (`kSecClassKey`, tag de aplicação), transforms de digest/assinatura.
3. **CommonCrypto restante** — `CCCalibratePBKDF`, GCM, 3DES, `CCKDF`, `CCRandom*`, e o que o `machocheck` dos apps pedir.
4. **Assinatura de código** — `LC_CODE_SIGNATURE`, CodeDirectory e hashes de página, entitlements, team ID do CMS,
   `SecStaticCodeCheckValidity` real, requisitos (subconjunto da linguagem), `SecTask*`.
5. **TCC completo** — todos os serviços que apps pedem, prompt para cada um, `tccutil reset`, painel de Privacidade
   (com a Camila, dona do Ajustes).
6. **UserNotifications** — gatilhos de tempo e calendário persistidos, categorias e ações, anexos, `NSUserNotification`.
7. **Spotlight** — índice com atualização por FSEvents, `mdfind`, `mdls`, `mdutil`, `NSMetadataQuery` ao vivo.
8. **Apple Events e AppleScript** — Apple Event Manager entre processos (Mach), `NSAppleEventDescriptor`,
   `NSAppleScript`, interpretador do subconjunto usado na prática e `/usr/bin/osascript`, portão de automação no TCC.
9. **Sparkle** — fluxo do Sparkle 1 e 2 conferido em harness: appcast, EdDSA, `ditto`/`hdiutil`, instalador XPC.
10. **Login items** — `SMAppService`, `SMLoginItemSetEnabled`, `LSSharedFileList` subindo no login.
11. **CloudKit/iCloud** — classes `CK*` respondendo "sem conta" (`CKAccountStatusNoAccount`, `CKErrorNotAuthenticated`),
    os 41 símbolos Swift, `NSUbiquitousKeyValueStore` local, `ubiquityIdentityToken` nulo.
12. **Launch Services** — `lsregister` e lacunas do `machocheck`.

## Placar

| Fase | Estado | Teste |
|---|---|---|
| 1 SecKey | ✅ (15 nov.); falta ECIES e OAEP+AESGCM | `gcc -O2 -DMOS_HOST_TEST -Itools -Ikernel/include tools/seckeytest.c kernel/net/crypto.c kernel/net/pk.c -o /tmp/seckeytest`, `/tmp/seckeytest self` → ok; `python3 -I tools/seckeytest.py /tmp/seckeytest` → **225/225** contra o OpenSSL 3.5.5 (RSA 1024/2048/3072, EC P-256/384/521) |
| 3 CommonCrypto | ✅ (15 nov.) | `python3 -I tools/cctest.py` → **512/512** contra OpenSSL/hashlib (AES ECB/CBC/CFB/CFB8/CTR/OFB/XTS/GCM, DES, 3DES, RC2, RC4, Blowfish, MD2/MD4/MD5/SHA-1/2, HMAC, PBKDF2) |
| 2 Certificados, confiança, PKCS#12, Keychain de chaves | ✅ (15 nov.) | `python3 -I tools/seccerttest.py` → **59/59** (PKCS#12 de 6 variantes do cryptography e do `openssl pkcs12`, PEM, nomes, cadeia); SecKey agora **231/231** |
| 5 TCC | ✅ diálogo, pedidos e painel (16 nov.; painel "Permissões dos apps" da Camila, PR #366) | `tools/tccprompttest.c` **134/134**, `tools/tccutiltest.sh` **8/8** |
| 11 CloudKit/iCloud | ✅ código e nomes (16 nov.); não executado em VM | `CloudKit.m` compila para Mach-O (170 classes); overlay `CloudKit.swift` compilado contra o Foundation Swift real: os **41/41** nomes mangled que os apps pedem saem dele |
| 7 Spotlight | ✅ (16 nov.); não executado em VM | `tools/agentes_host.c` **39/39** (predicado com `$time.*` e `InRange`), `tools/mdclitest.sh` **18/18** (mdfind, mdls, mdutil) |
| 8 Apple Events, AppleScript, osascript | ✅ (16 nov.); não executado em VM | `tools/astest.c` **118/118** sob ASan (descritores, API C `AEDesc`, linguagem), `tools/osascripttest.sh` **18/18** |
| 6 UserNotifications | ✅ (16 nov.); não executado em VM | `userland/tests-appkit/un_host.c` **49/49** sob ASan (gatilhos, calendário em hora local, Central, ações, persistência) |
| 10 Login items | ✅ (16 nov.); painel Ajustes > Itens de Início da Camila (PR #437) | `tools/loginitemtest.c` 25/25, `tools/smlogintest.c` 16/16, `tools/smjobtest.c` 26/0; `init.c` com `zig -fsyntax-only` |
| 12 Launch Services: lsregister e quarentena | ✅ (16 nov.); não executado em VM | `tools/lsregistertest.sh` **11/11**, `tools/gatekeepertest.c` **11/11** |
| 4 Assinatura de código | 🟡 leitura, conferência, CMS e cadeia, linguagem de requisitos (14 dez.), recursos selados e `SecTask*` (rodada 5, 14 dez.); falta `SecRequirementCopyString` (stub em `chrome.c`) e o Gatekeeper do kernel usar o leitor; não executado em VM | `tools/seccodetest.sh` **108/108** em 5 binários; `tools/secreqtest.sh` **193/193** na linguagem (103 requisitos contra o `csreq`), **62/62** por binário assinado em 7 binários e **52/52** no ad hoc contra o `codesign -v -R`, **4/4** do SecTrust da cadeia em 7 binários contra o `security verify-cert`; `tools/secrestest.sh` **105/105** (35 bundles e binários x 3 modos) e **24/24** em 8 apps instalados contra o `SecStaticCodeCheckValidity`, **10/10** do `SecTask` em 5 assinaturas |
| 9 Sparkle | a fazer | — |

## Fase 1 — o que entrou (15 nov.)

- `userland/libsystem/seckey_core.inc`: inteiros grandes (até 8192 bits), Montgomery, Knuth D, Miller-Rabin,
  geração RSA (e = 65537, p > q, d mod λ, CRT), PKCS#1 v1.5, PSS, OAEP, raw; ECDSA X9.62/RFC 4754; ECDH com KDF X9.63;
  importação de PKCS#1, PKCS#8, SPKI, SEC1 e X9.63.
- `userland/libsystem/seckey.c`: `SecKeyCreateRandomKey`, `SecKeyGeneratePair`, `SecKeyCreateWithData`,
  `SecKeyCopyPublicKey`, `SecKeyCopyExternalRepresentation`, `SecKeyCopyAttributes` (com `klbl` = SHA-1 da pública),
  `SecKeyGetBlockSize`, `SecKeyIsAlgorithmSupported`, `SecKeyCreateSignature`, `SecKeyVerifySignature`,
  `SecKeyCreateEncryptedData`, `SecKeyCreateDecryptedData`, `SecKeyCopyKeyExchangeResult`, `SecKeyRawSign/RawVerify`,
  `SecKeyEncrypt/Decrypt`, `SecCertificateCopyKey`, `SecCertificateCopyPublicKey`, `SecTrustCopyKey`,
  `SecTrustCopyPublicKey`. `SecIdentityCopyPrivateKey` passou a devolver um SecKey.
- Medido: geração RSA 2048 em ~0,5 s e 4096 em ~0,9 s no host (gcc -O2, Ryzen R2544).
- Limites atuais: sem Secure Enclave (erro -4, como Mac sem T2); ECIES e OAEP+AESGCM dizem "não suportado";
  chave com `kSecAttrIsPermanent` ainda não vai ao Keychain (fase 2). Não rodou em VM (build proibido até o fim).

## Fase 3 — CommonCrypto (15 nov.)

- `commoncrypto_cryptor.inc` (incluído por `commoncrypto2.c`) troca o CCCryptor só-AES por um genérico:
  AES, DES, 3DES, RC2, RC4, Blowfish; modos ECB, CBC, CFB, CFB8, CTR, OFB, RC4, XTS (`CCCryptorEncryptDataBlock`)
  e GCM (`CCCryptorGCM*`, `CCCryptorGCMOneshot*`, IV de qualquer tamanho). `cc_ciphers.inc` tem as cifras; as tabelas
  do Blowfish são os dígitos de pi calculados (Machin), não copiados.
- HMAC e PBKDF2 com SHA-224 de verdade (antes caíam no SHA-256 sem avisar). Novos: `CC_SHA224*`, `CC_MD2*`,
  `CC_MD4*`, `CCCalibratePBKDF`; os stubs desses nomes saíram de `sys_zerados.c`.
- Fora: CAST5 (`kCCUnimplemented`, as S-boxes não são deriváveis e nenhum app medido pede), modos F8/LRW/CCM.

## Fase 2 — certificados, confiança, PKCS#12 e Keychain (15 nov.)

- `seccert.c` + `seccert_core.inc`: `SecCertificateCopySubjectSummary`, `CopyCommonName`, `CopyEmailAddresses`,
  `CopySerialNumber(Data)`, `CopyNormalizedIssuer/SubjectSequence`, `CopyNotValidBefore/AfterDate`, `CopyValues`
  (assunto, emissor, série, validade no formato `{label, type, value}`), `SecItemImport`/`SecItemExport` (PEM, DER,
  PKCS#1, PKCS#8, SEC1, SPKI; com Keychain, os itens também vão para ele), `SecPKCS12Import` (PBES2 AES/3DES com
  PBKDF2-SHA1/224/256/384/512, PBE-SHA1-3DES, RC2-40/128, RC4, MAC, BER indefinido; a identidade vai para o Keychain
  como no macOS), `SecTrustSettingsSet/RemoveTrustSettings` e os domínios usuário/admin de `SecTrustSettingsCopy*`
  (arquivos `mos-trust-user.txt`/`mos-trust-admin.txt`), `SecCertificateAddToKeychain` (antes fingia sucesso).
- `security.c`: `SecPolicyCreateSSL` guarda o nome; `SecPolicyCreateWithProperties`, `SecPolicyCopyProperties`;
  `SecTrust` com âncoras do app, "só âncoras", data, política básica/SSL servidor/cliente, ajustes do usuário
  (âncora e "Nunca confiar"), `CopyResult`, `CopyProperties`, `CopyPolicies`, `GetTrustResult`, `EvaluateAsync*`
  na fila pedida, CFError com o OSStatus do macOS (expirado -67818, nome -67602...). O avaliador é
  `cx_sectrust_eval` (`sectrust.c`, o mesmo `x509.c` do kernel).
- Keychain: classes `kSecClassKey` e `kSecClassCertificate` (atributos `atag`, `kcls`, `type`, `klbl`, `subj`,
  `issr`, `slnr` preenchidos sozinhos), busca por `kSecValueRef`, `kSecReturnRef` devolve SecKey/SecCertificate.
  Arquivos antigos continuam legíveis (campos novos opcionais). `kSecAttrIsPermanent` grava as duas metades.
- Limites: sem busca de intermediários/OCSP pela rede (AIA); `CopyNormalized*` não normaliza maiúsculas; sem
  exportar PKCS#12/PKCS#7.

## Fase 5 — TCC (16 nov.)

- Diálogo para todos os serviços (tabela em `kernel/ui/tcc_prompt_core.inc`), inclusive Apple Events por app alvo
  (`kTCCServiceAppleEvents+<bundle>`) e notificações ("Não Permitir"/"Permitir"); ícone de cadeado para os serviços
  sem desenho próprio. Doc: `docs/tcc-prompt.md`.
- `cx_tcc_request_async` (`tcc.c`): o bloco de `requestAccessForMediaType:`, `CNContactStore requestAccess…`,
  `PHPhotoLibrary requestAuthorization:` e `UNUserNotificationCenter requestAuthorization…` volta depois da escolha
  (antes voltava na hora com "não"; o das notificações nunca voltava).
- `/usr/bin/tccutil reset` (`userland/cli-macos/tccutil.c`).

## Fase 11 — CloudKit e iCloud (16 nov.)

- `userland/frameworks/CloudKit/CloudKit.m` (substitui o `CloudKit.c` vazio): contêiner "sem conta"
  (`accountStatus` = `CKAccountStatusNoAccount` sem erro), bancos, todas as operações `CK*Operation` terminando com
  `CKErrorNotAuthenticated` no bloco de conclusão (e depois o `completionBlock`), objetos locais completos (CKRecord
  com valores, `changedKeys`, `encryptedValues`, cópia, `encodeSystemFieldsWithCoder:`; IDs com igualdade e hash;
  zonas, referências, assets, consultas, assinaturas, compartilhamento, `CKNotification` a partir do payload).
- `CloudKit.swift`: o overlay da Apple (subscripts, `CKRecordValueProtocol` e conformidades, `CKError` com
  `clientRecord`/`serverRecord`/`retryAfterSeconds`/`partialErrorsByItemID`, inits, blocos `…ResultBlock` com `Result`,
  `modifyRecordZones` async, `configuredWith`). Os 41 stubs saíram de `sys_zerados.c`.
- Build: `swift-needs` (Foundation) adia o overlay na 1ª passada de `build-frameworks-objc.sh`; `tools/build.sh`
  recompila esses frameworks depois do Foundation Swift.
- `userland/libsystem/icloud.c`: `NSUbiquitousKeyValueStore` local (~/Library/SyncedPreferences, limites da Apple,
  aviso de cota) e `NSFileManager` sem contêiner (erro 4353).
- Limite honesto: nada disso rodou num app ainda (precisa do build final). CKSyncEngine não existe.

## Fase 7 — Spotlight (16 nov.)

- Predicado (`mdq_core.c`): `$time.now/today/yesterday/this_week/this_month/this_year/iso` com deslocamento e fuso,
  `InRange(atributo, a, b)`.
- `mdquery.c`: datas (criação, modificação, último uso, adicionado), tamanhos lógico e físico, dono, invisível,
  número de itens da pasta, versão do app, `kMDItemWhereFroms` (xattr), `kMDItemTextContent` (texto até 256 KB);
  `MDItemCopyAttribute` devolve NSDate/NSNumber/NSArray; `.metadata_never_index` respeitado; `kMDQueryWantsUpdates`
  pelo FSEventStream com `kMDQueryDidUpdateNotification` (adicionados/alterados/removidos) e
  `MDQueryDisableUpdates` represando.
- `NSMetadataQuery`/`NSMetadataItem` reais (substituem a fachada de `foundation_more.c`): NSPredicate do app como
  filtro, escopos, ordem, notificações de início/fim/atualização no fio principal. `groupedResults`/`valueLists`
  vazios (o mOS não agrupa).
- `/usr/bin/mdfind`, `/usr/bin/mdls`, `/usr/bin/mdutil` (`userland/cli-macos`). Não há índice persistente: cada
  busca lê o disco (até 50 000 itens); `mdutil -E` só informa isso.

## Fase 8 — Apple Events, AppleScript e osascript (16 nov.)

- **Descritores** (`ae_core.inc`): escalares, listas, registros e eventos com atributos; coerções (texto ↔ números,
  `utf8`/`utxt`/`TEXT`, lista de um item, booleanos, `furl`, `ldt `); fio próprio (`'mOSE'`) entre processos.
- **API C** (`ae_capi.inc`): `AEDesc` com o layout da Apple (12 bytes, `pack(2)`), `AECreateDesc`, `AEDisposeDesc`,
  `AEDuplicateDesc`, `AECoerceDesc`/`AECoercePtr`, listas (`AECreateList`, `AEPutPtr`, `AEPutDesc`, `AEGetNthPtr`,
  `AEGetNthDesc`, `AECountItems`, `AEDeleteItem`), registros e parâmetros (`AEPutParamPtr`, `AEGetParamDesc`,
  `AESizeOfParam`, `AEDeleteParam`, `AE*KeyDesc`), atributos (`evcl`, `evid`, `rtid`, `tran`, `addr` e livres),
  `AECreateAppleEvent` (returnID automático) e `CreateObjSpecifier` (registro `'obj '`).
- **Entre apps** (`appleevents.c`): cada app atende `com.mos.ae.<bundle>` e `com.mos.ae.pid.<pid>` (pelo
  `cx_openurl_listen`); `AESend`/`AESendMessage` mandam pelo Mach e esperam a resposta (`kAEWaitReply`, timeout em
  ticks, `kNoTimeOut`); alvo fechado é aberto pelo Launch Services (menos `quit`). Tratador no fio principal:
  `AEInstallEventHandler`, `-[NSAppleEventManager setEventHandler:...]` (com curinga `****`), padrões do AppKit
  (`oapp`, `rapp`, `actv`, `quit`, `odoc`, `GURL`). `openurl.c` entrega documentos e URLs pelo mesmo caminho (as
  classes falsas `MOSURLAppleEvent` e companhia saíram).
- **Automação (TCC)**: mandar para outro app pede `kTCCServiceAppleEvents+<alvo>`; sem escolha abre o diálogo e o
  envio espera; `kAENeverInteract` dá `-1744`, negado dá `-1743`; `AEDeterminePermissionToAutomateTarget` real.
- **NSAppleEventDescriptor** completo (fábricas de texto, número, booleano, enum, tipo, data, arquivo, bundle, pid,
  lista, registro, evento; acessores; `sendEventWithOptions:timeout:error:`; `aeDesc`).
- **AppleScript** (`as_interp.inc`): a linguagem que scripts e apps usam, com `property`, `global`/`local`,
  `on run argv`, handlers; `applescript.c` liga ao sistema (Apple Events, `NSAlert` para `display dialog`/`alert` e
  `choose from list`, banner para `display notification`, `/bin/sh -c`, CGEvents com Acessibilidade, NSPasteboard,
  Launch Services). `NSAppleScript` (fonte, `compileAndReturnError:`, `executeAndReturnError:`,
  `executeAppleEvent:error:` com `psbr`/`snam`) e `NSUserAppleScriptTask`.
- **`/usr/bin/osascript`** (`cli-macos/osascript.c`): `-e` repetido, arquivo ou entrada padrão, argumentos,
  `-s h|s|e|o`, `-i`, erros no formato do macOS; TCC o vê como `com.mos.osascript`.
- Limites: `.scpt` compilado (binário) não roda (erro claro); só AppleScript (`-l JavaScript` dá erro); dicionários
  de script (`sdef`) dos apps não são lidos — comandos próprios de um app (fora de abrir/ativar/sair/abrir
  documento/URL) chegam como erro `-1708`.

## Fase 6 — UserNotifications (16 nov.)

- **Centro** (`un_center.c`): pendentes e entregues em listas separadas; gatilho de intervalo (repetição ≥ 60 s) e
  de calendário com a regra do NSCalendar (unidades abaixo da menor informada valem 0), em hora local e com dia da
  semana; mesmo identificador substitui; Central com as 64 mais novas; badge; categorias com ações. Tudo vai para
  `~/Library/Application Support/com.mos.usernotifications/<bundle>.txt`: o que venceu com o app fechado é entregue
  quando ele abre (uma vez só, e a repetição segue).
- **UserNotifications** (`usernotifications.c`): conteúdo completo (título, subtítulo, corpo, som, badge, userInfo em
  plist, categoria, thread, anexos, nível de interrupção, relevância), cópia mutável, pedidos, gatilhos com
  `nextTriggerDate`, `getPending`/`getDelivered`, remoções, categorias, `UNNotificationAction`/`UNTextInputNotificationAction`
  com ícone, `UNNotificationSound` (crítico também), anexos validados e movidos como no macOS, configurações,
  `setBadgeCount:`, `.provisional`; delegates no fio principal (na frente só aparece se o delegate pedir) e respostas
  com `UNTextInputNotificationResponse`. A tabela fixa de 48 objetos saiu (vazava e travava depois de 48).
- **Banner da Interface** (Camila, PR #402): `MOS_DESK_BANNER_EX` com subtítulo e até 4 ações (destrutiva, texto,
  abrir o app), `MOS_DESK_TAKE_EX` (clique, botão, texto, fechar) e `MOS_DESK_REMOVE`.
- **NSUserNotification** (`nsusernotification.c`): entregar, agendar (data e repetição por dias/horas/semanas, 1 mês
  ou 1 ano), botões de ação e resposta, ações adicionais, entregues/agendadas, delegate `shouldPresent`/`didDeliver`/`didActivate`.
- Limites: sem APNs (push falha com `UNErrorDomain`); a imagem do anexo não aparece no banner; outras repetições do
  `NSUserNotification` (ex.: a cada 2 meses) dão aviso e não são agendadas.

## Fase 10 — login items (16 nov.)

- O init (launchd) sobe login items que são `.app` pelo `Contents/MacOS/<CFBundleExecutable>` do Info.plist; antes o
  spawn de diretório falhava e `SMLoginItemSetEnabled`/`LSSharedFileList` nunca abriam o app.
- `SMAppService`: `mainAppService` e `loginItemServiceWithIdentifier:` gravam na lista de login items; o status vem da
  lista (o usuário pode tirar) e do disco; `notFound` sem o ajudante ou o plist; erros `SMAppServiceErrorDomain`;
  `statusForLegacyURL:`; `openSystemSettingsLoginItems` abre `x-apple.systempreferences:com.apple.LoginItems-Settings.extension`.
- Pedido à Camila: o painel Ajustes > Geral > Itens de Início (lista e interruptores de segundo plano) e a URL acima.

## Fase 12 — lsregister e aviso de app baixado (16 nov.)

- `MOS_LS_DUMP`, `MOS_LS_UNREGISTER` e `MOS_LS_RESCAN` no fim do enum (kernel/compat/launchsvc.c) e `/usr/bin/lsregister`
  (`-dump`, registrar com `-R`, `-u`, `-kill`/`-r`/`-seed`, `-v`).
- `kernel/compat/gatekeeper.c`: app com `com.apple.quarantine` sem a marca de aprovado (0x0040) abre o alerta
  "“X” é um app baixado da Internet…" com o agente e a data; Abrir grava a marca e abre; Cancelar não abre.
  O mOS não confere assinatura nem notarização (fase 4).


## Lacunas do corpus (13 dez.)

As lacunas de `docs/lacunas/natalia.md` vêm da medição de 17 nov. Cada item foi conferido no código antes de mexer:
os de C (CoreServices, Security, CoreLocation) já tinham entrado ou entraram agora; o que sobrava era quase todo Swift.

O que entrou:

- **LaunchServices SPI** (`userland/libsystem/openurl.c`): `_LSGetCurrentApplicationASN`, `_LSApplicationCheckIn`,
  `_LSCopyApplicationInformationItem`/`_LSSetApplicationInformationItem` (dicionário do próprio processo; outro ASN
  devolve -600), `_LSOpenURLsUsingBundleIdentifierWithCompletionHandler`. **Stub**: `_LSCopyLibraryItemURLs` devolve
  a lista vazia; as informações de outro processo não existem.
- **Security** (`security.c`, `seccert.c`, `seccert_core.inc`):
  - `SecAccessControlCreateWithFlags` guarda a proteção e as flags, e `SecAccessControlCopyData`/`CreateFromData`
    fazem a ida e volta. O formato é um texto do mOS (`mOS-access-control:<prot>:<flags>`), não o DER da Apple.
  - `SecTrustSerialize`/`SecTrustDeserialize` em plist binário: certificados, política (SSL/cliente/X.509 + host),
    âncoras, `anchorsOnly` e data. O resultado da avaliação não vai junto: o trust volta para ser avaliado de novo.
  - `SecCertificateGetSignatureHashAlgorithm` lê o OID da assinatura (RSA, RSA-PSS com o hash do parâmetro, ECDSA, DSA).
  - **Stub**: `SecTrustSetClientAuditToken` aceita e não muda nada.
- **CoreServices pequeno**: `MDQuerySetSortComparatorBlock`, `MDQueryCopySortingAttributes`, `TECClearConverterContextInfo`,
  `TECGetWebTextEncodings`, `FSPathCopyObjectSync`; `kCLDistanceFilterNone` (CoreLocation).
- **CloudKit**: `CKQueryNotification`, `CKRecordZoneNotification` e `CKDatabaseNotification` a partir do campo `ck` do
  push; no overlay Swift, a API async do `CKDatabase` (`records(for:)`, `modifyRecords`, `subscription(for:)`,
  `modifySubscriptions`, `recordZoneChanges`), os blocos com `Result` de `CKQueryOperation` e
  `CKFetchShareMetadataOperation`, `CKRecord.SystemType`, `CKRecordZoneSubscription(zoneID:subscriptionID:)` e o
  `fetchWebAuthTokenResultBlock`.
- **StoreKit**: `SKCloudServiceController` responde autorização negada e as consultas falham com `SKErrorDomain` 6;
  `SKStoreProductViewController` é um `NSViewController` cujo carregamento falha com o erro 7. **Stub honesto**: não
  há loja.
- **ExtensionKit**: `EXHostViewController` (subclasse de `NSViewController`, com `delegate`, `placeholderView` e
  `configuration`) e `AppExtensionSceneConfiguration(_:)` só com a cena. **Stub**: não há cena remota; a conexão XPC
  falha com `EXErrorDomain` 2.
- **Intents**: `INFocusStatus.isFocused` devolve `nil` (o mOS não tem Foco).
- **AppIntents.framework** (novo, `userland/frameworks/AppIntents`, só Swift, segunda passada do
  `build-frameworks-objc.sh`): `AppIntent`, `AppEntity`, `AppEnum`, `EntityQuery`/`EntityStringQuery`,
  `DynamicOptionsProvider`, `@Parameter` (texto com `inputOptions`, números com `controlStyle`, enum, entidade,
  arquivo, Bool com `displayName`), `@Property`, `IntentResult`/`IntentResultContainer` e os `.result(...)`,
  `IntentDialog`, `IntentDescription`, `DisplayRepresentation`, `TypeDisplayRepresentation`, `AppShortcutsProvider`,
  `AppShortcut` e as frases, `IntentFile`, `OpenIntent`, `WidgetConfigurationIntent`, os valores padrão (`String`,
  `Bool`, `Int`, `Double`, `Date`, `URL`, `Optional`, `Array`, `Never`).
  - `LocalizedStringResource` e `CustomLocalizedStringResourceConvertible` ficam neste módulo com
    `@_originallyDefinedIn(module: "Foundation", macOS 13)`, que dá o nome mangled do Foundation. Saem daqui quando o
    Foundation Swift do mOS tiver os dois.
  - **Stub**: não há Siri, Atalhos nem Spotlight de intents. Nada chama `perform()` sozinho, `requestConfirmation()`
    segue como se o usuário confirmasse, `updateAppShortcutParameters()` não faz nada. Um `@Parameter` obrigatório sem
    valor nem padrão para o processo (no macOS a Siri pediria o valor).
- **Swift de outras frentes, mínimo**: `UTType.calendarEvent` e `.log`, `Digest.description` do CryptoKit.

Onde foi verificado (macOS, host; nada rodou na VM):

- `tools/sighashtest.sh` (novo, no `tools/build.sh`): 14/14 casos de `SecCertificateGetSignatureHashAlgorithm` com
  certificados gerados pelo `openssl` (RSA SHA-1/256/384/512, PSS, ECDSA, DSA).
- Os `.c` mudados do libSystem compilam com o `zig cc` freestanding, em x86_64 e arm64. `CloudKit.m`, `StoreKit.m` e
  `ExtensionKit.m` compilam com `-target x86_64-macos`.
- Os overlays Swift compilam com o swift-frontend 6.4.2 do Xcode contra o `build/swift/objc` do checkout principal, e
  os nomes exportados foram comparados com as lacunas: ExtensionKit 15/15; AppIntents 274 dos 432 símbolos
  (92 % das ocorrências pesadas por app); CloudKit sem os 81 do `CKSyncEngine` e o `CKQuery(recordType:predicate:)`
  (o Foundation Swift do mOS não tem `NSPredicate`). Um cliente de teste com `AppEnum`, `AppEntity`, `EntityQuery`,
  `@Parameter`, `.result(value:)` e `AppShortcutsProvider` passa no typecheck contra o módulo AppIntents.
- Não rodou: o build completo, a imagem e o QEMU. Nenhum app do corpus foi aberto com estas mudanças.

O que falta:

- AppIntents: `SetFocusFilterIntent`, `AppIntentsExtension` (precisa do ExtensionFoundation), `TransientAppEntity`,
  `IndexedEntity` (CoreSpotlight), os esquemas do assistente, `ParameterSummaryBuilder`/`When`/`Switch`,
  `EntityQueryComparator`, `IntentParameterDependency` e as variantes com `optionsProvider`/`query`/`resolvers`.
- StoreKit 2 em Swift (`Product`, `Transaction`, `AppStore`; ~269 símbolos, até 12 apps).
- `CKSyncEngine` (81 símbolos) e o Swift do AuthenticationServices (20).

## Lacunas do corpus, segunda leva (14 dez.)

O que entrou:

- **StoreKit 2 em Swift** (`userland/frameworks/StoreKit/StoreKit.swift`, novo overlay da segunda passada, com
  `include/module.modulemap` e `swift-needs`):
  - Os tipos e as funções: `Product` (com `ProductType`, `PurchaseOption`, `PurchaseResult`, `SubscriptionPeriod`,
    `SubscriptionOffer`, `SubscriptionInfo` e `RenewalInfo`/`RenewalState`/`Status`), `Transaction` (todas as
    propriedades lidas das chaves do payload JWS, `updates`/`all`/`currentEntitlements`/`unfinished`, `latest(for:)`,
    `currentEntitlement(for:)`, `finish()`), `VerificationResult` (`@frozen`, `unverified` antes de `verified`, como o
    da Apple), `AppStore`, `AppTransaction`, `Storefront`, `PurchaseIntent`, `StoreKitError`.
  - O payload fica num `BackingValue` próprio (com leitor e escritor de JSON), porque o Foundation Swift do mOS não tem
    `JSONSerialization`.
  - **Stub honesto**: não há loja. `Product.products(for:)`, `purchase(options:)`, `AppStore.sync()` e
    `AppTransaction.shared` lançam `StoreKitError.networkError(URLError(.notConnectedToInternet))`, o mesmo que o
    StoreKit 1 do mOS dá. As sequências de transações terminam vazias, `canMakePayments` é `true` (como no StoreKit 1)
    e `Storefront.current` é `nil`.
  - Ficou de fora: `Product.price`, `SubscriptionOffer.price` e `priceFormatStyle`, porque o `Decimal` do Foundation
    Swift do mOS é uma struct Swift e não o `__C.NSDecimal` do nome mangled da Apple. Também ficou de fora
    `beginRefundRequest(for:in:)`, que pede o `UIWindowScene`.
  - Os stubs em assembly de `storekit_fw.c` continuam como reserva. O carregador resolve antes pelo framework.
- **AppIntents**:
  - `LocalizedStringResource` e `CustomLocalizedStringResourceConvertible` agora vêm do Foundation Swift
    (`Localization.swift`). A cópia que havia aqui tinha outro layout e deixava o nome ambíguo. O `init(title:)` de
    `EntityProperty` chamava a si mesmo (recursão infinita) e foi corrigido.
  - O que entrou de novo:
    - `TransientAppEntity` com a consulta padrão vazia e um `id` estável.
    - `SetFocusFilterIntent` com `FocusFilterSuggestionContext`/`FocusFilterAppContext`.
    - `AssistantEntity`/`AssistantIntent`/`AssistantSchemaEntity`/`AssistantSchemaIntent`.
    - `ParameterSummaryBuilder`.
    - Os inits de `@Property` para `String`, `Date`, `URL`, `Bool`, `Int`, `AppEnum`, `AppEntity` e `IntentFile`.
    - O `perform()` padrão de `WidgetConfigurationIntent`.
- **CloudKit**:
  - `CKSyncEngine` com `Configuration`, `State`/`State.Serialization` (`Codable`), as mudanças pendentes de registro e
    de zona, `FetchChangesOptions`/`SendChangesOptions` com `Scope`, os contextos, `RecordZoneChangeBatch` (também o
    `init(pendingChanges:recordProvider:)`), todos os `Event` e o `CKSyncEngineDelegate` com o padrão de
    `nextFetchChangesOptions`.
  - O estado pendente é real: as mudanças repetidas não entram de novo, a lista vai e volta pela `Serialization`, e
    cada mudança chega ao delegate como `.stateUpdate`.
  - Também entrou `CKQuery(recordType:predicate:)`.
  - **Stub**: sem conta do iCloud, `fetchChanges`/`sendChanges` lançam `CKError(.notAuthenticated)` e nada sincroniza
    sozinho.
- **Assinatura de código** (fase 4, parcial; `userland/libsystem/seccode_core.inc`, novo, usado por `security.c`):
  - O leitor entende Mach-O fino e universal (inclusive fatias de mesmo cputype), `LC_CODE_SIGNATURE`, o SuperBlob,
    os CodeDirectories (o de hash mais forte dá o cdhash; SHA-1, SHA-256, SHA-256 truncado e SHA-384) e os campos até
    a versão 0x20400 (time, codeLimit64, segmento executável). Também lê os requisitos, os entitlements em XML e DER
    e os certificados do CMS.
  - `SecStaticCodeCheckValidity`/`SecCodeCheckValidity` (inclusive o próprio processo, pelo `_NSGetExecutablePath`)
    conferem:
    - cada página do código;
    - os slots internos;
    - o Info.plist e o `_CodeSignature/CodeResources` do bundle contra os slots 1 e 3.
  - Os erros são os do macOS: `errSecCSUnsigned`, `errSecCSSignatureFailed`, `errSecCSSignatureInvalid`,
    `errSecCSInfoPlistFailed`, `errSecCSBadResource` e `errSecCSReqFailed`.
  - `SecCodeCopySigningInformation` dá:
    - identificador, time, `unique`/`cdhashes`, flags, algoritmo, formato e executável;
    - com `kSecCSSigningInformation`, os certificados (`SecCertificate`) e o CMS;
    - com `kSecCSRequirementInformation`, os entitlements e o dicionário deles.
  - `SecCodeCopyPath` devolve o caminho. `SecCodeCopyDesignatedRequirement` monta o requisito implícito
    (identificador e cdhash) quando há assinatura.
  - O que não é conferido:
    - a assinatura do CMS e a cadeia até uma âncora;
    - cada arquivo listado em CodeResources (só o hash do próprio CodeResources);
    - a linguagem de requisitos além de `identifier "x"` e `cdhash H"..."` ligados por `and`. Qualquer outra
      cláusula (`anchor apple`, `certificate leaf[...]`) reprova com `errSecCSReqFailed`.
  - O convidado do rendezvous do Chromium, que não tem caminho, continua "não assinado". `SecTask*` não mudou.

Onde foi verificado (macOS, host; nada rodou na VM nem no QEMU):

- `tools/storekit2test.sh` (novo, no `tools/build.sh`): **91/91** com o overlay compilado junto do teste contra o
  Foundation do host. Os casos cobrem:
  - a falta de loja;
  - `Product` e `Transaction` lidos de JSON;
  - `VerificationResult`;
  - os escapes e as entradas inválidas do JSON;
  - os períodos, as opções e os erros.
  - Uma mutação (código do `URLError` trocado) deu 85 ok e 6 falhas.
- `tools/seccodetest.sh` (novo, no `tools/build.sh`): **108/108** em 5 binários. São um universal x86_64+arm64
  assinado ad hoc com entitlements, um x86_64 com página de 4 KiB, e `/bin/ls`, `/usr/bin/true` e `/usr/bin/xattr`
  (assinatura da Apple, 3 fatias). O teste confere contra o `codesign -dvvv --arch x86_64`:
  - o cdhash e o identificador;
  - o número de certificados;
  - todas as páginas e os slots internos;
  - o byte adulterado achado na página certa;
  - a mudança do cdhash com o CodeDirectory adulterado;
  - as entradas ruins.
  - Duas mutações (hash de página com um byte a menos, cdhash deslocado) foram pegas.
  - A integração em `security.c` só foi compilada (zig cc freestanding, x86_64 e arm64). Os símbolos novos que ela
    importa existem no `build/libSystem.mos`. Ela não foi executada.
- Os nomes exportados, comparados com `docs/lacunas/natalia.md`, a partir do framework linkado por
  `tools/build-frameworks-objc.sh` num diretório temporário:
  - StoreKit: **275/281** símbolos (1224/1257 ocorrências). Faltam o `price` e o `Decimal` (ver acima).
  - CloudKit: **212/212** (280/280 ocorrências).
  - AppIntents: **314/432** (2700/2830 ocorrências).
  - A fatia arm64 do StoreKit também linka.
- Clientes de teste passam no typecheck contra os módulos:
  - AppIntents: `TransientAppEntity` com `@Property`, `SetFocusFilterIntent`, `WidgetConfigurationIntent`,
    `AssistantSchemaIntent`, `ParameterSummaryBuilder`.
  - CloudKit: um delegate de `CKSyncEngine` com todos os eventos, `RecordZoneChangeBatch`, a ida e volta da
    `Serialization` em JSON e `CKQuery(recordType:predicate:)`.
- Não rodou: o build completo, a imagem e o QEMU. Nenhum app do corpus foi aberto com estas mudanças.

O que falta:

- AppIntents:
  - `AppIntentsExtension` (3 apps). Puxaria os símbolos do ExtensionFoundation para todo app que usa AppIntents.
  - `IndexedEntity` (2 apps). Não há módulo do CoreSpotlight com `CSSearchableItemAttributeSet`.
  - Cerca de 110 símbolos de 1 app cada: `ShowInAppSearchResultsIntent`, `AppDependency`, `IntentItem`,
    `EntityQuerySort`, `EntityPropertyQuery` e os comparadores, as variantes de `@Parameter` com `optionsProvider`,
    a interpolação de `IntentDialog`, `EntityIdentifier` e `IntentProjection`.
- StoreKit 2: o `price` (precisa do `Decimal` como `NSDecimal` no Foundation Swift) e o reembolso com `UIWindowScene`.
- Fase 4 (o CMS, a cadeia e a linguagem de requisitos entraram em 14 dez., ver a seção abaixo):
  - os recursos selados um a um;
  - `SecTask*` com o status real;
  - `SecRequirementCopyString` (o stub fica em `chrome.c`, fora desta frente);
  - o Gatekeeper do kernel usar o leitor.
- O Swift do AuthenticationServices (20 símbolos, 1 a 2 apps cada).

## Fase 4 — CMS, cadeia e linguagem de requisitos (14 dez.)

O que entrou (commits db20356c, levado pelo commit amplo do checkout, e 1bde8a76):

- `userland/libsystem/secreq_core.inc` (novo): a linguagem de requisitos inteira, nos três sentidos.
  - `sr_compile`: texto -> blob 0xfade0c00, ou o conjunto 0xfade0c01 com `designated =>`, `host =>` etc. em ordem de
    tipo. Os bytes são os do `csreq -b`. Inclui comentários, `and`/`or`/`!`/parênteses, `=`/`~`/`<`/`>`/`<=`/`>=`,
    os curingas `*` do valor, `exists`/`absent`, hash `H"..."` de 20 bytes, `0x...`, `cert`/`anchor` como posição e
    `field.`/`policy.`/`timestamp.` com o OID em DER.
  - `sr_decompile`: blob -> texto com as regras do `csreq -t` (palavra simples sem aspas, palavra reservada entre
    aspas, `0x` para binário, `/* exists */`, parênteses só onde a precedência pede, o "certificate 2trusted" sem
    espaço como no macOS).
  - `sr_eval`: avalia contra o identificador, os cdhashes de todos os CodeDirectories, o campo platform, a cadeia
    conferida, o Info.plist e os entitlements. Regras medidas no `codesign -v -R`:
    - `anchor apple`: raiz da Apple (SHA-1 da Apple Root CA, G2 ou G3) e o primeiro intermediário é a
      "Apple Code Signing Certification Authority" da Apple Inc.; `anchor apple generic`: só a raiz da Apple;
    - `anchor trusted` e `certificate N trusted`: o certificado é raiz do sistema (a folha e o intermediário não são);
    - `certificate N[subject.X]`: atributo que não existe é falso até com `absent`; `=` sem curinga;
    - `certificate N[field.OID]`/`[policy.OID]`: `exists` e `absent` (o valor da extensão não é comparado);
    - `info[...]`/`entitlement[...]`: chave ausente satisfaz `absent`; listas casam por elemento; booleano só
      `exists`; `<`/`>` comparam como `kCFCompareNumerically` (2.3.5 < 2.25);
    - `platform = N` é o campo do CodeDirectory (27 no `/bin/ls`).
  - `sr_implicit_dr`: o designado implícito. Ad hoc dá `cdhash H"..."`, como o `codesign -d -r-`.
- `userland/libsystem/sectrust_cms.inc` (novo), usado por `sectrust.c`: confere o CMS destacado.
  - O SignerInfo aponta (emissor e serial) para um certificado do CMS.
  - O messageDigest é o hash do CodeDirectory do tipo 0.
  - A assinatura RSA PKCS#1 ou ECDSA sobre os atributos assinados bate.
  - Cada certificado foi assinado pelo seguinte, até a raiz autoassinada.
  - Lê o envelope em BER com comprimento indefinido, que o `codesign` grava nas assinaturas Developer ID.
- `sectrust.c`:
  - `cx_seccms_verify` e `cx_sectrust_is_root` (raiz da Apple pelo SHA-1, ou raiz da lista do sistema byte a byte);
  - `cx_sectrust_eval`, com o sistema ligado, aceita a raiz da Apple que vem na própria cadeia como âncora e não
    reprova mais as extensões críticas da Apple (o marcador 6.1.13 da folha Developer ID é crítico).
- `security.c`:
  - `SecStaticCodeCheckValidity`/`SecCodeCheckValidity` conferem o CMS (adulterado = `errSecCSSignatureFailed`) e
    avaliam o requisito de verdade (não satisfeito = `errSecCSReqFailed`, texto ruim = `errSecCSReqInvalid`);
  - `SecRequirementCreateWithString[AndErrors]` compila (erro = `errSecCSReqInvalid` e um `CFError`) e guarda o texto
    canônico; `SecRequirementCreateWithData` descompila; `SecRequirementCopyData` dá o blob do `csreq`;
  - `SecCodeCopyDesignatedRequirement` descompila o designado explícito da assinatura (ou monta o implícito);
  - `SecCodeCopySigningInformation`: os certificados na ordem da cadeia (folha primeiro), `kSecCodeInfoTrust` (um
    SecTrust da cadeia com a política X.509 básica) e, com `kSecCSRequirementInformation`, `requirements`,
    `requirement-data`, `designated-requirement` e `implicit-requirement`.
- Também em `seccode_core.inc`: o CodeDirectory do tipo 0 (o conteúdo que o CMS assina) e o cdhash de cada
  CodeDirectory.

Onde foi verificado (macOS, host; nada rodou na VM nem no QEMU):

- `tools/secreqtest.sh` (novo, no `tools/build.sh`):
  - linguagem: **193/193** em 103 requisitos. Os 90 que o `csreq` aceita dão os mesmos bytes do `csreq -b` e o mesmo
    texto do `csreq -t`; os 13 que ele recusa o mOS também recusa;
  - avaliação: **62/62** em cada um de 7 binários assinados (`/bin/ls`, `/usr/bin/true`, `/usr/bin/xattr`, e 4 apps
    de `/Applications` com Developer ID ou da Mac App Store, fatia x86_64) e **52/52** num ad hoc. Cada um tem 50
    requisitos comparados com o `codesign -v --arch x86_64 -R=`, o CMS e a cadeia conferidos, o CodeDirectory, um
    atributo assinado e a validade da folha adulterados (reprovam no ponto certo) e o designado comparado com o
    `codesign -d -r-`;
  - SecTrust da cadeia (`tools/secreqtrust.c`, o `sectrust.c` inteiro no host): **4/4** em cada um dos 7 binários
    assinados contra o `security verify-cert -p basic`. Antes da correção das extensões críticas, os Developer ID
    davam "extensão crítica desconhecida".
- Três mutações (comparação numérica trocada por `memcmp`, parênteses a mais no descompilador, a tag 0xa0 no lugar do
  SET na assinatura) deram 4 falhas na linguagem e 20 a 23 em cada binário assinado.
- A integração em `security.c` e `sectrust.c` só foi compilada (zig cc freestanding, x86_64 e arm64). Ela não foi
  executada.

O que é stub ou não é conferido:

- `notarized` dá sempre falso. No macOS ele vem do tíquete, grampeado ou consultado online. Por isso saiu da lista de
  avaliação: o `codesign` respondeu SIM nos apps notarizados.
- `legacy`, as datas (`timestamp.OID`, `<data>`), a âncora e o código nomeados dão não satisfeito.
- O valor de uma extensão (`field.OID = x`) não é comparado.
- Fora do CMS: as datas da cadeia (o macOS usa a hora da assinatura ou o carimbo de tempo), a revogação, o carimbo de
  tempo e o atributo de hashes alternativos da Apple. Digest SHA-1 no SignerInfo e o `sid` por SKI dão "não
  suportado". Nesse caso a validação não reprova, mas os requisitos de certificado não são satisfeitos.
- O designado implícito para cadeia que não é da Apple nem Developer ID (`certificate root = H"..."`) não foi medido.
- `SecRequirementCopyString` continua o stub de `chrome.c`, fora desta frente. `SecTaskValidateForRequirement` e
  `SecTask*` não mudaram.

## Rodada 5: recursos selados, SecTask e nome normalizado (14 dez.)

O que entrou (commits 352596ad, 3d26cd01 e ace16a0f):

- **Recursos selados** (`userland/libsystem/secres_core.inc`, novo, usado por `security.c`): o
  `SecStaticCodeCheckValidity`/`SecCodeCheckValidity` agora confere o `_CodeSignature/CodeResources` arquivo por
  arquivo, e não só o hash dele.
  - Lê o plist em XML e em binário (`bplist00`), com um leitor próprio, e as regras `rules2` com um ERE próprio
    (literais, `.`, classes, `^`, `$`, grupos com `|`, `*`, `+`, `?`). Sem `files2`, usa o formato antigo
    (`files`/`rules`, SHA-1).
  - Cada entrada de `files2` tem de bater. Arquivo ausente sem `optional`, hash diferente e link trocado dão
    `errSecCSBadResource` (-67054). Código aninhado sem assinatura dá -67062. Com outro cdhash, dá
    `errSecCSBadNestedCode` (-67021).
  - O cdhash gravado vale para qualquer fatia, porque o `codesign` grava o da fatia da máquina que assinou: um app
    assinado num Mac arm64 tem o cdhash arm64. Se nenhuma fatia bate, vale o `requirement` gravado ao lado,
    avaliado pelo `secreq_core.inc`.
  - Um arquivo no disco que não está selado e cuja regra de maior peso não é `omit` também dá -67054 ("file added").
    Ficam fora: diretório vazio, o executável principal, `_CodeSignature/`, `_MASReceipt/` e o `CodeResources`
    antigo da raiz. Um diretório de regra `nested` com extensão (`X.framework`) é um código, não se desce nele.
  - `CodeResources` ausente ou mexido passa de -67054 para `errSecCSResourceDirectoryFailed` (-67023), como no
    macOS.
  - Os flags agora valem (antes eram ignorados):
    - `kSecCSDoNotValidateExecutable` pula as páginas;
    - `kSecCSDoNotValidateResources` pula os recursos e o hash do `CodeResources`;
    - `kSecCSStrictValidate`/`kSecCSCheckNestedCode` conferem o código aninhado por inteiro, e o erro dele sobe
      como está. Também exigem que cada fatia termine na assinatura, que o arquivo termine na última fatia e que o
      enchimento entre as fatias seja zero (senão -67010), e que a raiz do `.app` só tenha `Contents` (senão
      `errSecCSUnsealedAppRoot`, -67014).
  - A base dos recursos é a pasta do executável (`X.app/Contents`, `X.framework/Versions/A`). O Info.plist do
    framework vem de `Versions/A/Resources/Info.plist`, e antes o `security.c` só procurava `Contents/Info.plist`.
  - `SecStaticCodeCheckValidityWithErrors`/`SecCodeCheckValidityWithErrors` devolvem um `CFError` do domínio
    OSStatus quando falham. Antes devolviam `NULL`.
- **SecTask** (`security.c`, `rs_task_status` em `secres_core.inc`):
  - `SecTaskCopySigningIdentifier` dá o identificador da assinatura do executável: o do próprio processo, ou o de
    `proc_pidpath` para a tarefa de outro pid. Sem assinatura, dá `NULL` sem erro.
  - `SecTaskGetCodeSignStatus` monta o status do `csops` a partir da assinatura:
    - `CS_SIGNED`, e `CS_VALID` quando as páginas no disco batem;
    - os flags do CodeDirectory que o kernel repassa (hard, kill, restrict, library-validation, runtime,
      linker-signed);
    - `CS_GET_TASK_ALLOW` pelo entitlement;
    - com o runtime endurecido, hard, kill, enforcement e forced-lv, como o macOS 26 dá.
  - `SecTaskValidateForRequirement` avalia o requisito contra a assinatura do processo, sem os recursos. Satisfeito
    dá 0, não satisfeito dá -67050, texto ruim dá -67052 e sem assinatura dá -67062.
- **Nome normalizado do certificado** (`sc_name_normalize` em `seccert_core.inc`, usado por `seccert.c` e
  `seccert_spi.c`):
  - `SecCertificateCopyNormalizedIssuerSequence`/`SubjectSequence` normalizam o PrintableString como o macOS:
    tiram os espaços das pontas, juntam os espaços repetidos e passam as letras para maiúsculas. Os outros tipos
    (UTF8String, IA5String, T61String, BMPString) ficam como estão. Antes o DER saía sem mudança.
  - `SecCertificateCopyNormalizedIssuerContent`/`SubjectContent` (a API pública) devolvem a mesma sequência, com o
    cabeçalho, como o macOS. Antes devolviam o conteúdo sem o cabeçalho.
  - `SecCertificateGetNormalizedIssuerContent`/`SubjectContent` (SPI) dão o conteúdo da sequência normalizada.
  - `SecCertificateCopyIssuerSHA1Digest`/`SHA256Digest` passam a ser o hash do emissor como está, com o cabeçalho do
    SEQUENCE. Antes era o hash do conteúdo, que não bate com o do macOS.
  - `SecCertificateGetSubject`/`GetIssuer` (CSSM) continuam com o nome original, não o normalizado.

Onde foi verificado (macOS 26 arm64, host; nada rodou na VM nem no QEMU):

- `tools/secrestest.sh` (novo; o `tools/seccodetest.sh` chama, então entra no `tools/build.sh` sem mudar ele):
  - **31/31** casos de unidade do ERE e do plist (XML com entidades, `data`, `real`, truncado);
  - **105/105** contra o `SecStaticCodeCheckValidity` do host. São 35 caminhos em 3 modos (padrão,
    `kSecCSDoNotValidateResources`, `kSecCSStrictValidate|kSecCSCheckNestedCode`): um `.app` ad hoc com recursos,
    link, `.lproj`, executável auxiliar universal, dylib e framework aninhado com Info.plist binário, e 29 variantes
    adulteradas, uma por regra, mais o framework e o auxiliar sozinhos, `/bin/ls` e `/usr/bin/true`;
  - **24/24** nos 8 menores apps de `/Applications` (Developer ID e Mac App Store, com Sparkle e `_MASReceipt`)
    nos 3 modos. Numa rodada à mão, com Slack, WhatsApp, Claude, ChatGPT e outros, deu **42/42** em 14 apps;
  - **10/10** do `SecTask`: um programa que pergunta ao `SecTask` do macOS o próprio status e identificador,
    assinado de 5 jeitos (só pelo linker, ad hoc, runtime, runtime com get-task-allow, library+kill+hard). Os bits
    comparados são os da máscara `RS_CS_MASK`.
  - Quatro mutações foram pegas. Ignorar o `omit` deu 24 falhas, ignorar o `optional` deu 2, inverter o peso das
    regras deu 24 e tirar a expansão do runtime deu 1.
- `tools/secnormtest.sh` (novo; o `tools/sighashtest.sh` chama): **156/156** certificados (4 gerados pelo `openssl`
  e as 152 raízes do `SystemRootCertificates.keychain`) contra o Security.framework. Cada um compara as sequências
  normalizadas, o `Get*Content` e os dois hashes do emissor. Uma mutação (sem maiúsculas) deu 98 falhas.
- O `seccodetest.sh` (108/108) e o `secreqtest.sh` continuam passando depois da mudança em `seccode_core.inc`.
- `security.c`, `seccert.c` e `seccert_spi.c` compilam com o `zig cc` freestanding em x86_64 e arm64, e todo símbolo
  que eles importam existe no `build/libSystem.mos`. A parte em CF (os `rs_io` sobre `lstat`/`opendir`/`readlink`,
  o `SecTask`, os embrulhos de `seccert*.c`) só foi compilada. Ela não foi executada.

O que é stub, aproximado ou não foi feito:

- `SecTaskGetCodeSignStatus` não dá os bits que dependem da política do kernel (`CS_DYLD_PLATFORM`, o `CS_KILL` que o
  macOS arm64 põe em todo processo, `CS_DEBUGGED`, `CS_PLATFORM_*`). O kernel do mOS não impõe assinatura, então
  `CS_VALID` quer dizer "as páginas no disco batem", e não "o kernel conferiu cada página carregada".
- `SecTaskCopyTeamIdentifier` (`security_onda5.c`, da frente de cobertura) continua `NULL`. O certo é o time do
  CodeDirectory, que o `sc_info.team` já tem. Fica o pedido à frente dona.
- `SecTaskCopyValueForEntitlement` (`mach.c`, fora desta frente) continua com a política fixa do mOS, que dá JIT, rede
  e get-task-allow a todos, e não lê os entitlements da assinatura.
- Recursos: os nomes não são comparados em NFD (o macOS normaliza o Unicode dos nomes de arquivo). As regras com
  `exclude` só pulam a subárvore. Os links que apontam para fora do bundle não são recusados em modo strict.
- `SecRequirementCopyString` continua o stub de `chrome.c`, fora desta frente.
- Não rodou: o build completo, a imagem e o QEMU. Nenhum app do corpus foi aberto com estas mudanças, e o Sparkle (fase
  9), que é quem mais pede esta validação, não foi exercitado.


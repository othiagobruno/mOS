# Core Data no mOS

Estado em 2026-12-14. O que está aqui foi medido no host (macOS 27.2, Apple Silicon, Core Data do sistema como
oráculo). Nada desta rodada rodou na VM.

## Onde fica

Há duas implementações, e o carregador escolhe pelo nome:

| Parte | Onde | Quem usa |
|---|---|---|
| `CoreData.framework` (Mach-O, ObjC em MRC + overlay Swift) | `userland/frameworks/CoreData/` (`CoreData.m`, `CoreData_container.m`, `CoreData_extra.m`, `cd_priv.h`, `CoreData.swift`, `include/CoreData_mos.h`) | apps que ligam `/System/Library/Frameworks/CoreData.framework`: a dylib vem antes do libSystem na busca do `kernel/compat/macho.c` |
| fachada no libSystem | `userland/libsystem/coredata_fw.c` (+ `coredata_store.inc`) | quem importa símbolos de Core Data sem a dylib na imagem |
| loja | `userland/libsystem/coredata_store.inc` sobre o SQLite do libSystem (`sqlite3_mos.c`) | as duas partes; a dylib chama os `moscd_*` que o `coredata_fw.c` exporta |

A loja grava em duas tabelas (`mos_object`, `mos_attr`). Os valores tipados (data, dados, UUID, URL, decimal,
relações, objetos arquivados) vão como texto marcado. O UUID da loja fica numa entidade interna, `_MOSMetadata`.

## O que entrou nesta rodada

Commits `7a650ce9` (framework) e `a9cc3e8a` (overlay Swift).

- **Mudanças pendentes até o `-save:`**: o objeto guarda as chaves alteradas, e o contexto guarda os inseridos, os
  alterados e os apagados. O save grava tudo numa transação (`BEGIN`/`COMMIT`, novos `moscd_begin`/`moscd_commit`) e
  posta `WillSave`, `DidSaveObjectIDs` e `DidSave`, nessa ordem, como o macOS. `ObjectsDidChange` sai no
  `processPendingChanges`.
- **Objetos**: um mapa de identidade por id da loja e a subclasse escolhida pela entidade. Os acessores `@dynamic` e
  `@NSManaged` vêm de `+resolveInstanceMethod:`. Também `changedValues`, `committedValuesForKeys:`, validação com o
  erro 1570 e `NSValidationKeyErrorKey`, `rollback`, `reset`, `refreshObject:`, `existingObjectWithID:` e
  `obtainPermanentIDsForObjects:`.
- **Fetch**: predicado (`evaluateWithObject:`), ordenação, offset e limite. Os quatro `resultType` (objetos, ids,
  dicionários, contagem) e os inseridos ainda não gravados entram no resultado. A loja filtra a entidade no `WHERE`.
- **Coordenador**: várias lojas, `registerStoreClass:`, remove, destroy, replace e migrate. A URI
  `x-coredata://<uuid>/<Entidade>/p<n>` e os metadados com o UUID da loja. Um tipo de loja desconhecido lança
  `NSInvalidArgumentException` ("Unsupported store type."), como no macOS. `destroyPersistentStore` deixa o arquivo
  vazio, também como no macOS.
- **Na dylib, e não mais no libSystem**: `NSPersistentContainer` (diretório padrão
  `~/Library/Application Support/<processo>/<nome>.sqlite`, migração automática e inferida ligadas),
  `NSPersistentStoreDescription`, `NSPersistentStore`, `NSMergePolicy` e as cinco políticas globais, e
  `NSPersistentCloudKitContainer` (sem sincronização).
- **Constantes com os valores do macOS**: os nomes das notificações estavam errados, também no `coredata_fw.c`
  (`NSManagingContextDidSaveChangesNotification` e afins). Entraram também as 56 constantes que faltavam no SDK e
  `NSCoreDataVersionNumber`.
- **Pedidos**: fetch assíncrono (síncrono por dentro), lote de delete, update e insert (contexto auxiliar + save),
  `NSSaveChangesRequest`, histórico persistente (token, change, transaction, result e request) e
  `NSFetchedResultsController`, com seções pelo `sectionNameKeyPath`, `indexPathForObject:`, `sectionIndexTitles` e o
  delegate avisado quando o contexto muda (insert, delete, move, update).
- **Modelos e migração**: as descrições de propriedade (fetched, expression, derived, composite, codable, fetch
  index), `NSMappingModel` inferido, `NSMigrationManager` (copia a loja), `NSEntityMigrationPolicy` e a migração em
  etapas (`NSStagedMigrationManager`, `NSLightweightMigrationStage`, `NSCustomMigrationStage`,
  `NSManagedObjectModelReference`). Também `NSIncrementalStore`, `NSAtomicStore`, `NSMergeConflict`,
  `NSConstraintConflict`, `NSQueryGenerationToken` e `NSCoreDataCoreSpotlightDelegate` (sem índice).
- **Overlay Swift** (`CoreData.swift`, agora sobre o Foundation, arquivo `swift-needs`): `fetch` genérico e `[Any]`
  com `throws`, `count(for:)`, `init(_: ConcurrencyType)`, `ScheduledTaskType`, `NotificationKey`, os cinco nomes
  Swift dos avisos, `StoreType` e as formas tipadas do coordenador (add, destroy, migrate, replace, metadados,
  `registerStoreClass`, `managedObjectID(for:)`), `AttributeType` e `.type`, o subscript de `NSManagedObject`,
  `perform`/`performAndWait` do contexto e do coordenador (async e síncrono), `performBackgroundTask`,
  `migrateStore(from:...)` e os 42 códigos de erro em `CocoaError.Code` e em `CocoaError` (com e sem `Error`), além
  das chaves de validação (`validationKey`, `affectedObjects`...).

As 11 classes do CoreData que [lacunas/eduardo.md](lacunas/eduardo.md) lista como ausentes saem agora na dylib
(`NSManagedObjectID`, `NSMergeConflict`, `NSAttributeDescription`, `NSExpressionDescription`, `NSBatchDeleteRequest`
e `NSBatchDeleteResult`, `NSFetchedResultsController`, `NSRelationshipDescription`, `NSBatchInsertRequest`,
`NSBatchUpdateRequest` e `NSBatchUpdateResult`). Conferido com `nm` na dylib. O corpus não foi medido de novo.

## Testes e placar

| Teste | Onde rodou | Resultado |
|---|---|---|
| `tools/coredata_dylib_hosttest.sh`, parte ObjC (`tools/coredata_dylib_hosttest.m`): o mesmo programa ligado ao Core Data do macOS e aos `.m` do mOS + a loja do libSystem | host macOS | **44 de 44 linhas iguais** ao Core Data do macOS |
| a mesma, parte Swift (`tools/coredata_swift_hosttest.swift`): o overlay do SDK contra o `CoreData.swift` do mOS compilado com `-D MOS_HOST_TEST` | host macOS | **20 de 20 linhas iguais** |
| `tools/cdtest.c` (a loja do libSystem) | host macOS | 42 verificações, 0 falhas |
| `tools/build-frameworks-objc.sh <saída> CoreData` | host macOS, zig 0.17.1 + swift-frontend 6.4.2 do Xcode | x86_64 ok (493 KB), arm64 ok (540 KB); 60 classes ObjC exportadas; 582 dos 1068 símbolos Swift do `CoreData.tbd` com o mesmo nome mangled |
| `coredata_fw.c` freestanding | host, `-target x86_64-freestanding-none` e `aarch64-freestanding-none` | compila |

O `.sh` confere com `class_getImageName` que o binário do mOS usou as próprias classes. O macOS carrega o Core Data
do sistema mesmo sem a ligação, e as duas cópias ficam no processo. O `tools/build.sh` chama o teste
(`ht ... coredata_dylib_hosttest.sh`). Fora do macOS, ele sai com "pulado".

O que os testes cobrem: constantes e nomes, loja desconhecida, metadados, inserir e buscar antes do save, a
sequência dos avisos, URI, fetch com predicado, ordenação, offset, limite, dicionário, ids e contagem, update com
`changedValues` e `committedValues`, delete, rollback, validação 1570, delete em lote, o FRC, a releitura num segundo
coordenador com os tipos e a relação to-one, o `NSPersistentContainer`, as opções da descrição e, no Swift, o
`fetch`/`count` com `throws`, os tipos Swift, o `CocoaError` da validação, `perform` async e `destroy`.

## O que é stub ou diferente do macOS

- Não lê `.momd`/`.mom` compilado. O modelo vem do código ou fica vazio, e a entidade é resolvida pelo nome.
- As relações inversas não são mantidas sozinhas. A regra de delete (cascade/nullify) não roda.
- Não há faults: o objeto já vem com os valores.
- `perform`/`performBlock` rodam o bloco na hora, na thread de quem chama. Não há fila privada de verdade.
- O contexto filho grava direto na loja, não no pai.
- As políticas de merge existem, mas não resolvem conflitos (não há detecção de conflito).
- O histórico persistente devolve resultado vazio. O CloudKit não sincroniza. O Spotlight não indexa.
- Migração: o mapeamento inferido e o `NSMigrationManager` copiam a loja, sem transformar o esquema.
- Do overlay Swift ficaram de fora os tipos internos do Swift (`CDSwiftResult`, `KnownKeysKnownTypesDictionary`), os
  adaptadores `Codable`, as mensagens tipadas do `NotificationCenter` (`DidSaveMessage`...), o `objectWillChange`
  (Combine), os inicializadores Swift do `NSCustomMigrationStage`, `AttributeType.codable` e `StoreType.xpc`, que não
  existe no macOS.
- No macOS 27.2 o Core Data do sistema não exporta o subscript de `NSManagedObject` que o SDK declara. Por isso o
  teste Swift usa `value(forKey:)`/`setValue(_:forKey:)` e o subscript do mOS não foi comparado com o oráculo.

## O que não foi executado

- Nada na VM (QEMU): nenhum app com Core Data foi aberto no mOS nesta rodada.
- O build completo (`tools/build-mac.sh`) não rodou. Rodou só o `build-frameworks-objc.sh` do CoreData numa pasta à
  parte, nas duas arquiteturas.
- O `machocheck` e o `tools/sdk-cobertura.py` não rodaram de novo, porque o corpus de apps não estava em `build/`. O
  placar de [compat-cobertura.md](compat-cobertura.md) ainda é o anterior.
- O teste de host não roda no Linux: precisa do Core Data do macOS como oráculo.

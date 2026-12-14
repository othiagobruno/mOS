/* Teste de host do CoreData.framework do mOS (userland/frameworks/CoreData) contra o Core Data do macOS.
 * O mesmo programa é ligado duas vezes pelo tools/coredata_dylib_hosttest.sh: com -framework CoreData (o oráculo) e com
 * os .m do mOS + a loja SQLite do libSystem (coredata_store.inc). As duas saídas têm de ser iguais linha a linha.
 * Só imprime o que o mOS deve reproduzir; diferenças conhecidas ficam fora (ver docs/coredata.md).
 * Uso: coredata_dylib_hosttest <pasta temporária> */
#import <Foundation/Foundation.h>
#import <CoreData/CoreData.h>
#include <stdio.h>
#include <objc/runtime.h>

#define P(...) printf(__VA_ARGS__)
static const char *S(id o) { return o ? [[o description] UTF8String] : "(nil)"; }

@interface Pessoa : NSManagedObject
@property (nonatomic, copy) NSString *nome;
@property (nonatomic) int64_t idade;
@property (nonatomic) double nota;
@property (nonatomic) BOOL ativo;
@property (nonatomic, retain) NSDate *nascimento;
@property (nonatomic, retain) NSData *foto;
@property (nonatomic, retain) NSManagedObject *chefe;
@property (nonatomic) int acordou;
@end
@implementation Pessoa
@dynamic nome, idade, nota, ativo, nascimento, foto, chefe;
@synthesize acordou = _acordou;
- (void)awakeFromInsert { [super awakeFromInsert]; self.acordou = 1; }
- (void)awakeFromFetch { [super awakeFromFetch]; self.acordou = 2; }
@end

static NSMutableArray *avisos;
@interface Ouvinte : NSObject
@end
@implementation Ouvinte
- (void)aviso:(NSNotification *)n {
    NSDictionary *u = n.userInfo;
    NSString *nome = n.name;
    if ([nome isEqualToString:NSManagedObjectContextObjectsDidChangeNotification]) nome = @"ObjectsDidChange";
    else if ([nome isEqualToString:NSManagedObjectContextWillSaveNotification]) nome = @"WillSave";
    else if ([nome isEqualToString:NSManagedObjectContextDidSaveNotification]) nome = @"DidSave";
    else if ([nome isEqualToString:NSManagedObjectContextDidSaveObjectIDsNotification]) nome = @"DidSaveObjectIDs";
    else return;
    [avisos addObject:[NSString stringWithFormat:@"%@ ins=%lu upd=%lu del=%lu insID=%lu", nome,
                       (unsigned long)[[u objectForKey:NSInsertedObjectsKey] count], (unsigned long)[[u objectForKey:NSUpdatedObjectsKey] count],
                       (unsigned long)[[u objectForKey:NSDeletedObjectsKey] count], (unsigned long)[[u objectForKey:NSInsertedObjectIDsKey] count]]];
}
@end
static void despeja(const char *rot) {
    P("%s avisos:", rot);
    for (NSString *s in avisos) P(" [%s]", s.UTF8String);
    P("\n");
    [avisos removeAllObjects];
}

static NSAttributeDescription *atributo(NSString *nome, NSAttributeType t, BOOL opcional, id padrao) {
    NSAttributeDescription *a = [[[NSAttributeDescription alloc] init] autorelease];
    a.name = nome;
    a.attributeType = t;
    a.optional = opcional;
    a.defaultValue = padrao;
    return a;
}
static NSManagedObjectModel *modelo(void) {
    NSManagedObjectModel *m = [[[NSManagedObjectModel alloc] init] autorelease];
    NSEntityDescription *p = [[[NSEntityDescription alloc] init] autorelease];
    NSEntityDescription *n = [[[NSEntityDescription alloc] init] autorelease];
    NSRelationshipDescription *chefe = [[[NSRelationshipDescription alloc] init] autorelease];
    p.name = @"Pessoa";
    p.managedObjectClassName = @"Pessoa";
    chefe.name = @"chefe";
    chefe.destinationEntity = p;
    chefe.minCount = 0;
    chefe.maxCount = 1;
    chefe.optional = YES;
    p.properties = @[ atributo(@"nome", NSStringAttributeType, NO, nil), atributo(@"idade", NSInteger64AttributeType, YES, @0),
                      atributo(@"nota", NSDoubleAttributeType, YES, nil), atributo(@"ativo", NSBooleanAttributeType, YES, @NO),
                      atributo(@"nascimento", NSDateAttributeType, YES, nil), atributo(@"foto", NSBinaryDataAttributeType, YES, nil), chefe ];
    n.name = @"Nota";
    n.properties = @[ atributo(@"titulo", NSStringAttributeType, YES, nil), atributo(@"ordem", NSInteger32AttributeType, YES, nil) ];
    m.entities = @[ p, n ];
    return m;
}
static NSArray *nomes(NSArray *objs) {
    NSMutableArray *a = [NSMutableArray array];
    for (id o in objs) [a addObject:[o valueForKey:@"nome"] ? [o valueForKey:@"nome"] : @"-"];
    return a;
}
static NSString *junta(NSArray *a) { return [a componentsJoinedByString:@","]; }

int main(int argc, char **argv) {
    @autoreleasepool {
        NSString *dir = argc > 1 ? [NSString stringWithUTF8String:argv[1]] : NSTemporaryDirectory();
        NSURL *url = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"teste.sqlite"]];
        NSManagedObjectModel *m = modelo();
        NSError *err = nil;
        Ouvinte *ouv = [[Ouvinte alloc] init];
        avisos = [[NSMutableArray alloc] init];
        [[NSFileManager defaultManager] removeItemAtURL:url error:nil];

        /* constantes */
        P("k %s %s %s %s\n", NSSQLiteStoreType.UTF8String, NSInMemoryStoreType.UTF8String, NSBinaryStoreType.UTF8String, NSXMLStoreType.UTF8String);
        P("k %s | %s | %s\n", NSManagedObjectContextDidSaveNotification.UTF8String, NSManagedObjectContextWillSaveNotification.UTF8String,
          NSManagedObjectContextObjectsDidChangeNotification.UTF8String);
        P("k %s %s %s %s %s %s\n", NSInsertedObjectsKey.UTF8String, NSUpdatedObjectsKey.UTF8String, NSDeletedObjectsKey.UTF8String,
          NSInsertedObjectIDsKey.UTF8String, NSStoreUUIDKey.UTF8String, NSStoreTypeKey.UTF8String);
        P("k %s %s %d\n", NSManagedObjectContextQueryGenerationKey.UTF8String, NSPersistentHistoryTokenKey.UTF8String,
          NSCoreDataVersionNumber >= 1634.0);

        /* modelo */
        NSEntityDescription *ep = [[m entitiesByName] objectForKey:@"Pessoa"];
        P("modelo %lu entidades; Pessoa: %lu atributos, %lu relacionamentos; chefe toMany=%d\n", (unsigned long)m.entities.count,
          (unsigned long)[[ep attributesByName] count], (unsigned long)[[ep relationshipsByName] count],
          [[[ep relationshipsByName] objectForKey:@"chefe"] isToMany]);
        P("tipo nome: %s, idade: %s\n", [[[ep attributesByName] objectForKey:@"nome"] attributeValueClassName].UTF8String,
          [[[ep attributesByName] objectForKey:@"idade"] attributeValueClassName].UTF8String);

        /* loja de tipo desconhecido */
        NSPersistentStoreCoordinator *c0 = [[[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:m] autorelease];
        @try {
            [c0 addPersistentStoreWithType:@"TipoQueNaoExiste" configuration:nil URL:url options:nil error:&err];
            P("loja ruim: sem exceção\n");
        } @catch (NSException *e) {
            P("loja ruim: %s %s\n", e.name.UTF8String, e.reason.UTF8String);
        }

        NSPersistentStoreCoordinator *coord = [[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:m];
        err = nil;
        NSPersistentStore *st = [coord addPersistentStoreWithType:NSSQLiteStoreType configuration:nil URL:url options:nil error:&err];
        P("loja: %s erro=%s tipo=%s uuid=%lu lojas=%lu porURL=%d\n", st ? "ok" : "nil", S(err), st.type.UTF8String,
          (unsigned long)st.identifier.length, (unsigned long)coord.persistentStores.count, [coord persistentStoreForURL:url] == st);
        P("metadados: tipo=%s uuid=%d\n", [[st.metadata objectForKey:NSStoreTypeKey] UTF8String],
          [[st.metadata objectForKey:NSStoreUUIDKey] isEqual:st.identifier]);

        NSManagedObjectContext *ctx = [[NSManagedObjectContext alloc] initWithConcurrencyType:NSMainQueueConcurrencyType];
        ctx.persistentStoreCoordinator = coord;
        [[NSNotificationCenter defaultCenter] addObserver:ouv selector:@selector(aviso:) name:nil object:ctx];
        P("contexto: conc=%lu temMudancas=%d\n", (unsigned long)ctx.concurrencyType, ctx.hasChanges);

        /* inserir */
        Pessoa *ana = [NSEntityDescription insertNewObjectForEntityForName:@"Pessoa" inManagedObjectContext:ctx];
        P("classe=%s acordou=%d inserido=%d atualizado=%d idade(padrão)=%lld ativo=%d temp=%d\n", NSStringFromClass([ana class]).UTF8String,
          ana.acordou, ana.isInserted, ana.isUpdated, ana.idade, ana.ativo, ana.objectID.isTemporaryID);
        ana.nome = @"Ana"; ana.idade = 31; ana.nota = 9.5; ana.ativo = YES;
        ana.nascimento = [NSDate dateWithTimeIntervalSinceReferenceDate:123456.5];
        ana.foto = [NSData dataWithBytes:"\x01\x02\xff" length:3];
        Pessoa *bia = [[[Pessoa alloc] initWithEntity:ep insertIntoManagedObjectContext:ctx] autorelease];
        bia.nome = @"Bia"; bia.idade = 22; bia.chefe = ana;
        NSManagedObject *caio = [NSEntityDescription insertNewObjectForEntityForName:@"Pessoa" inManagedObjectContext:ctx];
        [caio setValue:@"Caio" forKey:@"nome"];
        [caio setValue:@45 forKey:@"idade"];
        NSManagedObject *nota = [NSEntityDescription insertNewObjectForEntityForName:@"Nota" inManagedObjectContext:ctx];
        [nota setValue:@"lembrete" forKey:@"titulo"];
        P("antes de gravar: mudancas=%d inseridos=%lu registrados=%lu valor=%s\n", ctx.hasChanges, (unsigned long)ctx.insertedObjects.count,
          (unsigned long)ctx.registeredObjects.count, S([caio valueForKey:@"nome"]));
        NSFetchRequest *fr = [NSFetchRequest fetchRequestWithEntityName:@"Pessoa"];
        fr.sortDescriptors = @[ [NSSortDescriptor sortDescriptorWithKey:@"nome" ascending:YES] ];
        P("fetch pendente: %s\n", junta(nomes([ctx executeFetchRequest:fr error:nil])).UTF8String);
        fr.includesPendingChanges = NO;
        P("fetch sem pendentes: %lu\n", (unsigned long)[[ctx executeFetchRequest:fr error:nil] count]);
        fr.includesPendingChanges = YES;
        [ctx processPendingChanges];
        despeja("insercao");

        err = nil;
        BOOL ok = [ctx save:&err];
        P("save=%d erro=%s mudancas=%d inserido=%d temp=%d\n", ok, S(err), ctx.hasChanges, ana.isInserted, ana.objectID.isTemporaryID);
        despeja("save1");
        NSURL *uri = ana.objectID.URIRepresentation;
        P("uri: esquema=%s host=%d entidade=%s\n", uri.scheme.UTF8String, [uri.host isEqualToString:st.identifier], [uri.pathComponents[1] UTF8String]);
        P("id pela uri: %d\n", [[coord managedObjectIDForURIRepresentation:uri] isEqual:ana.objectID]);
        P("existingObject: %d registrado: %d\n", [ctx existingObjectWithID:ana.objectID error:nil] == ana, [ctx objectRegisteredForID:bia.objectID] == bia);

        /* fetch */
        NSFetchRequest *f2 = [NSFetchRequest fetchRequestWithEntityName:@"Pessoa"];
        f2.predicate = [NSPredicate predicateWithFormat:@"idade > 25"];
        f2.sortDescriptors = @[ [NSSortDescriptor sortDescriptorWithKey:@"idade" ascending:NO] ];
        P("idade>25 desc: %s\n", junta(nomes([ctx executeFetchRequest:f2 error:nil])).UTF8String);
        P("contagem: %lu\n", (unsigned long)[ctx countForFetchRequest:f2 error:nil]);
        f2.predicate = nil;
        f2.fetchOffset = 1; f2.fetchLimit = 1;
        P("offset1 limit1: %s\n", junta(nomes([ctx executeFetchRequest:f2 error:nil])).UTF8String);
        NSFetchRequest *f3 = [NSFetchRequest fetchRequestWithEntityName:@"Pessoa"];
        f3.resultType = NSDictionaryResultType;
        f3.propertiesToFetch = @[ @"nome" ];
        f3.sortDescriptors = @[ [NSSortDescriptor sortDescriptorWithKey:@"nome" ascending:YES] ];
        NSArray *dicts = [ctx executeFetchRequest:f3 error:nil];
        P("dicionarios: %lu primeiro=%s\n", (unsigned long)dicts.count, S([dicts.firstObject objectForKey:@"nome"]));
        f3.resultType = NSManagedObjectIDResultType;
        P("ids: %lu classe ok=%d\n", (unsigned long)[[ctx executeFetchRequest:f3 error:nil] count],
          [[[ctx executeFetchRequest:f3 error:nil] firstObject] isKindOfClass:[NSManagedObjectID class]]);
        f3.resultType = NSCountResultType;
        P("countResult: %s\n", S([[ctx executeFetchRequest:f3 error:nil] firstObject]));
        NSFetchRequest *fn = [NSFetchRequest fetchRequestWithEntityName:@"Nota"];
        P("notas: %lu identidade=%d\n", (unsigned long)[[ctx executeFetchRequest:fn error:nil] count],
          [[ctx executeFetchRequest:fn error:nil] firstObject] == nota);

        /* atualizar */
        ana.idade = 32;
        [caio setValue:@"Caio C." forKey:@"nome"];
        P("atualizado=%d mudou=%s commit=%s\n", ana.isUpdated, junta([[ana.changedValues allKeys] sortedArrayUsingSelector:@selector(compare:)]).UTF8String,
          S([[ana committedValuesForKeys:@[ @"idade" ]] objectForKey:@"idade"]));
        [ctx save:nil];
        despeja("save2");
        P("depois: atualizado=%d commit=%s\n", ana.isUpdated, S([[ana committedValuesForKeys:@[ @"idade" ]] objectForKey:@"idade"]));

        /* apagar */
        [ctx deleteObject:caio];
        P("apagado=%d apagados=%lu fetch=%s\n", caio.isDeleted, (unsigned long)ctx.deletedObjects.count,
          junta(nomes([ctx executeFetchRequest:fr error:nil])).UTF8String);
        [ctx save:nil];
        despeja("save3");
        P("depois: contexto=%d fetch=%lu\n", caio.managedObjectContext != nil, (unsigned long)[[ctx executeFetchRequest:fr error:nil] count]);

        /* rollback */
        NSManagedObject *temp = [NSEntityDescription insertNewObjectForEntityForName:@"Pessoa" inManagedObjectContext:ctx];
        [temp setValue:@"Temp" forKey:@"nome"];
        ana.nome = @"Ana X";
        [ctx rollback];
        P("rollback: mudancas=%d nome=%s fetch=%lu tempctx=%d\n", ctx.hasChanges, ana.nome.UTF8String,
          (unsigned long)[[ctx executeFetchRequest:fr error:nil] count], temp.managedObjectContext != nil);
        [ctx processPendingChanges];
        [avisos removeAllObjects];

        /* validação */
        NSManagedObject *semNome = [NSEntityDescription insertNewObjectForEntityForName:@"Pessoa" inManagedObjectContext:ctx];
        err = nil;
        ok = [ctx save:&err];
        P("validacao: save=%d dominio=%s codigo=%ld chave=%s\n", ok, err.domain.UTF8String, (long)err.code,
          S([err.userInfo objectForKey:NSValidationKeyErrorKey]));
        [ctx deleteObject:semNome];
        [ctx processPendingChanges];
        [avisos removeAllObjects];

        /* lote */
        NSBatchDeleteRequest *bd = [[[NSBatchDeleteRequest alloc] initWithFetchRequest:[NSFetchRequest fetchRequestWithEntityName:@"Nota"]] autorelease];
        bd.resultType = NSBatchDeleteResultTypeCount;
        NSBatchDeleteResult *bres = [ctx executeRequest:bd error:nil];
        P("lote: %s\n", S(bres.result));

        /* NSFetchedResultsController */
        NSFetchRequest *ff = [NSFetchRequest fetchRequestWithEntityName:@"Pessoa"];
        ff.sortDescriptors = @[ [NSSortDescriptor sortDescriptorWithKey:@"nome" ascending:YES] ];
        NSFetchedResultsController *frc = [[[NSFetchedResultsController alloc] initWithFetchRequest:ff managedObjectContext:ctx
                                                                                 sectionNameKeyPath:@"nome" cacheName:nil] autorelease];
        [frc performFetch:nil];
        P("frc: secoes=%lu objetos=%lu secao0=%s indice bia=%ld,%ld\n", (unsigned long)frc.sections.count, (unsigned long)frc.fetchedObjects.count,
          [frc.sections[0] name].UTF8String, (long)[[frc indexPathForObject:bia] indexAtPosition:0], (long)[[frc indexPathForObject:bia] indexAtPosition:1]);

        /* outro coordenador lê o que foi gravado */
        NSPersistentStoreCoordinator *c2 = [[[NSPersistentStoreCoordinator alloc] initWithManagedObjectModel:m] autorelease];
        [c2 addPersistentStoreWithType:NSSQLiteStoreType configuration:nil URL:url options:nil error:nil];
        NSManagedObjectContext *ctx2 = [[[NSManagedObjectContext alloc] initWithConcurrencyType:NSPrivateQueueConcurrencyType] autorelease];
        ctx2.persistentStoreCoordinator = c2;
        [ctx2 performBlockAndWait:^{
            NSArray *todos = [ctx2 executeFetchRequest:fr error:nil];
            Pessoa *a = todos.firstObject, *b = todos.count > 1 ? todos[1] : nil;
            P("releitura: %s classe=%s acordou=%d\n", junta(nomes(todos)).UTF8String, NSStringFromClass([a class]).UTF8String, a.acordou);
            P("tipos: idade=%lld nota=%g ativo=%d nasc=%g foto=%lu chefe=%s\n", a.idade, a.nota, a.ativo,
              a.nascimento.timeIntervalSinceReferenceDate, (unsigned long)a.foto.length, S([b.chefe valueForKey:@"nome"]));
            P("chefe é o mesmo objeto: %d\n", b.chefe == a);
        }];

        /* NSPersistentContainer */
        NSPersistentContainer *pc = [NSPersistentContainer persistentContainerWithName:@"Teste" managedObjectModel:m];
        NSPersistentStoreDescription *d = pc.persistentStoreDescriptions.firstObject;
        P("container: arquivo=%s tipo=%s mig=%d inf=%d timeout=%g vc=%lu\n", d.URL.lastPathComponent.UTF8String, d.type.UTF8String,
          d.shouldMigrateStoreAutomatically, d.shouldInferMappingModelAutomatically, d.timeout, (unsigned long)pc.viewContext.concurrencyType);
        d.URL = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"container.sqlite"]];
        __block int chamou = 0;
        [pc loadPersistentStoresWithCompletionHandler:^(NSPersistentStoreDescription *dd, NSError *e) { chamou++; P("carregou: erro=%s\n", S(e)); }];
        NSManagedObjectContext *bg = [pc newBackgroundContext];
        P("container: chamadas=%d lojas=%lu bg=%lu\n", chamou, (unsigned long)pc.persistentStoreCoordinator.persistentStores.count,
          (unsigned long)bg.concurrencyType);
        [bg release];
        NSPersistentStoreDescription *mem = [NSPersistentStoreDescription persistentStoreDescriptionWithURL:[NSURL fileURLWithPath:@"/dev/null"]];
        mem.type = NSInMemoryStoreType;
        [mem setOption:@YES forKey:NSPersistentHistoryTrackingKey];
        P("descricao: opcoes=%lu historico=%s\n", (unsigned long)mem.options.count, S([mem.options objectForKey:NSPersistentHistoryTrackingKey]));

        /* a classe usada tem de vir do binário do teste, não do Core Data do sistema (que o Foundation pode carregar) */
        fprintf(stderr, "imagem: %s\n", class_getImageName([NSManagedObjectContext class]));
        [[NSNotificationCenter defaultCenter] removeObserver:ouv];
        [ctx release];
        [coord release];
    }
    return 0;
}

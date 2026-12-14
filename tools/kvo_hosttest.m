/* Teste de host do KVO do libSystem (userland/libsystem/kvo.c) com a Foundation do macOS de oráculo.
 *
 * O mesmo programa roda duas vezes: "apple" usa o KVO da Foundation do sistema; "mos" troca, no NSObject, os
 * métodos de KVO pelos do kvo.c (cx_kvo_init, com os cx_* de tools/kvo_hosttest_shims.m) e repete os cenários.
 * As duas saídas têm de ser iguais linha a linha. Só roda no macOS (tools/kvo_hosttest.sh).
 *   ./kvo_hosttest apple|mos */
#import <Foundation/Foundation.h>
#include <string.h>

void cx_kvo_init(Class ob);

static NSString *fmt(id v) {
    if (!v) return @"nil";
    if (v == [NSNull null]) return @"<null>";
    if ([v isKindOfClass:[NSIndexSet class]]) {
        NSMutableArray *a = [NSMutableArray array];
        [v enumerateIndexesUsingBlock:^(NSUInteger i, BOOL *s) { (void)s; [a addObject:@(i).stringValue]; }];
        return [NSString stringWithFormat:@"idx{%@}", [a componentsJoinedByString:@","]];
    }
    if ([v isKindOfClass:[NSSet class]]) {
        NSArray *a = [[[v allObjects] valueForKey:@"description"] sortedArrayUsingSelector:@selector(compare:)];
        return [NSString stringWithFormat:@"set{%@}", [a componentsJoinedByString:@","]];
    }
    if ([v isKindOfClass:[NSArray class]]) {
        NSMutableArray *a = [NSMutableArray array];
        for (id x in v) [a addObject:fmt(x)];
        return [NSString stringWithFormat:@"[%@]", [a componentsJoinedByString:@","]];
    }
    return [v description];
}

@interface Obs : NSObject
@property (copy) NSString *tag;
@end
@implementation Obs
- (void)observeValueForKeyPath:(NSString *)kp ofObject:(id)o change:(NSDictionary *)ch context:(void *)ctx {
    (void)o;
    NSMutableArray *parts = [NSMutableArray array];
    for (NSString *k in [[ch allKeys] sortedArrayUsingSelector:@selector(compare:)])
        [parts addObject:[NSString stringWithFormat:@"%@=%@", k, fmt(ch[k])]];
    printf("  %s %s ctx=%ld {%s}\n", self.tag.UTF8String, kp.UTF8String, (long)ctx, [parts componentsJoinedByString:@" "].UTF8String);
}
@end

@interface Pessoa : NSObject
@property (copy) NSString *nome, *sobrenome, *apelido;
@property (readonly) NSString *nomeCompleto, *resumo;
@property (readonly) NSUInteger qtd;
@property NSInteger idade;
@property double altura;
@property (strong) NSMutableArray *itens;
@property (strong) NSMutableSet *tags;
@end
@implementation Pessoa
- (NSString *)nomeCompleto { return [NSString stringWithFormat:@"%@ %@", self.nome, self.sobrenome]; }
- (NSString *)resumo { return [NSString stringWithFormat:@"%@ (%ld)", self.nomeCompleto, (long)self.idade]; }
+ (NSSet *)keyPathsForValuesAffectingNomeCompleto { return [NSSet setWithObjects:@"nome", @"sobrenome", nil]; }
+ (NSSet *)keyPathsForValuesAffectingResumo { return [NSSet setWithObjects:@"nomeCompleto", @"idade", nil]; }
- (NSUInteger)qtd { return self.itens.count; }
+ (NSSet *)keyPathsForValuesAffectingQtd { return [NSSet setWithObject:@"itens"]; }
+ (BOOL)automaticallyNotifiesObserversOfIdade { return NO; }
+ (BOOL)automaticallyNotifiesObserversForKey:(NSString *)k {
    if ([k isEqualToString:@"apelido"]) return NO;
    return [super automaticallyNotifiesObserversForKey:k];
}
@end

/* chave dependente pelo método genérico, sem o +keyPathsForValuesAffecting<Chave> */
@interface Conta : NSObject
@property NSInteger saldo, limite;
@property (readonly) NSInteger disponivel;
@end
@implementation Conta
- (NSInteger)disponivel { return self.saldo + self.limite; }
+ (NSSet *)keyPathsForValuesAffectingValueForKey:(NSString *)k {
    if ([k isEqualToString:@"disponivel"]) return [NSSet setWithObjects:@"saldo", @"limite", nil];
    return [super keyPathsForValuesAffectingValueForKey:k];
}
@end


/* caminhos de vários níveis: pessoa.endereco.pais.nome */
@interface Pais : NSObject
@property (copy) NSString *nome;
@end
@implementation Pais
@end
@interface Endereco : NSObject
@property (copy) NSString *rua, *cidade;
@property (strong) Pais *pais;
@property (strong) NSMutableArray *linhas;
@end
@implementation Endereco
@end
typedef struct { int a, b, c, d, e, f; } Trio;
@interface Morador : NSObject
@property (strong) Endereco *endereco;
@property (readonly) NSString *cidadeNatal, *paisNatal;
@property NSRange faixa;
@property NSRect quadro;
@property NSPoint ponto;
@property NSSize tamanho;
@property Trio trio;
@property NSInteger valor;
- (void)poeValor:(NSInteger)v;
@end
@implementation Morador
- (void)poeValor:(NSInteger)v { _valor = v; }
- (NSString *)cidadeNatal { return self.endereco.cidade; }
+ (NSSet *)keyPathsForValuesAffectingCidadeNatal { return [NSSet setWithObject:@"endereco.cidade"]; }
- (NSString *)paisNatal { return self.endereco.pais.nome; }
+ (NSSet *)keyPathsForValuesAffectingPaisNatal { return [NSSet setWithObject:@"endereco.pais.nome"]; }
@end
static Endereco *novo_end(NSString *rua, NSString *cid, NSString *pais) {
    Endereco *e = [Endereco new]; e.rua = rua; e.cidade = cid; e.pais = [Pais new]; e.pais.nome = pais;
    e.linhas = [NSMutableArray arrayWithObject:@"l0"];
    return e;
}
static Trio trio(int x) { Trio t = { x, x + 1, x + 2, x + 3, x + 4, x + 5 }; return t; }

/* duas threads com will/did intercalados na mesma chave: a pilha de mudanças é de cada thread */
static dispatch_semaphore_t s1, s2;
static void thread_dois(Morador *m) {
    dispatch_semaphore_wait(s2, DISPATCH_TIME_FOREVER);
    [m willChangeValueForKey:@"valor"];
    [m poeValor:3];
    dispatch_semaphore_signal(s1);
    dispatch_semaphore_wait(s2, DISPATCH_TIME_FOREVER);
    [m didChangeValueForKey:@"valor"];
    dispatch_semaphore_signal(s1);
}

/* proxies de coleção: A = métodos de mutação, B = só o setter, C = só a variável de instância */
@interface Lista : NSObject {
@public
    NSMutableArray *_itensA, *itensC;
    NSMutableSet *_marcasA, *marcasC;
    NSMutableOrderedSet *_ordA;
}
@property (strong) NSArray *itensB;
@property (strong) NSSet *marcasB;
@property (strong) NSOrderedSet *ordB;
@end
@implementation Lista
- (NSArray *)itensA { return _itensA; }
- (void)insertObject:(id)o inItensAAtIndex:(NSUInteger)i { [_itensA insertObject:o atIndex:i]; }
- (void)removeObjectFromItensAAtIndex:(NSUInteger)i { [_itensA removeObjectAtIndex:i]; }
- (void)replaceObjectInItensAAtIndex:(NSUInteger)i withObject:(id)o { [_itensA replaceObjectAtIndex:i withObject:o]; }
- (NSSet *)marcasA { return _marcasA; }
- (void)addMarcasAObject:(id)o { [_marcasA addObject:o]; }
- (void)removeMarcasAObject:(id)o { [_marcasA removeObject:o]; }
- (void)addMarcasA:(NSSet *)s { [_marcasA unionSet:s]; }
- (NSOrderedSet *)ordA { return _ordA; }
- (void)insertOrdA:(NSArray *)a atIndexes:(NSIndexSet *)ix { [_ordA insertObjects:a atIndexes:ix]; }
- (void)removeOrdAAtIndexes:(NSIndexSet *)ix { [_ordA removeObjectsAtIndexes:ix]; }
@end

static void lista_ops(NSMutableArray *pa) {
    [pa addObject:@"a2"];
    [pa insertObject:@"a0" atIndex:0];
    [pa removeObjectAtIndex:1];
    [pa replaceObjectAtIndex:0 withObject:@"r"];
    [pa addObjectsFromArray:@[@"x", @"y"]];
    [pa removeLastObject];
    [pa removeObject:@"r"];
    pa[0] = @"s";
    pa[pa.count] = @"t";
    [pa insertObjects:@[@"m", @"n"] atIndexes:[NSIndexSet indexSetWithIndexesInRange:NSMakeRange(1, 2)]];
    [pa replaceObjectsAtIndexes:[NSIndexSet indexSetWithIndex:0] withObjects:@[@"q"]];
    [pa removeObjectsAtIndexes:[NSIndexSet indexSetWithIndex:2]];
    [pa addObjectsFromArray:@[@"u", @"v", @"u"]];
    [pa removeObjectsInArray:@[@"u"]];
    [pa removeObject:@"zz"];
    [pa removeObjectsInRange:NSMakeRange(1, 2)];
    [pa setArray:@[@"q", @"m", @"x", @"t"]];
    printf("  lido: count=%lu [0]=%s tudo=%s array=%d mutavel=%d\n", (unsigned long)pa.count, [pa[0] description].UTF8String,
           fmt([pa copy]).UTF8String, [pa isKindOfClass:[NSArray class]], [pa isKindOfClass:[NSMutableArray class]]);
    [pa removeAllObjects];
}
static void conj_ops(NSMutableSet *ps) {
    [ps addObject:@"a"];
    [ps addObject:@"a"];
    [ps addObjectsFromArray:@[@"b", @"c"]];
    [ps removeObject:@"b"];
    [ps unionSet:[NSSet setWithObjects:@"c", @"d", nil]];
    [ps minusSet:[NSSet setWithObjects:@"a", @"z", nil]];
    [ps addObject:@"e"];
    [ps intersectSet:[NSSet setWithObjects:@"c", @"e", @"f", nil]];
    [ps setSet:[NSSet setWithObjects:@"e", @"g", nil]];
    printf("  lido: count=%lu membro=%s tudo=%s set=%d\n", (unsigned long)ps.count, [[ps member:@"g"] description].UTF8String,
           fmt([ps copy]).UTF8String, [ps isKindOfClass:[NSSet class]]);
    [ps removeAllObjects];
}
static void ord_ops(NSMutableOrderedSet *po) {
    [po addObject:@"a"];
    [po addObject:@"a"];
    [po insertObject:@"b" atIndex:0];
    [po addObjectsFromArray:@[@"b", @"c", @"d"]];
    [po removeObjectAtIndex:1];
    [po replaceObjectAtIndex:0 withObject:@"z"];
    [po removeObject:@"d"];
    printf("  lido: count=%lu [0]=%s tudo=%s oset=%d\n", (unsigned long)po.count, [[po objectAtIndex:0] description].UTF8String,
           fmt([[po copy] array]).UTF8String, [po isKindOfClass:[NSOrderedSet class]]);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc > 1 && !strcmp(argv[1], "mos")) cx_kvo_init([NSObject class]);
        Obs *a = [Obs new]; a.tag = @"A";
        Obs *b = [Obs new]; b.tag = @"B";
        Pessoa *p = [Pessoa new];
        p.nome = @"Ana"; p.sobrenome = @"Lima"; p.idade = 30;
        p.itens = [NSMutableArray arrayWithObjects:@"x", @"y", nil];
        p.tags = [NSMutableSet setWithObject:@"b"];

        printf("1 setter simples, New|Old|Prior\n");
        [p addObserver:a forKeyPath:@"nome" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld | NSKeyValueObservingOptionPrior context:(void *)1];
        p.nome = @"Bia";
        p.nome = @"Bia";
        p.nome = nil;
        p.nome = @"Ana";
        [p removeObserver:a forKeyPath:@"nome"];
        p.nome = @"Cris";
        p.nome = @"Ana";

        printf("2 Initial\n");
        [p addObserver:a forKeyPath:@"nome" options:NSKeyValueObservingOptionInitial | NSKeyValueObservingOptionNew context:0];
        [p addObserver:b forKeyPath:@"sobrenome" options:NSKeyValueObservingOptionInitial context:0];
        [p removeObserver:a forKeyPath:@"nome"];
        [p removeObserver:b forKeyPath:@"sobrenome"];

        printf("3 chave dependente (keyPathsForValuesAffectingNomeCompleto)\n");
        [p addObserver:a forKeyPath:@"nomeCompleto" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        p.sobrenome = @"Souza";
        p.nome = @"Duda";
        [p willChangeValueForKey:@"nome"]; [p didChangeValueForKey:@"nome"];
        [p removeObserver:a forKeyPath:@"nomeCompleto"];
        p.nome = @"Ana";

        printf("4 dependente com Prior\n");
        [p addObserver:a forKeyPath:@"nomeCompleto" options:NSKeyValueObservingOptionPrior | NSKeyValueObservingOptionOld context:0];
        p.sobrenome = @"Lima";
        [p removeObserver:a forKeyPath:@"nomeCompleto"];

        printf("5 dependente transitivo (resumo <- nomeCompleto <- nome)\n");
        [p addObserver:b forKeyPath:@"resumo" options:NSKeyValueObservingOptionNew context:0];
        p.nome = @"Eva";

        printf("6 automaticallyNotifiesObserversOfIdade = NO\n");
        [p addObserver:a forKeyPath:@"idade" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        p.idade = 31;
        [p willChangeValueForKey:@"idade"]; p.idade = 32; [p didChangeValueForKey:@"idade"];
        [p removeObserver:a forKeyPath:@"idade"];
        [p removeObserver:b forKeyPath:@"resumo"];

        printf("7 automaticallyNotifiesObserversForKey: NO para apelido\n");
        [p addObserver:a forKeyPath:@"apelido" options:NSKeyValueObservingOptionNew context:0];
        p.apelido = @"Nina";
        [p willChangeValueForKey:@"apelido"]; p.apelido = @"Lia"; [p didChangeValueForKey:@"apelido"];
        [p removeObserver:a forKeyPath:@"apelido"];
        printf("  auto(nome)=%d auto(idade)=%d auto(apelido)=%d\n", [Pessoa automaticallyNotifiesObserversForKey:@"nome"],
               [Pessoa automaticallyNotifiesObserversForKey:@"idade"], [Pessoa automaticallyNotifiesObserversForKey:@"apelido"]);
        printf("  affecting(nomeCompleto)=%s affecting(nome)=%s\n", fmt([Pessoa keyPathsForValuesAffectingValueForKey:@"nomeCompleto"]).UTF8String,
               fmt([Pessoa keyPathsForValuesAffectingValueForKey:@"nome"]).UTF8String);

        printf("8 setter double\n");
        [p addObserver:a forKeyPath:@"altura" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        p.altura = 1.5;
        p.altura = 1.75;
        [p removeObserver:a forKeyPath:@"altura"];

        printf("9 willChange:valuesAtIndexes:forKey:\n");
        [p addObserver:a forKeyPath:@"itens" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld | NSKeyValueObservingOptionPrior context:0];
        [p addObserver:b forKeyPath:@"itens" options:0 context:0];
        NSIndexSet *ix = [NSIndexSet indexSetWithIndexesInRange:NSMakeRange(1, 2)];
        [p willChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"itens"];
        [p.itens insertObjects:@[@"i1", @"i2"] atIndexes:ix];
        [p didChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"itens"];
        ix = [NSIndexSet indexSetWithIndex:0];
        [p willChange:NSKeyValueChangeRemoval valuesAtIndexes:ix forKey:@"itens"];
        [p.itens removeObjectsAtIndexes:ix];
        [p didChange:NSKeyValueChangeRemoval valuesAtIndexes:ix forKey:@"itens"];
        ix = [NSIndexSet indexSetWithIndex:1];
        [p willChange:NSKeyValueChangeReplacement valuesAtIndexes:ix forKey:@"itens"];
        [p.itens replaceObjectsAtIndexes:ix withObjects:@[@"r"]];
        [p didChange:NSKeyValueChangeReplacement valuesAtIndexes:ix forKey:@"itens"];
        p.itens = [NSMutableArray arrayWithObject:@"z"];
        [p removeObserver:b forKeyPath:@"itens"];

        printf("10 índices numa chave dependente\n");
        [p addObserver:b forKeyPath:@"qtd" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        ix = [NSIndexSet indexSetWithIndex:1];
        [p willChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"itens"];
        [p.itens addObject:@"w"];
        [p didChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"itens"];
        [p removeObserver:b forKeyPath:@"qtd"];
        [p removeObserver:a forKeyPath:@"itens"];

        printf("11 willChangeValueForKey:withSetMutation:usingObjects:\n");
        [p addObserver:a forKeyPath:@"tags" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        [p addObserver:b forKeyPath:@"tags" options:NSKeyValueObservingOptionPrior | NSKeyValueObservingOptionOld context:0];
        NSSet *s = [NSSet setWithObjects:@"a", @"b", nil];
        [p willChangeValueForKey:@"tags" withSetMutation:NSKeyValueUnionSetMutation usingObjects:s];
        [p.tags unionSet:s];
        [p didChangeValueForKey:@"tags" withSetMutation:NSKeyValueUnionSetMutation usingObjects:s];
        s = [NSSet setWithObjects:@"b", @"c", nil];
        [p willChangeValueForKey:@"tags" withSetMutation:NSKeyValueMinusSetMutation usingObjects:s];
        [p.tags minusSet:s];
        [p didChangeValueForKey:@"tags" withSetMutation:NSKeyValueMinusSetMutation usingObjects:s];
        [p.tags addObjectsFromArray:@[@"d", @"e"]];
        s = [NSSet setWithObjects:@"a", @"e", @"f", nil];
        [p willChangeValueForKey:@"tags" withSetMutation:NSKeyValueIntersectSetMutation usingObjects:s];
        [p.tags intersectSet:s];
        [p didChangeValueForKey:@"tags" withSetMutation:NSKeyValueIntersectSetMutation usingObjects:s];
        s = [NSSet setWithObjects:@"e", @"g", nil];
        [p willChangeValueForKey:@"tags" withSetMutation:NSKeyValueSetSetMutation usingObjects:s];
        [p.tags setSet:s];
        [p didChangeValueForKey:@"tags" withSetMutation:NSKeyValueSetSetMutation usingObjects:s];
        [p removeObserver:a forKeyPath:@"tags"];
        [p removeObserver:b forKeyPath:@"tags"];

        printf("12 keyPathsForValuesAffectingValueForKey: sobrescrito\n");
        Conta *c = [Conta new];
        [c addObserver:a forKeyPath:@"disponivel" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)7];
        c.saldo = 10;
        c.limite = 5;
        [c removeObserver:a forKeyPath:@"disponivel"];
        c.saldo = 1;

        printf("13 dois observadores, um contexto cada\n");
        [p addObserver:a forKeyPath:@"sobrenome" options:NSKeyValueObservingOptionNew context:(void *)1];
        [p addObserver:a forKeyPath:@"sobrenome" options:NSKeyValueObservingOptionOld context:(void *)2];
        p.sobrenome = @"Reis";
        [p removeObserver:a forKeyPath:@"sobrenome" context:(void *)1];
        p.sobrenome = @"Melo";
        [p removeObserver:a forKeyPath:@"sobrenome" context:(void *)2];
        printf("14 ordem com dois Prior e um dependente\n");
        [p addObserver:a forKeyPath:@"nome" options:NSKeyValueObservingOptionPrior context:(void *)1];
        [p addObserver:b forKeyPath:@"nomeCompleto" options:NSKeyValueObservingOptionPrior context:(void *)2];
        [p addObserver:b forKeyPath:@"nome" options:NSKeyValueObservingOptionPrior | NSKeyValueObservingOptionNew context:(void *)3];
        p.nome = @"Gil";
        [p removeObserver:a forKeyPath:@"nome"];
        [p removeObserver:b forKeyPath:@"nome"];
        [p removeObserver:b forKeyPath:@"nomeCompleto"];
        printf("15 removeObserver:forKeyPath: sem contexto tira só o mais recente\n");
        [p addObserver:a forKeyPath:@"apelido" options:0 context:(void *)1];
        [p addObserver:a forKeyPath:@"apelido" options:0 context:(void *)2];
        [p removeObserver:a forKeyPath:@"apelido"];
        [p willChangeValueForKey:@"apelido"]; [p didChangeValueForKey:@"apelido"];
        [p removeObserver:a forKeyPath:@"apelido"];
        [p willChangeValueForKey:@"apelido"]; [p didChangeValueForKey:@"apelido"];
        printf("16 caminho de dois e de três níveis\n");
        Morador *m = [Morador new];
        m.endereco = novo_end(@"R1", @"C1", @"P1");
        [m addObserver:a forKeyPath:@"endereco.rua" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld | NSKeyValueObservingOptionPrior context:(void *)1];
        [m addObserver:b forKeyPath:@"endereco.pais.nome" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)2];
        m.endereco.rua = @"R2";
        m.endereco.pais.nome = @"P2";
        Endereco *velho = m.endereco;
        m.endereco = novo_end(@"R3", @"C3", @"P3");
        velho.rua = @"Rv"; velho.pais.nome = @"Pv";
        m.endereco.rua = @"R4";
        Pais *pv = m.endereco.pais;
        m.endereco.pais = [Pais new];
        pv.nome = @"Px";
        m.endereco.pais.nome = @"P5";
        m.endereco = nil;
        velho.rua = @"Rw";
        m.endereco = velho;
        velho.pais.nome = @"P6";
        [m.endereco willChangeValueForKey:@"rua"]; [m.endereco didChangeValueForKey:@"rua"];
        [m removeObserver:a forKeyPath:@"endereco.rua"];
        velho.rua = @"R7";
        velho.pais.nome = @"P7";
        [m removeObserver:b forKeyPath:@"endereco.pais.nome" context:(void *)2];
        velho.pais.nome = @"P8";

        printf("17 índices no fim de um caminho\n");
        [m addObserver:a forKeyPath:@"endereco.linhas" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        ix = [NSIndexSet indexSetWithIndex:1];
        [m.endereco willChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"linhas"];
        [m.endereco.linhas addObject:@"l1"];
        [m.endereco didChange:NSKeyValueChangeInsertion valuesAtIndexes:ix forKey:@"linhas"];
        [m removeObserver:a forKeyPath:@"endereco.linhas"];

        printf("18 keyPathsForValuesAffecting com caminho de vários níveis\n");
        [m addObserver:a forKeyPath:@"cidadeNatal" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        [m addObserver:b forKeyPath:@"paisNatal" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld | NSKeyValueObservingOptionPrior context:0];
        m.endereco.cidade = @"C8";
        m.endereco.pais.nome = @"P9";
        velho = m.endereco;
        m.endereco = novo_end(@"R9", @"C9", @"P10");
        velho.cidade = @"Cv"; velho.pais.nome = @"Pv";
        m.endereco.cidade = @"C10";
        m.endereco.pais = [Pais new];
        m.endereco.pais.nome = @"P11";
        [m removeObserver:a forKeyPath:@"cidadeNatal"];
        [m removeObserver:b forKeyPath:@"paisNatal"];
        m.endereco.cidade = @"C11";

        printf("19 setter com struct\n");
        [m addObserver:a forKeyPath:@"faixa" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        [m addObserver:a forKeyPath:@"quadro" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        [m addObserver:a forKeyPath:@"ponto" options:NSKeyValueObservingOptionNew context:0];
        [m addObserver:a forKeyPath:@"tamanho" options:NSKeyValueObservingOptionNew context:0];
        [m addObserver:a forKeyPath:@"trio" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        m.faixa = NSMakeRange(3, 4);
        m.quadro = NSMakeRect(1, 2, 3, 4);
        m.quadro = NSMakeRect(5.5, 6, 7, 8.25);
        m.ponto = NSMakePoint(9, 10);
        m.tamanho = NSMakeSize(11, 12);
        m.trio = trio(1);
        m.trio = trio(7);
        printf("  lidos: faixa=%s quadro=%s ponto=%s tamanho=%s trio=%d,%d,%d,%d,%d,%d\n", NSStringFromRange(m.faixa).UTF8String,
               NSStringFromRect(m.quadro).UTF8String, NSStringFromPoint(m.ponto).UTF8String, NSStringFromSize(m.tamanho).UTF8String,
               m.trio.a, m.trio.b, m.trio.c, m.trio.d, m.trio.e, m.trio.f);
        [m removeObserver:a forKeyPath:@"faixa"];
        [m removeObserver:a forKeyPath:@"quadro"];
        [m removeObserver:a forKeyPath:@"ponto"];
        [m removeObserver:a forKeyPath:@"tamanho"];
        [m removeObserver:a forKeyPath:@"trio"];
        m.faixa = NSMakeRange(0, 1);

        printf("20 pilha de mudanças por thread\n");
        m.valor = 1;
        [m addObserver:a forKeyPath:@"valor" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        s1 = dispatch_semaphore_create(0); s2 = dispatch_semaphore_create(0);
        NSThread *t = [[NSThread alloc] initWithBlock:^{ thread_dois(m); }];
        [t start];
        [m willChangeValueForKey:@"valor"];
        [m poeValor:2];
        dispatch_semaphore_signal(s2);
        dispatch_semaphore_wait(s1, DISPATCH_TIME_FOREVER);
        [m didChangeValueForKey:@"valor"];
        dispatch_semaphore_signal(s2);
        dispatch_semaphore_wait(s1, DISPATCH_TIME_FOREVER);
        [m removeObserver:a forKeyPath:@"valor"];
        printf("21 mutableArrayValueForKey: com métodos de mutação\n");
        Lista *l = [Lista new];
        l->_itensA = [NSMutableArray arrayWithObject:@"a1"];
        l.itensB = @[@"a1"];
        l->itensC = [NSMutableArray arrayWithObject:@"a1"];
        l->_marcasA = [NSMutableSet set]; l.marcasB = [NSSet set]; l->marcasC = [NSMutableSet set];
        l->_ordA = [NSMutableOrderedSet orderedSet]; l.ordB = [NSOrderedSet orderedSet];
        [l addObserver:a forKeyPath:@"itensA" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld | NSKeyValueObservingOptionPrior context:0];
        lista_ops([l mutableArrayValueForKey:@"itensA"]);
        [l insertObject:@"d" inItensAAtIndex:0];
        [l removeObserver:a forKeyPath:@"itensA"];
        printf("22 mutableArrayValueForKey: só com o setter\n");
        [l addObserver:a forKeyPath:@"itensB" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        lista_ops([l mutableArrayValueForKey:@"itensB"]);
        [l removeObserver:a forKeyPath:@"itensB"];
        printf("23 mutableArrayValueForKey: só com a variável\n");
        [l addObserver:a forKeyPath:@"itensC" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        lista_ops([l mutableArrayValueForKey:@"itensC"]);
        [l removeObserver:a forKeyPath:@"itensC"];
        printf("24 mutableSetValueForKey: (métodos, setter, variável)\n");
        [l addObserver:a forKeyPath:@"marcasA" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)1];
        [l addObserver:a forKeyPath:@"marcasB" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)2];
        [l addObserver:a forKeyPath:@"marcasC" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)3];
        conj_ops([l mutableSetValueForKey:@"marcasA"]);
        [l addMarcasAObject:@"k"];
        [l removeMarcasAObject:@"k"];
        conj_ops([l mutableSetValueForKey:@"marcasB"]);
        conj_ops([l mutableSetValueForKey:@"marcasC"]);
        [l removeObserver:a forKeyPath:@"marcasA"];
        [l removeObserver:a forKeyPath:@"marcasB"];
        [l removeObserver:a forKeyPath:@"marcasC"];
        printf("25 mutableOrderedSetValueForKey: (métodos, setter)\n");
        [l addObserver:a forKeyPath:@"ordA" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)1];
        [l addObserver:a forKeyPath:@"ordB" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:(void *)2];
        ord_ops([l mutableOrderedSetValueForKey:@"ordA"]);
        ord_ops([l mutableOrderedSetValueForKey:@"ordB"]);
        [l removeObserver:a forKeyPath:@"ordA"];
        [l removeObserver:a forKeyPath:@"ordB"];
        printf("26 mutableArrayValueForKeyPath: num caminho observado\n");
        m.endereco = novo_end(@"R", @"C", @"P");
        [m addObserver:b forKeyPath:@"endereco.linhas" options:NSKeyValueObservingOptionNew | NSKeyValueObservingOptionOld context:0];
        [[m mutableArrayValueForKeyPath:@"endereco.linhas"] addObject:@"l9"];
        [m removeObserver:b forKeyPath:@"endereco.linhas"];
        printf("  lido: %s\n", fmt(m.endereco.linhas).UTF8String);
        printf("fim\n");
    }
    return 0;
}

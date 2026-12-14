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
        printf("fim\n");
    }
    return 0;
}

/* Oráculo do teste de NSPredicate/NSExpression/KVC de coleção (tools/fdn_pred_hosttest.sh): roda os casos de
 * tools/fdn_pred_casos.txt na Foundation do macOS e imprime uma linha por caso, no mesmo formato que o
 * tools/fdn_pred_test.c imprime com o núcleo do mOS (fdn_pred_core.c + fdn_kvc_core.c).
 *   clang -fobjc-arc -framework Foundation tools/fdn_pred_oraculo.m -o oraculo && ./oraculo tools/fdn_pred_casos.txt
 * Linhas dos casos (campos separados por " ¦ "):
 *   O <json>              objeto atual (JSON; {"$set":[...]}, {"$oset":[...]} e {"$date":s} viram NSSet, NSOrderedSet, NSDate)
 *   V <json>              variáveis de substituição dos próximos P ({} limpa)
 *   P <formato> [<args>]  NSPredicate: predicateFormat e o resultado no objeto atual
 *   S <formato> [<args>]  NSPredicate com as variáveis substituídas (predicateWithSubstitutionVariables:)
 *   E <formato> [<args>]  NSExpression: description e o valor no objeto atual
 *   K <caminho>           valueForKeyPath: no objeto atual
 *   U <caminho>           o mesmo, com o array do resultado em ordem (a ordem de @distinctUnionOf... é a do hash)
 *   F <formato> [<args>]  filteredArrayUsingPredicate: no objeto atual (um array)
 *   # comentário */
#import <Foundation/Foundation.h>

static id conv(id j) {
    if ([j isKindOfClass:[NSDictionary class]]) {
        NSDictionary *d = j;
        if (d.count == 1 && d[@"$set"]) { NSMutableSet *s = [NSMutableSet set]; for (id x in d[@"$set"]) [s addObject:conv(x)]; return s; }
        if (d.count == 1 && d[@"$oset"]) { NSMutableOrderedSet *s = [NSMutableOrderedSet orderedSet]; for (id x in d[@"$oset"]) [s addObject:conv(x)]; return s; }
        if (d.count == 1 && d[@"$date"]) return [NSDate dateWithTimeIntervalSince1970:[d[@"$date"] doubleValue]];
        NSMutableDictionary *m = [NSMutableDictionary dictionary];
        for (id k in d) m[k] = conv(d[k]);
        return m;
    }
    if ([j isKindOfClass:[NSArray class]]) { NSMutableArray *a = [NSMutableArray array]; for (id x in j) [a addObject:conv(x)]; return a; }
    return j;
}
static id parse(NSString *s) {
    if (!s.length) return nil;
    NSError *e = nil;
    id j = [NSJSONSerialization JSONObjectWithData:[s dataUsingEncoding:NSUTF8StringEncoding] options:NSJSONReadingFragmentsAllowed error:&e];
    if (!j) { fprintf(stderr, "JSON inválido: %s\n", s.UTF8String); exit(2); }
    return conv(j);
}
static NSString *num(NSNumber *n) {
    if ([n isKindOfClass:[NSDecimalNumber class]]) return [@"D:" stringByAppendingString:n.description];
    if (n == (id)kCFBooleanTrue) return @"true";
    if (n == (id)kCFBooleanFalse) return @"false";
    double d = n.doubleValue;
    if (d == (double)(long long)d && fabs(d) < 1e18) return [NSString stringWithFormat:@"%lld", (long long)d];
    char b[64]; snprintf(b, sizeof b, "%.15g", d);
    if (strtod(b, 0) != d) snprintf(b, sizeof b, "%.17g", d);
    return @(b);
}
static NSString *canon(id v) {
    if (!v) return @"nil";
    if (v == [NSNull null]) return @"null";
    if ([v isKindOfClass:[NSString class]]) {
        NSMutableString *m = [NSMutableString stringWithString:@"\""];
        [m appendString:[[v stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"] stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""]];
        [m appendString:@"\""];
        return m;
    }
    if ([v isKindOfClass:[NSNumber class]]) return num(v);
    if ([v isKindOfClass:[NSDate class]]) return [NSString stringWithFormat:@"date:%@", num(@([v timeIntervalSince1970]))];
    if ([v isKindOfClass:[NSArray class]] || [v isKindOfClass:[NSOrderedSet class]]) {
        NSMutableArray *p = [NSMutableArray array];
        for (id x in v) [p addObject:canon(x)];
        return [NSString stringWithFormat:@"%@[%@]", [v isKindOfClass:[NSOrderedSet class]] ? @"oset" : @"", [p componentsJoinedByString:@", "]];
    }
    if ([v isKindOfClass:[NSSet class]]) {
        NSMutableArray *p = [NSMutableArray array];
        for (id x in v) [p addObject:canon(x)];
        [p sortUsingSelector:@selector(compare:)];
        return [NSString stringWithFormat:@"set[%@]", [p componentsJoinedByString:@", "]];
    }
    if ([v isKindOfClass:[NSDictionary class]]) {
        NSMutableArray *p = [NSMutableArray array];
        for (id k in [[v allKeys] sortedArrayUsingSelector:@selector(compare:)]) [p addObject:[NSString stringWithFormat:@"%@: %@", canon(k), canon(v[k])]];
        return [NSString stringWithFormat:@"{%@}", [p componentsJoinedByString:@", "]];
    }
    return [NSString stringWithFormat:@"<%@>", NSStringFromClass([v class])];
}
static NSString *exc(NSException *e) { return [NSString stringWithFormat:@"EXC %@", e.name]; }

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 2) { fprintf(stderr, "uso: oraculo casos.txt\n"); return 2; }
        NSString *all = [NSString stringWithContentsOfFile:@(argv[1]) encoding:NSUTF8StringEncoding error:nil];
        id obj = nil;
        NSDictionary *vars = @{};
        for (NSString *line in [all componentsSeparatedByString:@"\n"]) {
            if (!line.length || [line hasPrefix:@"#"]) continue;
            NSArray *f = [line componentsSeparatedByString:@" ¦ "];
            NSString *k = f[0], *a = f.count > 1 ? f[1] : @"";
            NSArray *args = f.count > 2 ? parse(f[2]) : @[];
            NSString *out;
            @try {
                if ([k isEqual:@"O"]) { obj = parse(a); continue; }
                if ([k isEqual:@"V"]) { vars = parse(a); continue; }
                if ([k isEqual:@"P"] || [k isEqual:@"S"] || [k isEqual:@"F"]) {
                    NSPredicate *p = [NSPredicate predicateWithFormat:a argumentArray:args];
                    if ([k isEqual:@"S"]) p = [p predicateWithSubstitutionVariables:vars];
                    NSString *r;
                    @try {
                        if ([k isEqual:@"F"]) r = canon([obj filteredArrayUsingPredicate:p]);
                        else r = [p evaluateWithObject:obj substitutionVariables:vars] ? @"YES" : @"NO";
                    } @catch (NSException *e) { r = exc(e); }
                    out = [NSString stringWithFormat:@"%@ | %@", p.predicateFormat, r];
                } else if ([k isEqual:@"E"]) {
                    NSExpression *e = [NSExpression expressionWithFormat:a argumentArray:args];
                    NSString *r;
                    @try { r = canon([e expressionValueWithObject:obj context:[vars mutableCopy]]); } @catch (NSException *x) { r = exc(x); }
                    out = [NSString stringWithFormat:@"%@ (%lu) | %@", e.description, (unsigned long)e.expressionType, r];
                } else if ([k isEqual:@"K"]) {
                    out = canon([obj valueForKeyPath:a]);
                } else if ([k isEqual:@"U"]) {
                    id r = [obj valueForKeyPath:a];
                    if ([r isKindOfClass:[NSArray class]]) {
                        NSMutableArray *p = [NSMutableArray array];
                        for (id x in r) [p addObject:canon(x)];
                        [p sortUsingSelector:@selector(compare:)];
                        out = [NSString stringWithFormat:@"[%@]", [p componentsJoinedByString:@", "]];
                    } else out = canon(r);
                } else continue;
            } @catch (NSException *e) { out = exc(e); }
            printf("%s ¦ %s ¦ %s\n", k.UTF8String, a.UTF8String, out.UTF8String);
        }
    }
    return 0;
}

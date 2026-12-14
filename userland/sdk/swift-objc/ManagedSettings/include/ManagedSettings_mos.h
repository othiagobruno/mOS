/*
 * mOS — a parte ObjC que o overlay Swift do ManagedSettings (../*.swift) usa e que o Foundation.h do SDK do mOS não
 * declara: o NSUserDefaults do libSystem (userland/libsystem/foundation.c), onde os ajustes de cada
 * ManagedSettingsStore ficam guardados. O overlay usa a classe pelo nome ObjC (só internamente, fora da API pública).
 * Só o overlay lê este cabeçalho; declara só o que ele usa.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface NSUserDefaults : NSObject
- (nullable instancetype)initWithSuiteName:(nullable NSString *)suitename;
- (nullable id)objectForKey:(NSString *)defaultName;
- (void)setObject:(nullable id)value forKey:(NSString *)defaultName;
- (void)removeObjectForKey:(NSString *)defaultName;
- (nullable NSData *)dataForKey:(NSString *)defaultName;
- (BOOL)synchronize;
@end

NS_ASSUME_NONNULL_END

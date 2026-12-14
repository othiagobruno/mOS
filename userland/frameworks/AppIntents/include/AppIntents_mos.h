/* mOS — AppIntents não tem parte em C/ObjC; este cabeçalho existe para o módulo clang de mesmo nome e para as classes
 * ObjC que a interface Swift do AppIntents cita (as chaves do Spotlight das @Property e o lugar dos @Parameter). Só a
 * declaração, para os nomes mangled serem os da Apple (__C.CSSearchableItemAttributeSet...): as classes vêm do
 * libSystem (corespotlight_classes.c, wa_small_fw.c). */
#pragma once
#import <objc/NSObject.h>

@interface CSSearchableItemAttributeSet : NSObject
@end

@interface CSCustomAttributeKey : NSObject
@end

@interface CLPlacemark : NSObject
@end

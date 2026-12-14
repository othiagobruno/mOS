/* mOS — o AppIntentsTypeSupport da Apple é só Swift; este cabeçalho existe para o módulo clang de mesmo nome e para a
 * classe ObjC que a interface Swift cita (CLPlacemark, do libSystem.mos). Só a declaração, para o nome mangled ser o da
 * Apple (So11CLPlacemarkC). O AppIntents_mos.h declara a mesma classe: quando o AppIntents passar a reexportar este
 * módulo, aquele cabeçalho deve trocar a declaração por @import AppIntentsTypeSupport. */
#pragma once
#import <objc/NSObject.h>

@interface CLPlacemark : NSObject
@end

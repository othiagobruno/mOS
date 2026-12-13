// mOS: funções C que o libswiftCore do macOS exporta e o fonte aberto do Swift 6.4.2 não traz.
// Compilado na etapa "runtime C++" do tools/build-libswift-real.sh e ligado no libswiftCore.dylib.
#include <stdint.h>

typedef const void *CFStringRef;
typedef const void *CFAllocatorRef;
typedef long CFIndex;
typedef uint32_t CFStringEncoding;
extern CFStringRef CFStringCreateWithBytes(CFAllocatorRef, const uint8_t *, CFIndex, CFStringEncoding, unsigned char);

#define MOS_kCFStringEncodingASCII 0x0600

// Stdlibs antigas (Swift 5.0 a 5.2) criavam por aqui o NSString pequeno (tagged pointer) de uma String ASCII.
// O CFString devolvido é o mesmo valor: o CoreFoundation decide se ele cabe num tagged pointer.
__attribute__((visibility("default")))
CFStringRef _swift_stdlib_CFStringCreateTaggedPointerString(const uint8_t *bytes, CFIndex len) {
    return CFStringCreateWithBytes((CFAllocatorRef)0, bytes, len, MOS_kCFStringEncodingASCII, 0);
}

/* mOS — oráculo do tools/secrestest.c: o SecStaticCodeCheckValidity do macOS, numa unidade separada para os tipos
 * do Security.framework não cruzarem com os do kernel. */
#include <Security/Security.h>
#include <string.h>

int oraculo(const char *path, unsigned flags) {
    CFURLRef u = CFURLCreateFromFileSystemRepresentation(0, (const UInt8 *)path, (CFIndex)strlen(path), 1);
    SecStaticCodeRef s = 0;
    OSStatus r = SecStaticCodeCreateWithPath(u, 0, &s);
    if (!r) r = SecStaticCodeCheckValidity(s, flags, 0);
    if (s) CFRelease(s);
    CFRelease(u);
    return (int)r;
}

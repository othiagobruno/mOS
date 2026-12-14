/* Só para tools/kvo_hosttest.sh: os cx_* que o kvo.c usa, feitos sobre o runtime e a Foundation do macOS. */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
id cx_str(const char *s) { return s ? [NSString stringWithUTF8String:s] : nil; }
const char *cx_cstr(id o) { return [o isKindOfClass:[NSString class]] ? [(NSString *)o UTF8String] : 0; }
id cx_num_i(long long v) { return @(v); }
id cx_num_bool(signed char b) { return @((BOOL)b); }
Class cx_class_named(const char *n) { return objc_getClass(n); }
/* troca o método do NSObject (o KVO da Foundation fica de fora), com o tipo do método que já existia */
static void put_method(Class c, const char *s, void *imp) {
    SEL sel = sel_registerName(s);
    Method m = class_getInstanceMethod(c, sel);
    const char *t = m ? method_getTypeEncoding(m) : "v@:";
    class_replaceMethod(c, sel, (IMP)imp, t);
}
void cx_add_method(Class c, const char *s, void *imp) { put_method(c, s, imp); }
void cx_add_cmethod(Class c, const char *s, void *imp) { put_method(object_getClass(c), s, imp); }

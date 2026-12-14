/* Host (macOS): o accelerate_linearalgebra.c pede a classe pelo cx_class_named do libSystem; aqui é a do libobjc. */
#include <objc/runtime.h>
void *cx_class_named(const char *name) { return (void *)objc_getClass(name); }

/*
 * mOS libSystem — AppKit: _NSThemeWidget, a classe dos botões da barra de título (fechar, minimizar, zoom).
 *
 * No AppKit é uma subclasse privada de NSButton, e os botões de -standardWindowButton: são instâncias das
 * subclasses dela. Os apps importam a classe para isKindOfClass:, para subclassificar ou para trocar métodos dela.
 * No mOS a moldura da janela (botões incluídos) é desenhada pelo window server do kernel, e -standardWindowButton:
 * devolve nil (nsurl.c). A classe existe com a superclasse certa e o comportamento de NSButton, mais o que um botão
 * de moldura tem de diferente: sem borda, aceita o primeiro clique sem ativar a janela e não recebe o foco do teclado.
 */
#include "foundation.h"

cx_class_t NSThemeWidget_c __asm__("OBJC_CLASS_$__NSThemeWidget");
cx_class_t NSThemeWidget_m __asm__("OBJC_METACLASS_$__NSThemeWidget");

static BOOL tw_yes(id self, SEL c, id ev) { (void)self; (void)c; (void)ev; return YES; }
static BOOL tw_no(id self, SEL c) { (void)self; (void)c; return NO; }

void cx_theme_widget_init(void) {
    if (cx_class_named("_NSThemeWidget")) return;
    cx_class_t *button = cx_class_named("NSButton");
    if (!button) button = cx_class_named("NSControl");
    if (!button) button = cx_class_named("NSView");
    if (!button) return;
    cx_define_class(&NSThemeWidget_c, &NSThemeWidget_m, "_NSThemeWidget", button, 0);
    cx_add_method(&NSThemeWidget_c, "isBordered", (void *)tw_no);
    cx_add_method(&NSThemeWidget_c, "acceptsFirstMouse:", (void *)tw_yes);
    cx_add_method(&NSThemeWidget_c, "acceptsFirstResponder", (void *)tw_no);
    cx_add_method(&NSThemeWidget_c, "canBecomeKeyView", (void *)tw_no);
}

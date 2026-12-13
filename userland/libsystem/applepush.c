/*
 * mOS libSystem — ApplePushService.framework (privado): os nomes de ambiente do APNs que o app passa a
 * -[APSConnection initWithEnvironmentName:...]. A conexão (APSConnection, classes_corpus.c) é fachada: o mOS não fala
 * com o serviço de push da Apple, então nenhum token chega e nenhuma mensagem é entregue.
 */
#include "foundation.h"

extern cx_class_t NSConstantString_aps __asm__("__CFConstantStringClassReference");
#define KS(sym, val) static nsstr_t sym##_o = { &NSConstantString_aps, 0, (char *)val, sizeof(val) - 1 }; id sym = (id)&sym##_o;
KS(APSEnvironmentProduction, "production")
KS(APSEnvironmentDevelopment, "development")

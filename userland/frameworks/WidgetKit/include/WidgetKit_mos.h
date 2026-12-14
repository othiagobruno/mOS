/*
 * mOS — a parte C/ObjC que o overlay Swift do WidgetKit (../*.swift) usa. Só o overlay Swift lê este cabeçalho.
 *
 * INIntent: a classe do Intents com o nome do SDK, para os nomes mangled saírem iguais (So8INIntentC, em
 * IntentConfiguration, IntentTimelineProvider, IntentRecommendation e WidgetInfo.configuration). A classe é a do
 * libSystem (intents_*.c); o overlay só guarda e repassa instâncias.
 *
 * _mos_wk_esperar: o ponto de entrada de uma extensão de widget (Widget.main, WidgetBundle.main, ControlWidget.main)
 * não volta: no macOS a extensão fica esperando o chronod pedir as linhas do tempo. Aqui a thread principal vira o
 * laço da fila principal do libdispatch (dispatch_main, userland/libsystem/dispatch.c). A declaração do dispatch_main
 * fica dentro da função para o Swift não ver um segundo dispatch_main ao lado do módulo Dispatch.
 */
#pragma once
#import <objc/NSObject.h>

@interface INIntent : NSObject
@end

static inline __attribute__((noreturn)) void _mos_wk_esperar(void) {
    extern void dispatch_main(void) __attribute__((noreturn));
    dispatch_main();
}

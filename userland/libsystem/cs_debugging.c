/*
 * mOS libSystem — DebugLib do CarbonCore (CoreServices/Debugging.h) e MachineExceptions.h.
 * DebugAssert monta a mensagem de asserção e a entrega à rotina instalada com InstallDebugAssertOutputHandler; sem
 * rotina, escreve no stderr (o console do processo). Componentes de depuração (NewDebugComponent/NewDebugOption)
 * ficam numa tabela do processo; a opção 0 (kComponentDebugOption) de cada componente liga e desliga as asserções
 * dele, lida e escrita pela rotina do próprio componente (kGetDebugOption / kSetDebugOption).
 * Debugger() avisa no stderr e segue: o mOS não tem depurador anexável ao processo.
 * InstallExceptionHandler: o Mac OS X não chama mais esses tratadores desde o 10.13 e a função devolve
 * kMPInvalidIDErr (Debugging.h/MachineExceptions.h do SDK dizem isso); aqui é igual.
 */
#include "sys.h"
#include "libc.h"

typedef i32 OSStatus;
typedef u32 OSType;
typedef u8 Boolean;
int snprintf(char *s, unsigned long n, const char *f, ...);

enum {
    noErr = 0, memFullErr = -108,
    debuggingExecutionContextErr = -13880, debuggingDuplicateSignatureErr = -13881, debuggingDuplicateOptionErr = -13882,
    debuggingInvalidSignatureErr = -13883, debuggingInvalidOptionErr = -13884, debuggingInvalidNameErr = -13885,
    debuggingNoCallbackErr = -13886, debuggingNoMatchErr = -13887,
    kComponentDebugOption = 0, kGetDebugOption = 1, kSetDebugOption = 2,
    kMPInvalidIDErr = -29290,
};

typedef void (*DebugComponentCallbackProcPtr)(i32 optionSelectorNum, u32 command, Boolean *optionSetting);
typedef void (*DebugAssertOutputHandlerProcPtr)(OSType componentSignature, u32 options, const char *assertionString,
                                                const char *exceptionLabelString, const char *errorString, const char *fileName,
                                                long lineNumber, void *value, const u8 *outputMsg);
typedef OSStatus (*ExceptionHandlerProcPtr)(void *theException);

/* ================================================================ tabela de componentes */
#define DBG_MAXCOMP 64
#define DBG_MAXOPT 32
typedef struct { i32 sel; u8 name[256]; } dbg_opt;
typedef struct { OSType sig; u8 name[256]; DebugComponentCallbackProcPtr cb; int nopt; dbg_opt opt[DBG_MAXOPT]; } dbg_comp;
static dbg_comp dbg_tab[DBG_MAXCOMP];
static int dbg_n;
static DebugAssertOutputHandlerProcPtr dbg_handler;

static int dbg_find(OSType sig) { for (int i = 0; i < dbg_n; i++) if (dbg_tab[i].sig == sig) return i; return -1; }
static void pcopy(u8 *dst, const u8 *src) { unsigned n = src[0]; memcpy(dst, src, n + 1u); }

OSStatus NewDebugComponent(OSType componentSignature, const u8 *componentName, DebugComponentCallbackProcPtr componentCallback) {
    if (!componentName) return debuggingInvalidNameErr;
    if (dbg_find(componentSignature) >= 0) return debuggingDuplicateSignatureErr;
    if (dbg_n >= DBG_MAXCOMP) return memFullErr;
    dbg_comp *c = &dbg_tab[dbg_n++];
    memset(c, 0, sizeof *c);
    c->sig = componentSignature;
    pcopy(c->name, componentName);
    c->cb = componentCallback;
    return noErr;
}
OSStatus NewDebugOption(OSType componentSignature, i32 optionSelectorNum, const u8 *optionName) {
    int i = dbg_find(componentSignature);
    if (i < 0) return debuggingInvalidSignatureErr;
    if (!optionName) return debuggingInvalidNameErr;
    dbg_comp *c = &dbg_tab[i];
    if (!c->cb) return debuggingNoCallbackErr;
    if (optionSelectorNum == kComponentDebugOption) return debuggingDuplicateOptionErr;   /* a 0 já existe */
    for (int k = 0; k < c->nopt; k++) if (c->opt[k].sel == optionSelectorNum) return debuggingDuplicateOptionErr;
    if (c->nopt >= DBG_MAXOPT) return memFullErr;
    c->opt[c->nopt].sel = optionSelectorNum;
    pcopy(c->opt[c->nopt].name, optionName);
    c->nopt++;
    return noErr;
}
OSStatus DisposeDebugComponent(OSType componentSignature) {
    int i = dbg_find(componentSignature);
    if (i < 0) return debuggingInvalidSignatureErr;
    dbg_tab[i] = dbg_tab[--dbg_n];
    return noErr;
}
/* itemIndex começa em 1 */
OSStatus GetDebugComponentInfo(u32 itemIndex, OSType *componentSignature, u8 *componentName) {
    if (itemIndex < 1 || itemIndex > (u32)dbg_n) return debuggingNoMatchErr;
    dbg_comp *c = &dbg_tab[itemIndex - 1];
    if (componentSignature) *componentSignature = c->sig;
    if (componentName) pcopy(componentName, c->name);
    return noErr;
}
static Boolean dbg_get(dbg_comp *c, i32 sel) {
    Boolean v = 1;                                                      /* sem rotina: ligado */
    if (c->cb) c->cb(sel, kGetDebugOption, &v);
    return v;
}
/* itemIndex começa em 0; o 0 é kComponentDebugOption, com o nome do componente */
OSStatus GetDebugOptionInfo(u32 itemIndex, OSType componentSignature, i32 *optionSelectorNum, u8 *optionName, Boolean *optionSetting) {
    int i = dbg_find(componentSignature);
    if (i < 0) return debuggingInvalidSignatureErr;
    dbg_comp *c = &dbg_tab[i];
    if (itemIndex > (u32)c->nopt) return debuggingNoMatchErr;
    i32 sel = itemIndex ? c->opt[itemIndex - 1].sel : kComponentDebugOption;
    if (optionSelectorNum) *optionSelectorNum = sel;
    if (optionName) pcopy(optionName, itemIndex ? c->opt[itemIndex - 1].name : c->name);
    if (optionSetting) *optionSetting = dbg_get(c, sel);
    return noErr;
}
OSStatus SetDebugOptionValue(OSType componentSignature, i32 optionSelectorNum, Boolean newOptionSetting) {
    int i = dbg_find(componentSignature);
    if (i < 0) return debuggingInvalidSignatureErr;
    dbg_comp *c = &dbg_tab[i];
    int known = optionSelectorNum == kComponentDebugOption;
    for (int k = 0; k < c->nopt && !known; k++) known = c->opt[k].sel == optionSelectorNum;
    if (!known) return debuggingInvalidOptionErr;
    if (!c->cb) return debuggingNoCallbackErr;
    Boolean v = newOptionSetting;
    c->cb(optionSelectorNum, kSetDebugOption, &v);
    return noErr;
}

/* ================================================================ asserções */
void InstallDebugAssertOutputHandler(DebugAssertOutputHandlerProcPtr handler) { dbg_handler = handler; }
DebugAssertOutputHandlerProcPtr NewDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerProcPtr r) { return r; }
void DisposeDebugAssertOutputHandlerUPP(DebugAssertOutputHandlerProcPtr u) { (void)u; }
void InvokeDebugAssertOutputHandlerUPP(OSType componentSignature, u32 options, const char *assertionString, const char *exceptionLabelString,
                                       const char *errorString, const char *fileName, long lineNumber, void *value, const u8 *outputMsg,
                                       DebugAssertOutputHandlerProcPtr userUPP) {
    if (userUPP) userUPP(componentSignature, options, assertionString, exceptionLabelString, errorString, fileName, lineNumber, value, outputMsg);
}
DebugComponentCallbackProcPtr NewDebugComponentCallbackUPP(DebugComponentCallbackProcPtr r) { return r; }
void DisposeDebugComponentCallbackUPP(DebugComponentCallbackProcPtr u) { (void)u; }
void InvokeDebugComponentCallbackUPP(i32 optionSelectorNum, u32 command, Boolean *optionSetting, DebugComponentCallbackProcPtr userUPP) {
    if (userUPP) userUPP(optionSelectorNum, command, optionSetting);
}

void DebugAssert(OSType componentSignature, u32 options, const char *assertionString, const char *exceptionLabelString, const char *errorString,
                 const char *fileName, long lineNumber, void *value) {
    int i = dbg_find(componentSignature);
    if (i >= 0 && !dbg_get(&dbg_tab[i], kComponentDebugOption)) return;   /* asserções desse componente desligadas */
    char m[256];
    int n = snprintf(m, sizeof m, "AssertMacros: %s, %s%s%s file: %s, line: %ld, value: %ld", assertionString ? assertionString : "",
                     errorString ? errorString : "", exceptionLabelString ? " " : "", exceptionLabelString ? exceptionLabelString : "",
                     fileName ? fileName : "", lineNumber, (long)value);
    if (n < 0) n = 0;
    if (n > 255) n = 255;
    if (dbg_handler) {
        u8 p[256];
        p[0] = (u8)n;
        memcpy(p + 1, m, (unsigned long)n);
        dbg_handler(componentSignature, options, assertionString, exceptionLabelString, errorString, fileName, lineNumber, value, p);
        return;
    }
    write(2, m, (unsigned long)n);
    write(2, "\n", 1);
}
/* sem depurador para onde parar: avisa e continua */
void Debugger(void) {
    static const char msg[] = "Debugger() was called!\n";
    write(2, msg, sizeof msg - 1);
}
/* o código do processo roda sempre no nível de tarefa (sem interrupção nem tarefa adiada) */
u32 TaskLevel(void) { return 0; }

/* ================================================================ MachineExceptions */
ExceptionHandlerProcPtr NewExceptionHandlerUPP(ExceptionHandlerProcPtr r) { return r; }
void DisposeExceptionHandlerUPP(ExceptionHandlerProcPtr u) { (void)u; }
OSStatus InvokeExceptionHandlerUPP(void *theException, ExceptionHandlerProcPtr userUPP) { return userUPP ? userUPP(theException) : -50; }
ExceptionHandlerProcPtr InstallExceptionHandler(ExceptionHandlerProcPtr theHandler) {
    (void)theHandler;
    return (ExceptionHandlerProcPtr)(long)kMPInvalidIDErr;
}

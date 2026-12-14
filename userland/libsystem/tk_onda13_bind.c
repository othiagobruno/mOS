/*
 * mOS libSystem — Tk 8.5 (onda 13): tabelas de bindings, sequências de eventos, eventos virtuais,
 * substituições %, keysyms e teclado.
 *   A sintaxe das sequências, a forma canônica que "bind" devolve (ordem dos modificadores, "Button"/"Key",
 *   o caractere solto para teclas imprimíveis sem modificador, Command = Mod1 e Option = Mod2) e as
 *   mensagens de erro foram medidas no Tk 8.5 do macOS.
 *   No Tk do macOS o keycode de um XKeyEvent carrega o keysym; aqui também (tk_onda13_evento.c).
 */
#include "tk_onda13_int.h"

/* ================================================================ keysyms */
static const char *const latin1[256 - 32] = {
    "space", "exclam", "quotedbl", "numbersign", "dollar", "percent", "ampersand", "apostrophe", "parenleft",
    "parenright", "asterisk", "plus", "comma", "minus", "period", "slash", "0", "1", "2", "3", "4", "5", "6", "7",
    "8", "9", "colon", "semicolon", "less", "equal", "greater", "question", "at", "A", "B", "C", "D", "E", "F", "G",
    "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "bracketleft",
    "backslash", "bracketright", "asciicircum", "underscore", "grave", "a", "b", "c", "d", "e", "f", "g", "h", "i",
    "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "braceleft", "bar",
    "braceright", "asciitilde", 0,
    /* 0x80-0x9f */
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    "nobreakspace", "exclamdown", "cent", "sterling", "currency", "yen", "brokenbar", "section", "diaeresis",
    "copyright", "ordfeminine", "guillemotleft", "notsign", "hyphen", "registered", "macron", "degree", "plusminus",
    "twosuperior", "threesuperior", "acute", "mu", "paragraph", "periodcentered", "cedilla", "onesuperior",
    "masculine", "guillemotright", "onequarter", "onehalf", "threequarters", "questiondown", "Agrave", "Aacute",
    "Acircumflex", "Atilde", "Adiaeresis", "Aring", "AE", "Ccedilla", "Egrave", "Eacute", "Ecircumflex",
    "Ediaeresis", "Igrave", "Iacute", "Icircumflex", "Idiaeresis", "ETH", "Ntilde", "Ograve", "Oacute",
    "Ocircumflex", "Otilde", "Odiaeresis", "multiply", "Oslash", "Ugrave", "Uacute", "Ucircumflex", "Udiaeresis",
    "Yacute", "THORN", "ssharp", "agrave", "aacute", "acircumflex", "atilde", "adiaeresis", "aring", "ae",
    "ccedilla", "egrave", "eacute", "ecircumflex", "ediaeresis", "igrave", "iacute", "icircumflex", "idiaeresis",
    "eth", "ntilde", "ograve", "oacute", "ocircumflex", "otilde", "odiaeresis", "division", "oslash", "ugrave",
    "uacute", "ucircumflex", "udiaeresis", "yacute", "thorn", "ydiaeresis"};
static const struct { const char *n; KeySym k; } funcoes[] = {
    {"BackSpace", 0xff08}, {"Tab", 0xff09}, {"Linefeed", 0xff0a}, {"Clear", 0xff0b}, {"Return", 0xff0d},
    {"Pause", 0xff13}, {"Scroll_Lock", 0xff14}, {"Sys_Req", 0xff15}, {"Escape", 0xff1b}, {"Multi_key", 0xff20},
    {"Kanji", 0xff21}, {"Home", 0xff50}, {"Left", 0xff51}, {"Up", 0xff52}, {"Right", 0xff53}, {"Down", 0xff54},
    {"Prior", 0xff55}, {"Page_Up", 0xff55}, {"Next", 0xff56}, {"Page_Down", 0xff56}, {"End", 0xff57},
    {"Begin", 0xff58}, {"Select", 0xff60}, {"Print", 0xff61}, {"Execute", 0xff62}, {"Insert", 0xff63},
    {"Undo", 0xff65}, {"Redo", 0xff66}, {"Menu", 0xff67}, {"Find", 0xff68}, {"Cancel", 0xff69}, {"Help", 0xff6a},
    {"Break", 0xff6b}, {"Mode_switch", 0xff7e}, {"script_switch", 0xff7e}, {"Num_Lock", 0xff7f},
    {"KP_Space", 0xff80}, {"KP_Tab", 0xff89}, {"KP_Enter", 0xff8d}, {"KP_F1", 0xff91}, {"KP_F2", 0xff92},
    {"KP_F3", 0xff93}, {"KP_F4", 0xff94}, {"KP_Home", 0xff95}, {"KP_Left", 0xff96}, {"KP_Up", 0xff97},
    {"KP_Right", 0xff98}, {"KP_Down", 0xff99}, {"KP_Prior", 0xff9a}, {"KP_Page_Up", 0xff9a}, {"KP_Next", 0xff9b},
    {"KP_Page_Down", 0xff9b}, {"KP_End", 0xff9c}, {"KP_Begin", 0xff9d}, {"KP_Insert", 0xff9e},
    {"KP_Delete", 0xff9f}, {"KP_Multiply", 0xffaa}, {"KP_Add", 0xffab}, {"KP_Separator", 0xffac},
    {"KP_Subtract", 0xffad}, {"KP_Decimal", 0xffae}, {"KP_Divide", 0xffaf}, {"KP_0", 0xffb0}, {"KP_1", 0xffb1},
    {"KP_2", 0xffb2}, {"KP_3", 0xffb3}, {"KP_4", 0xffb4}, {"KP_5", 0xffb5}, {"KP_6", 0xffb6}, {"KP_7", 0xffb7},
    {"KP_8", 0xffb8}, {"KP_9", 0xffb9}, {"KP_Equal", 0xffbd}, {"Shift_L", 0xffe1}, {"Shift_R", 0xffe2},
    {"Control_L", 0xffe3}, {"Control_R", 0xffe4}, {"Caps_Lock", 0xffe5}, {"Shift_Lock", 0xffe6}, {"Meta_L", 0xffe7},
    {"Meta_R", 0xffe8}, {"Alt_L", 0xffe9}, {"Alt_R", 0xffea}, {"Super_L", 0xffeb}, {"Super_R", 0xffec},
    {"Hyper_L", 0xffed}, {"Hyper_R", 0xffee}, {"Delete", 0xffff}, {"quoteright", 0x27}, {"quoteleft", 0x60},
    {"Ooblique", 0xd8}, {"ooblique", 0xf8}, {0, 0}};
KeySym mos_tk13_keysym_nome(const char *nome) {
    if (!nome || !*nome) return NoSymbol;
    for (int i = 0; i < 256 - 32; i++)
        if (latin1[i] && !strcmp(nome, latin1[i])) return (KeySym)(i + 32);
    for (int i = 0; funcoes[i].n; i++)
        if (!strcmp(nome, funcoes[i].n)) return funcoes[i].k;
    if (nome[0] == 'F' && nome[1] >= '1' && nome[1] <= '9') {
        char *fim;
        long n = strtol(nome + 1, &fim, 10);
        if (!*fim && n >= 1 && n <= 35) return (KeySym)(0xffbe + n - 1);
    }
    if (nome[0] == 'U' && nome[1]) {
        char *fim;
        unsigned long cp = strtoul(nome + 1, &fim, 16);
        if (!*fim && cp > 0 && cp <= 0x10ffff) return cp < 0x100 ? (KeySym)cp : (KeySym)(0x1000000 | cp);
    }
    return NoSymbol;
}
const char *mos_tk13_nome_keysym(KeySym ks) {
    if (ks >= 32 && ks < 256) return latin1[ks - 32];
    for (int i = 0; funcoes[i].n; i++)
        if (funcoes[i].k == ks) return funcoes[i].n;
    if (ks >= 0xffbe && ks <= 0xffe0) {
        static char b[8];
        snprintf(b, sizeof b, "F%d", (int)(ks - 0xffbe + 1));
        return b;
    }
    if ((ks & 0xff000000UL) == 0x1000000UL) {
        static char b[16];
        snprintf(b, sizeof b, "U%04lX", (unsigned long)(ks & 0xffffff));
        return b;
    }
    return 0;
}
KeySym TkStringToKeysym(char *name) { return mos_tk13_keysym_nome(name); }
char *TkKeysymToString(KeySym keysym) { return (char *)mos_tk13_nome_keysym(keysym); }
KeySym XStringToKeysym(const char *string) { return mos_tk13_keysym_nome(string); }
char *XKeysymToString(KeySym keysym) { return (char *)mos_tk13_nome_keysym(keysym); }
int mos_tk13_utf8_de(unsigned int cp, char *buf) {
    if (cp < 0x80) {
        buf[0] = (char)cp;
        buf[1] = 0;
        return 1;
    }
    if (cp < 0x800) {
        buf[0] = (char)(0xc0 | cp >> 6);
        buf[1] = (char)(0x80 | (cp & 0x3f));
        buf[2] = 0;
        return 2;
    }
    if (cp < 0x10000) {
        buf[0] = (char)(0xe0 | cp >> 12);
        buf[1] = (char)(0x80 | (cp >> 6 & 0x3f));
        buf[2] = (char)(0x80 | (cp & 0x3f));
        buf[3] = 0;
        return 3;
    }
    buf[0] = (char)(0xf0 | cp >> 18);
    buf[1] = (char)(0x80 | (cp >> 12 & 0x3f));
    buf[2] = (char)(0x80 | (cp >> 6 & 0x3f));
    buf[3] = (char)(0x80 | (cp & 0x3f));
    buf[4] = 0;
    return 4;
}
unsigned int mos_tk13_ks_para_unicode(KeySym ks) {
    if ((ks >= 0x20 && ks < 0x7f) || (ks >= 0xa0 && ks <= 0xff)) return (unsigned)ks;
    if ((ks & 0xff000000UL) == 0x1000000UL) return (unsigned)(ks & 0xffffff);
    switch (ks) {
    case 0xff08: return 8;
    case 0xff09:
    case 0xff89: return 9;
    case 0xff0a: return 10;
    case 0xff0d:
    case 0xff8d: return 13;
    case 0xff1b: return 27;
    case 0xffff: return 127;
    case 0xff80: return ' ';
    case 0xffaa: return '*';
    case 0xffab: return '+';
    case 0xffac: return ',';
    case 0xffad: return '-';
    case 0xffae: return '.';
    case 0xffaf: return '/';
    case 0xffbd: return '=';
    }
    if (ks >= 0xffb0 && ks <= 0xffb9) return (unsigned)('0' + ks - 0xffb0);
    return 0;
}
KeySym mos_tk13_unicode_para_ks(unsigned int cp) {
    switch (cp) {
    case 8: return 0xff08;
    case 9: return 0xff09;
    case 10:
    case 13: return 0xff0d;
    case 27: return 0xff1b;
    case 127: return 0xffff;
    }
    if ((cp >= 0x20 && cp < 0x7f) || (cp >= 0xa0 && cp <= 0xff)) return cp;
    if (cp >= 0x100) return 0x1000000UL | cp;
    return NoSymbol;
}
static int tecla_modificadora(KeySym ks) {
    return (ks >= 0xffe1 && ks <= 0xffee) || ks == 0xff7e || ks == 0xff7f;
}

/* ================================================================ teclado do display */
KeySym XKeycodeToKeysym(Display *display, KeyCode keycode, int index) {
    (void)display;
    KeySym ks = keycode;
    /* índice 1 = com Shift: letras maiúsculas */
    if (index & 1) {
        if (ks >= 'a' && ks <= 'z') return ks - 32;
        if ((ks >= 0xe0 && ks <= 0xfe && ks != 0xf7)) return ks - 32;
        return ks;
    }
    if (ks >= 'A' && ks <= 'Z') return ks + 32;
    if (ks >= 0xc0 && ks <= 0xde && ks != 0xd7) return ks + 32;
    return ks;
}
KeyCode XKeysymToKeycode(Display *display, KeySym keysym) {
    (void)display;
    if (keysym >= 'A' && keysym <= 'Z') return keysym + 32;
    if (keysym >= 0xc0 && keysym <= 0xde && keysym != 0xd7) return keysym + 32;
    return keysym;
}
/* modificadores do Tk do macOS: Shift, Caps Lock, Control, Mod1 = Command (Meta), Mod2 = Option (Alt) */
XModifierKeymap *XGetModifierMapping(Display *d) {
    (void)d;
    XModifierKeymap *m = malloc(sizeof *m);
    if (!m) return 0;
    m->max_keypermod = 2;
    m->modifiermap = calloc(16, sizeof(KeyCode));
    if (!m->modifiermap) {
        free(m);
        return 0;
    }
    static const KeySym mapa[8][2] = {{0xffe1, 0xffe2}, {0xffe5, 0}, {0xffe3, 0xffe4}, {0xffe7, 0xffe8},
                                      {0xffe9, 0xffea}, {0xff7f, 0}, {0, 0}, {0, 0}};
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 2; j++) m->modifiermap[i * 2 + j] = mapa[i][j];
    return m;
}
void XFreeModifiermap(XModifierKeymap *modmap) {
    if (modmap) {
        free(modmap->modifiermap);
        free(modmap);
    }
}
void TkpInitKeymapInfo(TkDisplay *dispPtr) {
    dispPtr->bindInfoStale = 0;
    XModifierKeymap *m = XGetModifierMapping(dispPtr->display);
    dispPtr->lockUsage = LU_CAPS;
    dispPtr->modeModMask = 0;
    dispPtr->metaModMask = Mod1Mask;
    dispPtr->altModMask = Mod2Mask;
    if (dispPtr->modKeyCodes) free(dispPtr->modKeyCodes);
    dispPtr->modKeyCodes = 0;
    dispPtr->numModKeyCodes = 0;
    if (!m) return;
    int n = 0;
    KeyCode *v = malloc(sizeof(KeyCode) * 16);
    for (int i = 0; v && i < 8 * m->max_keypermod; i++) {
        KeyCode k = m->modifiermap[i];
        if (!k) continue;
        int dup = 0;
        for (int j = 0; j < n; j++)
            if (v[j] == k) dup = 1;
        if (!dup) v[n++] = k;
    }
    dispPtr->modKeyCodes = v;
    dispPtr->numModKeyCodes = n;
    XFreeModifiermap(m);
}
void XRefreshKeyboardMapping(XMappingEvent *event_map) {
    TkDisplay *d = event_map ? TkGetDisplay(event_map->display) : 0;
    if (d) d->bindInfoStale = 1;
}
KeySym TkpGetKeySym(TkDisplay *dispPtr, XEvent *eventPtr) {
    if (dispPtr->bindInfoStale) TkpInitKeymapInfo(dispPtr);
    KeySym ks = eventPtr->xkey.keycode;
    unsigned st = eventPtr->xkey.state;
    int shift = (st & ShiftMask) != 0;
    if ((st & LockMask) && dispPtr->lockUsage != LU_IGNORE) shift = !shift || dispPtr->lockUsage == LU_SHIFT;
    if (shift && ((ks >= 'a' && ks <= 'z') || (ks >= 0xe0 && ks <= 0xfe && ks != 0xf7))) ks -= 32;
    return ks;
}
void TkpSetKeycodeAndState(Tk_Window tkwin, KeySym keySym, XEvent *eventPtr) {
    (void)tkwin;
    if (keySym == NoSymbol) {
        eventPtr->xkey.keycode = 0;
        return;
    }
    eventPtr->xkey.keycode = keySym;
    KeyCode k = XKeysymToKeycode(eventPtr->xkey.display, keySym);
    if (XKeycodeToKeysym(eventPtr->xkey.display, k, 0) != keySym) eventPtr->xkey.state |= ShiftMask;
    unsigned cp = mos_tk13_ks_para_unicode(keySym);
    char *tc = eventPtr->xkey.trans_chars;
    if (cp) {
        int n = mos_tk13_utf8_de(cp, tc);
        eventPtr->xkey.nbytes = (char)n;
    } else {
        tc[0] = 0;
        eventPtr->xkey.nbytes = 0;
    }
}
char *TkpGetString(TkWindow *winPtr, XEvent *eventPtr, Tcl_DString *dsPtr) {
    (void)winPtr;
    Tcl_DStringInit(dsPtr);
    int n = eventPtr->xkey.nbytes;
    if (n > 0 && n < XMaxTransChars) Tcl_DStringAppend(dsPtr, eventPtr->xkey.trans_chars, n);
    else if (eventPtr->type == KeyPress) {
        unsigned cp = mos_tk13_ks_para_unicode(TkpGetKeySym(winPtr->dispPtr, eventPtr));
        char b[8];
        if (cp) Tcl_DStringAppend(dsPtr, b, mos_tk13_utf8_de(cp, b));
    }
    return Tcl_DStringValue(dsPtr);
}
void TkpRedirectKeyEvent(TkWindow *winPtr, XEvent *eventPtr) {
    /* janela contêiner com o foco: a tecla vai para a aplicação embutida */
    if (!winPtr || !(winPtr->flags & TK_CONTAINER)) return;
    TkWindow *outra = TkpGetOtherWindow(winPtr);
    if (!outra || !outra->window) return;
    eventPtr->xkey.window = outra->window;
    Tk_QueueWindowEvent(eventPtr, TCL_QUEUE_TAIL);
}

/* ================================================================ padrões */
#define META_V (AnyModifier << 1)
#define ALT_V (AnyModifier << 2)
typedef struct mod {
    const char *n;
    unsigned mask;
    int conta;
} mod;
static const mod mods[] = {
    {"Control", ControlMask, 0}, {"Shift", ShiftMask, 0}, {"Lock", LockMask, 0}, {"Meta", META_V, 0},
    {"M", META_V, 0}, {"Alt", ALT_V, 0}, {"B1", Button1Mask, 0}, {"Button1", Button1Mask, 0},
    {"B2", Button2Mask, 0}, {"Button2", Button2Mask, 0}, {"B3", Button3Mask, 0}, {"Button3", Button3Mask, 0},
    {"B4", Button4Mask, 0}, {"Button4", Button4Mask, 0}, {"B5", Button5Mask, 0}, {"Button5", Button5Mask, 0},
    {"Mod1", Mod1Mask, 0}, {"M1", Mod1Mask, 0}, {"Command", Mod1Mask, 0}, {"Mod2", Mod2Mask, 0},
    {"M2", Mod2Mask, 0}, {"Option", Mod2Mask, 0}, {"Mod3", Mod3Mask, 0}, {"M3", Mod3Mask, 0},
    {"Mod4", Mod4Mask, 0}, {"M4", Mod4Mask, 0}, {"Mod5", Mod5Mask, 0}, {"M5", Mod5Mask, 0},
    {"Double", 0, 2}, {"Triple", 0, 3}, {"Quadruple", 0, 4}, {"Any", 0, 0}, {0, 0, 0}};
typedef struct tipo_ev {
    const char *n;
    int tipo;
    unsigned long mask;
} tipo_ev;
static const tipo_ev tipos[] = {
    {"Key", KeyPress, KeyPressMask}, {"KeyPress", KeyPress, KeyPressMask},
    {"KeyRelease", KeyRelease, KeyPressMask | KeyReleaseMask}, {"Button", ButtonPress, ButtonPressMask},
    {"ButtonPress", ButtonPress, ButtonPressMask}, {"ButtonRelease", ButtonRelease, ButtonPressMask | ButtonReleaseMask},
    {"Motion", MotionNotify, ButtonPressMask | PointerMotionMask}, {"Enter", EnterNotify, EnterWindowMask},
    {"Leave", LeaveNotify, LeaveWindowMask}, {"FocusIn", FocusIn, FocusChangeMask},
    {"FocusOut", FocusOut, FocusChangeMask}, {"Expose", Expose, ExposureMask},
    {"Visibility", VisibilityNotify, VisibilityChangeMask}, {"Destroy", DestroyNotify, StructureNotifyMask},
    {"Unmap", UnmapNotify, StructureNotifyMask}, {"Map", MapNotify, StructureNotifyMask},
    {"Reparent", ReparentNotify, StructureNotifyMask}, {"Configure", ConfigureNotify, StructureNotifyMask},
    {"Gravity", GravityNotify, StructureNotifyMask}, {"Circulate", CirculateNotify, StructureNotifyMask},
    {"Property", PropertyNotify, PropertyChangeMask}, {"Colormap", ColormapNotify, ColormapChangeMask},
    {"Activate", ActivateNotify, ActivateMask}, {"Deactivate", DeactivateNotify, ActivateMask},
    {"MouseWheel", MouseWheelEvent, MouseWheelMask}, {"CirculateRequest", CirculateRequest, SubstructureRedirectMask},
    {"ConfigureRequest", ConfigureRequest, SubstructureRedirectMask}, {"Create", CreateNotify, SubstructureNotifyMask},
    {"MapRequest", MapRequest, SubstructureRedirectMask}, {"ResizeRequest", ResizeRequest, ResizeRedirectMask},
    {0, 0, 0}};
static const char *nome_tipo(int t) {
    for (int i = 0; tipos[i].n; i++)
        if (tipos[i].tipo == t && strcmp(tipos[i].n, "KeyPress") && strcmp(tipos[i].n, "ButtonPress")) return tipos[i].n;
    return "?";
}
static unsigned long mascara_tipo(int t) {
    for (int i = 0; tipos[i].n; i++)
        if (tipos[i].tipo == t) return tipos[i].mask;
    return 0;
}
typedef struct padrao {
    int tipo;                       /* tipo X, ou VirtualEvent */
    unsigned mods;
    int conta;                      /* 1..4 (Double = 2...) */
    unsigned long detalhe;          /* botão, keysym ou Tk_Uid do virtual; 0 = qualquer */
} padrao;
typedef struct sequencia {
    padrao *p;                      /* em ordem cronológica, já com as repetições do Double/Triple */
    int n;                          /* elementos expandidos */
    int n_spec;                     /* elementos escritos (para a especificidade) */
    char *texto;                    /* forma canônica */
    char *script;
    Tk_EventProc *proc_c;           /* TkCreateBindingProcedure */
    TkBindEvalProc *eval;
    TkBindFreeProc *libera;
    ClientData cd;
    unsigned long mask;
    int virtual;                    /* <<Nome>> */
    struct sequencia *prox;
} sequencia;
typedef struct objeto {
    ClientData obj;
    sequencia *seqs;                /* mais nova primeiro */
    struct objeto *prox;
} objeto;
#define ANEL 30
typedef struct registro {
    XEvent ev;
    unsigned long detalhe;
    TkWindow *win;
} registro;
typedef struct tabela_b {
    Tcl_Interp *interp;
    objeto *objs;
    registro anel[ANEL];
    int pos, cheio;
} tabela_b;
/* tabela de eventos virtuais (uma por aplicação) */
typedef struct virt {
    Tk_Uid nome;
    sequencia *fisicas;
    struct virt *prox;
} virt;
struct TkBindInfo_ {
    virt *virts;
    struct ativo *ativos;
};
typedef struct ativo {
    TkWindow *w;
    int morta;
    struct ativo *ant;
} ativo;
static ativo *pilha_ativos;

static int erro(Tcl_Interp *interp, const char *fmt, const char *a) {
    if (interp) mos_tk13_erro(interp, fmt, a);
    return 0;
}
/* lê um elemento "<...>" ou um caractere; devolve o número de padrões (expandidos) ou 0 em erro */
static int le_evento(Tcl_Interp *interp, const char **pp, padrao *out, int *virtual_p, int *conta_p) {
    const char *p = *pp;
    padrao pat;
    memset(&pat, 0, sizeof pat);
    pat.conta = 1;
    *virtual_p = 0;
    if (*p != '<') {
        /* caractere solto = KeyPress daquele keysym */
        Tcl_UniChar c;
        int k = Tcl_UtfToUniChar(p, &c);
        pat.tipo = KeyPress;
        pat.detalhe = mos_tk13_unicode_para_ks(c);
        if (c == ' ') pat.detalhe = ' ';
        *pp = p + (k > 0 ? k : 1);
        out[0] = pat;
        *conta_p = 1;
        return 1;
    }
    if (p[1] == '<') {
        const char *f = strchr(p + 2, '>');
        if (f == p + 2) return erro(interp, "virtual event \"<<>>\" is badly formed", 0);
        if (!f || f[1] != '>') return erro(interp, "missing \">\" in virtual binding", 0);
        char nome[256];
        size_t k = (size_t)(f - p) + 2;
        if (k >= sizeof nome) k = sizeof nome - 1;
        memcpy(nome, p, k);
        nome[k] = 0;
        pat.tipo = VirtualEvent;
        pat.detalhe = (unsigned long)(uintptr_t)Tk_GetUid(nome);
        *pp = f + 2;
        out[0] = pat;
        *virtual_p = 1;
        *conta_p = 1;
        return 1;
    }
    p++;
    char campo[128];
    int tem_tipo = 0;
    const tipo_ev *te = 0;
    for (;;) {
        while (*p == '-' || *p == ' ' || *p == '\t') p++;
        if (*p == '>') {
            p++;
            break;
        }
        if (!*p) return erro(interp, "missing \">\" in binding", 0);
        size_t k = 0;
        while (*p && *p != '-' && *p != '>' && *p != ' ' && *p != '\t' && k + 1 < sizeof campo) campo[k++] = *p++;
        campo[k] = 0;
        /* modificador? */
        const mod *m = 0;
        if (!tem_tipo && !pat.detalhe)
            for (int i = 0; mods[i].n; i++)
                if (!strcmp(campo, mods[i].n)) m = &mods[i];
        if (m && (*p == '-' || 1)) {
            /* "Control" sem nada depois é tipo/keysym ruim, como no Tk */
            const char *q = p;
            while (*q == '-' || *q == ' ') q++;
            if (*q == '>' || !*q) {
                m = 0;
            } else {
                pat.mods |= m->mask;
                if (m->conta) pat.conta = m->conta;
                continue;
            }
        }
        if (!tem_tipo && !pat.detalhe) {
            for (int i = 0; tipos[i].n; i++)
                if (!strcmp(campo, tipos[i].n)) te = &tipos[i];
            if (te) {
                tem_tipo = 1;
                pat.tipo = te->tipo;
                continue;
            }
        }
        if (pat.detalhe) return erro(interp, "extra characters after detail in binding", 0);
        /* detalhe: botão ou keysym */
        if (campo[0] >= '1' && campo[0] <= '5' && !campo[1]) {
            if (!tem_tipo || pat.tipo == ButtonPress || pat.tipo == ButtonRelease) {
                if (!tem_tipo) pat.tipo = ButtonPress;
                pat.detalhe = (unsigned long)(campo[0] - '0');
                tem_tipo = 1;
                continue;
            }
            if (pat.tipo == KeyPress || pat.tipo == KeyRelease) {
                pat.detalhe = (unsigned long)campo[0];
                continue;
            }
            return erro(interp, "specified button \"%s\" for non-button event", campo);
        }
        KeySym ks = mos_tk13_keysym_nome(campo);
        if (ks == NoSymbol) return erro(interp, "bad event type or keysym \"%s\"", campo);
        if (!tem_tipo) {
            pat.tipo = KeyPress;
            tem_tipo = 1;
        } else if (pat.tipo != KeyPress && pat.tipo != KeyRelease)
            return erro(interp, "specified keysym \"%s\" for non-key event", campo);
        pat.detalhe = ks;
    }
    if (!tem_tipo) {
        if (pat.mods || pat.conta > 1) {
            /* só modificadores: o último lido não era tipo */
        }
        return erro(interp, "no event type or button # or keysym", 0);
    }
    *pp = p;
    for (int i = 0; i < pat.conta; i++) out[i] = pat;
    *conta_p = pat.conta;
    return pat.conta;
}
static void texto_padrao(Tcl_DString *ds, const padrao *pat) {
    if (pat->tipo == VirtualEvent) {
        Tcl_DStringAppend(ds, (const char *)(uintptr_t)pat->detalhe, -1);
        return;
    }
    if (pat->tipo == KeyPress && !pat->mods && pat->conta == 1 && pat->detalhe > ' ' && pat->detalhe < 127
        && pat->detalhe != '<') {
        char c = (char)pat->detalhe;
        Tcl_DStringAppend(ds, &c, 1);
        return;
    }
    Tcl_DStringAppend(ds, "<", 1);
    if (pat->conta == 2) Tcl_DStringAppend(ds, "Double-", -1);
    else if (pat->conta == 3) Tcl_DStringAppend(ds, "Triple-", -1);
    else if (pat->conta == 4) Tcl_DStringAppend(ds, "Quadruple-", -1);
    unsigned m = pat->mods;
    for (int i = 0; mods[i].n; i++)
        if (mods[i].mask && (m & mods[i].mask)) {
            m &= ~mods[i].mask;
            Tcl_DStringAppend(ds, mods[i].n, -1);
            Tcl_DStringAppend(ds, "-", 1);
        }
    Tcl_DStringAppend(ds, nome_tipo(pat->tipo), -1);
    if (pat->detalhe) {
        Tcl_DStringAppend(ds, "-", 1);
        if (pat->tipo == ButtonPress || pat->tipo == ButtonRelease) {
            char b[8];
            snprintf(b, sizeof b, "%lu", pat->detalhe);
            Tcl_DStringAppend(ds, b, -1);
        } else {
            const char *n = mos_tk13_nome_keysym(pat->detalhe);
            Tcl_DStringAppend(ds, n ? n : "??", -1);
        }
    }
    Tcl_DStringAppend(ds, ">", 1);
}
/* sequência inteira; *virtual: 1 se for um único <<virtual>> */
static sequencia *parse_seq(Tcl_Interp *interp, const char *s, int permite_virtual) {
    padrao buf[64];
    int n = 0, n_spec = 0, tem_virtual = 0;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    const char *p = s;
    while (*p) {
        if (*p == ' ' || *p == '\t' || *p == '\n') {
            p++;
            continue;
        }
        if (n >= 60) {
            erro(interp, "event sequence too long", 0);
            goto falha;
        }
        int v, conta;
        int k = le_evento(interp, &p, buf + n, &v, &conta);
        if (!k) goto falha;
        texto_padrao(&ds, &buf[n]);
        if (v) tem_virtual = 1;
        n += k;
        n_spec++;
    }
    if (!n) {
        erro(interp, "no events specified in binding", 0);
        goto falha;
    }
    if (tem_virtual && (n_spec > 1 || !permite_virtual)) {
        erro(interp, n_spec > 1 ? "virtual events may not be composed" : "virtual event not allowed in definition of another virtual event", 0);
        goto falha;
    }
    sequencia *q = mos_tk13_alloc(sizeof *q);
    q->p = mos_tk13_alloc(sizeof(padrao) * (size_t)n);
    memcpy(q->p, buf, sizeof(padrao) * (size_t)n);
    q->n = n;
    q->n_spec = n_spec;
    q->texto = mos_tk13_strdup(Tcl_DStringValue(&ds));
    q->virtual = tem_virtual;
    for (int i = 0; i < n; i++) q->mask |= buf[i].tipo == VirtualEvent ? VirtualEventMask : mascara_tipo(buf[i].tipo);
    Tcl_DStringFree(&ds);
    return q;
falha:
    Tcl_DStringFree(&ds);
    return 0;
}
static void libera_seq(sequencia *q) {
    if (q->libera) q->libera(q->cd);
    free(q->p);
    free(q->texto);
    free(q->script);
    free(q);
}
static int mesmas(const sequencia *a, const sequencia *b) { return !strcmp(a->texto, b->texto); }

/* ================================================================ tabela de bindings */
Tk_BindingTable Tk_CreateBindingTable(Tcl_Interp *interp) {
    tabela_b *t = mos_tk13_alloc(sizeof *t);
    t->interp = interp;
    return (Tk_BindingTable)t;
}
void Tk_DeleteBindingTable(Tk_BindingTable bindingTable) {
    tabela_b *t = (tabela_b *)bindingTable;
    if (!t) return;
    while (t->objs) {
        objeto *o = t->objs;
        t->objs = o->prox;
        while (o->seqs) {
            sequencia *q = o->seqs;
            o->seqs = q->prox;
            libera_seq(q);
        }
        free(o);
    }
    free(t);
}
static objeto *acha_obj(tabela_b *t, ClientData obj, int cria) {
    for (objeto *o = t->objs; o; o = o->prox)
        if (o->obj == obj) return o;
    if (!cria) return 0;
    objeto *o = mos_tk13_alloc(sizeof *o);
    o->obj = obj;
    o->prox = t->objs;
    t->objs = o;
    return o;
}
static sequencia *instala(tabela_b *t, ClientData object, sequencia *nova) {
    objeto *o = acha_obj(t, object, 1);
    for (sequencia **pp = &o->seqs; *pp; pp = &(*pp)->prox)
        if (mesmas(*pp, nova)) {
            sequencia *velha = *pp;
            nova->prox = velha->prox;
            *pp = nova;
            /* a posição na lista (ordem de criação) se mantém */
            return velha;
        }
    nova->prox = o->seqs;
    o->seqs = nova;
    return 0;
}
unsigned long Tk_CreateBinding(Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr,
                               const char *command, int append) {
    tabela_b *t = (tabela_b *)bindingTable;
    sequencia *q = parse_seq(interp, eventStr, 1);
    if (!q) return 0;
    objeto *o = acha_obj(t, object, 1);
    for (sequencia *s = o->seqs; s; s = s->prox)
        if (mesmas(s, q)) {
            if (append && s->script) {
                size_t a = strlen(s->script), b = strlen(command);
                char *n = malloc(a + b + 2);
                memcpy(n, s->script, a);
                n[a] = '\n';
                memcpy(n + a + 1, command, b + 1);
                free(s->script);
                s->script = n;
            } else {
                free(s->script);
                s->script = mos_tk13_strdup(command);
                if (s->libera) s->libera(s->cd);
                s->proc_c = 0;
                s->eval = 0;
                s->libera = 0;
            }
            unsigned long m = s->mask;
            libera_seq(q);
            return m;
        }
    q->script = mos_tk13_strdup(command);
    instala(t, object, q);
    return q->mask;
}
unsigned long TkCreateBindingProcedure(Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object,
                                       const char *eventString, TkBindEvalProc *eventProc, TkBindFreeProc *freeProc,
                                       ClientData clientData) {
    tabela_b *t = (tabela_b *)bindingTable;
    sequencia *q = parse_seq(interp, eventString, 1);
    if (!q) return 0;
    q->eval = eventProc;
    q->libera = freeProc;
    q->cd = clientData;
    sequencia *velha = instala(t, object, q);
    if (velha) libera_seq(velha);
    return q->mask;
}
int Tk_DeleteBinding(Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr) {
    tabela_b *t = (tabela_b *)bindingTable;
    sequencia *q = parse_seq(interp, eventStr, 1);
    if (!q) return TCL_ERROR;
    objeto *o = acha_obj(t, object, 0);
    if (o)
        for (sequencia **pp = &o->seqs; *pp; pp = &(*pp)->prox)
            if (mesmas(*pp, q)) {
                sequencia *s = *pp;
                *pp = s->prox;
                libera_seq(s);
                break;
            }
    libera_seq(q);
    return TCL_OK;
}
const char *Tk_GetBinding(Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object, const char *eventStr) {
    tabela_b *t = (tabela_b *)bindingTable;
    sequencia *q = parse_seq(interp, eventStr, 1);
    if (!q) return 0;
    const char *r = 0;
    objeto *o = acha_obj(t, object, 0);
    if (o)
        for (sequencia *s = o->seqs; s; s = s->prox)
            if (mesmas(s, q)) {
                r = s->script ? s->script : "";
                break;
            }
    libera_seq(q);
    return r;
}
void Tk_GetAllBindings(Tcl_Interp *interp, Tk_BindingTable bindingTable, ClientData object) {
    tabela_b *t = (tabela_b *)bindingTable;
    objeto *o = acha_obj(t, object, 0);
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    if (o)
        for (sequencia *s = o->seqs; s; s = s->prox) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->texto, -1));
    Tcl_SetObjResult(interp, l);
}
void Tk_DeleteAllBindings(Tk_BindingTable bindingTable, ClientData object) {
    tabela_b *t = (tabela_b *)bindingTable;
    for (objeto **pp = &t->objs; *pp; pp = &(*pp)->prox)
        if ((*pp)->obj == object) {
            objeto *o = *pp;
            *pp = o->prox;
            while (o->seqs) {
                sequencia *q = o->seqs;
                o->seqs = q->prox;
                libera_seq(q);
            }
            free(o);
            return;
        }
}

/* ================================================================ eventos virtuais (comando "event") */
static struct TkBindInfo_ *bind_info(TkMainInfo *m) {
    if (!m->bindInfo) m->bindInfo = (TkBindInfo)mos_tk13_alloc(sizeof(struct TkBindInfo_));
    return (struct TkBindInfo_ *)m->bindInfo;
}
static int nome_virtual_ok(const char *s) {
    size_t n = strlen(s);
    return n > 4 && !strncmp(s, "<<", 2) && !strcmp(s + n - 2, ">>");
}
int mos_tk13_ev_add(Tcl_Interp *interp, TkMainInfo *m, const char *virtual, int n, Tcl_Obj *const seqs[]) {
    if (!nome_virtual_ok(virtual)) {
        mos_tk13_erro(interp, "virtual event \"%s\" is badly formed", virtual);
        return TCL_ERROR;
    }
    struct TkBindInfo_ *bi = bind_info(m);
    Tk_Uid u = Tk_GetUid(virtual);
    virt *v;
    for (v = bi->virts; v && v->nome != u; v = v->prox);
    for (int i = 0; i < n; i++) {
        sequencia *q = parse_seq(interp, Tcl_GetString(seqs[i]), 0);
        if (!q) return TCL_ERROR;
        if (!v) {
            v = mos_tk13_alloc(sizeof *v);
            v->nome = u;
            v->prox = bi->virts;
            bi->virts = v;
        }
        int existe = 0;
        for (sequencia *s = v->fisicas; s; s = s->prox)
            if (mesmas(s, q)) existe = 1;
        if (existe) {
            libera_seq(q);
            continue;
        }
        /* "event info <<V>>" lista na ordem em que as sequências entraram (medido) */
        sequencia **fim = &v->fisicas;
        while (*fim) fim = &(*fim)->prox;
        q->prox = 0;
        *fim = q;
    }
    return TCL_OK;
}
int mos_tk13_ev_delete(Tcl_Interp *interp, TkMainInfo *m, const char *virtual, int n, Tcl_Obj *const seqs[]) {
    if (!nome_virtual_ok(virtual)) {
        mos_tk13_erro(interp, "virtual event \"%s\" is badly formed", virtual);
        return TCL_ERROR;
    }
    struct TkBindInfo_ *bi = bind_info(m);
    Tk_Uid u = Tk_GetUid(virtual);
    for (virt **vp = &bi->virts; *vp; vp = &(*vp)->prox) {
        virt *v = *vp;
        if (v->nome != u) continue;
        if (n == 0) {
            while (v->fisicas) {
                sequencia *q = v->fisicas;
                v->fisicas = q->prox;
                libera_seq(q);
            }
        }
        for (int i = 0; i < n; i++) {
            sequencia *q = parse_seq(interp, Tcl_GetString(seqs[i]), 0);
            if (!q) return TCL_ERROR;
            for (sequencia **pp = &v->fisicas; *pp; pp = &(*pp)->prox)
                if (mesmas(*pp, q)) {
                    sequencia *s = *pp;
                    *pp = s->prox;
                    libera_seq(s);
                    break;
                }
            libera_seq(q);
        }
        if (!v->fisicas) {
            *vp = v->prox;
            free(v);
        }
        return TCL_OK;
    }
    return TCL_OK;
}
int mos_tk13_ev_info(Tcl_Interp *interp, TkMainInfo *m, const char *virtual) {
    struct TkBindInfo_ *bi = bind_info(m);
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    if (!virtual) {
        for (virt *v = bi->virts; v; v = v->prox) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(v->nome, -1));
    } else {
        if (!nome_virtual_ok(virtual)) {
            mos_tk13_erro(interp, "virtual event \"%s\" is badly formed", virtual);
            return TCL_ERROR;
        }
        Tk_Uid u = Tk_GetUid(virtual);
        for (virt *v = bi->virts; v; v = v->prox)
            if (v->nome == u)
                for (sequencia *s = v->fisicas; s; s = s->prox) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(s->texto, -1));
    }
    Tcl_SetObjResult(interp, l);
    return TCL_OK;
}
/* sequência de "event generate": um único evento (tipo, detalhe, modificadores e contagem) */
int mos_tk13_ev_parse_um(Tcl_Interp *interp, const char *s, int *tipo, unsigned long *detalhe, unsigned *modsp, int *conta) {
    sequencia *q = parse_seq(interp, s, 1);
    if (!q) return TCL_ERROR;
    if (q->n_spec != 1) {
        int duplo = q->n_spec > 0 && q->p[0].conta > 1;
        libera_seq(q);
        mos_tk13_erro(interp, duplo ? "Double or Triple modifier not allowed" : "only one event specification allowed");
        return TCL_ERROR;
    }
    *tipo = q->p[0].tipo;
    *detalhe = q->p[0].detalhe;
    *modsp = q->p[0].mods;
    *conta = q->p[0].conta;
    libera_seq(q);
    return TCL_OK;
}

/* ================================================================ correspondência */
#define PERTO_MS 500
#define PERTO_PX 5
static unsigned long detalhe_de(TkDisplay *d, XEvent *e) {
    switch (e->type) {
    case KeyPress:
    case KeyRelease: return TkpGetKeySym(d, e);
    case ButtonPress:
    case ButtonRelease: return e->xbutton.button;
    case VirtualEvent: return (unsigned long)(uintptr_t)((XVirtualEvent *)e)->name;
    }
    return 0;
}
static unsigned estado_de(XEvent *e) {
    switch (e->type) {
    case KeyPress:
    case KeyRelease:
    case MouseWheelEvent: return e->xkey.state;
    case ButtonPress:
    case ButtonRelease: return e->xbutton.state;
    case MotionNotify: return e->xmotion.state;
    case EnterNotify:
    case LeaveNotify: return e->xcrossing.state;
    case VirtualEvent: return ((XVirtualEvent *)e)->state;
    }
    return 0;
}
static int casa_um(TkDisplay *d, const padrao *p, registro *r) {
    XEvent *e = &r->ev;
    if (e->type != p->tipo) return 0;
    if (p->detalhe && p->detalhe != r->detalhe) return 0;
    unsigned need = p->mods, st = estado_de(e);
    if (need & META_V) need = (need & ~META_V) | (d ? d->metaModMask : Mod1Mask);
    if (need & ALT_V) need = (need & ~ALT_V) | (d ? d->altModMask : Mod2Mask);
    if ((st & need) != need) return 0;
    return 1;
}
static int perto(registro *a, registro *b) {
    XEvent *x = &a->ev, *y = &b->ev;
    long dt = (long)(x->xbutton.time - y->xbutton.time);
    if (dt < 0) dt = -dt;
    if (dt > PERTO_MS) return 0;
    if (x->type == ButtonPress || x->type == ButtonRelease || x->type == MotionNotify) {
        int dx = x->xbutton.x_root - y->xbutton.x_root, dy = x->xbutton.y_root - y->xbutton.y_root;
        if (dx < -PERTO_PX || dx > PERTO_PX || dy < -PERTO_PX || dy > PERTO_PX) return 0;
    }
    return 1;
}
/* casa a sequência contra o anel (do mais novo para trás); 1 se casou */
static int casa_seq(tabela_b *t, TkDisplay *d, const sequencia *q, TkWindow *w) {
    int idx = (t->pos - 1 + ANEL) % ANEL, usados = t->cheio ? ANEL : t->pos;
    int i = q->n - 1;
    registro *ultimo = 0;
    int primeiro = 1;
    for (int k = 0; k < usados && i >= 0; k++, idx = (idx - 1 + ANEL) % ANEL) {
        registro *r = &t->anel[idx];
        const padrao *p = &q->p[i];
        if (r->win != w && !primeiro) return 0;
        if (casa_um(d, p, r)) {
            if (ultimo && p->conta > 1 && !perto(ultimo, r)) return 0;
            ultimo = r;
            i--;
            primeiro = 0;
            continue;
        }
        if (primeiro) return 0;
        /* eventos no meio de uma sequência que podem ser ignorados */
        int te = r->ev.type;
        if (p->tipo == KeyPress || p->tipo == KeyRelease) {
            if (te == ButtonPress || te == ButtonRelease) return 0;
            if (te == KeyPress && !tecla_modificadora(r->detalhe)) return 0;
        } else if (p->tipo == ButtonPress || p->tipo == ButtonRelease) {
            if ((te == KeyPress || te == KeyRelease) && !tecla_modificadora(r->detalhe)) return 0;
            if (te == ButtonPress) return 0;
        } else if (te == p->tipo) return 0;
    }
    return i < 0;
}
static int bits(unsigned m) {
    int n = 0;
    for (; m; m &= m - 1) n++;
    return n;
}
/* a sequência a é mais específica que b? */
static int melhor_que(const sequencia *a, const sequencia *b) {
    if (!b) return 1;
    if (a->n != b->n) return a->n > b->n;
    int ma = 0, mb = 0, da = 0, db = 0;
    for (int i = 0; i < a->n; i++) {
        ma += bits(a->p[i].mods);
        mb += bits(b->p[i].mods);
        da += a->p[i].detalhe != 0;
        db += b->p[i].detalhe != 0;
    }
    if (ma != mb) return ma > mb;
    return da > db;
}
static void anota(tabela_b *t, XEvent *e, TkWindow *w, TkDisplay *d) {
    /* movimentos seguidos na mesma janela ocupam uma só casa */
    int ant = (t->pos - 1 + ANEL) % ANEL;
    if (e->type == MotionNotify && (t->pos || t->cheio) && t->anel[ant].ev.type == MotionNotify && t->anel[ant].win == w) {
        t->anel[ant].ev = *e;
        return;
    }
    t->anel[t->pos].ev = *e;
    t->anel[t->pos].win = w;
    t->anel[t->pos].detalhe = detalhe_de(d, e);
    t->pos = (t->pos + 1) % ANEL;
    if (!t->pos) t->cheio = 1;
}

/* ================================================================ substituições % */
static void anexa(Tcl_DString *ds, const char *v) {
    int flags;
    int n = Tcl_ScanElement(v, &flags);
    char *b = malloc((size_t)n + 1);
    if (!b) return;
    n = Tcl_ConvertElement(v, b, flags | TCL_DONT_USE_BRACES);
    Tcl_DStringAppend(ds, b, n);
    free(b);
}
static const char *nome_detalhe(int d) {
    static const char *const n[] = {"NotifyAncestor", "NotifyVirtual", "NotifyInferior", "NotifyNonlinear",
                                    "NotifyNonlinearVirtual", "NotifyPointer", "NotifyPointerRoot", "NotifyDetailNone"};
    return d >= 0 && d < 8 ? n[d] : "??";
}
static const char *nome_modo(int m) {
    static const char *const n[] = {"NotifyNormal", "NotifyGrab", "NotifyUngrab", "NotifyWhileGrabbed"};
    return m >= 0 && m < 4 ? n[m] : "??";
}
static void expande(const char *script, XEvent *e, TkWindow *w, Tcl_DString *out) {
    char num[64];
    for (const char *p = script; *p;) {
        const char *q = strchr(p, '%');
        if (!q) {
            Tcl_DStringAppend(out, p, -1);
            break;
        }
        Tcl_DStringAppend(out, p, (int)(q - p));
        char c = q[1];
        p = q + (c ? 2 : 1);
        const char *v = "??";
        int t = e->type;
        int com_xy = t == KeyPress || t == KeyRelease || t == ButtonPress || t == ButtonRelease || t == MotionNotify
                     || t == EnterNotify || t == LeaveNotify || t == MouseWheelEvent || t == VirtualEvent;
        switch (c) {
        case '%': v = "%"; break;
        case '#': snprintf(num, sizeof num, "%lu", e->xany.serial); v = num; break;
        case 'a':
            if (t == ConfigureNotify) {
                snprintf(num, sizeof num, "0x%lx", (unsigned long)e->xconfigure.above);
                v = num;
            }
            break;
        case 'b':
            if (t == ButtonPress || t == ButtonRelease) {
                snprintf(num, sizeof num, "%u", e->xbutton.button);
                v = num;
            }
            break;
        case 'c':
            if (t == Expose) {
                snprintf(num, sizeof num, "%d", e->xexpose.count);
                v = num;
            }
            break;
        case 'd':
            if (t == EnterNotify || t == LeaveNotify) v = nome_detalhe(e->xcrossing.detail);
            else if (t == FocusIn || t == FocusOut) v = nome_detalhe(e->xfocus.detail);
            else if (t == VirtualEvent) {
                Tcl_Obj *u = ((XVirtualEvent *)e)->user_data;
                v = u ? Tcl_GetString(u) : "";
            }
            break;
        case 'f':
            if (t == EnterNotify || t == LeaveNotify) v = e->xcrossing.focus ? "1" : "0";
            break;
        case 'h':
            if (t == ConfigureNotify || t == Expose) {
                snprintf(num, sizeof num, "%d", t == Expose ? e->xexpose.height : e->xconfigure.height);
                v = num;
            }
            break;
        case 'i': snprintf(num, sizeof num, "0x%lx", (unsigned long)e->xany.window); v = num; break;
        case 'k':
            if (t == KeyPress || t == KeyRelease || t == MouseWheelEvent) {
                snprintf(num, sizeof num, "%u", (unsigned)e->xkey.keycode);
                v = num;
            }
            break;
        case 'm':
            if (t == EnterNotify || t == LeaveNotify) v = nome_modo(e->xcrossing.mode);
            else if (t == FocusIn || t == FocusOut) v = nome_modo(e->xfocus.mode);
            break;
        case 'o':
            if (t == MapNotify) v = e->xmap.override_redirect ? "1" : "0";
            else if (t == ConfigureNotify) v = e->xconfigure.override_redirect ? "1" : "0";
            else if (t == CreateNotify) v = e->xcreatewindow.override_redirect ? "1" : "0";
            else if (t == ReparentNotify) v = e->xreparent.override_redirect ? "1" : "0";
            break;
        case 'p':
            if (t == CirculateNotify) v = e->xcirculate.place == PlaceOnTop ? "PlaceOnTop" : "PlaceOnBottom";
            break;
        case 's':
            if (com_xy) {
                snprintf(num, sizeof num, "%u", estado_de(e));
                v = num;
            } else if (t == VisibilityNotify) {
                static const char *const vs[] = {"VisibilityUnobscured", "VisibilityPartiallyObscured", "VisibilityFullyObscured"};
                v = e->xvisibility.state >= 0 && e->xvisibility.state < 3 ? vs[e->xvisibility.state] : "??";
            } else if (t == PropertyNotify)
                v = e->xproperty.state == PropertyNewValue ? "NewValue" : "Delete";
            break;
        case 't':
            if (com_xy || t == PropertyNotify) {
                snprintf(num, sizeof num, "%lu", (unsigned long)(t == PropertyNotify ? e->xproperty.time : e->xkey.time));
                v = num;
            }
            break;
        case 'v':
            if (t == ConfigureRequest) {
                snprintf(num, sizeof num, "0x%lx", (unsigned long)e->xconfigurerequest.value_mask);
                v = num;
            }
            break;
        case 'w':
            if (t == ConfigureNotify || t == Expose) {
                snprintf(num, sizeof num, "%d", t == Expose ? e->xexpose.width : e->xconfigure.width);
                v = num;
            }
            break;
        case 'x':
        case 'y':
            if (com_xy) {
                snprintf(num, sizeof num, "%d", c == 'x' ? e->xkey.x : e->xkey.y);
                v = num;
            } else if (t == ConfigureNotify) {
                snprintf(num, sizeof num, "%d", c == 'x' ? e->xconfigure.x : e->xconfigure.y);
                v = num;
            } else if (t == Expose) {
                snprintf(num, sizeof num, "%d", c == 'x' ? e->xexpose.x : e->xexpose.y);
                v = num;
            }
            break;
        case 'A':
            if (t == KeyPress || t == KeyRelease) {
                Tcl_DString ds;
                TkpGetString(w, e, &ds);
                anexa(out, Tcl_DStringValue(&ds));
                Tcl_DStringFree(&ds);
                continue;
            }
            break;
        case 'B':
            if (t == ConfigureNotify) {
                snprintf(num, sizeof num, "%d", e->xconfigure.border_width);
                v = num;
            }
            break;
        case 'D':
            if (t == MouseWheelEvent) {
                snprintf(num, sizeof num, "%d", (int)e->xkey.keycode);
                v = num;
            }
            break;
        case 'E': v = e->xany.send_event ? "1" : "0"; break;
        case 'K':
        case 'N':
            if (t == KeyPress || t == KeyRelease) {
                KeySym ks = TkpGetKeySym(w->dispPtr, e);
                if (c == 'N') {
                    snprintf(num, sizeof num, "%lu", (unsigned long)ks);
                    v = num;
                } else {
                    const char *n = mos_tk13_nome_keysym(ks);
                    v = n ? n : "??";
                }
            }
            break;
        case 'P':
            if (t == PropertyNotify) {
                const char *n = Tk_GetAtomName((Tk_Window)w, e->xproperty.atom);
                v = n ? n : "??";
            }
            break;
        case 'R':
            if (com_xy) {
                snprintf(num, sizeof num, "0x%lx", (unsigned long)e->xkey.root);
                v = num;
            }
            break;
        case 'S':
            if (com_xy) {
                snprintf(num, sizeof num, "0x%lx", (unsigned long)e->xkey.subwindow);
                v = num;
            }
            break;
        case 'T': snprintf(num, sizeof num, "%d", t); v = num; break;
        case 'W': v = w && w->pathName ? w->pathName : "??"; break;
        case 'X':
        case 'Y':
            if (com_xy) {
                snprintf(num, sizeof num, "%d", c == 'X' ? e->xkey.x_root : e->xkey.y_root);
                v = num;
            }
            break;
        case 0: v = "%"; break;
        default: v = "??"; break;
        }
        anexa(out, v);
    }
}

/* ================================================================ despacho */
void Tk_BindEvent(Tk_BindingTable bindingTable, XEvent *eventPtr, Tk_Window tkwin, int numObjects, ClientData *objectPtr) {
    tabela_b *t = (tabela_b *)bindingTable;
    TkWindow *w = TKW(tkwin);
    if (!t || !w) return;
    TkDisplay *d = w->dispPtr;
    if (d && d->bindInfoStale) TkpInitKeymapInfo(d);
    /* eventos de teclas modificadoras não disparam KeyPress sem detalhe? disparam: o Tk só os ignora no meio
     * de sequências */
    anota(t, eventPtr, w, d);
    struct TkBindInfo_ *bi = w->mainPtr ? bind_info(w->mainPtr) : 0;
    /* virtuais que casam com o evento físico */
    Tk_Uid virtuais[16];
    int nv = 0;
    if (eventPtr->type != VirtualEvent && bi)
        for (virt *v = bi->virts; v && nv < 16; v = v->prox)
            for (sequencia *s = v->fisicas; s; s = s->prox)
                if (casa_seq(t, d, s, w)) {
                    virtuais[nv++] = v->nome;
                    break;
                }
    Tcl_Interp *interp = t->interp;
    ativo at = {w, 0, pilha_ativos};
    pilha_ativos = &at;
    Tcl_Preserve((ClientData)interp);
    for (int i = 0; i < numObjects && !at.morta; i++) {
        objeto *o = acha_obj(t, objectPtr[i], 0);
        if (!o) continue;
        sequencia *melhor = 0;
        for (sequencia *s = o->seqs; s; s = s->prox) {
            if (s->virtual) continue;
            if (casa_seq(t, d, s, w) && melhor_que(s, melhor)) melhor = s;
        }
        if (!melhor)
            for (sequencia *s = o->seqs; s; s = s->prox) {
                if (!s->virtual) continue;
                Tk_Uid nome = (Tk_Uid)(uintptr_t)s->p[0].detalhe;
                if (eventPtr->type == VirtualEvent) {
                    if (((XVirtualEvent *)eventPtr)->name == nome) melhor = s;
                } else
                    for (int k = 0; k < nv; k++)
                        if (virtuais[k] == nome) melhor = s;
                if (melhor) break;
            }
        if (!melhor) continue;
        int r;
        if (melhor->eval) {
            KeySym ks = (eventPtr->type == KeyPress || eventPtr->type == KeyRelease) ? TkpGetKeySym(d, eventPtr) : NoSymbol;
            r = melhor->eval(melhor->cd, interp, eventPtr, tkwin, ks);
        } else {
            Tcl_DString ds;
            Tcl_DStringInit(&ds);
            expande(melhor->script ? melhor->script : "", eventPtr, w, &ds);
            r = Tcl_EvalEx(interp, Tcl_DStringValue(&ds), Tcl_DStringLength(&ds), TCL_EVAL_GLOBAL);
            Tcl_DStringFree(&ds);
        }
        if (r == TCL_BREAK) break;
        if (r == TCL_ERROR) {
            Tcl_AddErrorInfo(interp, "\n    (command bound to event)");
            Tcl_BackgroundError(interp);
        }
    }
    Tcl_Release((ClientData)interp);
    pilha_ativos = at.ant;
}
void TkBindEventProc(TkWindow *winPtr, XEvent *eventPtr) {
    if (!winPtr->mainPtr || !winPtr->pathName) return;
    ClientData objs[32], *lista = objs;
    int n;
    if (winPtr->numTags && winPtr->tagPtr) {
        n = winPtr->numTags;
        if (n > 32) lista = malloc(sizeof(ClientData) * (size_t)n);
        for (int i = 0; i < n; i++) {
            const char *s = (const char *)winPtr->tagPtr[i];
            /* nome de janela: o Uid do caminho dela */
            lista[i] = (ClientData)(s[0] == '.' ? Tk_GetUid(s) : s);
        }
    } else {
        n = 0;
        objs[n++] = (ClientData)Tk_GetUid(winPtr->pathName);
        objs[n++] = (ClientData)winPtr->classUid;
        TkWindow *t = winPtr;
        while (t && !(t->flags & TK_TOP_LEVEL)) t = t->parentPtr;
        if (t && t != winPtr) objs[n++] = (ClientData)Tk_GetUid(t->pathName);
        objs[n++] = (ClientData)Tk_GetUid("all");
    }
    Tk_BindEvent(winPtr->mainPtr->bindingTable, eventPtr, (Tk_Window)winPtr, n, lista);
    if (lista != objs) free(lista);
}
void TkBindInit(TkMainInfo *mainPtr) {
    mainPtr->bindingTable = Tk_CreateBindingTable(mainPtr->interp);
    bind_info(mainPtr);
}
void TkBindFree(TkMainInfo *mainPtr) {
    Tk_DeleteBindingTable(mainPtr->bindingTable);
    mainPtr->bindingTable = 0;
    struct TkBindInfo_ *bi = (struct TkBindInfo_ *)mainPtr->bindInfo;
    if (bi) {
        while (bi->virts) {
            virt *v = bi->virts;
            bi->virts = v->prox;
            while (v->fisicas) {
                sequencia *q = v->fisicas;
                v->fisicas = q->prox;
                libera_seq(q);
            }
            free(v);
        }
        free(bi);
        mainPtr->bindInfo = 0;
    }
}
void TkBindDeadWindow(TkWindow *winPtr) {
    /* para o despacho em curso dessa janela e apaga os bindings do nome dela */
    for (ativo *a = pilha_ativos; a; a = a->ant)
        if (a->w == winPtr) a->morta = 1;
    if (winPtr->mainPtr && winPtr->mainPtr->bindingTable && winPtr->pathName)
        Tk_DeleteAllBindings(winPtr->mainPtr->bindingTable, (ClientData)Tk_GetUid(winPtr->pathName));
    tabela_b *t = winPtr->mainPtr ? (tabela_b *)winPtr->mainPtr->bindingTable : 0;
    if (t)
        for (int i = 0; i < ANEL; i++)
            if (t->anel[i].win == winPtr) t->anel[i].win = 0;
}
void mos_tk13_bind_janela(TkWindow *w, XEvent *ev) { TkBindEventProc(w, ev); }

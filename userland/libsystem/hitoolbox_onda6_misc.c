/*
 * mOS libSystem — HIToolbox (onda 6): o resto do Carbon clássico que não é janela nem controle.
 *   KeyTranslate com o layout US (KCHR embutido, com as teclas mortas ´ ` ˆ ˜ ¨) ou com o 'KCHR' que o app passar;
 *   IsCmdChar; TSM (documentos de entrada com propriedades, ativo, janela de entrada); SendTextInputEvent ao foco;
 *   Help Tags (ligado/desligado e atraso); LM* (limiares de repetição do teclado, tipo do teclado); GetDblTime/
 *   GetCaretTime pelas preferências; GetGrayRgn; GetApplicationScript; escala (HIGetScaleFactor/HISizeConvert);
 *   HIDictionaryWindowShow pelo DictionaryServices do mOS; CreateTypeStringWithOSType; acessibilidade de HIObjects
 *   (AXUIElement com identificador de 64 bits) e descrições padrão de papéis e ações; Debug* no stderr.
 */
#include "hitoolbox_onda6.h"
#include "../../kernel/include/compat_gui.h"

typedef char **h6m_Handle;
int snprintf(char *b, size_t n, const char *fmt, ...);
h6m_Handle NewHandle(long size);
id h6dlg_new_text(h6_R f, id text, int editable);   /* hitoolbox_onda6_dialogs.c */
id NSAccessibilityCreateAXUIElementRef(id element);  /* appkit_ax.c */
int cx_ax_kind_id(id obj, int *kind, int *idn);
int cx_ax_is_element(id e);
void cx_ax_note_view(id obj, const char *note);      /* axobserver.c */
typedef struct { long loc, len; } h6m_range;         /* CFRange */
id DCSCopyTextDefinition(id dict, id text, h6m_range range);   /* dcs.c */
h6m_range DCSGetTermRangeInString(id dict, id text, long offset);
void *GetMainEventQueue(void);                       /* carbon_events.c */
int GetNumEventsInQueue(void *q);
cc_event *FindSpecificEventInQueue(void *q, u8 (*cmp)(cc_event *e, void *data), void *data);

static id defaults(void) { return MSG0(id, (id)h6_cls("NSUserDefaults"), "standardUserDefaults"); }
static int has_default(const char *k) { id d = defaults(); return d && MSG(id, d, "objectForKey:", cx_str(k)) != 0; }
static double default_d(const char *k) { return MSG(double, defaults(), "doubleForKey:", cx_str(k)); }
static int pt_br(void) { const char *l = cx_locale_id(); return l && l[0] == 'p' && l[1] == 't'; }

/* ================================================================ KeyTranslate */
/* layout US (MacRoman), teclas 0..50 (ANSI); 0 na tabela de Option = tecla morta */
static const u8 h6m_kplain[51] = {
    'a', 's', 'd', 'f', 'h', 'g', 'z', 'x', 'c', 'v', 0xA4, 'b', 'q', 'w', 'e', 'r', 'y', 't', '1', '2', '3', '4', '6',
    '5', '=', '9', '7', '-', '8', '0', ']', 'o', 'u', '[', 'i', 'p', '\r', 'l', 'j', '\'', 'k', ';', '\\', ',', '/',
    'n', 'm', '.', '\t', ' ', '`'};
static const u8 h6m_kshift[51] = {
    'A', 'S', 'D', 'F', 'H', 'G', 'Z', 'X', 'C', 'V', 0xB1, 'B', 'Q', 'W', 'E', 'R', 'Y', 'T', '!', '@', '#', '$', '^',
    '%', '+', '(', '&', '_', '*', ')', '}', 'O', 'U', '{', 'I', 'P', '\r', 'L', 'J', '"', 'K', ':', '|', '<', '?',
    'N', 'M', '>', '\t', ' ', '~'};
static const u8 h6m_kopt[51] = {
    0x8C, 0xA7, 0xB6, 0xC4, 0xFA, 0xA9, 0xBD, 0xC5, 0x8D, 0xC3, 0xA4, 0xBA, 0xCF, 0xB7, 0, 0xA8, 0xB4, 0xA0, 0xC1, 0xAA,
    0xA3, 0xA2, 0xA4, 0xB0, 0xAD, 0xBB, 0xA6, 0xD0, 0xA5, 0xBC, 0xD4, 0xBF, 0, 0xD2, 0, 0xB9, '\r', 0xC2, 0xC6, 0xBE,
    0xFB, 0xC9, 0xC7, 0xB2, 0xD6, 0, 0xB5, 0xB3, '\t', 0xCA, 0};
static const u8 h6m_koptshift[51] = {
    0x81, 0xEA, 0xEB, 0xEC, 0xEE, 0xFD, 0xFC, 0xFE, 0x82, 0xD7, 0xB1, 0xF5, 0xCE, 0xE3, 0xAB, 0xE4, 0xE7, 0xFF, 0xDA,
    0xDB, 0xDC, 0xDD, 0xDF, 0xDE, 0xB1, 0xE1, 0xE0, 0xD1, 0xA1, 0xE2, 0xD5, 0xAF, 0xAC, 0xD3, 0xF6, 0xB8, '\r', 0xF1,
    0xEF, 0xAE, 0xF0, 0xF2, 0xC8, 0xF8, 0xC0, 0xF7, 0xE5, 0xF9, '\t', 0xCA, 0x60};
/* teclas mortas (Option + tecla): o acento sozinho e as combinações */
static const struct { u8 key, alone; const char *from; const u8 *to; } h6m_dead[] = {
    {14, 0xAB, "aeiouAEIOU", (const u8 *)"\x87\x8E\x92\x97\x9C\xE7\x83\xEA\xEE\xF2"},           /* ´ */
    {50, 0x60, "aeiouAEIOU", (const u8 *)"\x88\x8F\x93\x98\x9D\xCB\xE9\xED\xF1\xF4"},           /* ` */
    {34, 0xF6, "aeiouAEIOU", (const u8 *)"\x89\x90\x94\x99\x9E\xE5\xE6\xEB\xEF\xF3"},           /* ˆ */
    {45, 0xF7, "aonAON", (const u8 *)"\x8B\x9B\x96\xCC\xCD\x84"},                               /* ˜ */
    {32, 0xAC, "aeiouyAEIOUY", (const u8 *)"\x8A\x91\x95\x9A\x9F\xD8\x80\xE8\xEC\x85\x86\xD9"}, /* ¨ */
};
#define H6M_NDEAD ((int)(sizeof h6m_dead / sizeof h6m_dead[0]))

/* teclas fora do bloco de letras: o mesmo código em todas as tabelas */
static int special_key(int kc) {
    switch (kc) {
    case 36: return '\r';
    case 48: return '\t';
    case 49: return ' ';
    case 51: return 0x08;         /* delete */
    case 52: case 76: return 0x03;   /* enter */
    case 53: case 71: return 0x1B;   /* esc, clear */
    case 65: return '.';
    case 67: return '*';
    case 69: return '+';
    case 75: return '/';
    case 78: return '-';
    case 81: return '=';
    case 82: return '0';
    case 83: case 84: case 85: case 86: case 87: case 88: case 89: return '1' + (kc - 83);
    case 91: return '8';
    case 92: return '9';
    case 96: case 97: case 98: case 99: case 100: case 101: case 103: case 105: case 106: case 107: case 109:
    case 111: case 113: case 118: case 120: case 122: return 0x10;   /* teclas de função */
    case 114: return 0x05;        /* help */
    case 115: return 0x01;        /* home */
    case 116: return 0x0B;        /* page up */
    case 117: return 0x7F;        /* forward delete */
    case 119: return 0x04;        /* end */
    case 121: return 0x0C;        /* page down */
    case 123: return 0x1C;        /* ← */
    case 124: return 0x1D;        /* → */
    case 125: return 0x1F;        /* ↓ */
    case 126: return 0x1E;        /* ↑ */
    default: return -1;
    }
}
/* modificadores do byte alto (Events.h >> 8): 1 cmd, 2 shift, 4 caps, 8 option, 16 control, 32/64/128 direitos */
static u32 builtin_translate(int kc, u8 mods, u32 *state, int up) {
    int shift = (mods & 0x22) != 0, caps = (mods & 0x04) != 0, opt = (mods & 0x48) != 0, ctrl = (mods & 0x90) != 0;
    if (mods & 0x01) opt = 0;     /* com Command o US usa as tabelas sem Option */
    int sp = special_key(kc);
    int ch;
    if (sp >= 0) ch = sp;
    else if (kc <= 50) {
        if (opt) ch = shift ? h6m_koptshift[kc] : h6m_kopt[kc];
        else {
            ch = shift ? h6m_kshift[kc] : h6m_kplain[kc];
            if (caps && !shift && ch >= 'a' && ch <= 'z') ch -= 32;
        }
        if (opt && !shift && ch == 0) {   /* tecla morta */
            if (up) return 0;
            u32 prev = *state;
            for (int i = 0; i < H6M_NDEAD; i++)
                if (h6m_dead[i].key == kc) {
                    if (prev) { *state = 0; return ((u32)h6m_dead[prev - 1].alone << 16) | h6m_dead[i].alone; }
                    *state = (u32)(i + 1);
                    return 0;
                }
            ch = 0;
        }
        if (ctrl && !opt) {
            int b = h6m_kplain[kc];
            if (b >= 'a' && b <= 'z') ch = b & 0x1F;
            else if (b == '[' || b == '\\' || b == ']') ch = b & 0x1F;
        }
    } else ch = 0;
    if (up) return (u32)(ch & 0xFF);   /* soltar a tecla não consome a tecla morta */
    if (*state) {
        int d = (int)*state - 1;
        *state = 0;
        if (d >= 0 && d < H6M_NDEAD) {
            if (ch == ' ') return h6m_dead[d].alone;
            for (int i = 0; h6m_dead[d].from[i]; i++)
                if ((u8)h6m_dead[d].from[i] == ch) return h6m_dead[d].to[i];
            return ((u32)h6m_dead[d].alone << 16) | (u32)(ch & 0xFF);   /* sem combinação: o acento e o caractere */
        }
    }
    return (u32)(ch & 0xFF);
}
static u16 be16(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
/* 'KCHR': versão, 256 índices de tabela por modificador, n tabelas de 128, registros de tecla morta
 * {tabela, tecla, n, n pares (gatilho, resultado), par sem combinação} */
static int kchr_sane(const u8 *k) {
    u16 nt = be16(k + 258);
    if (nt == 0 || nt > 64) return 0;
    for (int i = 0; i < 256; i++) if (k[2 + i] >= nt) return 0;
    return 1;
}
static u32 kchr_translate(const u8 *k, int kc, u8 mods, u32 *state, int up) {
    u16 nt = be16(k + 258);
    const u8 *tables = k + 260;
    int t = k[2 + mods];
    u8 ch = tables[t * 128 + kc];
    const u8 *dk = tables + nt * 128;
    int ndead = (i16)be16(dk);
    dk += 2;
    if (up) return ch;
    if (ch == 0) {                /* pode ser tecla morta desta tabela */
        const u8 *p = dk;
        for (int i = 0; i < ndead && i < 256; i++) {
            int n = (i16)be16(p + 2);
            if (n < 0 || n > 256) break;
            if (p[0] == t && p[1] == kc) {
                if (*state) {     /* duas mortas: o acento da primeira e o desta */
                    const u8 *q = (const u8 *)(long)*state;
                    *state = 0;
                    int qn = (i16)be16(q + 2);
                    return ((u32)q[4 + 2 * qn + 1] << 16) | p[4 + 2 * n + 1];
                }
                *state = (u32)(long)p;   /* o estado guarda o registro (o KCHR fica residente enquanto o app usa) */
                return 0;
            }
            p += 4 + 2 * n + 2;
        }
    }
    if (*state) {
        const u8 *p = (const u8 *)(long)*state;
        *state = 0;
        int n = (i16)be16(p + 2);
        for (int i = 0; i < n; i++) if (p[4 + 2 * i] == ch) return p[4 + 2 * i + 1];
        return ((u32)p[4 + 2 * n + 1] << 16) | ch;
    }
    return ch;
}
/* o estado de um KCHR do app guarda o ponteiro do registro: só cabe em 32 bits; acima disso, o estado volta a ser o
 * índice da tecla morta do layout embutido */
u32 KeyTranslate(const void *transData, u16 keycode, u32 *state) {
    u32 dummy = 0;
    if (!state) state = &dummy;
    int kc = keycode & 0x7F, up = (keycode & 0x80) != 0;
    u8 mods = (u8)(keycode >> 8);
    const u8 *k = transData;
    if (k && (u64)(long)k < 0x100000000ULL && kchr_sane(k)) return kchr_translate(k, kc, mods, state, up);
    return builtin_translate(kc, mods, state, up);
}

H6_PACK_BEGIN
typedef struct { u16 what; unsigned long message; u32 when; h6_Point where; u16 modifiers; } h6m_EventRecord;
H6_PACK_END
Boolean IsCmdChar(const h6m_EventRecord *event, i16 test) {
    if (!event || !(event->modifiers & 0x100)) return 0;
    if (event->what != 3 && event->what != 5) return 0;   /* keyDown / autoKey */
    u8 ch = (u8)(event->message & 0xFF);
    /* com Command o caractere da mensagem já vem sem Shift no Mac; confere também pela tecla traduzida sem Command */
    if (ch == (u8)test) return 1;
    u32 st = 0;
    u16 kc = (u16)((event->message >> 8) & 0x7F) | (u16)(event->modifiers & 0xFE00);
    u32 r = KeyTranslate(0, kc, &st) & 0xFF;
    return r == (u8)test;
}

/* ================================================================ Text Services Manager */
enum {
    H6M_tsmInvalidDocIDErr = -2505, H6M_tsmDocNotActiveErr = -2507, H6M_tsmUnsupportedTypeErr = -2518,
    H6M_tsmDocPropertyNotFoundErr = -2528, H6M_tsmDocPropertyBufferTooSmallErr = -2529
};
#define H6M_kTextServiceDocumentInterfaceType 0x74737663u   /* 'tsvc' */
#define H6M_kTSMTEDocumentInterfaceType 0x746d5445u        /* 'tmTE' */
#define H6M_kUnicodeDocumentInterfaceType 0x75646f63u      /* 'udoc' */
#define H6M_kTSMDocumentRefconPropertyTag 0x72656663u      /* 'refc' */
#define H6M_kTSMDocumentUseFloatingWindowPropertyTag 0x7573776du   /* 'uswm' */

typedef struct h6m_tprop { struct h6m_tprop *next; u32 tag; u32 size; u8 data[]; } h6m_tprop;
typedef struct h6m_tsmdoc {
    struct h6m_tsmdoc *next;
    u32 magic;
    u32 ifaces[3];
    int nifaces;
    long refcon;
    int use_input_window;
    h6m_tprop *props;
} h6m_tsmdoc;
#define H6M_TSM_MAGIC 0x74736d64u
static h6m_tsmdoc *g_docs, *g_active;
static int g_use_input_window;    /* UseInputWindow(NULL, ...): vale para todos os documentos */

static h6m_tsmdoc *doc_ok(const void *d) {
    for (h6m_tsmdoc *x = g_docs; x; x = x->next) if (x == d && x->magic == H6M_TSM_MAGIC) return x;
    return 0;
}
static h6m_tprop **prop_slot(h6m_tsmdoc *d, u32 tag) {
    h6m_tprop **pp = &d->props;
    while (*pp && (*pp)->tag != tag) pp = &(*pp)->next;
    return pp;
}
/* TSMSetDocumentProperty / TSMRemoveDocumentProperty / TSMGetActiveDocument (vscode_frameworks.c e appkit_carbon.c)
 * podem usar estes */
OSStatus h6_tsm_set_property(void *doc, u32 tag, u32 size, const void *data) {
    h6m_tsmdoc *d = doc_ok(doc);
    if (!d) return H6M_tsmInvalidDocIDErr;
    if (size && !data) return paramErr;
    h6m_tprop **pp = prop_slot(d, tag);
    h6m_tprop *np = malloc(sizeof *np + size);
    if (!np) return h6_memFullErr;
    np->tag = tag; np->size = size;
    if (size) memcpy(np->data, data, size);
    if (*pp) { np->next = (*pp)->next; free(*pp); } else np->next = 0;
    *pp = np;
    return noErr;
}
OSStatus h6_tsm_remove_property(void *doc, u32 tag) {
    h6m_tsmdoc *d = doc_ok(doc);
    if (!d) return H6M_tsmInvalidDocIDErr;
    h6m_tprop **pp = prop_slot(d, tag);
    if (!*pp) return H6M_tsmDocPropertyNotFoundErr;
    h6m_tprop *x = *pp;
    *pp = x->next;
    free(x);
    return noErr;
}
void *h6_tsm_active_document(void) { return g_active; }

i16 NewTSMDocument(i16 numOfInterface, const u32 *supportedInterfaceTypes, void **idocID, long refcon) {
    if (!idocID) return paramErr;
    *idocID = 0;
    if (numOfInterface <= 0 || !supportedInterfaceTypes) return paramErr;
    h6m_tsmdoc *d = calloc(1, sizeof *d);
    if (!d) return h6_memFullErr;
    for (int i = 0; i < numOfInterface; i++) {
        u32 t = supportedInterfaceTypes[i];
        /* o TSMTE (TextEdit) só existe em 32 bits: o macOS de 64 bits recusa o tipo */
        if (t != H6M_kTextServiceDocumentInterfaceType && t != H6M_kUnicodeDocumentInterfaceType) { free(d); return H6M_tsmUnsupportedTypeErr; }
        int dup = 0;
        for (int k = 0; k < d->nifaces; k++) if (d->ifaces[k] == t) dup = 1;
        if (!dup && d->nifaces < 3) d->ifaces[d->nifaces++] = t;
    }
    d->magic = H6M_TSM_MAGIC;
    d->refcon = refcon;
    d->use_input_window = g_use_input_window;
    d->next = g_docs; g_docs = d;
    /* as propriedades de tipo (somente leitura) e o refcon */
    for (int k = 0; k < d->nifaces; k++) h6_tsm_set_property(d, d->ifaces[k], sizeof refcon, &refcon);
    h6_tsm_set_property(d, H6M_kTSMDocumentRefconPropertyTag, sizeof refcon, &refcon);
    if (d->use_input_window) { Boolean b = 1; h6_tsm_set_property(d, H6M_kTSMDocumentUseFloatingWindowPropertyTag, 1, &b); }
    *idocID = d;
    return noErr;
}
i16 ActivateTSMDocument(void *idocID) {
    h6m_tsmdoc *d = doc_ok(idocID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    g_active = d;                 /* o anterior deixa de ser o ativo */
    return noErr;
}
i16 DeactivateTSMDocument(void *idocID) {
    h6m_tsmdoc *d = doc_ok(idocID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    if (g_active != d) return H6M_tsmDocNotActiveErr;
    g_active = 0;
    return noErr;
}
/* confirma o texto em composição: os métodos de entrada do mOS entregam o texto já confirmado (kEventTextInput
 * UnicodeForKeyEvent), então não há área ativa a fechar */
i16 FixTSMDocument(void *idocID) {
    h6m_tsmdoc *d = doc_ok(idocID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    if (g_active != d) return H6M_tsmDocNotActiveErr;
    return noErr;
}
i16 DeleteTSMDocument(void *idocID) {
    h6m_tsmdoc *d = doc_ok(idocID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    if (g_active == d) g_active = 0;
    for (h6m_tsmdoc **pp = &g_docs; *pp; pp = &(*pp)->next) if (*pp == d) { *pp = d->next; break; }
    while (d->props) { h6m_tprop *x = d->props; d->props = x->next; free(x); }
    d->magic = 0;
    free(d);
    return noErr;
}
static void set_input_window(h6m_tsmdoc *d, int use) {
    d->use_input_window = use;
    if (use) { Boolean b = 1; h6_tsm_set_property(d, H6M_kTSMDocumentUseFloatingWindowPropertyTag, 1, &b); }
    else h6_tsm_remove_property(d, H6M_kTSMDocumentUseFloatingWindowPropertyTag);
}
i16 UseInputWindow(void *idocID, Boolean useWindow) {
    if (!idocID) {                /* NULL: todos os documentos do app, inclusive os próximos */
        g_use_input_window = useWindow != 0;
        for (h6m_tsmdoc *d = g_docs; d; d = d->next) set_input_window(d, useWindow != 0);
        return noErr;
    }
    h6m_tsmdoc *d = doc_ok(idocID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    set_input_window(d, useWindow != 0);
    return noErr;
}
OSStatus TSMGetDocumentProperty(void *docID, u32 propertyTag, u32 bufferSize, u32 *actualSize, void *propertyBuffer) {
    h6m_tsmdoc *d = doc_ok(docID);
    if (!d) return H6M_tsmInvalidDocIDErr;
    h6m_tprop *p = *prop_slot(d, propertyTag);
    if (!p) return H6M_tsmDocPropertyNotFoundErr;
    if (actualSize) *actualSize = p->size;
    if (!propertyBuffer) return noErr;   /* só o tamanho */
    if (bufferSize < p->size) return H6M_tsmDocPropertyBufferTooSmallErr;
    memcpy(propertyBuffer, p->data, p->size);
    return noErr;
}

/* kEventClassTextInput ao foco do teclado: a vista com o foco da janela de cima, a janela, ou o app */
OSStatus SendTextInputEvent(cc_event *inEvent) {
    if (!inEvent || inEvent->cls != 0x74657874u /* 'text' */) return paramErr;
    void *t = GetApplicationEventTarget();
    id w = NSApp ? MSG0(id, NSApp, "keyWindow") : 0;
    if (w) {
        h6_win *wi = h6_wininfo(w);
        h6_rec *r = wi && wi->focus ? h6_get(wi->focus, H6_K_VIEW) : 0;
        if (!r) r = h6_get(w, H6_K_WIN);
        if (r) t = &r->tgt;
    }
    return SendEventToEventTarget(inEvent, t);
}

/* ================================================================ Help Tags */
static int g_tags_on = 1, g_tag_delay_set;
static i32 g_tag_delay_ms;
Boolean HMAreHelpTagsDisplayed(void) { return (Boolean)g_tags_on; }
OSStatus HMSetHelpTagsDisplayed(Boolean inDisplayTags) { g_tags_on = inDisplayTags != 0; return noErr; }
int h6_hm_tags_enabled(void) { return g_tags_on; }   /* para quem mostra as etiquetas (dicas do AppKit) */
OSStatus HMSetTagDelay(i32 inDelay) {
    /* Duration: positivo em milissegundos, negativo em microssegundos */
    if (inDelay < 0) inDelay = -(inDelay / 1000);
    g_tag_delay_ms = inDelay;
    g_tag_delay_set = 1;
    return noErr;
}
OSStatus HMGetTagDelay(i32 *outDelay) {
    if (!outDelay) return paramErr;
    if (g_tag_delay_set) *outDelay = g_tag_delay_ms;
    else *outDelay = has_default("NSInitialToolTipDelay") ? (i32)default_d("NSInitialToolTipDelay") : 1000;
    return noErr;
}

/* ================================================================ Low Memory */
u8 h6_lm_kbd_type = 40;           /* kKeyboardANSI do USB (o que o LMGetKbdType de vscode_frameworks.c devolve) */
u8 h6_lm_kbd_last = 0;
static int g_kthresh = -1, g_krthresh = -1;
void LMSetKbdType(u8 v) { h6_lm_kbd_type = v; }
void LMSetKbdLast(u8 v) { h6_lm_kbd_last = v; }
/* InitialKeyRepeat/KeyRepeat do macOS vêm em unidades de 15 ms; os limiares do Carbon em ticks (1/60 s) */
static i16 ticks15(const char *k, i16 def) {
    if (!has_default(k)) return def;
    double t = default_d(k) * 15.0 / (1000.0 / 60.0);
    return (i16)(t < 1 ? 1 : t > 32767 ? 32767 : t + 0.5);
}
i16 LMGetKeyThresh(void) { return g_kthresh >= 0 ? (i16)g_kthresh : ticks15("InitialKeyRepeat", 22); }
i16 LMGetKeyRepThresh(void) { return g_krthresh >= 0 ? (i16)g_krthresh : ticks15("KeyRepeat", 5); }
void LMSetKeyThresh(i16 v) { g_kthresh = v < 0 ? 0 : v; }
void LMSetKeyRepThresh(i16 v) { g_krthresh = v < 0 ? 0 : v; }

/* ================================================================ tempos, região cinza, script */
u32 GetDblTime(void) {
    double s = has_default("com.apple.mouse.doubleClickThreshold") ? default_d("com.apple.mouse.doubleClickThreshold") : 0.5;
    if (s <= 0) s = 0.5;
    return (u32)(s * 60 + 0.5);
}
u32 GetCaretTime(void) {
    /* NSTextInsertionPointBlinkPeriodOn em ms; o padrão do Carbon é 32 ticks */
    if (has_default("NSTextInsertionPointBlinkPeriodOn")) {
        double ms = default_d("NSTextInsertionPointBlinkPeriodOn");
        if (ms > 0) return (u32)(ms * 60 / 1000 + 0.5);
    }
    return 32;
}
/* região retangular da área de trabalho (tela única do mOS, com a barra de menus) no formato do QuickDraw:
 * rgnSize (10 = só o retângulo) e rgnBBox */
static h6m_Handle g_gray;
void *GetGrayRgn(void) {
    gui_wininfo_t i = {1440, 876, 0, 0};
    SYS1(GUI_SCREEN, &i);
    if (!g_gray) g_gray = NewHandle(10);
    if (!g_gray || !*g_gray) return 0;
    struct rgn { u16 size; h6_Rect bbox; } *r = (struct rgn *)*g_gray;   /* 10 bytes, sem preenchimento */
    r->size = 10;
    r->bbox.top = 0; r->bbox.left = 0;
    r->bbox.bottom = (i16)h6_screen_h(); r->bbox.right = (i16)i.w;
    return g_gray;
}
/* o script do app pela língua dele; as línguas do mOS (pt, en, es, fr, de, it) são todas do script romano */
i16 GetApplicationScript(void) {
    const char *l = cx_locale_id();
    if (l && l[0] == 'j' && l[1] == 'a') return 1;    /* smJapanese */
    if (l && l[0] == 'z' && l[1] == 'h') return (l[2] == '-' && (l[3] == 'T' || l[3] == 'H')) ? 2 : 25;   /* smTradChinese / smSimpChinese */
    if (l && l[0] == 'k' && l[1] == 'o') return 3;    /* smKorean */
    if (l && l[0] == 'a' && l[1] == 'r') return 4;    /* smArabic */
    if (l && l[0] == 'h' && l[1] == 'e') return 5;    /* smHebrew */
    if (l && l[0] == 'e' && l[1] == 'l') return 6;    /* smGreek */
    if (l && l[0] == 'r' && l[1] == 'u') return 7;    /* smCyrillic */
    if (l && l[0] == 't' && l[1] == 'h') return 21;   /* smThai */
    return 0;                     /* smRoman */
}

/* ================================================================ escala */
double HIGetScaleFactor(void) {
    id s = MSG0(id, (id)h6_cls("NSScreen"), "mainScreen");
    double f = s ? MSG0(double, s, "backingScaleFactor") : 1.0;
    return f > 0 ? f : 1.0;
}
typedef struct { double w, h; } h6m_size;
/* pontos (72 dpi globais) por unidade de cada espaço */
static int to_points(h6m_size *s, u32 space, void *obj, int inverse) {
    switch (space) {
    case 1: return 1;             /* kHICoordSpace72DPIGlobal */
    case 2: {                     /* kHICoordSpaceScreenPixel */
        double f = HIGetScaleFactor();
        if (inverse) { s->w *= f; s->h *= f; } else { s->w /= f; s->h /= f; }
        return 1;
    }
    case 3: {                     /* kHICoordSpaceWindow: a escala da janela (HIWindowGetScaleMode) */
        h6_win *wi = obj ? h6_wininfo(obj) : 0;
        if (!wi) return 0;
        double f = wi->scale > 0 ? wi->scale : 1.0;
        if (inverse) { s->w /= f; s->h /= f; } else { s->w *= f; s->h *= f; }
        return 1;
    }
    case 4: {                     /* kHICoordSpaceView: pelo convertRect da vista até a janela, depois a janela */
        if (!obj || !h6_viewinfo(obj)) return 0;
        h6_R r = {0, 0, s->w, s->h};
        h6_R o = ((h6_R (*)(id, SEL, h6_R, id))objc_msgSend_stret)((id)obj, sel_registerName(inverse ? "convertRect:fromView:" : "convertRect:toView:"), r, (id)0);
        s->w = o.w; s->h = o.h;
        id w = MSG0(id, (id)obj, "window");
        return w ? to_points(s, 3, w, inverse) : 1;
    }
    default: return 0;
    }
}
void HISizeConvert(h6m_size *ioSize, u32 inSourceSpace, void *inSourceObject, u32 inDestinationSpace, void *inDestinationObject) {
    if (!ioSize) return;
    h6m_size s = *ioSize;
    /* espaço desconhecido ou sem o objeto que ele pede: o tamanho fica como veio */
    if (!to_points(&s, inSourceSpace, inSourceObject, 0)) return;
    if (!to_points(&s, inDestinationSpace, inDestinationObject, 1)) return;
    *ioSize = s;
}

/* ================================================================ dicionário */
static id g_dict_win;
static id plain_text(id t) {
    if (!t) return 0;
    cx_class_t *c = object_getClass(t);
    if (cx_is_subclass(c, h6_cls("NSString"))) return t;
    if (cx_is_subclass(c, h6_cls("NSAttributedString"))) return MSG0(id, t, "string");
    if (cx_is_subclass(c, h6_cls("NSData"))) {   /* RTF */
        id a = MSG(id, MSG0(id, (id)h6_cls("NSAttributedString"), "alloc"), "initWithRTF:documentAttributes:", t, (id)0);
        return a ? MSG0(id, objc_autorelease(a), "string") : 0;
    }
    return 0;
}
typedef struct { double x, y; } h6m_point;
void HIDictionaryWindowShow(id dictionary, id textString, h6m_range selectionRange, id textFont, h6m_point textOrigin,
                            Boolean verticalText, const void *viewTransform) {
    (void)dictionary; (void)textFont; (void)verticalText; (void)viewTransform;   /* só alinham o título do painel */
    id text = plain_text(textString);
    if (!text) return;
    long len = (long)MSG0(u64, text, "length");
    h6m_range r = selectionRange;
    if (r.len <= 0) r = DCSGetTermRangeInString(0, text, r.loc);
    if (r.loc < 0 || r.len <= 0 || r.loc + r.len > len) return;
    typedef struct { u64 loc, len; } nsrange;
    nsrange nr = {(u64)r.loc, (u64)r.len};
    id term = MSG(id, text, "substringWithRange:", nr);
    id def = DCSCopyTextDefinition(0, text, r);
    if (g_dict_win) { MSG0(void, g_dict_win, "close"); objc_release(g_dict_win); g_dict_win = 0; }
    double W = 360, H = 220;
    h6_R g = {textOrigin.x, textOrigin.y + 4, W, H};   /* abaixo da linha de base, como o painel do macOS */
    h6_R c = h6_cocoa_from_global(g);
    id w = MSG(id, MSG0(id, (id)h6_cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:",
               c, (u64)(1 | 2), (u64)2, (BOOL)NO);
    if (!w) { if (def) objc_release(def); return; }
    MSG(void, w, "setReleasedWhenClosed:", (BOOL)NO);
    MSG(void, w, "setTitle:", cx_str(pt_br() ? "Dicionário" : "Dictionary"));
    id root = h6_hiview_new((h6_R){0, 0, W, H});
    if (root) {
        MSG(void, w, "setContentView:", root);
        id t = h6dlg_new_text((h6_R){12, 10, W - 24, 22}, term, 0);
        id f = MSG(id, (id)h6_cls("NSFont"), "boldSystemFontOfSize:", 15.0);
        if (t && f) MSG(void, t, "setFont:", f);
        if (t) MSG(void, root, "addSubview:", t);
        id body = def ? def : cx_str(pt_br() ? "Nenhuma entrada encontrada." : "No entries found.");
        id b = h6dlg_new_text((h6_R){12, 40, W - 24, H - 52}, body, 0);
        if (b) MSG(void, root, "addSubview:", b);
    }
    if (def) objc_release(def);
    MSG(void, w, "makeKeyAndOrderFront:", (id)0);
    g_dict_win = w;
}

/* tipo de dado dos Serviços a partir de um OSType, no formato que o Pasteboard e o NSServices entendem */
id CreateTypeStringWithOSType(u32 inType) {
    char b[48];
    snprintf(b, sizeof b, "CorePasteboardFlavorType 0x%08X", inType);
    return h6_str(b);
}

/* ================================================================ acessibilidade de HIObjects */
/* elemento (HIObject, identificador ≠ 0): sub-elemento que o próprio HIObject descreve (linhas, partes) */
static cx_class_t *g_axcls;
typedef struct { void *hiobj; u64 ident; } h6m_axel;
/* os dois campos ficam nas palavras extras da instância, logo depois do isa */
static h6m_axel *axel(id self) {
    return self && g_axcls && object_getClass(self) == g_axcls ? (h6m_axel *)((u8 *)self + sizeof(void *)) : 0;
}
static BOOL ax_equal(id self, SEL c, id o) {
    (void)c;
    h6m_axel *a = axel(self), *b = axel(o);
    return a && b && a->hiobj == b->hiobj && a->ident == b->ident;
}
static u64 ax_hash(id self, SEL c) { (void)c; h6m_axel *a = axel(self); return a ? ((u64)(long)a->hiobj ^ (a->ident * 0x9E3779B97F4A7C15ULL)) : 0; }
static id ax_new(void *hiobj, u64 ident) {
    if (!g_axcls) {
        cx_class_t *ns = h6_cls("NSObject");
        if (!ns) return 0;
        g_axcls = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXCarbonAXElement", ns, (u32)sizeof(h6m_axel));
        if (!g_axcls) return 0;
        cx_add_method(g_axcls, "isEqual:", (void *)ax_equal);
        cx_add_method(g_axcls, "hash", (void *)ax_hash);
    }
    id o = MSG0(id, MSG0(id, (id)g_axcls, "alloc"), "init");
    h6m_axel *a = axel(o);
    if (!a) return o;
    a->hiobj = hiobj; a->ident = ident;
    return o;
}
id AXUIElementCreateWithHIObjectAndIdentifier(void *inHIObject, u64 inIdentifier) {
    if (!inHIObject) return 0;
    /* identificador 0 de uma janela, vista ou menu do AppKit: o elemento que a árvore AX do mOS já serve */
    if (inIdentifier == 0 && !h6_is_pure(inHIObject)) {
        id e = NSAccessibilityCreateAXUIElementRef((id)inHIObject);
        if (e) return e;
    }
    return ax_new(inHIObject, inIdentifier);
}
typedef struct { int kind, idn; void *found; } h6m_axfind;
static int ax_match(h6_rec *r, void *ctx) {
    h6m_axfind *f = ctx;
    int k = 0, i = 0;
    if (r->pure || !r->key || !cx_ax_kind_id((id)r->key, &k, &i)) return 0;
    if (k == f->kind && i == f->idn) { f->found = r->key; return 1; }
    return 0;
}
void *AXUIElementGetHIObject(id inUIElement) {
    h6m_axel *a = axel(inUIElement);
    if (a) return a->hiobj;
    if (!inUIElement || !cx_ax_is_element(inUIElement)) return 0;
    h6m_axfind f = {0, 0, 0};
    if (!cx_ax_kind_id(inUIElement, &f.kind, &f.idn)) return 0;
    if (f.kind != 2 && f.kind != 3) return 0;   /* o app e o sistema não são HIObjects */
    h6_each(f.kind == 2 ? H6_K_WIN : H6_K_VIEW, ax_match, &f);
    if (!f.found && f.kind == 2 && NSApp) {   /* janela do AppKit sem registro do Carbon: o próprio NSWindow */
        id ws = MSG0(id, NSApp, "windows");
        u64 n = ws ? MSG0(u64, ws, "count") : 0;
        for (u64 i = 0; i < n && !f.found; i++) {
            id w = MSG(id, ws, "objectAtIndex:", i);
            int k = 0, idn = 0;
            if (w && cx_ax_kind_id(w, &k, &idn) && k == 2 && idn == f.idn) f.found = w;
        }
    }
    return f.found;
}
void AXUIElementGetIdentifier(id inUIElement, u64 *outIdentifier) {
    if (!outIdentifier) return;
    h6m_axel *a = axel(inUIElement);
    *outIdentifier = a ? a->ident : 0;   /* o elemento do próprio objeto tem identificador 0 */
}
void AXNotificationHIObjectNotify(id inNotification, void *inHIObject, u64 inIdentifier) {
    if (!inNotification || !inHIObject) return;
    /* as notificações vão aos observadores AX pelo objeto do AppKit; um sub-elemento (identificador ≠ 0) avisa pelo
     * objeto que o contém, que é onde o observador do mOS se registra */
    (void)inIdentifier;
    if (!h6_is_pure(inHIObject)) cx_ax_note_view((id)inHIObject, cx_cstr(inNotification));
}

static const char *const h6m_roles[][2] = {
    {"AXApplication", "application"}, {"AXSystemWide", "system wide"}, {"AXWindow", "window"}, {"AXSheet", "sheet"},
    {"AXDrawer", "drawer"}, {"AXGrowArea", "grow area"}, {"AXImage", "image"}, {"AXUnknown", "unknown"},
    {"AXButton", "button"}, {"AXRadioButton", "radio button"}, {"AXCheckBox", "check box"},
    {"AXPopUpButton", "pop up button"}, {"AXMenuButton", "menu button"}, {"AXTabGroup", "tab group"},
    {"AXTable", "table"}, {"AXColumn", "column"}, {"AXRow", "row"}, {"AXOutline", "outline"}, {"AXBrowser", "browser"},
    {"AXScrollArea", "scroll area"}, {"AXScrollBar", "scroll bar"}, {"AXRadioGroup", "radio group"}, {"AXList", "list"},
    {"AXGroup", "group"}, {"AXValueIndicator", "value indicator"}, {"AXComboBox", "combo box"}, {"AXSlider", "slider"},
    {"AXIncrementor", "stepper"}, {"AXBusyIndicator", "busy indicator"}, {"AXProgressIndicator", "progress indicator"},
    {"AXRelevanceIndicator", "relevance indicator"}, {"AXToolbar", "toolbar"},
    {"AXDisclosureTriangle", "disclosure triangle"}, {"AXTextField", "text field"}, {"AXTextArea", "text entry area"},
    {"AXStaticText", "text"}, {"AXHeading", "heading"}, {"AXMenuBar", "menu bar"}, {"AXMenuBarItem", "menu bar item"},
    {"AXMenu", "menu"}, {"AXMenuItem", "menu item"}, {"AXSplitGroup", "split group"}, {"AXSplitter", "splitter"},
    {"AXColorWell", "color well"}, {"AXTimeField", "time field"}, {"AXDateField", "date field"},
    {"AXHelpTag", "help tag"}, {"AXMatte", "matte"}, {"AXDockItem", "dock item"}, {"AXRuler", "ruler"},
    {"AXRulerMarker", "ruler marker"}, {"AXGrid", "grid"}, {"AXLevelIndicator", "level indicator"}, {"AXCell", "cell"},
    {"AXLayoutArea", "layout area"}, {"AXLayoutItem", "layout item"}, {"AXHandle", "handle"}, {"AXPopover", "popover"},
    {"AXLink", "link"},
};
static const char *const h6m_subroles[][2] = {
    {"AXCloseButton", "close button"}, {"AXMinimizeButton", "minimize button"}, {"AXZoomButton", "zoom button"},
    {"AXToolbarButton", "toolbar button"}, {"AXFullScreenButton", "full screen button"},
    {"AXSecureTextField", "secure text field"}, {"AXTableRow", "table row"}, {"AXOutlineRow", "outline row"},
    {"AXUnknown", "unknown"}, {"AXStandardWindow", "standard window"}, {"AXDialog", "dialog"},
    {"AXSystemDialog", "system dialog"}, {"AXFloatingWindow", "floating window"},
    {"AXSystemFloatingWindow", "system floating window"}, {"AXIncrementArrow", "increment arrow"},
    {"AXDecrementArrow", "decrement arrow"}, {"AXIncrementPage", "increment page"},
    {"AXDecrementPage", "decrement page"}, {"AXSortButton", "sort button"}, {"AXSearchField", "search text field"},
    {"AXTimeline", "timeline"}, {"AXRatingIndicator", "rating indicator"}, {"AXContentList", "content list"},
    {"AXDefinitionList", "definition list"}, {"AXDescriptionList", "description list"}, {"AXToggle", "toggle button"},
    {"AXSwitch", "switch"}, {"AXApplicationDockItem", "application dock item"},
    {"AXDocumentDockItem", "document dock item"}, {"AXFolderDockItem", "folder dock item"},
    {"AXMinimizedWindowDockItem", "minimized window dock item"}, {"AXURLDockItem", "URL dock item"},
    {"AXDockExtraDockItem", "dock extra dock item"}, {"AXTrashDockItem", "trash dock item"},
    {"AXSeparatorDockItem", "separator dock item"}, {"AXProcessSwitcherList", "process switcher list"},
};
static const char *find2(const char *const (*t)[2], int n, const char *k) {
    for (int i = 0; i < n; i++) if (!strcmp(t[i][0], k)) return t[i][1];
    return 0;
}
/* as descrições do sistema em inglês: o app sem localização própria recebe as do inglês, como no macOS */
id HICopyAccessibilityRoleDescription(id inRole, id inSubrole) {
    if (!inRole) return 0;
    const char *rd = find2(h6m_roles, (int)(sizeof h6m_roles / sizeof h6m_roles[0]), cx_cstr(inRole));
    if (!rd) return 0;
    if (inSubrole) {
        const char *sd = find2(h6m_subroles, (int)(sizeof h6m_subroles / sizeof h6m_subroles[0]), cx_cstr(inSubrole));
        if (!sd) return 0;        /* subpapel desconhecido: NULL, como diz o header */
        return h6_str(sd);
    }
    return h6_str(rd);
}
id HICopyAccessibilityActionDescription(id inAction) {
    static const char *const t[][2] = {
        {"AXPress", "press"}, {"AXIncrement", "increment"}, {"AXDecrement", "decrement"}, {"AXConfirm", "confirm"},
        {"AXCancel", "cancel"}, {"AXRaise", "raise"}, {"AXShowMenu", "show menu"}, {"AXPick", "pick"},
        {"AXShowAlternateUI", "show alternate UI"}, {"AXShowDefaultUI", "show default UI"},
        {"AXScrollToVisible", "scroll to visible"}, {"AXZoomWindow", "zoom window"}, {"AXDelete", "delete"},
    };
    if (!inAction) return 0;
    const char *d = find2(t, (int)(sizeof t / sizeof t[0]), cx_cstr(inAction));
    /* ação fora da lista: o header diz "indefinido"; devolve o próprio nome, que é o que os leitores de tela leem */
    return d ? h6_str(d) : h6_cfstr(inAction);
}

/* ================================================================ depuração */
static const struct { u32 cls, kind; const char *name; } h6m_evnames[] = {
{0x61636365u, 1, "kEventAccessibleGetChildAtPoint"},
    {0x61636365u, 2, "kEventAccessibleGetFocusedChild"},
    {0x61636365u, 21, "kEventAccessibleGetAllAttributeNames"},
    {0x61636365u, 22, "kEventAccessibleGetNamedAttribute"},
    {0x61636365u, 23, "kEventAccessibleSetNamedAttribute"},
    {0x61636365u, 24, "kEventAccessibleIsNamedAttributeSettable"},
    {0x61636365u, 25, "kEventAccessibleGetAllParameterizedAttributeNames"},
    {0x61636365u, 41, "kEventAccessibleGetAllActionNames"},
    {0x61636365u, 42, "kEventAccessiblePerformNamedAction"},
    {0x61636365u, 44, "kEventAccessibleGetNamedActionDescription"},
    {0x6170706cu, 1, "kEventAppActivated"},
    {0x6170706cu, 2, "kEventAppDeactivated"},
    {0x6170706cu, 3, "kEventAppQuit"},
    {0x6170706cu, 4, "kEventAppLaunchNotification"},
    {0x6170706cu, 5, "kEventAppLaunched"},
    {0x6170706cu, 6, "kEventAppTerminated"},
    {0x6170706cu, 7, "kEventAppFrontSwitched"},
    {0x6170706cu, 8, "kEventAppFocusMenuBar"},
    {0x6170706cu, 9, "kEventAppFocusNextDocumentWindow"},
    {0x6170706cu, 10, "kEventAppFocusNextFloatingWindow"},
    {0x6170706cu, 11, "kEventAppFocusToolbar"},
    {0x6170706cu, 12, "kEventAppFocusDrawer"},
    {0x6170706cu, 20, "kEventAppGetDockTileMenu"},
    {0x6170706cu, 21, "kEventAppUpdateDockTile"},
    {0x6170706cu, 104, "kEventAppIsEventInInstantMouser"},
    {0x6170706cu, 107, "kEventAppHidden"},
    {0x6170706cu, 108, "kEventAppShown"},
    {0x6170706cu, 109, "kEventAppSystemUIModeChanged"},
    {0x6170706cu, 110, "kEventAppAvailableWindowBoundsChanged"},
    {0x6170706cu, 111, "kEventAppActiveWindowChanged"},
    {0x6170706du, 1, "kEventAppearanceScrollBarVariantChanged"},
    {0x636c6f63u, 1, "kEventClockDateOrTimeChanged"},
    {0x636d6473u, 1, "kEventCommandProcess"},
    {0x636d6473u, 2, "kEventCommandUpdateStatus"},
    {0x636e746cu, 1, "kEventControlHit"},
    {0x636e746cu, 2, "kEventControlSimulateHit"},
    {0x636e746cu, 3, "kEventControlHitTest"},
    {0x636e746cu, 4, "kEventControlDraw"},
    {0x636e746cu, 5, "kEventControlApplyBackground"},
    {0x636e746cu, 6, "kEventControlApplyTextColor"},
    {0x636e746cu, 7, "kEventControlSetFocusPart"},
    {0x636e746cu, 8, "kEventControlGetFocusPart"},
    {0x636e746cu, 9, "kEventControlActivate"},
    {0x636e746cu, 10, "kEventControlDeactivate"},
    {0x636e746cu, 11, "kEventControlSetCursor"},
    {0x636e746cu, 12, "kEventControlContextualMenuClick"},
    {0x636e746cu, 13, "kEventControlClick"},
    {0x636e746cu, 14, "kEventControlGetNextFocusCandidate"},
    {0x636e746cu, 15, "kEventControlGetAutoToggleValue"},
    {0x636e746cu, 16, "kEventControlInterceptSubviewClick"},
    {0x636e746cu, 17, "kEventControlGetClickActivation"},
    {0x636e746cu, 18, "kEventControlDragEnter"},
    {0x636e746cu, 19, "kEventControlDragWithin"},
    {0x636e746cu, 20, "kEventControlDragLeave"},
    {0x636e746cu, 21, "kEventControlDragReceive"},
    {0x636e746cu, 22, "kEventControlInvalidateForSizeChange"},
    {0x636e746cu, 23, "kEventControlTrackingAreaEntered"},
    {0x636e746cu, 24, "kEventControlTrackingAreaExited"},
    {0x636e746cu, 51, "kEventControlTrack"},
    {0x636e746cu, 52, "kEventControlGetScrollToHereStartPoint"},
    {0x636e746cu, 53, "kEventControlGetIndicatorDragConstraint"},
    {0x636e746cu, 54, "kEventControlIndicatorMoved"},
    {0x636e746cu, 55, "kEventControlGhostingFinished"},
    {0x636e746cu, 56, "kEventControlGetActionProcPart"},
    {0x636e746cu, 101, "kEventControlGetPartRegion"},
    {0x636e746cu, 102, "kEventControlGetPartBounds"},
    {0x636e746cu, 103, "kEventControlSetData"},
    {0x636e746cu, 104, "kEventControlGetData"},
    {0x636e746cu, 105, "kEventControlGetSizeConstraints"},
    {0x636e746cu, 106, "kEventControlGetFrameMetrics"},
    {0x636e746cu, 151, "kEventControlValueFieldChanged"},
    {0x636e746cu, 152, "kEventControlAddedSubControl"},
    {0x636e746cu, 153, "kEventControlRemovingSubControl"},
    {0x636e746cu, 154, "kEventControlBoundsChanged"},
    {0x636e746cu, 157, "kEventControlVisibilityChanged"},
    {0x636e746cu, 158, "kEventControlTitleChanged"},
    {0x636e746cu, 159, "kEventControlOwningWindowChanged"},
    {0x636e746cu, 160, "kEventControlHiliteChanged"},
    {0x636e746cu, 161, "kEventControlEnabledStateChanged"},
    {0x636e746cu, 162, "kEventControlLayoutInfoChanged"},
    {0x636e746cu, 164, "kEventControlFocusPartChanged"},
    {0x636e746cu, 201, "kEventControlArbitraryMessage"},
    {0x636e746cu, 1000, "kEventControlInitialize"},
    {0x636e746cu, 1001, "kEventControlDispose"},
    {0x636e746cu, 1003, "kEventControlGetOptimalBounds"},
    {0x636e746cu, 1004, "kEventControlOptimalBoundsChanged"},
    {0x64656c65u, 1, "kEventDelegateInstalled"},
    {0x64656c65u, 2, "kEventDelegateRemoved"},
    {0x64656c65u, 3, "kEventDelegateGetTargetClasses"},
    {0x64656c65u, 4, "kEventDelegateIsGroup"},
    {0x64656c65u, 5, "kEventDelegateGetGroupClasses"},
    {0x65707063u, 1, "kEventAppleEvent"},
    {0x67657374u, 1, "kEventGestureStarted"},
    {0x67657374u, 2, "kEventGestureEnded"},
    {0x67657374u, 4, "kEventGestureMagnify"},
    {0x67657374u, 5, "kEventGestureSwipe"},
    {0x67657374u, 6, "kEventGestureRotate"},
    {0x68696362u, 1, "kEventComboBoxListItemSelected"},
    {0x68696462u, 1, "kEventDataBrowserDrawCustomItem"},
    {0x68696f62u, 1, "kEventHIObjectConstruct"},
    {0x68696f62u, 2, "kEventHIObjectInitialize"},
    {0x68696f62u, 3, "kEventHIObjectDestruct"},
    {0x68696f62u, 4, "kEventHIObjectIsEqual"},
    {0x68696f62u, 5, "kEventHIObjectPrintDebugInfo"},
    {0x68696f62u, 6, "kEventHIObjectEncode"},
    {0x68696f62u, 7, "kEventHIObjectCreatedFromArchive"},
    {0x68696f62u, 8, "kEventHIObjectGetInitParameters"},
    {0x696e6b20u, 10, "kEventInkPoint"},
    {0x696e6b20u, 11, "kEventInkGesture"},
    {0x696e6b20u, 12, "kEventInkText"},
    {0x6b657962u, 1, "kEventRawKeyDown"},
    {0x6b657962u, 2, "kEventRawKeyRepeat"},
    {0x6b657962u, 3, "kEventRawKeyUp"},
    {0x6b657962u, 4, "kEventRawKeyModifiersChanged"},
    {0x6b657962u, 5, "kEventHotKeyPressed"},
    {0x6b657962u, 6, "kEventHotKeyReleased"},
    {0x6d616373u, 2, "kEventSystemTimeDateChanged"},
    {0x6d616373u, 3, "kEventSystemDisplaysAsleep"},
    {0x6d616373u, 4, "kEventSystemDisplaysAwake"},
    {0x6d616373u, 6, "kEventSystemDisplayReconfigured"},
    {0x6d616373u, 10, "kEventSystemUserSessionActivated"},
    {0x6d616373u, 11, "kEventSystemUserSessionDeactivated"},
    {0x6d656e75u, 1, "kEventMenuBeginTracking"},
    {0x6d656e75u, 2, "kEventMenuEndTracking"},
    {0x6d656e75u, 3, "kEventMenuChangeTrackingMode"},
    {0x6d656e75u, 4, "kEventMenuOpening"},
    {0x6d656e75u, 5, "kEventMenuClosed"},
    {0x6d656e75u, 6, "kEventMenuTargetItem"},
    {0x6d656e75u, 7, "kEventMenuMatchKey"},
    {0x6d656e75u, 8, "kEventMenuEnableItems"},
    {0x6d656e75u, 9, "kEventMenuPopulate"},
    {0x6d656e75u, 100, "kEventMenuMeasureItemWidth"},
    {0x6d656e75u, 101, "kEventMenuMeasureItemHeight"},
    {0x6d656e75u, 102, "kEventMenuDrawItem"},
    {0x6d656e75u, 103, "kEventMenuDrawItemContent"},
    {0x6d656e75u, 1001, "kEventMenuDispose"},
    {0x6d656e75u, 1004, "kEventMenuCalculateSize"},
    {0x6d656e75u, 1005, "kEventMenuCreateFrameView"},
    {0x6d656e75u, 1006, "kEventMenuGetFrameBounds"},
    {0x6d656e75u, 1007, "kEventMenuBecomeScrollable"},
    {0x6d656e75u, 1008, "kEventMenuCeaseToBeScrollable"},
    {0x6d656e75u, 2000, "kEventMenuBarShown"},
    {0x6d656e75u, 2001, "kEventMenuBarHidden"},
    {0x6d6f7573u, 1, "kEventMouseDown"},
    {0x6d6f7573u, 2, "kEventMouseUp"},
    {0x6d6f7573u, 5, "kEventMouseMoved"},
    {0x6d6f7573u, 6, "kEventMouseDragged"},
    {0x6d6f7573u, 8, "kEventMouseEntered"},
    {0x6d6f7573u, 9, "kEventMouseExited"},
    {0x6d6f7573u, 10, "kEventMouseWheelMoved"},
    {0x6d6f7573u, 11, "kEventMouseScroll"},
    {0x7363726cu, 1, "kEventScrollableGetInfo"},
    {0x7363726cu, 2, "kEventScrollableInfoChanged"},
    {0x7363726cu, 10, "kEventScrollableScrollTo"},
    {0x73657276u, 1, "kEventServiceCopy"},
    {0x73657276u, 2, "kEventServicePaste"},
    {0x73657276u, 3, "kEventServiceGetTypes"},
    {0x73657276u, 4, "kEventServicePerform"},
    {0x73726664u, 1, "kEventSearchFieldCancelClicked"},
    {0x73726664u, 2, "kEventSearchFieldSearchClicked"},
    {0x74626172u, 1, "kEventToolbarGetDefaultIdentifiers"},
    {0x74626172u, 2, "kEventToolbarGetAllowedIdentifiers"},
    {0x74626172u, 3, "kEventToolbarCreateItemWithIdentifier"},
    {0x74626172u, 4, "kEventToolbarCreateItemFromDrag"},
    {0x74626172u, 5, "kEventToolbarItemAdded"},
    {0x74626172u, 6, "kEventToolbarItemRemoved"},
    {0x74626172u, 7, "kEventToolbarDisplayModeChanged"},
    {0x74626172u, 8, "kEventToolbarDisplaySizeChanged"},
    {0x74626172u, 9, "kEventToolbarLayoutChanged"},
    {0x74626172u, 10, "kEventToolbarGetSelectableIdentifiers"},
    {0x74626172u, 12, "kEventToolbarBeginMultiChange"},
    {0x74626172u, 13, "kEventToolbarEndMultiChange"},
    {0x74626974u, 1, "kEventToolbarItemImageChanged"},
    {0x74626974u, 2, "kEventToolbarItemLabelChanged"},
    {0x74626974u, 3, "kEventToolbarItemHelpTextChanged"},
    {0x74626974u, 4, "kEventToolbarItemCommandIDChanged"},
    {0x74626974u, 5, "kEventToolbarItemGetPersistentData"},
    {0x74626974u, 6, "kEventToolbarItemCreateCustomView"},
    {0x74626974u, 7, "kEventToolbarItemEnabledStateChanged"},
    {0x74626974u, 8, "kEventToolbarItemPerformAction"},
    {0x74626974u, 10, "kEventToolbarItemWouldAcceptDrop"},
    {0x74626974u, 11, "kEventToolbarItemAcceptDrop"},
    {0x74626974u, 12, "kEventToolbarItemSelectedStateChanged"},
    {0x74626976u, 3, "kEventToolbarItemViewConfigForMode"},
    {0x74626976u, 4, "kEventToolbarItemViewConfigForSize"},
    {0x74626976u, 5, "kEventToolbarItemViewEnterConfigMode"},
    {0x74626976u, 6, "kEventToolbarItemViewExitConfigMode"},
    {0x74626c74u, 1, "kEventTabletPoint"},
    {0x74626c74u, 2, "kEventTabletProximity"},
    {0x74646163u, 1, "kEventTSMDocumentAccessGetLength"},
    {0x74646163u, 2, "kEventTSMDocumentAccessGetSelectedRange"},
    {0x74646163u, 3, "kEventTSMDocumentAccessGetCharactersPtr"},
    {0x74646163u, 4, "kEventTSMDocumentAccessGetCharactersPtrForLargestBuffer"},
    {0x74646163u, 5, "kEventTSMDocumentAccessGetCharacters"},
    {0x74646163u, 6, "kEventTSMDocumentAccessGetFont"},
    {0x74646163u, 7, "kEventTSMDocumentAccessGetGlyphInfo"},
    {0x74646163u, 8, "kEventTSMDocumentAccessLockDocument"},
    {0x74646163u, 9, "kEventTSMDocumentAccessUnlockDocument"},
    {0x74646163u, 11, "kEventTSMDocumentAccessGetFirstRectForRange"},
    {0x74657874u, 1, "kEventTextInputUpdateActiveInputArea"},
    {0x74657874u, 2, "kEventTextInputUnicodeForKeyEvent"},
    {0x74657874u, 3, "kEventTextInputOffsetToPos"},
    {0x74657874u, 4, "kEventTextInputPosToOffset"},
    {0x74657874u, 5, "kEventTextInputShowHideBottomWindow"},
    {0x74657874u, 6, "kEventTextInputGetSelectedText"},
    {0x74657874u, 7, "kEventTextInputUnicodeText"},
    {0x74657874u, 14, "kEventTextInputFilterText"},
    {0x74657874u, 16, "kEventTextInputIsMouseEventInInlineInputArea"},
    {0x74786664u, 1, "kEventTextAccepted"},
    {0x74786664u, 2, "kEventTextShouldChangeInRange"},
    {0x74786664u, 3, "kEventTextDidChange"},
    {0x766f6c20u, 1, "kEventVolumeMounted"},
    {0x766f6c20u, 2, "kEventVolumeUnmounted"},
    {0x77696e64u, 1, "kEventWindowUpdate"},
    {0x77696e64u, 2, "kEventWindowDrawContent"},
    {0x77696e64u, 5, "kEventWindowActivated"},
    {0x77696e64u, 6, "kEventWindowDeactivated"},
    {0x77696e64u, 7, "kEventWindowGetClickActivation"},
    {0x77696e64u, 8, "kEventWindowGetClickModality"},
    {0x77696e64u, 22, "kEventWindowShowing"},
    {0x77696e64u, 23, "kEventWindowHiding"},
    {0x77696e64u, 24, "kEventWindowShown"},
    {0x77696e64u, 25, "kEventWindowHidden"},
    {0x77696e64u, 26, "kEventWindowBoundsChanging"},
    {0x77696e64u, 27, "kEventWindowBoundsChanged"},
    {0x77696e64u, 28, "kEventWindowResizeStarted"},
    {0x77696e64u, 29, "kEventWindowResizeCompleted"},
    {0x77696e64u, 30, "kEventWindowDragStarted"},
    {0x77696e64u, 31, "kEventWindowDragCompleted"},
    {0x77696e64u, 32, "kEventWindowClickDragRgn"},
    {0x77696e64u, 33, "kEventWindowClickResizeRgn"},
    {0x77696e64u, 34, "kEventWindowClickCollapseRgn"},
    {0x77696e64u, 35, "kEventWindowClickCloseRgn"},
    {0x77696e64u, 36, "kEventWindowClickZoomRgn"},
    {0x77696e64u, 37, "kEventWindowClickContentRgn"},
    {0x77696e64u, 38, "kEventWindowClickProxyIconRgn"},
    {0x77696e64u, 40, "kEventWindowCursorChange"},
    {0x77696e64u, 41, "kEventWindowClickToolbarButtonRgn"},
    {0x77696e64u, 42, "kEventWindowClickStructureRgn"},
    {0x77696e64u, 66, "kEventWindowCollapse"},
    {0x77696e64u, 67, "kEventWindowCollapsed"},
    {0x77696e64u, 68, "kEventWindowCollapseAll"},
    {0x77696e64u, 69, "kEventWindowExpand"},
    {0x77696e64u, 70, "kEventWindowExpanded"},
    {0x77696e64u, 71, "kEventWindowExpandAll"},
    {0x77696e64u, 72, "kEventWindowClose"},
    {0x77696e64u, 73, "kEventWindowClosed"},
    {0x77696e64u, 74, "kEventWindowCloseAll"},
    {0x77696e64u, 75, "kEventWindowZoom"},
    {0x77696e64u, 76, "kEventWindowZoomed"},
    {0x77696e64u, 77, "kEventWindowZoomAll"},
    {0x77696e64u, 78, "kEventWindowContextualMenuSelect"},
    {0x77696e64u, 79, "kEventWindowPathSelect"},
    {0x77696e64u, 80, "kEventWindowGetIdealSize"},
    {0x77696e64u, 81, "kEventWindowGetMinimumSize"},
    {0x77696e64u, 82, "kEventWindowGetMaximumSize"},
    {0x77696e64u, 83, "kEventWindowConstrain"},
    {0x77696e64u, 84, "kEventWindowRestoreFromDock"},
    {0x77696e64u, 85, "kEventWindowHandleContentClick"},
    {0x77696e64u, 86, "kEventWindowCollapsing"},
    {0x77696e64u, 87, "kEventWindowExpanding"},
    {0x77696e64u, 88, "kEventWindowTransitionStarted"},
    {0x77696e64u, 89, "kEventWindowTransitionCompleted"},
    {0x77696e64u, 90, "kEventWindowGetDockTileMenu"},
    {0x77696e64u, 91, "kEventWindowHandleActivate"},
    {0x77696e64u, 92, "kEventWindowHandleDeactivate"},
    {0x77696e64u, 93, "kEventWindowGetIdealStandardState"},
    {0x77696e64u, 94, "kEventWindowUpdateDockTile"},
    {0x77696e64u, 95, "kEventWindowColorSpaceChanged"},
    {0x77696e64u, 96, "kEventWindowRestoredAfterRelaunch"},
    {0x77696e64u, 128, "kEventWindowProxyBeginDrag"},
    {0x77696e64u, 129, "kEventWindowProxyEndDrag"},
    {0x77696e64u, 150, "kEventWindowToolbarSwitchMode"},
    {0x77696e64u, 200, "kEventWindowFocusAcquired"},
    {0x77696e64u, 201, "kEventWindowFocusRelinquish"},
    {0x77696e64u, 202, "kEventWindowFocusContent"},
    {0x77696e64u, 203, "kEventWindowFocusToolbar"},
    {0x77696e64u, 204, "kEventWindowFocusDrawer"},
    {0x77696e64u, 205, "kEventWindowFocusLost"},
    {0x77696e64u, 206, "kEventWindowFocusRestored"},
    {0x77696e64u, 210, "kEventWindowSheetOpening"},
    {0x77696e64u, 211, "kEventWindowSheetOpened"},
    {0x77696e64u, 212, "kEventWindowSheetClosing"},
    {0x77696e64u, 213, "kEventWindowSheetClosed"},
    {0x77696e64u, 220, "kEventWindowDrawerOpening"},
    {0x77696e64u, 221, "kEventWindowDrawerOpened"},
    {0x77696e64u, 222, "kEventWindowDrawerClosing"},
    {0x77696e64u, 223, "kEventWindowDrawerClosed"},
    {0x77696e64u, 240, "kEventWindowGetFullScreenContentSize"},
    {0x77696e64u, 241, "kEventWindowFullScreenEnterStarted"},
    {0x77696e64u, 242, "kEventWindowFullScreenEnterCompleted"},
    {0x77696e64u, 243, "kEventWindowFullScreenExitStarted"},
    {0x77696e64u, 244, "kEventWindowFullScreenExitCompleted"},
    {0x77696e64u, 1000, "kEventWindowDrawFrame"},
    {0x77696e64u, 1001, "kEventWindowDrawPart"},
    {0x77696e64u, 1002, "kEventWindowGetRegion"},
    {0x77696e64u, 1003, "kEventWindowHitTest"},
    {0x77696e64u, 1004, "kEventWindowInit"},
    {0x77696e64u, 1005, "kEventWindowDispose"},
    {0x77696e64u, 1006, "kEventWindowDragHilite"},
    {0x77696e64u, 1007, "kEventWindowModified"},
    {0x77696e64u, 1008, "kEventWindowSetupProxyDragImage"},
    {0x77696e64u, 1009, "kEventWindowStateChanged"},
    {0x77696e64u, 1010, "kEventWindowMeasureTitle"},
    {0x77696e64u, 1011, "kEventWindowDrawGrowBox"},
    {0x77696e64u, 1012, "kEventWindowGetGrowImageRegion"},
    {0x77696e64u, 1013, "kEventWindowPaint"},
    {0x77696e64u, 1019, "kEventWindowAttributesChanged"},
    {0x77696e64u, 1020, "kEventWindowTitleChanged"},
};
static const char *event_name(u32 cls, u32 kind) {
    for (usize i = 0; i < sizeof h6m_evnames / sizeof h6m_evnames[0]; i++)
        if (h6m_evnames[i].cls == cls && h6m_evnames[i].kind == kind) return h6m_evnames[i].name;
    return 0;
}
static void four(u32 v, char out[5]) {
    for (int i = 0; i < 4; i++) { char c = (char)(v >> (24 - 8 * i)); out[i] = c >= 32 && c < 127 ? c : '?'; }
    out[4] = 0;
}
static void print_event(cc_event *e, const char *prefix) {
    if (!e) { cx_fdprintf(2, "%sEvent: NULL\n", prefix); return; }
    char c[5];
    four(e->cls, c);
    const char *n = event_name(e->cls, e->kind);
    cx_fdprintf(2, "%sEvent %p: class '%s', kind %u%s%s%s, time %.3f\n", prefix, (void *)e, c, e->kind, n ? " (" : "",
                n ? n : "", n ? ")" : "", e->time);
    for (cc_param *p = e->params; p; p = p->next) {
        char pn[5], pt[5];
        four(p->name, pn); four(p->type, pt);
        cx_fdprintf(2, "%s    param '%s' type '%s' size %lu:", prefix, pn, pt, (unsigned long)p->size);
        for (cc_size i = 0; i < p->size && i < 16; i++) cx_fdprintf(2, " %02x", p->data[i]);
        cx_fdprintf(2, "%s\n", p->size > 16 ? " ..." : "");
    }
}
void DebugPrintEvent(cc_event *inEvent) { print_event(inEvent, ""); }
static u8 print_cmp(cc_event *e, void *data) { (void)data; print_event(e, "  "); return 0; }
void DebugPrintEventQueue(void *inQueue) {
    if (!inQueue) { cx_fdprintf(2, "EventQueue: NULL\n"); return; }
    cx_fdprintf(2, "EventQueue %p: %d event(s)\n", inQueue, GetNumEventsInQueue(inQueue));
    FindSpecificEventInQueue(inQueue, print_cmp, 0);
}
void DebugPrintMainEventQueue(void) { DebugPrintEventQueue(GetMainEventQueue()); }

/* rastreio: classe/tipo marcados; carbon_events.c pode chamar h6_debug_trace_event ao despachar */
typedef struct { u32 cls, kind; } h6m_trace;
static h6m_trace *g_trace;
static int g_ntrace, g_captrace, g_trace_on;
void DebugSetEventTraceEnabled(Boolean inEnabled) { g_trace_on = inEnabled != 0; }
void DebugTraceEvent(u32 inEventClass, u32 inEventKind, Boolean inTrace) {
    for (int i = 0; i < g_ntrace; i++)
        if (g_trace[i].cls == inEventClass && g_trace[i].kind == inEventKind) {
            if (!inTrace) g_trace[i] = g_trace[--g_ntrace];
            return;
        }
    if (!inTrace) return;
    if (g_ntrace == g_captrace) {
        int nc = g_captrace ? g_captrace * 2 : 16;
        h6m_trace *nt = realloc(g_trace, (usize)nc * sizeof *nt);
        if (!nt) return;
        g_trace = nt; g_captrace = nc;
    }
    g_trace[g_ntrace].cls = inEventClass; g_trace[g_ntrace].kind = inEventKind; g_ntrace++;
}
void DebugTraceEventByName(const char *inEventName, Boolean inTrace) {
    if (!inEventName) return;
    for (usize i = 0; i < sizeof h6m_evnames / sizeof h6m_evnames[0]; i++)
        if (!strcmp(h6m_evnames[i].name, inEventName)) { DebugTraceEvent(h6m_evnames[i].cls, h6m_evnames[i].kind, inTrace); return; }
    cx_fdprintf(2, "DebugTraceEventByName: unknown event name \"%s\"\n", inEventName);
}
void DebugPrintTracedEvents(void) {
    cx_fdprintf(2, "Event tracing is %s; %d traced event type(s)\n", g_trace_on ? "enabled" : "disabled", g_ntrace);
    for (int i = 0; i < g_ntrace; i++) {
        char c[5];
        four(g_trace[i].cls, c);
        const char *n = event_name(g_trace[i].cls, g_trace[i].kind);
        cx_fdprintf(2, "  '%s' %u%s%s\n", c, g_trace[i].kind, n ? " " : "", n ? n : "");
    }
}
int h6_debug_trace_wants(u32 cls, u32 kind) {
    if (!g_trace_on) return 0;
    for (int i = 0; i < g_ntrace; i++) if (g_trace[i].cls == cls && g_trace[i].kind == kind) return 1;
    return 0;
}
void h6_debug_trace_event(cc_event *e, const char *where) {
    if (!e || !h6_debug_trace_wants(e->cls, e->kind)) return;
    cx_fdprintf(2, "[event trace] %s\n", where ? where : "");
    print_event(e, "  ");
}

static const char *class_name(u32 c) {
    static const char *const n[] = {"", "alert", "movable alert", "modal", "movable modal", "floating", "document",
                                    "desktop", "utility", "", "help", "", "toolbar", "plain", "overlay", "sheet alert",
                                    "alt plain", "", "simple", "", "drawer"};
    return c < sizeof n / sizeof n[0] && n[c][0] ? n[c] : "unknown";
}
static void print_window(id w, const char *prefix) {
    if (!w) { cx_fdprintf(2, "%sWindow: NULL\n", prefix); return; }
    id t = MSG0(id, w, "title");
    h6_R f = h6_global_from_cocoa(h6_ns_frame(w));
    h6_rec *r = h6_find(w);
    h6_win *wi = r ? h6_wininfo(w) : 0;
    cx_fdprintf(2, "%sWindow %p \"%s\" bounds {%d, %d, %d, %d}%s%s", prefix, (void *)w, t ? cx_cstr(t) : "",
                (int)f.y, (int)f.x, (int)(f.y + f.h), (int)(f.x + f.w), MSG0(BOOL, w, "isVisible") ? " visible" : " hidden",
                MSG0(BOOL, w, "isKeyWindow") ? " key" : "");
    if (wi) {
        char gc[24] = "";
        if (wi->group) snprintf(gc, sizeof gc, " group %p", wi->group);
        cx_fdprintf(2, " class %u (%s) attributes 0x%08x kind %d%s%s", wi->wclass, class_name(wi->wclass), wi->attrs,
                    wi->kind, gc, wi->modified ? " modified" : "");
    }
    cx_fdprintf(2, "\n");
}
void DebugPrintWindow(void *windowRef) { print_window((id)windowRef, ""); }
void DebugPrintWindowList(void) {
    id ws = NSApp ? MSG0(id, NSApp, "orderedWindows") : 0;
    u64 n = ws ? MSG0(u64, ws, "count") : 0;
    cx_fdprintf(2, "Window list (%lu, front to back):\n", (unsigned long)n);
    for (u64 i = 0; i < n; i++) print_window(MSG(id, ws, "objectAtIndex:", i), "  ");
}
static void print_group_windows(void *group) {
    id ws = NSApp ? MSG0(id, NSApp, "orderedWindows") : 0;
    u64 n = ws ? MSG0(u64, ws, "count") : 0, k = 0;
    for (u64 i = 0; i < n; i++) {
        id w = MSG(id, ws, "objectAtIndex:", i);
        h6_win *wi = h6_find(w) ? h6_wininfo(w) : 0;
        if (wi && wi->group == group) { print_window(w, "    "); k++; }
    }
    if (!k) cx_fdprintf(2, "    (no windows)\n");
}
static void print_group(h6_rec *g) {
    cx_fdprintf(2, "WindowGroup %p attributes 0x%08x refs %d\n", g->key, g->attrs, g->refs);
    print_group_windows(g->key);
}
void DebugPrintWindowGroup(void *inGroup) {
    h6_rec *g = h6_find(inGroup);
    if (!g || g->kind != H6_K_GROUP) { cx_fdprintf(2, "DebugPrintWindowGroup: %p is not a window group\n", inGroup); return; }
    print_group(g);
}
static int each_group(h6_rec *r, void *ctx) { (void)ctx; print_group(r); return 0; }
void DebugPrintAllWindowGroups(void) {
    cx_fdprintf(2, "All window groups:\n");
    h6_each(H6_K_GROUP, each_group, 0);
}

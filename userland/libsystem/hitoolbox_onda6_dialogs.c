/*
 * mOS libSystem — HIToolbox (onda 6): Dialog Manager, alertas padrão e Notification Manager.
 *   DialogRef = a própria NSWindow (como WindowRef): GetDialogWindow/GetDialogFromWindow são a identidade para as janelas
 *   registradas aqui. Os itens são vistas do AppKit dentro de uma raiz invertida (_CXHIView), com o retângulo local do
 *   Carbon (origem em cima, à esquerda). Cada item guarda o tipo do DITL (com kItemDisableBit).
 *   CreateStandardAlert/CreateStandardSheet montam a janela à mão (o NSAlert só cria a janela dentro de -runModal, e o
 *   DialogRef precisa existir antes, com índices fixos): 1 OK, 2 Cancelar, 3 Outro, 4 Ajuda, 5 texto do erro,
 *   6 explicação, 7 ícone. O botão ausente fica escondido, para o índice não andar.
 *   RunStandardAlert roda o laço modal (o do NSApplication; com filtro, timeout ou máscara, um laço próprio que entrega
 *   EventRecords ao ModalFilterUPP) e descarta o alerta. A folha manda kEventCommandProcess com kHICommandOK/Cancel/Other
 *   ao alvo pedido depois de se esconder e se descartar, como diz o Dialogs.h.
 *   AppendDITL lê o recurso DITL (big-endian; controle 'CNTL' pelo Resource Manager), ParamText troca ^0..^3 nos textos
 *   estáticos (também nos diálogos abertos), DialogSelect/StdFilterProc tratam EventRecord.
 *   NMInstall/NMRemove: fila do Notification Manager; o ícone pula no Dock (requestUserAttention:), som -1 é o alerta do
 *   sistema e nmStr vira um alerta não modal; nmResp roda depois (-1 = tirar da fila sozinho).
 */
#include "hitoolbox_onda6.h"
#include "../../kernel/include/compat_gui.h"

typedef char **h6d_Handle;
h6d_Handle NewHandle(long size);
long GetHandleSize(h6d_Handle h);
void SetHandleSize(h6d_Handle h, long size);
void DisposeHandle(h6d_Handle h);
h6d_Handle GetResource(u32 type, i16 rid);
unsigned TickCount(void);
void NSBeep(void);
void *dispatch_get_main_queue(void);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
u32 KeyTranslate(const void *trans, u16 keycode, u32 *state);   /* hitoolbox_onda6_misc.c */

/* ---- ABI (Dialogs.h, Events.h e Notification.h ficam em pack(2)) */
H6_PACK_BEGIN
typedef struct {
    u32 version;                  /* kStdCFStringAlertVersionOne (1) ou Two (2, com icon) */
    Boolean movable, helpButton;
    id defaultText, cancelText, otherText;   /* (CFStringRef)-1 = título padrão */
    i16 defaultButton, cancelButton;         /* kAlertStdAlertOKButton 1, Cancel 2, Other 3 */
    u16 position;                 /* WindowPositionMethod */
    u32 flags;                    /* kStdAlertDoNotDisposeSheet... */
    void *icon;                   /* IconRef (só na versão 2) */
} h6d_AlertParam;
typedef struct { u16 what; unsigned long message; u32 when; h6_Point where; u16 modifiers; } h6d_EventRecord;
typedef struct h6d_NMRec {
    struct h6d_NMRec *qLink;
    i16 qType, nmFlags;
    long nmPrivate;               /* reservado ao Notification Manager: aqui, o pedido de atenção do Dock */
    i16 nmReserved, nmMark;
    void *nmIcon, *nmSound;
    u8 *nmStr;
    void *nmResp;
    long nmRefCon;
} h6d_NMRec;
H6_PACK_END
_Static_assert(sizeof(h6d_AlertParam) == 48, "AlertStdCFStringAlertParamRec tem 48 bytes no pack(2)");
_Static_assert(sizeof(h6d_EventRecord) == 20, "EventRecord tem 20 bytes no pack(2)");
_Static_assert(sizeof(h6d_NMRec) == 64, "NMRec tem 64 bytes no pack(2)");
typedef Boolean (*h6d_filter)(void *dlg, h6d_EventRecord *ev, i16 *item);
typedef void (*h6d_nmresp)(h6d_NMRec *rec);

#define H6D_DEFAULT_TEXT ((id)(long)-1)
enum { H6D_OK = 1, H6D_CANCEL = 2, H6D_OTHER = 3, H6D_HELP = 4, H6D_ERRTEXT = 5, H6D_EXPLTEXT = 6, H6D_ICON = 7 };
enum { H6D_kItemDisableBit = 128 };
enum { H6D_kStdAlertDoNotDisposeSheet = 1u << 0, H6D_kStdAlertDoNotCloseOnHelp = 1u << 4, H6D_kAlertFlagsAlertIsMovable = 1u << 2 };
#define H6D_CMD_OK 0x6f6b2020u      /* 'ok  ' kHICommandOK */
#define H6D_CMD_CANCEL 0x6e6f7421u  /* 'not!' kHICommandCancel */
#define H6D_CMD_OTHER 0x6f746872u   /* 'othr' kHICommandOther */
#define H6D_CMD_HELP 0x61686c70u    /* 'ahlp' kHICommandAppHelp */

/* ---- registro de cada diálogo */
typedef struct {
    id view;                      /* 0 só no item de ajuda (kHelpDialogItem) */
    id tmpl;                      /* texto estático com ^0..^3 (retido) */
    i16 type;                     /* DialogItemType com kItemDisableBit */
    h6_Rect r;                    /* retângulo local de quando o item nasceu */
    h6d_Handle texth;             /* Handle de texto devolvido por GetDialogItem */
    h6d_Handle h;                 /* Handle/UPP guardado do item (usuário, ícone) */
    u8 manual;                    /* caixa do DITL: o Carbon não alterna, quem trata o item alterna */
} h6d_item;
typedef struct h6d_dlg {
    struct h6d_dlg *next;
    id win, root;
    h6d_item *it;
    int n, cap;
    int std, sheet;               /* alerta padrão / folha padrão */
    void *notify;                 /* EventTargetRef da folha */
    u32 alert_flags;
    u16 position;
    i16 hit, pending;             /* item que encerrou o laço / clique ainda não lido por DialogSelect */
    int in_modal;                 /* 0 não, 1 runModalForWindow:, 2 laço próprio */
    i16 default_item, cancel_item;
    i16 timeout_item;
    u32 timeout_s;
    u16 event_mask;               /* SetModalDialogEventMask (everyEvent = 0xFFFF) */
    h6d_NMRec *nm;                /* alerta de um pedido do Notification Manager */
    int dying;                    /* escondido, descarte marcado para a próxima volta do laço */
    id strs[6];                   /* textos retidos (erro, explicação, botões) */
} h6d_dlg;
static h6d_dlg *g_dlgs;
static id g_param[4];             /* ParamText */

static h6d_dlg *dlg_find(const void *w) {
    if (!w) return 0;
    for (h6d_dlg *d = g_dlgs; d; d = d->next) if (d->win == (id)w) return d;
    return 0;
}
static int item_of(h6d_dlg *d, id view) {
    for (int i = 0; i < d->n; i++) if (d->it[i].view == view) return i + 1;
    return 0;
}
static h6d_item *item_at(h6d_dlg *d, i16 i) { return d && i >= 1 && i <= d->n ? &d->it[i - 1] : 0; }
static int item_enabled(const h6d_item *it) { return !(it->type & H6D_kItemDisableBit); }
static h6_Rect item_rect(const h6d_item *it) { return it->view ? h6_to_qd(h6_view_frame(it->view)) : it->r; }

/* ================================================================ alvo dos botões */
static void dlg_hit(h6d_dlg *d, i16 idx);
static cx_class_t *g_tgt_cls;
static id g_tgt;
static int btn_kind(id b) {
    if (!b || !cx_responds(object_getClass(b), sel_registerName("_cxButtonType"))) return 0;
    i64 t = MSG0(i64, b, "_cxButtonType");
    return t == 3 || t == 4 ? (int)t : 0;
}
static void tg_item(id self, SEL c, id sender) {
    (void)self; (void)c;
    if (!sender) return;
    id w = MSG0(id, sender, "window");
    h6d_dlg *d = dlg_find(w);
    int idx = d ? item_of(d, sender) : 0;
    int kind = btn_kind(sender);
    if (d && idx > 0 && d->it[idx - 1].manual && kind == 3) {
        i64 st = MSG0(i64, sender, "state");
        MSG(void, sender, "setState:", (i64)(st ? 0 : 1));   /* desfaz a troca do NSButton */
    }
    i16 part = kind ? 11 /* kControlCheckBoxPart = kControlRadioButtonPart */ : 10 /* kControlButtonPart */;
    h6_control_event(sender, 1 /* kEventControlHit */, part, 0);
    h6_view *vi = h6_viewinfo(sender);
    if (vi && vi->action) ((void (*)(void *, i16))vi->action)(sender, part);
    h6_rec *r = h6_find(sender);
    if (r && r->cmd && !(d && d->std)) {
        h6_HICommand cmd;
        memset(&cmd, 0, sizeof cmd);
        cmd.attributes = H6_kHICommandFromControl; cmd.commandID = r->cmd; cmd.menu.menuRef = sender;
        h6_process_command(sender, &cmd);
    }
    if (d && idx > 0) dlg_hit(d, (i16)idx);
}
static id tgt(void) {
    if (!g_tgt) {
        cx_class_t *ns = h6_cls("NSObject");
        if (!ns) return 0;
        g_tgt_cls = cx_define_class(calloc(1, sizeof(cx_class_t)), calloc(1, sizeof(cx_class_t)), "_CXH6DialogTarget", ns, 0);
        if (!g_tgt_cls) return 0;
        cx_add_method(g_tgt_cls, "h6Item:", (void *)tg_item);
        g_tgt = MSG0(id, MSG0(id, (id)g_tgt_cls, "alloc"), "init");
    }
    return g_tgt;
}

/* ---- vistas dos itens (também usadas pelos nibs, hitoolbox_onda6_nib.c): kind 0 botão, 3 caixa, 4 rádio */
id h6dlg_new_button(h6_R f, id title, int kind) {
    id b = MSG(id, MSG0(id, (id)h6_cls("NSButton"), "alloc"), "initWithFrame:", f);
    if (!b) return 0;
    if (kind == 3 || kind == 4) MSG(void, b, "setButtonType:", (u64)kind);
    MSG(void, b, "setTitle:", title ? title : cx_str(""));
    MSG(void, b, "setTarget:", tgt());
    MSG(void, b, "setAction:", sel_registerName("h6Item:"));
    return b;
}
id h6dlg_new_text(h6_R f, id text, int editable) {
    id t = MSG(id, MSG0(id, (id)h6_cls("NSTextField"), "alloc"), "initWithFrame:", f);
    if (!t) return 0;
    MSG(void, t, "setStringValue:", text ? text : cx_str(""));
    MSG(void, t, "setEditable:", (BOOL)(editable ? YES : NO));
    MSG(void, t, "setSelectable:", (BOOL)(editable ? YES : NO));
    MSG(void, t, "setBezeled:", (BOOL)(editable ? YES : NO));
    MSG(void, t, "setDrawsBackground:", (BOOL)(editable ? YES : NO));
    return t;
}
static void set_font(id v, double pt, int bold) {
    id f = MSG(id, (id)h6_cls("NSFont"), bold ? "boldSystemFontOfSize:" : "systemFontOfSize:", pt);
    if (f) MSG(void, v, "setFont:", f);
}

/* ---- ParamText: ^0..^3 trocados pelos parâmetros */
static id subst(id tmpl) {
    const char *s = tmpl ? cx_cstr(tmpl) : "";
    usize cap = strlen(s) + 1, n = 0;
    for (int i = 0; i < 4; i++) if (g_param[i]) cap += 4 * strlen(cx_cstr(g_param[i]));
    char *out = malloc(cap + 1);
    if (!out) return tmpl;
    for (const char *p = s; *p; p++) {
        if (p[0] == '^' && p[1] >= '0' && p[1] <= '3') {
            const char *v = g_param[p[1] - '0'] ? cx_cstr(g_param[p[1] - '0']) : "";
            usize k = strlen(v);
            if (n + k < cap) { memcpy(out + n, v, k); n += k; }
            p++;
            continue;
        }
        if (n < cap) out[n++] = *p;
    }
    out[n] = 0;
    id r = cx_str(out);
    free(out);
    return r;
}
void ParamText(const u8 *p0, const u8 *p1, const u8 *p2, const u8 *p3) {
    const u8 *in[4] = {p0, p1, p2, p3};
    for (int i = 0; i < 4; i++) {
        if (!in[i]) continue;                       /* NULL deixa o parâmetro como estava */
        if (g_param[i]) objc_release(g_param[i]);
        g_param[i] = h6_pstr(in[i]);
    }
    for (h6d_dlg *d = g_dlgs; d; d = d->next)
        for (int i = 0; i < d->n; i++)
            if (d->it[i].tmpl && d->it[i].view) MSG(void, d->it[i].view, "setStringValue:", subst(d->it[i].tmpl));
}

/* ================================================================ registro */
static h6d_dlg *dlg_new(id win, id root) {
    h6d_dlg *d = calloc(1, sizeof *d);
    if (!d) return 0;
    d->win = win; d->root = root; d->event_mask = 0xFFFF;
    d->next = g_dlgs; g_dlgs = d;
    return d;
}
static h6d_item *item_add(h6d_dlg *d, i16 type, const h6_Rect *r, id view, id tmpl) {
    if (d->n == d->cap) {
        int nc = d->cap ? d->cap * 2 : 8;
        h6d_item *ni = realloc(d->it, (usize)nc * sizeof *ni);
        if (!ni) return 0;
        d->it = ni; d->cap = nc;
    }
    h6d_item *it = &d->it[d->n++];
    memset(it, 0, sizeof *it);
    it->type = type; it->r = *r; it->view = view; it->tmpl = tmpl;
    if (view && d->root) {
        MSG(void, d->root, "addSubview:", view);
        h6_view_set_frame(view, h6_from_qd(r));
    }
    return it;
}
static void hide_window(id w) {
    id parent = cx_responds(object_getClass(w), sel_registerName("sheetParent")) ? MSG0(id, w, "sheetParent") : 0;
    if (parent) MSG(void, parent, "endSheet:", w);
    MSG(void, w, "orderOut:", (id)0);
}
static void dlg_dispose(h6d_dlg *d) {
    for (h6d_dlg **pp = &g_dlgs; *pp; pp = &(*pp)->next) if (*pp == d) { *pp = d->next; break; }
    id w = d->win;
    hide_window(w);
    for (int i = 0; i < d->n; i++) {
        h6d_item *it = &d->it[i];
        if (it->view) h6_forget(it->view);
        if (it->tmpl) objc_release(it->tmpl);
        if (it->texth) DisposeHandle(it->texth);
    }
    if (d->root) h6_forget(d->root);
    h6_forget(w);
    for (int i = 0; i < 6; i++) if (d->strs[i]) objc_release(d->strs[i]);
    MSG0(void, w, "close");
    objc_release(w);
    free(d->it);
    free(d);
}
/* descarte fora da ação do botão: a janela e o botão ainda estão na pilha do -sendEvent: */
static void dispose_async(void *ctx) {
    for (h6d_dlg *x = g_dlgs; x; x = x->next) if (x == ctx) { dlg_dispose(x); return; }
}
static void dispose_later(h6d_dlg *d) {
    if (d->dying) return;
    d->dying = 1;
    hide_window(d->win);
    dispatch_async_f(dispatch_get_main_queue(), d, dispose_async);
}
/* DisposeDialog e quem mais descartar um DialogRef criado aqui */
void h6dlg_dispose(void *dlg) { h6d_dlg *d = dlg_find(dlg); if (d) dlg_dispose(d); }
int h6dlg_is_dialog(const void *w) { return dlg_find(w) != 0; }
/* SetDialogDefaultItem / SetDialogCancelItem: o item que Return/Enter e Esc/Cmd-. escolhem */
OSErr h6dlg_set_special(void *dlg, int cancel, i16 item) {
    h6d_dlg *d = dlg_find(dlg);
    if (!d) return paramErr;
    if (cancel) d->cancel_item = item; else d->default_item = item;
    return noErr;
}
i16 h6dlg_get_special(void *dlg, int cancel) { h6d_dlg *d = dlg_find(dlg); return d ? (cancel ? d->cancel_item : d->default_item) : 0; }
u16 h6dlg_event_mask(void *dlg) { h6d_dlg *d = dlg_find(dlg); return d ? d->event_mask : 0xFFFF; }

/* ================================================================ EventRecord a partir do NSEvent */
static u16 carbon_mods(u64 ns) {
    u16 m = 0;
    if (ns & (1u << 20)) m |= 0x100;    /* cmdKey */
    if (ns & (1u << 17)) m |= 0x200;    /* shiftKey */
    if (ns & (1u << 16)) m |= 0x400;    /* alphaLock */
    if (ns & (1u << 19)) m |= 0x800;    /* optionKey */
    if (ns & (1u << 18)) m |= 0x1000;   /* controlKey */
    return m;
}
static void to_record(id ev, h6d_EventRecord *er) {
    memset(er, 0, sizeof *er);
    er->when = TickCount();
    h6_P m = MSG0(h6_P, (id)h6_cls("NSEvent"), "mouseLocation");
    er->where.h = (i16)m.x;
    er->where.v = (i16)(h6_screen_h() - m.y);
    u64 pressed = MSG0(u64, (id)h6_cls("NSEvent"), "pressedMouseButtons");
    er->modifiers = (u16)((pressed & 1) ? 0 : 0x80 /* btnState: botão solto */);
    if (!ev) return;
    u64 t = MSG0(u64, ev, "type");
    er->modifiers |= carbon_mods(MSG0(u64, ev, "modifierFlags"));
    switch (t) {
    case 1: case 3: er->what = 1; break;                                       /* mouseDown */
    case 2: case 4: er->what = 2; break;                                       /* mouseUp */
    case 10: case 11: {
        u16 kc = MSG0(u16, ev, "keyCode");
        u32 st = 0;
        u32 ch = KeyTranslate(0, (u16)((kc & 0x7F) | (er->modifiers & 0xFF00)), &st) & 0xFF;
        er->message = ch | ((unsigned long)(kc & 0xFF) << 8);
        er->what = t == 11 ? 4 : MSG0(BOOL, ev, "isARepeat") ? 5 : 3;   /* keyUp / autoKey / keyDown */
        break;
    }
    default: er->what = 0;                                                     /* nullEvent */
    }
}

/* ================================================================ laço modal */
static i16 run_modal(h6d_dlg *d, h6d_filter filter) {
    id w = d->win;
    d->hit = 0;
    if (!filter && !d->timeout_s && d->event_mask == 0xFFFF) {
        d->in_modal = 1;
        i64 r = MSG(i64, NSApp, "runModalForWindow:", w);
        d->in_modal = 0;
        if (!d->hit && r > 0 && r <= d->n) d->hit = (i16)r;
    } else {
        d->in_modal = 2;
        MSG(void, w, "makeKeyAndOrderFront:", (id)0);
        double deadline = d->timeout_s ? cx_now() + d->timeout_s : 0;
        id mode = cx_str("kCFRunLoopDefaultMode");
        id datecls = (id)h6_cls("NSDate");
        while (!d->hit && MSG0(BOOL, w, "isVisible")) {
            void *pool = objc_autoreleasePoolPush();
            id until = MSG(id, datecls, "dateWithTimeIntervalSinceNow:", 0.05);
            id ev = MSG(id, NSApp, "nextEventMatchingMask:untilDate:inMode:dequeue:", (u64)~0ULL, until, mode, (BOOL)YES);
            h6d_EventRecord er;
            to_record(ev, &er);
            /* o mouse e o teclado reiniciam a contagem do SetDialogTimeout */
            if (deadline && (er.what == 1 || er.what == 3 || er.what == 5)) deadline = cx_now() + d->timeout_s;
            int eaten = 0;
            if (filter && (er.what == 0 || (d->event_mask & (1u << er.what)))) {
                i16 item = 0;
                if (filter(w, &er, &item)) { eaten = 1; if (item > 0) d->hit = item; }
            }
            if (ev && !eaten) MSG(void, NSApp, "sendEvent:", ev);
            if (!d->hit && deadline && cx_now() >= deadline) d->hit = d->timeout_item;
            objc_autoreleasePoolPop(pool);
        }
        d->in_modal = 0;
    }
    /* janela fechada por fora: vale o Cancelar, senão o padrão */
    if (!d->hit) d->hit = d->cancel_item > 0 ? d->cancel_item : d->default_item > 0 ? d->default_item : 1;
    return d->hit;
}

/* ================================================================ alerta padrão */
static h6_R screen_rect(void) {
    gui_wininfo_t i = {1440, 876, 0, 0};
    SYS1(GUI_SCREEN, &i);
    h6_R r = {0, 24, (double)i.w, (double)i.h};   /* abaixo da barra de menus, em coordenadas globais */
    return r;
}
static void place(id w, u16 method, double cw, double ch) {
    h6_R s = screen_rect(), g = {0, 0, cw, ch};
    id ref = 0;
    /* na janela-mãe: kWindowCenterOnParentWindow 2, kWindowAlertPositionOnParentWindow 8 e os antigos 0xA80A/0xB00A
     * (a tela da janela-mãe é a tela única do mOS) */
    if (method == 2 || method == 8 || method == 0xA80A || method == 0xB00A) {
        ref = MSG0(id, NSApp, "mainWindow");
        if (ref == w) ref = 0;
    }
    if (ref) s = h6_global_from_cocoa(h6_ns_frame(ref));
    g.x = s.x + (s.w - cw) / 2;
    /* centralizado (1, 2, 3 e 0x280A, 0xA80A, 0x680A); o resto é a posição de alerta (um terço de cima) */
    int center = method == 1 || method == 2 || method == 3 || method == 0x280A || method == 0xA80A || method == 0x680A;
    g.y = center ? s.y + (s.h - ch) / 2 : s.y + (s.h - ch) / 3;
    if (g.y < 24) g.y = 24;
    h6_R c = h6_cocoa_from_global(g);
    h6_R f = ((h6_R (*)(id, SEL, h6_R))objc_msgSend_stret)(w, sel_registerName("frameRectForContentRect:"), c);
    ((void (*)(id, SEL, h6_R, BOOL))objc_msgSend)(w, sel_registerName("setFrame:display:"), f, (BOOL)YES);
}
/* altura de um texto quebrado em linhas (estimativa pela largura média do caractere da fonte do sistema) */
static double text_h(id s, double width, double pt) {
    const u8 *p = (const u8 *)(s ? cx_cstr(s) : "");
    int per = (int)(width / (pt * 0.55));
    if (per < 1) per = 1;
    int lines = 0, col = 0;
    for (;; p++) {
        if (!*p || *p == '\n') { lines += col / per + 1; col = 0; if (!*p) break; continue; }
        if ((*p & 0xC0) != 0x80) col++;
    }
    return lines * (pt + 4);
}
static int pt_br(void) { const char *l = cx_locale_id(); return l && l[0] == 'p' && l[1] == 't'; }
static id default_title(int which) {
    if (which == H6D_OK) return cx_str("OK");
    if (which == H6D_CANCEL) return cx_str(pt_br() ? "Cancelar" : "Cancel");
    return cx_str(pt_br() ? "Não Salvar" : "Don't Save");
}
static double btn_w(id t) {
    const u8 *p = (const u8 *)(t ? cx_cstr(t) : "");
    int n = 0;
    for (; *p; p++) if ((*p & 0xC0) != 0x80) n++;
    double w = n * 7.0 + 24;
    return w < 69 ? 69 : w;
}
static OSStatus std_defaults(h6d_AlertParam *p, u32 version) {
    if (!p) return paramErr;
    if (version != 1 && version != 2) return paramErr;
    p->version = version;
    p->movable = 0; p->helpButton = 0;
    p->defaultText = H6D_DEFAULT_TEXT; p->cancelText = 0; p->otherText = 0;
    p->defaultButton = H6D_OK; p->cancelButton = 0;
    p->position = 0;              /* kWindowDefaultPosition */
    p->flags = 0;
    if (version == 2) p->icon = 0;   /* a versão 1 não tem o campo: não escreve além do fim */
    return noErr;
}
OSStatus GetStandardAlertDefaultParams(h6d_AlertParam *param, u32 version) { return std_defaults(param, version); }

static id keep_str(h6d_dlg *d, int slot, id s) { if (!s) return 0; d->strs[slot] = h6_cfstr(s); return d->strs[slot]; }

static OSStatus std_alert(i16 type, id err, id expl, const h6d_AlertParam *pp, int sheet, void *notify, void **out) {
    if (!out) return paramErr;
    *out = 0;
    h6d_AlertParam p;
    std_defaults(&p, 2);
    if (pp) {
        if (pp->version != 1 && pp->version != 2) return paramErr;
        memcpy(&p, pp, pp->version == 2 ? sizeof p : 40);   /* versão 1: até flags */
        if (pp->version == 1) p.icon = 0;
    }
    int plain = type == 3;        /* kAlertPlainAlert: sem ícone */
    int movable = !sheet && (p.movable || (p.flags & H6D_kAlertFlagsAlertIsMovable));
    double W = 420, tx = plain ? 24 : 104, tw = W - tx - 24;
    id e = err ? err : cx_str("");
    double eh = text_h(e, tw, 13);
    int has_expl = expl && MSG0(u64, expl, "length") > 0;
    double xh = has_expl ? text_h(expl, tw, 11) : 0;
    double bottom = 15 + eh + (has_expl ? 8 + xh : 0);
    if (!plain && bottom < 15 + 64) bottom = 15 + 64;
    double by = bottom + 20, H = by + 20 + 20;

    h6_R cr = {0, 0, W, H};
    id win = MSG(id, MSG0(id, (id)h6_cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:",
                 cr, (u64)(movable ? 1 : 0), (u64)2, (BOOL)NO);
    if (!win) return h6_memFullErr;
    MSG(void, win, "setReleasedWhenClosed:", (BOOL)NO);
    MSG(void, win, "setTitle:", cx_str(""));
    id root = h6_hiview_new(cr);
    if (root) MSG(void, win, "setContentView:", root);
    h6d_dlg *d = dlg_new(win, root);
    if (!d) { objc_release(win); return h6_memFullErr; }
    d->std = 1; d->sheet = sheet; d->notify = notify; d->alert_flags = p.flags; d->position = p.position;

    /* botões: 1 OK (direita), 2 Cancelar (à esquerda dele), 3 Outro (à esquerda, alinhado ao texto), 4 Ajuda */
    id titles[3] = {p.defaultText, p.cancelText, p.otherText};
    id btn[4] = {0, 0, 0, 0};
    int present[3] = {0, 0, 0};
    double x = W - 20;
    for (int i = 0; i < 3; i++) {
        id t = titles[i] == H6D_DEFAULT_TEXT ? default_title(i + 1) : titles[i];
        t = keep_str(d, i + 2, t);
        present[i] = t != 0;
        double bw = btn_w(t);
        h6_R f = {0, by, bw, 20};
        if (i < 2) { if (t) { x -= bw; f.x = x; x -= 12; } } else f.x = p.helpButton ? (tx > 52 ? tx : 52) : tx;
        btn[i] = h6dlg_new_button(f, t ? t : cx_str(""), 0);
        if (btn[i] && !t) MSG(void, btn[i], "setHidden:", (BOOL)YES);
    }
    h6_R hf = {20, by, 20, 20};
    btn[3] = h6dlg_new_button(hf, cx_str("?"), 0);
    if (btn[3] && !p.helpButton) MSG(void, btn[3], "setHidden:", (BOOL)YES);
    for (int i = 0; i < 4; i++) {
        h6_R f = btn[i] ? h6_ns_frame(btn[i]) : hf;
        h6_Rect q = h6_to_qd(f);
        item_add(d, 4 /* kButtonDialogItem */, &q, btn[i], 0);
    }
    if (p.defaultButton >= 1 && p.defaultButton <= 3 && present[p.defaultButton - 1] && btn[p.defaultButton - 1]) {
        d->default_item = p.defaultButton;
        MSG(void, btn[p.defaultButton - 1], "setKeyEquivalent:", cx_str("\r"));
    }
    if (p.cancelButton >= 1 && p.cancelButton <= 3 && p.cancelButton != p.defaultButton && present[p.cancelButton - 1] && btn[p.cancelButton - 1]) {
        d->cancel_item = p.cancelButton;
        MSG(void, btn[p.cancelButton - 1], "setKeyEquivalent:", cx_str("\033"));
    }
    /* 5 erro (negrito 13), 6 explicação (11), 7 ícone */
    h6_R ef = {tx, 15, tw, eh};
    id et = h6dlg_new_text(ef, keep_str(d, 0, e), 0);
    if (et) set_font(et, 13, 1);
    h6_Rect q = h6_to_qd(ef);
    item_add(d, 8 | H6D_kItemDisableBit, &q, et, 0);
    h6_R xf = {tx, 15 + eh + 8, tw, has_expl ? xh : 0};
    id xt = h6dlg_new_text(xf, has_expl ? keep_str(d, 1, expl) : cx_str(""), 0);
    if (xt) { set_font(xt, 11, 0); if (!has_expl) MSG(void, xt, "setHidden:", (BOOL)YES); }
    q = h6_to_qd(xf);
    item_add(d, 8 | H6D_kItemDisableBit, &q, xt, 0);
    if (!plain) {
        h6_R icf = {24, 15, 64, 64};
        id iv = MSG(id, MSG0(id, (id)h6_cls("NSImageView"), "alloc"), "initWithFrame:", icf);
        /* nota e parada mostram o ícone do app; cuidado, o triângulo de cautela (a arte é a do mOS). O IconRef da
         * versão 2 não é convertido: o Icon Services do mOS não produz NSImage a partir dele. */
        id img = MSG(id, (id)h6_cls("NSImage"), "imageNamed:", cx_str(type == 2 ? "NSCaution" : "NSApplicationIcon"));
        if (iv && img) MSG(void, iv, "setImage:", img);
        q = h6_to_qd(icf);
        item_add(d, 32 | H6D_kItemDisableBit, &q, iv, 0);
    }

    h6_win *wi = h6_wininfo(win);
    h6_rec *wr = h6_find(win);
    u32 wclass = sheet ? 15 /* kSheetAlertWindowClass */ : movable ? 2 /* kMovableAlertWindowClass */ : 1 /* kAlertWindowClass */;
    if (wi) {
        wi->wclass = wclass;
        wi->modality = sheet ? 3 /* kWindowModalityWindowModal */ : 2 /* kWindowModalityAppModal */;
        wi->default_btn = d->default_item ? btn[d->default_item - 1] : 0;
        wi->cancel_btn = d->cancel_item ? btn[d->cancel_item - 1] : 0;
        wi->root = root;
        wi->kind = 2;             /* kDialogWindowKind */
    }
    if (wr) wr->wclass = wclass;
    if (!sheet) place(win, p.position, W, H);
    *out = win;
    return noErr;
}
OSStatus CreateStandardAlert(i16 type, id error, id explanation, const h6d_AlertParam *param, void **outAlert) {
    return std_alert(type, error, explanation, param, 0, 0, outAlert);
}
OSStatus CreateStandardSheet(i16 type, id error, id explanation, const h6d_AlertParam *param, void *notifyTarget, void **outSheet) {
    return std_alert(type, error, explanation, param, 1, notifyTarget, outSheet);
}
OSStatus RunStandardAlert(void *alert, h6d_filter filter, i16 *outItemHit) {
    h6d_dlg *d = dlg_find(alert);
    if (!d || !d->std || d->sheet) return paramErr;
    i16 hit = run_modal(d, filter);
    if (outItemHit) *outItemHit = hit;
    dlg_dispose(d);
    return noErr;
}

/* ---- comando da folha e do alerta */
static void send_cmd(void *target, const h6_HICommand *cmd, u32 opts) {
    cc_event *e = cc_event_new(H6_kEventClassCommand, 1 /* kEventCommandProcess */, GetCurrentEventTime(), 0);
    if (!e) return;
    u32 mods = 0;
    cc_event_set(e, H6_kEventParamDirectObject, H6_typeHICommand, sizeof *cmd, cmd);
    cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
    SendEventToEventTargetWithOptions(e, target, opts);
    cc_event_release(e);
}
static void sheet_done(h6d_dlg *d, i16 idx) {
    u32 code = idx == H6D_OK ? H6D_CMD_OK : idx == H6D_CANCEL ? H6D_CMD_CANCEL : idx == H6D_OTHER ? H6D_CMD_OTHER : H6D_CMD_HELP;
    id w = d->win;
    void *notify = d->notify;
    int keep = (d->alert_flags & H6D_kStdAlertDoNotDisposeSheet) != 0;
    h6_HICommand cmd;
    memset(&cmd, 0, sizeof cmd);
    cmd.commandID = code;
    if (idx == H6D_HELP && (d->alert_flags & H6D_kStdAlertDoNotCloseOnHelp)) {
        cmd.attributes = H6_kHICommandFromWindow; cmd.menu.menuRef = w;
        if (notify) send_cmd(notify, &cmd, 0);
        return;
    }
    /* primeiro os tratadores instalados na própria folha (sem propagar: o app recebe só pelo notifyTarget) */
    h6_rec *wr = h6_find(w);
    if (wr) { cmd.attributes = H6_kHICommandFromWindow; cmd.menu.menuRef = w; send_cmd(&wr->tgt, &cmd, 1 /* kEventTargetDontPropagate */); }
    if (keep) hide_window(w);
    else { dispose_later(d); cmd.attributes = 0; cmd.menu.menuRef = 0; }
    if (notify) send_cmd(notify, &cmd, 0);
}
static void nm_done(h6d_dlg *d, i16 idx);
static void dlg_hit(h6d_dlg *d, i16 idx) {
    if (d->dying) return;
    if (d->nm) { nm_done(d, idx); return; }
    if (d->sheet) { sheet_done(d, idx); return; }
    if (d->std && idx == H6D_HELP && (d->alert_flags & H6D_kStdAlertDoNotCloseOnHelp)) {
        h6_HICommand cmd;
        memset(&cmd, 0, sizeof cmd);
        cmd.attributes = H6_kHICommandFromWindow; cmd.commandID = H6D_CMD_HELP; cmd.menu.menuRef = d->win;
        h6_process_command(d->win, &cmd);
        return;
    }
    if (d->in_modal) {
        d->hit = idx;
        if (d->in_modal == 1) MSG(void, NSApp, "stopModalWithCode:", (i64)idx);
        return;
    }
    d->pending = idx;             /* diálogo não modal: DialogSelect entrega */
}

/* ================================================================ itens */
void *GetDialogWindow(void *dlg) { return dlg_find(dlg) ? dlg : 0; }
void *GetDialogFromWindow(void *window) { return dlg_find(window) ? window : 0; }
i16 CountDITL(void *dlg) { h6d_dlg *d = dlg_find(dlg); return d ? (i16)d->n : 0; }

static h6d_Handle text_handle(h6d_item *it) {
    u8 buf[256];
    id s = it->view ? MSG0(id, it->view, "stringValue") : 0;
    h6_to_pstr(s, buf, (int)sizeof buf);
    if (!it->texth) it->texth = NewHandle(buf[0]);
    else SetHandleSize(it->texth, buf[0]);
    if (it->texth && *it->texth && buf[0]) memcpy(*it->texth, buf + 1, buf[0]);
    return it->texth;
}
void GetDialogItem(void *dlg, i16 item, i16 *itemType, void **itemHandle, h6_Rect *box) {
    h6d_item *it = item_at(dlg_find(dlg), item);
    if (!it) {
        if (itemType) *itemType = 0;
        if (itemHandle) *itemHandle = 0;
        if (box) memset(box, 0, sizeof *box);
        return;
    }
    i16 base = it->type & 0x7F;
    if (itemType) *itemType = it->type;
    if (itemHandle) {
        if (base >= 4 && base <= 7) *itemHandle = it->view;            /* o ControlRef */
        else if (base == 8 || base == 16) *itemHandle = text_handle(it);   /* o texto, como Handle */
        else *itemHandle = it->h;
    }
    if (box) *box = item_rect(it);
}
OSErr GetDialogItemAsControl(void *dlg, i16 item, void **outControl) {
    if (!outControl) return paramErr;
    *outControl = 0;
    h6d_item *it = item_at(dlg_find(dlg), item);
    if (!it || !it->view || (it->type & 0x7F) == 1) return h6_errItemNotControl;
    *outControl = it->view;
    return noErr;
}

static u16 be16(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
static id pstr_of(const u8 *data, int len) {
    u8 buf[256];
    if (len > 255) len = 255;
    buf[0] = (u8)len;
    memcpy(buf + 1, data, (usize)len);
    return h6_pstr(buf);
}
/* item 'CNTL' (kResourceControlDialogItem): o recurso diz o tipo (procID), o valor e o título */
static id control_from_cntl(i16 rid, h6_R f) {
    h6d_Handle h = GetResource(0x434e544cu /* 'CNTL' */, rid);
    if (!h || !*h || GetHandleSize(h) < 22) return h6_hiview_new(f);
    const u8 *p = (const u8 *)*h;
    i16 value = (i16)be16(p + 8), max = (i16)be16(p + 12), min = (i16)be16(p + 14), proc = (i16)be16(p + 16);
    int tl = GetHandleSize(h) > 22 ? p[22] : 0;
    if (22 + 1 + tl > GetHandleSize(h)) tl = 0;
    id view;
    if ((proc >> 4) == 0) {       /* CDEF 0: botão, caixa (variação 1) e rádio (variação 2) */
        int var = proc & 7;
        id t = pstr_of(p + 23, tl);
        view = h6dlg_new_button(f, t, var == 1 ? 3 : var == 2 ? 4 : 0);
        objc_release(t);
        if (view && var) MSG(void, view, "setState:", (i64)value);
    } else {
        view = h6_hiview_new(f);  /* outros CDEFs: a vista do Carbon guarda valor, mínimo e máximo */
    }
    h6_view *vi = view ? h6_viewinfo(view) : 0;
    if (vi) { vi->value = value; vi->min = min; vi->max = max; vi->has_minmax = 1; }
    return view;
}
static void ditl_item(h6d_dlg *d, u8 type, const h6_Rect *r, const u8 *data, int len) {
    u8 base = type & 0x7F;
    h6_R f = h6_from_qd(r);
    id view = 0, tmpl = 0;
    int manual = 0;
    switch (base) {
    case 4: case 5: case 6: {     /* botão, caixa, rádio */
        id t = pstr_of(data, len);
        view = h6dlg_new_button(f, t, base == 4 ? 0 : base == 5 ? 3 : 4);
        objc_release(t);
        manual = 1;
        break;
    }
    case 7: view = control_from_cntl(len >= 2 ? (i16)be16(data) : 0, f); manual = 1; break;
    case 8: tmpl = pstr_of(data, len); view = h6dlg_new_text(f, subst(tmpl), 0); break;
    case 16: { id t = pstr_of(data, len); view = h6dlg_new_text(f, t, 1); objc_release(t); break; }
    case 1: break;                /* kHelpDialogItem: não aparece */
    default:
        /* usuário, ícone 'ICON'/'cicn' e PICT: o lugar do item; o desenho é do app (o mOS não decodifica PICT) */
        view = h6_hiview_new(f);
        break;
    }
    h6d_item *it = item_add(d, (i16)type, r, view, tmpl);
    if (it) it->manual = (u8)manual;
}
void AppendDITL(void *dlg, void *ditl, i16 method) {
    h6d_dlg *d = dlg_find(dlg);
    h6d_Handle h = ditl;
    if (!d || !h || !*h) return;
    long size = GetHandleSize(h);
    if (size < 2) return;
    const u8 *p = (const u8 *)*h, *end = p + size;
    int count = (i16)be16(p) + 1;
    p += 2;
    h6_R cur = d->root ? h6_ns_bounds(d->root) : (h6_R){0, 0, 0, 0};
    int dx = 0, dy = 0;
    if (method == 1 /* appendDITLRight */) dx = (int)cur.w;
    else if (method == 2 /* appendDITLBottom */) dy = (int)cur.h;
    else if (method < 0) {        /* relativo ao canto do item -method */
        h6d_item *ref = item_at(d, (i16)-method);
        if (ref) { h6_Rect rr = item_rect(ref); dx = rr.left; dy = rr.top; }
    }
    double maxr = cur.w, maxb = cur.h;
    for (int i = 0; i < count && end - p >= 14; i++) {
        p += 4;                   /* espaço do Handle/proc */
        h6_Rect r;
        r.top = (i16)(be16(p) + dy); r.left = (i16)(be16(p + 2) + dx);
        r.bottom = (i16)(be16(p + 4) + dy); r.right = (i16)(be16(p + 6) + dx);
        p += 8;
        u8 type = *p++, len = *p++;
        if (end - p < len) break;
        ditl_item(d, type, &r, p, len);
        p += len + (len & 1);     /* os dados vão até o par seguinte */
        if (r.right > maxr) maxr = r.right;
        if (r.bottom > maxb) maxb = r.bottom;
    }
    if (method != 0 && (maxr > cur.w || maxb > cur.h)) {
        id w = d->win;
        h6_R fr = h6_ns_frame(w);
        h6_P top_left = {fr.x, fr.y + fr.h};
        MSG(void, w, "setContentSize:", ((h6_S){maxr, maxb}));
        MSG(void, w, "setFrameTopLeftPoint:", top_left);   /* o Carbon cresce para baixo e para a direita */
        if (d->root) MSG(void, d->root, "setFrame:", ((h6_R){0, 0, maxr, maxb}));
    }
}

/* ================================================================ eventos clássicos */
static int is_key_event(const h6d_EventRecord *e) { return e->what == 3 || e->what == 5; }
static i16 key_item(h6d_dlg *d, const h6d_EventRecord *e) {
    u8 ch = (u8)(e->message & 0xFF), kc = (u8)((e->message >> 8) & 0xFF);
    if (ch == '\r' || ch == 0x03) return d->default_item > 0 ? d->default_item : 1;   /* Return/Enter */
    if (ch == 0x1B || kc == 53 || ((e->modifiers & 0x100) && ch == '.')) return d->cancel_item;   /* Esc, Cmd-. */
    return 0;
}
Boolean StdFilterProc(void *dlg, h6d_EventRecord *ev, i16 *itemHit) {
    h6d_dlg *d = dlg_find(dlg);
    if (!d || !ev || !is_key_event(ev)) return 0;
    i16 item = key_item(d, ev);
    h6d_item *it = item_at(d, item);
    if (!it || !item_enabled(it)) return 0;
    if (it->view && cx_responds(object_getClass(it->view), sel_registerName("isEnabled")) && !MSG0(BOOL, it->view, "isEnabled")) return 0;
    if (itemHit) *itemHit = item;
    return 1;
}
static h6d_dlg *dlg_at(h6_Point where) {
    for (h6d_dlg *d = g_dlgs; d; d = d->next) {
        if (!MSG0(BOOL, d->win, "isVisible")) continue;
        h6_R g = h6_global_from_cocoa(h6_ns_frame(d->win));
        if (where.h >= g.x && where.h < g.x + g.w && where.v >= g.y && where.v < g.y + g.h) return d;
    }
    return 0;
}
static h6d_dlg *dlg_key(void) {
    for (h6d_dlg *d = g_dlgs; d; d = d->next) if (MSG0(BOOL, d->win, "isKeyWindow")) return d;
    return 0;
}
Boolean DialogSelect(const h6d_EventRecord *ev, void **theDialog, i16 *itemHit) {
    /* clique já entregue pelo AppKit (botão de um diálogo não modal) */
    for (h6d_dlg *d = g_dlgs; d; d = d->next) {
        if (!d->pending) continue;
        i16 idx = d->pending;
        d->pending = 0;
        h6d_item *it = item_at(d, idx);
        if (theDialog) *theDialog = d->win;
        if (it && item_enabled(it)) { if (itemHit) *itemHit = idx; return 1; }
    }
    if (!ev) return 0;
    h6d_dlg *d = ev->what == 1 ? dlg_at(ev->where) : is_key_event(ev) ? dlg_key() : 0;
    if (!d) return 0;
    if (theDialog) *theDialog = d->win;
    i16 idx = 0;
    if (is_key_event(ev)) {
        idx = key_item(d, ev);
        if (!idx) {               /* tecla num campo de texto: o item do campo com o foco */
            id fr = MSG0(id, d->win, "firstResponder");
            /* o campo, ou o editor de campo cujo delegate é o campo */
            id fd = fr && cx_responds(object_getClass(fr), sel_registerName("delegate")) ? MSG0(id, fr, "delegate") : 0;
            for (int i = 0; i < d->n && !idx; i++)
                if ((d->it[i].type & 0x7F) == 16 && d->it[i].view && (fr == d->it[i].view || fd == d->it[i].view)) idx = (i16)(i + 1);
        }
    } else {
        h6_R c = h6_global_from_cocoa(((h6_R (*)(id, SEL, h6_R))objc_msgSend_stret)(d->win, sel_registerName("contentRectForFrameRect:"), h6_ns_frame(d->win)));
        i16 lv = (i16)(ev->where.v - c.y), lh = (i16)(ev->where.h - c.x);
        for (int i = d->n - 1; i >= 0 && !idx; i--) {
            h6d_item *it = &d->it[i];
            if (!it->view || MSG0(BOOL, it->view, "isHidden")) continue;
            h6_Rect r = item_rect(it);
            if (lv >= r.top && lv < r.bottom && lh >= r.left && lh < r.right) {
                idx = (i16)(i + 1);
                if ((it->type & 0x7F) == 16) MSG(BOOL, d->win, "makeFirstResponder:", it->view);
            }
        }
    }
    h6d_item *it = item_at(d, idx);
    if (!it || !item_enabled(it)) return 0;
    if (itemHit) *itemHit = idx;
    return 1;
}
OSStatus SetDialogTimeout(void *dlg, i16 buttonToPress, u32 secondsToWait) {
    h6d_dlg *d = dlg_find(dlg);
    if (!d) return paramErr;
    d->timeout_item = buttonToPress;
    d->timeout_s = secondsToWait;     /* 0 desliga; vale no laço modal (RunStandardAlert e ModalDialog) */
    return noErr;
}
/* para o laço do ModalDialog: segundos e item do timeout (0 = sem timeout) */
u32 h6dlg_timeout(void *dlg, i16 *item) { h6d_dlg *d = dlg_find(dlg); if (item) *item = d ? d->timeout_item : 0; return d ? d->timeout_s : 0; }
OSStatus SetModalDialogEventMask(void *dlg, u16 mask) {
    h6d_dlg *d = dlg_find(dlg);
    if (!d) return paramErr;
    d->event_mask = mask;
    return noErr;
}

/* ================================================================ depuração */
static const char *type_name(i16 t) {
    switch (t & 0x7F) {
    case 0: return "user"; case 1: return "help"; case 4: return "button"; case 5: return "checkbox";
    case 6: return "radio button"; case 7: return "control"; case 8: return "static text"; case 16: return "edit text";
    case 32: return "icon"; case 64: return "picture"; default: return "unknown";
    }
}
void DebugPrintDialogInfo(void *dlg) {
    h6d_dlg *d = dlg_find(dlg);
    if (!d) { cx_fdprintf(2, "DebugPrintDialogInfo: %p is not a dialog\n", dlg); return; }
    id title = MSG0(id, d->win, "title");
    cx_fdprintf(2, "Dialog %p \"%s\"%s%s: %d items, default item %d, cancel item %d, event mask 0x%04x\n", (void *)d->win,
                title ? cx_cstr(title) : "", d->std ? " (standard alert)" : "", d->sheet ? " (sheet)" : "", d->n,
                d->default_item, d->cancel_item, d->event_mask);
    if (d->timeout_s) cx_fdprintf(2, "  timeout: item %d after %u s\n", d->timeout_item, d->timeout_s);
    for (int i = 0; i < d->n; i++) {
        h6d_item *it = &d->it[i];
        h6_Rect r = item_rect(it);
        id s = it->view && cx_responds(object_getClass(it->view), sel_registerName("stringValue")) ? MSG0(id, it->view, "stringValue") : 0;
        if (!s && it->view && cx_responds(object_getClass(it->view), sel_registerName("title"))) s = MSG0(id, it->view, "title");
        cx_fdprintf(2, "  item %d: %s%s (%d) rect {%d, %d, %d, %d} view %p%s%s%s\n", i + 1, type_name(it->type),
                    item_enabled(it) ? "" : " disabled", it->type, r.top, r.left, r.bottom, r.right, (void *)it->view,
                    s ? " \"" : "", s ? cx_cstr(s) : "", s ? "\"" : "");
    }
}

/* ================================================================ Notification Manager */
static h6d_NMRec *g_nmq;
static int nm_queued(h6d_NMRec *n) { for (h6d_NMRec *q = g_nmq; q; q = q->qLink) if (q == n) return 1; return 0; }
OSErr NMRemove(h6d_NMRec *n);
static void nm_respond(h6d_NMRec *n) {
    if (!n || !nm_queued(n)) return;
    if (n->nmResp == (void *)(long)-1) NMRemove(n);   /* -1: tirar da fila depois de avisar */
    else if (n->nmResp) ((h6d_nmresp)n->nmResp)(n);
}
static void nm_async(void *ctx) { nm_respond(ctx); }
static void nm_done(h6d_dlg *d, i16 idx) {
    (void)idx;
    h6d_NMRec *n = d->nm;
    d->nm = 0;
    dispose_later(d);
    nm_respond(n);
}
OSErr NMInstall(h6d_NMRec *n) {
    if (!n) return paramErr;
    if (n->qType != 8 /* nmType */) return -299;   /* nmTypErr */
    if (nm_queued(n)) return noErr;
    n->qLink = 0;
    h6d_NMRec **pp = &g_nmq;
    while (*pp) pp = &(*pp)->qLink;
    *pp = n;
    n->nmPrivate = 0;
    if (NSApp && !MSG0(BOOL, NSApp, "isActive")) n->nmPrivate = (long)MSG(i64, NSApp, "requestUserAttention:", (u64)0 /* NSCriticalRequest */);
    /* som: -1 = o alerta do sistema; um 'snd ' próprio também sai como o alerta (o mOS não toca recursos de som) */
    if (n->nmSound) NSBeep();
    if (n->nmStr && n->nmStr[0]) {
        void *a = 0;
        id msg = h6_pstr(n->nmStr);
        OSStatus rc = std_alert(1 /* kAlertNoteAlert */, msg, 0, 0, 0, 0, &a);
        objc_release(msg);
        h6d_dlg *d = rc == noErr ? dlg_find(a) : 0;
        if (d) { d->nm = n; MSG(void, d->win, "makeKeyAndOrderFront:", (id)0); return noErr; }
    }
    if (n->nmResp) dispatch_async_f(dispatch_get_main_queue(), n, nm_async);
    return noErr;
}
OSErr NMRemove(h6d_NMRec *n) {
    if (!n) return paramErr;
    h6d_NMRec **pp = &g_nmq;
    while (*pp && *pp != n) pp = &(*pp)->qLink;
    if (!*pp) return -1;          /* qErr: não está na fila */
    *pp = n->qLink;
    n->qLink = 0;
    if (n->nmPrivate && NSApp) MSG(void, NSApp, "cancelUserAttentionRequest:", (i64)n->nmPrivate);
    n->nmPrivate = 0;
    for (h6d_dlg *d = g_dlgs; d; d = d->next) if (d->nm == n) { d->nm = 0; dispose_later(d); break; }
    return noErr;
}

/*
 * mOS libSystem — HIToolbox (onda 6): HIToolbar e HIToolbarItem (HIToolbar.h).
 *
 * HIToolbarRef e HIToolbarItemRef são HIObjects só do Carbon (h6_new_pure, tipos H6_K_TOOLBAR e H6_K_TBITEM): o
 * h6_rec é o alvo de eventos; os dados próprios ficam em ext. A barra guarda o identificador, os atributos, o modo e
 * o tamanho de exibição, o delegado e os itens (retidos); o item guarda identificador, rótulo, ajuda, ícone (IconRef
 * adquirido), menu (retido), comando (rec->cmd), atributos (rec->attrs) e as sobreposições por janela de
 * HIToolbarItemChangeAttributesInWindow.
 *
 * Eventos, como no Carbon: kEventClassToolbar vai ao delegado (HIToolbarSetDelegate; sem delegado, à própria barra):
 * CreateItemWithIdentifier, ItemAdded, ItemRemoved, DisplayModeChanged, DisplaySizeChanged. Quem não responde ao
 * CreateItemWithIdentifier recebe os itens padrão (separador, espaço, espaço flexível, personalizar, imprimir,
 * fontes). kEventClassToolbarItem vai ao próprio item (ImageChanged, LabelChanged, HelpTextChanged,
 * CommandIDChanged, EnabledStateChanged, SelectedStateChanged). A janela guarda a barra em h6_wininfo(w)->toolbar
 * (SetWindowToolbar fica no núcleo).
 */
#include "hitoolbox_onda6.h"

OSErr AcquireIconRef(void *ref);
OSErr ReleaseIconRef(void *ref);

#define TB_kEventClassToolbar 0x74626172u        /* 'tbar' */
#define TB_kEventClassToolbarItem 0x74626974u    /* 'tbit' */
#define TB_kEventParamToolbar 0x74626172u        /* 'tbar' */
#define TB_kEventParamToolbarItem 0x74626974u    /* 'tbit' */
#define TB_kEventParamItemIdentifier 0x74626969u /* 'tbii' */
#define TB_kEventParamItemConfigData 0x74626964u /* 'tbid' */
#define TB_kEventParamIndex 0x696e6478u          /* 'indx' */
#define TB_kEventParamDisplayMode 0x7462646du    /* 'tbdm' */
#define TB_kEventParamDisplaySize 0x74626473u    /* 'tbds' */
#define TB_typeHIToolbarRef 0x74626172u          /* 'tbar' */
#define TB_typeHIToolbarItemRef 0x74626974u      /* 'tbit' */
#define TB_typeCFTypeRef 0x63667479u             /* 'cfty' */
#define TB_typeCFIndex 0x63666978u               /* 'cfix' */
#define TB_typeDisplayMode 0x7462646du           /* 'tbdm' */
#define TB_typeDisplaySize 0x74626473u           /* 'tbds' */

/* atributos (HIToolbar.h) */
#define TB_VALID_ATTRS 0x3u                      /* kHIToolbarValidAttrs: AutoSavesConfig | IsConfigurable */
#define TB_ITEM_VALID 0xFFu                      /* kHIToolbarItemValidAttrs */
#define TB_ITEM_MUTABLE 0xE6u                    /* kHIToolbarItemMutableAttrs */
#define TB_ITEM_SEPARATOR (1u << 3)              /* kHIToolbarItemIsSeparator */
#define TB_ITEM_DISABLED (1u << 6)
#define TB_ITEM_SELECTED (1u << 7)

typedef struct {
    id ident;                     /* CFString retido */
    u32 attrs;
    u32 mode, size;               /* HIToolbarDisplayMode / HIToolbarDisplaySize */
    void *delegate;               /* HIObjectRef (não retido, como no Carbon) */
    void **items;                 /* HIToolbarItemRef retidos */
    long n, cap;
} tb_bar;
typedef struct { void *win; u32 value, mask; } tb_override;
typedef struct {
    id ident, label, help_short, help_long;   /* retidos */
    void *toolbar;                /* barra em que está (não retida) */
    void *icon;                   /* IconRef adquirido */
    id menu;                      /* MenuRef retido */
    tb_override *ovr;
    int novr;
} tb_item;

static tb_bar *tb_of(void *ref) {
    h6_rec *r = ref ? h6_find(ref) : 0;
    return r && r->pure && r->kind == H6_K_TOOLBAR ? r->ext : 0;
}
static h6_rec *tbi_rec(void *ref) {
    h6_rec *r = ref ? h6_find(ref) : 0;
    return r && r->pure && r->kind == H6_K_TBITEM && r->ext ? r : 0;
}
static void tb_free(void *p) {
    tb_bar *b = p;
    if (b->ident) objc_release(b->ident);
    for (long i = 0; i < b->n; i++) {
        h6_rec *ir = tbi_rec(b->items[i]);
        if (ir) ((tb_item *)ir->ext)->toolbar = 0;
        h6_release(b->items[i]);
    }
    free(b->items);
    free(b);
}
static void tbi_free(void *p) {
    tb_item *t = p;
    if (t->ident) objc_release(t->ident);
    if (t->label) objc_release(t->label);
    if (t->help_short) objc_release(t->help_short);
    if (t->help_long) objc_release(t->help_long);
    if (t->icon) ReleaseIconRef(t->icon);
    if (t->menu) objc_release(t->menu);
    free(t->ovr);
    free(t);
}

/* evento kEventClassToolbar com kEventParamToolbar já posto; vai ao delegado ou, sem ele, à barra */
static cc_event *tb_event(void *toolbar, u32 kind) {
    cc_event *e = cc_event_new(TB_kEventClassToolbar, kind, GetCurrentEventTime(), 0);
    if (e) cc_event_set(e, TB_kEventParamToolbar, TB_typeHIToolbarRef, sizeof toolbar, &toolbar);
    return e;
}
static OSStatus tb_send(void *toolbar, cc_event *e) {
    tb_bar *b = tb_of(toolbar);
    h6_rec *t = b && b->delegate ? h6_find(b->delegate) : 0;
    if (!t) t = h6_find(toolbar);
    return t ? SendEventToEventTarget(e, &t->tgt) : h6_eventNotHandledErr;
}
static void tb_notify_item(void *toolbar, u32 kind, void *item, long index) {
    cc_event *e = tb_event(toolbar, kind);
    if (!e) return;
    cc_event_set(e, TB_kEventParamToolbarItem, TB_typeHIToolbarItemRef, sizeof item, &item);
    if (index >= 0) cc_event_set(e, TB_kEventParamIndex, TB_typeCFIndex, sizeof index, &index);
    tb_send(toolbar, e);
    cc_event_release(e);
}

/* ================================================================ barra */
OSStatus HIToolbarCreate(id inIdentifier, u32 inAttributes, void **outToolbar) {
    if (!outToolbar) return paramErr;
    *outToolbar = 0;
    if (!inIdentifier || (inAttributes & ~TB_VALID_ATTRS)) return paramErr;
    h6_rec *r = h6_new_pure(H6_K_TOOLBAR, sizeof(tb_bar));
    if (!r) return h6_memFullErr;
    tb_bar *b = r->ext;
    b->ident = h6_cfstr(inIdentifier);
    b->attrs = inAttributes;
    r->attrs = inAttributes;
    r->ext_free = tb_free;
    *outToolbar = r;
    return noErr;
}
OSStatus HIToolbarChangeAttributes(void *inToolbar, u32 inAttrsToSet, u32 inAttrsToClear) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || ((inAttrsToSet | inAttrsToClear) & ~TB_VALID_ATTRS)) return paramErr;
    b->attrs = (b->attrs | inAttrsToSet) & ~inAttrsToClear;
    h6_find(inToolbar)->attrs = b->attrs;
    return noErr;
}
OSStatus HIToolbarSetDelegate(void *inToolbar, void *inDelegate) {
    tb_bar *b = tb_of(inToolbar);
    if (!b) return paramErr;
    b->delegate = inDelegate;
    return noErr;
}
OSStatus HIToolbarGetDisplayMode(void *inToolbar, u32 *outDisplayMode) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || !outDisplayMode) return paramErr;
    *outDisplayMode = b->mode;
    return noErr;
}
OSStatus HIToolbarSetDisplayMode(void *inToolbar, u32 inDisplayMode) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || inDisplayMode > 3) return paramErr;                  /* Default, IconAndLabel, IconOnly, LabelOnly */
    if (b->mode == inDisplayMode) return noErr;
    b->mode = inDisplayMode;
    cc_event *e = tb_event(inToolbar, 7 /* kEventToolbarDisplayModeChanged */);
    if (e) {
        cc_event_set(e, TB_kEventParamDisplayMode, TB_typeDisplayMode, sizeof inDisplayMode, &inDisplayMode);
        tb_send(inToolbar, e);
        cc_event_release(e);
    }
    return noErr;
}
OSStatus HIToolbarGetDisplaySize(void *inToolbar, u32 *outSize) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || !outSize) return paramErr;
    *outSize = b->size;
    return noErr;
}
OSStatus HIToolbarSetDisplaySize(void *inToolbar, u32 inSize) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || inSize > 2) return paramErr;                         /* Default, Normal, Small */
    if (b->size == inSize) return noErr;
    b->size = inSize;
    cc_event *e = tb_event(inToolbar, 8 /* kEventToolbarDisplaySizeChanged */);
    if (e) {
        cc_event_set(e, TB_kEventParamDisplaySize, TB_typeDisplaySize, sizeof inSize, &inSize);
        tb_send(inToolbar, e);
        cc_event_release(e);
    }
    return noErr;
}
OSStatus HIToolbarAppendItem(void *inToolbar, void *inItem) {
    tb_bar *b = tb_of(inToolbar);
    h6_rec *ir = tbi_rec(inItem);
    if (!b || !ir) return paramErr;
    if (b->n == b->cap) {
        long nc = b->cap ? b->cap * 2 : 8;
        void **v = realloc(b->items, (usize)nc * sizeof *v);
        if (!v) return h6_memFullErr;
        b->items = v; b->cap = nc;
    }
    h6_retain(inItem);
    long index = b->n;
    b->items[b->n++] = inItem;
    ((tb_item *)ir->ext)->toolbar = inToolbar;
    tb_notify_item(inToolbar, 5 /* kEventToolbarItemAdded */, inItem, index);
    return noErr;
}
OSStatus HIToolbarRemoveItemAtIndex(void *inToolbar, long inIndex) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || inIndex < 0 || inIndex >= b->n) return paramErr;
    void *item = b->items[inIndex];
    for (long i = inIndex; i + 1 < b->n; i++) b->items[i] = b->items[i + 1];
    b->n--;
    h6_rec *ir = tbi_rec(item);
    if (ir) ((tb_item *)ir->ext)->toolbar = 0;
    tb_notify_item(inToolbar, 6 /* kEventToolbarItemRemoved */, item, -1);
    h6_release(item);
    return noErr;
}
/* CFArray dos itens (+1); os itens não são objetos ObjC, então o vetor só guarda os ponteiros */
OSStatus HIToolbarCopyItems(void *inToolbar, id *outItems) {
    tb_bar *b = tb_of(inToolbar);
    if (!b || !outItems) return paramErr;
    cx_class_t *k = h6_cls("NSArray");
    id a = k ? MSG(id, (id)k, "arrayWithObjects:count:", (id *)b->items, (u64)b->n) : 0;
    if (!a) return h6_memFullErr;
    *outItems = objc_retain(a);
    return noErr;
}

/* ================================================================ itens */
OSStatus HIToolbarItemCreate(id inIdentifier, u32 inOptions, void **outItem) {
    if (!outItem) return paramErr;
    *outItem = 0;
    if (!inIdentifier || (inOptions & ~TB_ITEM_VALID)) return paramErr;
    h6_rec *r = h6_new_pure(H6_K_TBITEM, sizeof(tb_item));
    if (!r) return h6_memFullErr;
    tb_item *t = r->ext;
    t->ident = h6_cfstr(inIdentifier);
    r->attrs = inOptions;
    r->ext_free = tbi_free;
    *outItem = r;
    return noErr;
}
/* itens padrão que a barra cria quando o delegado não cria (HIToolbar.h, "Standard Toolbox-provided item identifiers") */
static int tb_ident_is(id s, const char *name) {
    const char *c = s ? cx_cstr(s) : 0;
    return c && strcmp(c, name) == 0;
}
static void *tb_standard_item(id ident) {
    u32 opts = 0, cmd = 0;
    const char *label = 0;
    if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.separator")) opts = TB_ITEM_SEPARATOR | 1u /* AllowDuplicates */;
    else if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.space")) { opts = 1u; label = "Espaço"; }
    else if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.flexiblespace")) { opts = 1u; label = "Espaço Flexível"; }
    else if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.customize")) { cmd = 0x74636667u /* kHICommandCustomizeToolbar 'tcfg' */; label = "Personalizar"; }
    else if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.print")) { cmd = 0x70726e74u /* kHICommandPrint 'prnt' */; label = "Imprimir"; }
    else if (tb_ident_is(ident, "com.apple.hitoolbox.toolbar.fonts")) { cmd = 0x73686670u /* kHICommandShowHideFontPanel 'shfp' */; label = "Fontes"; }
    else return 0;
    void *item = 0;
    if (HIToolbarItemCreate(ident, opts, &item) != noErr) return 0;
    h6_rec *r = h6_find(item);
    r->cmd = cmd;
    if (label) ((tb_item *)r->ext)->label = h6_str(label);
    return item;
}
OSStatus HIToolbarCreateItemWithIdentifier(void *inToolbar, id inIdentifier, id inConfigData, void **outItem) {
    if (!outItem) return paramErr;
    *outItem = 0;
    if (!tb_of(inToolbar) || !inIdentifier) return paramErr;
    cc_event *e = tb_event(inToolbar, 3 /* kEventToolbarCreateItemWithIdentifier */);
    if (!e) return h6_memFullErr;
    cc_event_set(e, TB_kEventParamItemIdentifier, H6_typeCFStringRef, sizeof inIdentifier, &inIdentifier);
    if (inConfigData) cc_event_set(e, TB_kEventParamItemConfigData, TB_typeCFTypeRef, sizeof inConfigData, &inConfigData);
    void *item = 0;
    OSStatus rc = tb_send(inToolbar, e);
    if (rc == noErr) cc_event_get(e, TB_kEventParamToolbarItem, TB_typeHIToolbarItemRef, 0, sizeof item, 0, &item);
    cc_event_release(e);
    if (!item) item = tb_standard_item(inIdentifier);
    if (!item) return rc == noErr ? h6_eventNotHandledErr : rc;
    *outItem = item;                                               /* +1: quem criou passa a posse a quem chamou */
    return noErr;
}
OSStatus HIToolbarItemCopyIdentifier(void *inItem, id *outIdentifier) {
    h6_rec *r = tbi_rec(inItem);
    if (!r || !outIdentifier) return paramErr;
    tb_item *t = r->ext;
    *outIdentifier = t->ident ? objc_retain(t->ident) : 0;
    return noErr;
}
void *HIToolbarItemGetToolbar(void *inItem) {
    h6_rec *r = tbi_rec(inItem);
    return r ? ((tb_item *)r->ext)->toolbar : 0;
}
OSStatus HIToolbarItemGetCommandID(void *inItem, u32 *outCommandID) {
    h6_rec *r = tbi_rec(inItem);
    if (!r || !outCommandID) return paramErr;
    *outCommandID = r->cmd;
    return noErr;
}
OSStatus HIToolbarItemSetCommandID(void *inItem, u32 inCommandID) {
    h6_rec *r = tbi_rec(inItem);
    if (!r) return paramErr;
    if (r->cmd == inCommandID) return noErr;
    r->cmd = inCommandID;
    h6_send_simple(inItem, TB_kEventClassToolbarItem, 4 /* kEventToolbarItemCommandIDChanged */);
    return noErr;
}
static void tb_set_str(id *slot, id s) {
    id n = h6_cfstr(s);
    if (*slot) objc_release(*slot);
    *slot = n;
}
OSStatus HIToolbarItemSetLabel(void *inItem, id inLabel) {
    h6_rec *r = tbi_rec(inItem);
    if (!r) return paramErr;
    tb_set_str(&((tb_item *)r->ext)->label, inLabel);
    h6_send_simple(inItem, TB_kEventClassToolbarItem, 2 /* kEventToolbarItemLabelChanged */);
    return noErr;
}
OSStatus HIToolbarItemSetHelpText(void *inItem, id inShortText, id inLongText) {
    h6_rec *r = tbi_rec(inItem);
    if (!r) return paramErr;
    tb_item *t = r->ext;
    tb_set_str(&t->help_short, inShortText);
    tb_set_str(&t->help_long, inLongText);
    h6_send_simple(inItem, TB_kEventClassToolbarItem, 3 /* kEventToolbarItemHelpTextChanged */);
    return noErr;
}
OSStatus HIToolbarItemSetIconRef(void *inItem, void *inIcon) {
    h6_rec *r = tbi_rec(inItem);
    if (!r) return paramErr;
    tb_item *t = r->ext;
    if (inIcon) AcquireIconRef(inIcon);
    if (t->icon) ReleaseIconRef(t->icon);
    t->icon = inIcon;
    h6_send_simple(inItem, TB_kEventClassToolbarItem, 1 /* kEventToolbarItemImageChanged */);
    return noErr;
}
OSStatus HIToolbarItemSetMenu(void *inItem, void *inMenu) {
    h6_rec *r = tbi_rec(inItem);
    if (!r) return paramErr;
    if (inMenu && !h6_is_menu(inMenu)) return paramErr;
    tb_item *t = r->ext;
    if (inMenu) objc_retain((id)inMenu);
    if (t->menu) objc_release(t->menu);
    t->menu = (id)inMenu;
    return noErr;
}
static void tb_attr_events(void *item, u32 changed) {
    if (changed & TB_ITEM_DISABLED) h6_send_simple(item, TB_kEventClassToolbarItem, 7 /* kEventToolbarItemEnabledStateChanged */);
    if (changed & TB_ITEM_SELECTED) h6_send_simple(item, TB_kEventClassToolbarItem, 12 /* kEventToolbarItemSelectedStateChanged */);
}
OSStatus HIToolbarItemChangeAttributes(void *inItem, u32 inAttrsToSet, u32 inAttrsToClear) {
    h6_rec *r = tbi_rec(inItem);
    if (!r || ((inAttrsToSet | inAttrsToClear) & ~TB_ITEM_MUTABLE)) return paramErr;
    u32 old = r->attrs;
    r->attrs = (r->attrs | inAttrsToSet) & ~inAttrsToClear;
    tb_attr_events(inItem, old ^ r->attrs);
    return noErr;
}
/* sobreposição por janela: os bits postos ou tirados ficam na máscara da janela até sair por
 * inAttrsToNoLongerOverride; os de fora da máscara seguem os atributos gerais do item */
OSStatus HIToolbarItemChangeAttributesInWindow(void *inItem, void *inWindow, u32 inAttrsToSet, u32 inAttrsToClear, u32 inAttrsToNoLongerOverride) {
    h6_rec *r = tbi_rec(inItem);
    if (!r || ((inAttrsToSet | inAttrsToClear | inAttrsToNoLongerOverride) & ~TB_ITEM_MUTABLE)) return paramErr;
    if (!inWindow) return HIToolbarItemChangeAttributes(inItem, inAttrsToSet, inAttrsToClear);
    if (!h6_is_window(inWindow)) return h6_errInvalidWindowRef;
    tb_item *t = r->ext;
    tb_override *o = 0;
    for (int i = 0; i < t->novr; i++) if (t->ovr[i].win == inWindow) o = &t->ovr[i];
    if (!o) {
        tb_override *v = realloc(t->ovr, (usize)(t->novr + 1) * sizeof *v);
        if (!v) return h6_memFullErr;
        t->ovr = v;
        o = &t->ovr[t->novr++];
        o->win = inWindow; o->value = 0; o->mask = 0;
    }
    u32 before = (r->attrs & ~o->mask) | (o->value & o->mask);
    o->mask |= inAttrsToSet | inAttrsToClear;
    o->value = (o->value | inAttrsToSet) & ~inAttrsToClear;
    o->mask &= ~inAttrsToNoLongerOverride;
    o->value &= o->mask;
    u32 after = (r->attrs & ~o->mask) | (o->value & o->mask);
    if (!o->mask) {                                                /* nada mais sobreposto: a janela sai da lista */
        *o = t->ovr[t->novr - 1];
        t->novr--;
    }
    tb_attr_events(inItem, before ^ after);
    return noErr;
}

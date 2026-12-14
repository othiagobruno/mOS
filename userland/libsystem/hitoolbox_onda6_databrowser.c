/*
 * mOS libSystem — HIToolbox (onda 6): Data Browser (HIDataBrowser.h).
 *
 * O HIToolbox de 64 bits ainda exporta as funções do Data Browser, mas não tem CreateDataBrowserControl nem
 * AddDataBrowserListViewColumn: o ControlRef chega de outro lugar (nib, HIObjectCreate). No mOS qualquer ControlRef
 * (NSView) vira Data Browser na primeira chamada: o estado fica em h6_viewinfo(v)->more (com more_free), com
 * itens (ID, contêiner, estado), seleção, colunas (propriedade, flags, largura, posição), ordenação, geometria da
 * tabela e as DataBrowserCallbacks / DataBrowserCustomCallbacks, chamadas como no Carbon (itemDataCallback para texto
 * e ícone, itemCompareCallback para ordenar, itemNotificationCallback a cada item adicionado, removido, selecionado
 * ou desmarcado). Sem API de criação de coluna em 64 bits, a coluna nasce no primeiro Set* que a nomeia (largura,
 * posição ou flags); os Get* de coluna desconhecida dão errDataBrowserPropertyNotFound.
 *
 * Numa vista do próprio Carbon (_CXHIView, h6_hiview_new) o arquivo instala os tratadores de kEventControlDraw (a
 * lista: linhas, colunas na ordem, texto e ícone do itemDataCallback, drawItemCallback das células sem texto,
 * seleção) e de kEventControlClick (seleção pelo clique, com Cmd e Shift conforme as DataBrowserSelectionFlags).
 * Os headers do HIToolbox usam #pragma pack(push, 2): as structs ficam entre H6_PACK_BEGIN / H6_PACK_END.
 */
#include "hitoolbox_onda6.h"

typedef char **Handle;
long GetHandleSize(Handle h);
void SetHandleSize(Handle h, long size);
void CGContextFillRect(void *c, h6_R r);
void CGContextSetRGBFillColor(void *c, double r, double g, double b, double a);
OSStatus PlotIconRefInContext(id cgctx, const h6_R *r, u32 align, u32 transform, const void *label, u32 flags, void *icon);
extern id NSFontAttributeName, NSForegroundColorAttributeName;

/* erros (HIDataBrowser.h) */
#define db_errNotConfigured (-4970)
#define db_errItemNotFound (-4971)
#define db_errPropertyNotFound (-4972)

/* DataBrowserItemState */
#define DB_SELECTED 1u                 /* kDataBrowserItemIsSelected */
#define DB_OPEN 2u                     /* kDataBrowserContainerIsOpen */
#define DB_ANY_STATE 0xFFFFFFFFu       /* kDataBrowserItemAnyState */
/* DataBrowserItemNotification */
#define DB_N_ADDED 1u
#define DB_N_REMOVED 2u
#define DB_N_SELECTED 5u
#define DB_N_DESELECTED 6u
#define DB_N_SELECTION_CHANGED 14u
/* DataBrowserSelectionFlags */
#define DB_SEL_ONLY_ONE (1u << 1)
#define DB_SEL_CMD_TOGGLES (1u << 3)
#define DB_SEL_NO_DISJOINT (1u << 4)
#define DB_SEL_ALWAYS_EXTEND (1u << 5)
#define DB_SEL_NEVER_EMPTY (1u << 6)

H6_PACK_BEGIN
/* DataBrowserCallbacks: version @0, os 10 ponteiros da v1 a partir de @4 (84 bytes) */
typedef struct {
    u32 version;
    void *item_data, *item_compare, *item_notification, *add_drag_item, *accept_drag, *receive_drag, *post_process_drag,
        *item_help_content, *get_contextual_menu, *select_contextual_menu;
} db_callbacks;
/* DataBrowserCustomCallbacks: version @0, 7 ponteiros a partir de @4 (60 bytes) */
typedef struct {
    u32 version;
    void *draw_item, *edit_text, *hit_test, *tracking, *drag_region, *accept_drag, *receive_drag;
} db_custom_callbacks;
H6_PACK_END

typedef OSStatus (*db_item_data_fn)(void *browser, u64 item, u64 property, void *item_data, Boolean set_value);
typedef Boolean (*db_compare_fn)(void *browser, u64 one, u64 two, u64 sort_property);
/* a versão "WithItem" ocupa o mesmo campo; o quarto argumento (DataBrowserItemDataRef) vai 0 */
typedef void (*db_notify_fn)(void *browser, u64 item, u32 message, void *item_data);
typedef void (*db_draw_fn)(void *browser, u64 item, u64 property, u32 state, const h6_Rect *rect, i16 depth, Boolean color);

/* DataBrowserItemDataRef: o que o itemDataCallback preenche com SetDataBrowserItemData* */
#define DB_DATA_MAGIC 0x44424944u      /* 'DBID' */
typedef struct { u32 magic; u64 item, property; id text; void *icon; } db_item_data;

typedef struct { u64 id, parent; u32 state; } db_item;
typedef struct { u64 prop; u32 flags; u16 width; } db_col;      /* a ordem no vetor é a posição */
typedef struct db6 {
    void *view;
    db_item *items; usize n, cap;
    db_col *cols; usize ncol, capcol;
    u64 sort_prop;
    u32 sel_flags;
    u16 row_h, col_w;
    Boolean var_w, var_h;
    db_callbacks cb;
    db_custom_callbacks ccb;
    void *draw_handler;
    u64 anchor;                    /* último item clicado (âncora do Shift) */
} db6;

/* ================================================================ estado */
static void db_free(void *p) {
    db6 *d = p;
    if (d->draw_handler) RemoveEventHandler(d->draw_handler);
    free(d->items);
    free(d->cols);
    free(d);
}
static OSStatus db_draw_event(void *call, cc_event *ev, void *data);
static db6 *db_of(void *browser, OSStatus *err) {
    h6_view *vi = browser ? h6_viewinfo(browser) : 0;
    if (!vi) { if (err) *err = browser ? h6_errUnknownControl : paramErr; return 0; }
    if (vi->more) {
        if (vi->more_free != db_free) { if (err) *err = h6_errUnknownControl; return 0; }   /* outro tipo de controle */
        return vi->more;
    }
    db6 *d = calloc(1, sizeof *d);
    if (!d) { if (err) *err = h6_memFullErr; return 0; }
    d->view = browser;
    d->row_h = 18;
    d->col_w = 80;
    d->var_w = 1;
    vi->more = d;
    vi->more_free = db_free;
    if (h6_is_hiview(browser)) {
        h6_rec *r = h6_get(browser, H6_K_VIEW);
        static const cc_spec ev[2] = {{H6_kEventClassControl, 4 /* kEventControlDraw */}, {H6_kEventClassControl, 13 /* kEventControlClick */}};
        if (r) InstallEventHandler(&r->tgt, db_draw_event, 2, ev, d, &d->draw_handler);
    }
    return d;
}
static void db_redraw(db6 *d) { if (d->view) MSG(void, (id)d->view, "setNeedsDisplay:", (BOOL)YES); }
static db_item *db_find(db6 *d, u64 id) {
    for (usize i = 0; i < d->n; i++) if (d->items[i].id == id) return &d->items[i];
    return 0;
}
static db_col *db_col_find(db6 *d, u64 prop, usize *pos) {
    for (usize i = 0; i < d->ncol; i++) if (d->cols[i].prop == prop) { if (pos) *pos = i; return &d->cols[i]; }
    return 0;
}
/* sem AddDataBrowserListViewColumn em 64 bits: o Set* registra a coluna no fim da ordem */
static db_col *db_col_get(db6 *d, u64 prop) {
    db_col *c = db_col_find(d, prop, 0);
    if (c) return c;
    if (d->ncol == d->capcol) {
        usize nc = d->capcol ? d->capcol * 2 : 4;
        db_col *v = realloc(d->cols, nc * sizeof *v);
        if (!v) return 0;
        d->cols = v; d->capcol = nc;
    }
    c = &d->cols[d->ncol++];
    c->prop = prop; c->flags = 0; c->width = d->col_w;
    return c;
}
static void db_notify(db6 *d, u64 item, u32 msg) {
    if (d->cb.item_notification) ((db_notify_fn)d->cb.item_notification)(d->view, item, msg, 0);
}
static int db_state_match(u32 s, u32 want) {
    if (want == DB_ANY_STATE) return 1;
    if (want == 0) return s == 0;
    return (s & want) == want;
}
/* ordena os irmãos pelo itemCompareCallback (ordem crescente, estável) */
static void db_sort(db6 *d) {
    if (!d->sort_prop || !d->cb.item_compare) return;
    db_compare_fn cmp = (db_compare_fn)d->cb.item_compare;
    for (usize i = 1; i < d->n; i++) {
        db_item it = d->items[i];
        usize j = i;
        while (j > 0 && cmp(d->view, it.id, d->items[j - 1].id, d->sort_prop)) { d->items[j] = d->items[j - 1]; j--; }
        d->items[j] = it;
    }
}
/* lista visível: os itens da raiz e, abaixo de cada contêiner aberto, os filhos dele */
typedef struct { u64 *ids; usize n, cap; } db_ids;
static int db_ids_add(db_ids *v, u64 id) {
    if (v->n == v->cap) {
        usize nc = v->cap ? v->cap * 2 : 16;
        u64 *p = realloc(v->ids, nc * sizeof *p);
        if (!p) return -1;
        v->ids = p; v->cap = nc;
    }
    v->ids[v->n++] = id;
    return 0;
}
static void db_flatten(db6 *d, u64 container, int depth, int only_open, db_ids *out) {
    if (depth > 64) return;
    for (usize i = 0; i < d->n; i++) {
        db_item *it = &d->items[i];
        if (it->parent != container || it->id == container) continue;
        if (db_ids_add(out, it->id)) return;
        if (!only_open || (it->state & DB_OPEN)) db_flatten(d, it->id, depth + 1, only_open, out);
    }
}

/* ================================================================ callbacks */
OSStatus InitDataBrowserCallbacks(db_callbacks *callbacks) {
    if (!callbacks) return paramErr;
    memset(callbacks, 0, sizeof *callbacks);
    callbacks->version = 0;                                        /* kDataBrowserLatestCallbacks */
    return noErr;
}
OSStatus InitDataBrowserCustomCallbacks(db_custom_callbacks *callbacks) {
    if (!callbacks) return paramErr;
    memset(callbacks, 0, sizeof *callbacks);
    callbacks->version = 0;                                        /* kDataBrowserLatestCustomCallbacks */
    return noErr;
}
OSStatus SetDataBrowserCallbacks(void *browser, const db_callbacks *callbacks) {
    OSStatus err = noErr;
    if (!callbacks) return paramErr;
    if (callbacks->version != 0) return paramErr;                  /* só existe a v1 */
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->cb = *callbacks;
    db_sort(d);
    db_redraw(d);
    return noErr;
}
OSStatus SetDataBrowserCustomCallbacks(void *browser, const db_custom_callbacks *callbacks) {
    OSStatus err = noErr;
    if (!callbacks) return paramErr;
    if (callbacks->version != 0) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->ccb = *callbacks;
    db_redraw(d);
    return noErr;
}
OSStatus SetDataBrowserItemDataText(void *itemData, id theData) {
    db_item_data *x = itemData;
    if (!x || x->magic != DB_DATA_MAGIC) return paramErr;
    if (x->text) objc_release(x->text);
    x->text = h6_cfstr(theData);
    return noErr;
}
OSStatus SetDataBrowserItemDataIcon(void *itemData, void *theData) {
    db_item_data *x = itemData;
    if (!x || x->magic != DB_DATA_MAGIC) return paramErr;
    x->icon = theData;
    return noErr;
}

/* ================================================================ itens */
OSStatus AddDataBrowserItems(void *browser, u64 container, unsigned long numItems, const u64 *items, u64 preSortProperty) {
    (void)preSortProperty;
    OSStatus err = noErr;
    if (numItems && !items) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    if (container && !db_find(d, container)) return db_errItemNotFound;
    db_ids added = {0, 0, 0};
    for (unsigned long i = 0; i < numItems; i++) {
        u64 id = items[i];
        if (id == 0 || id == container || db_find(d, id)) continue;   /* kDataBrowserNoItem e repetidos não entram */
        if (d->n == d->cap) {
            usize nc = d->cap ? d->cap * 2 : 16;
            db_item *v = realloc(d->items, nc * sizeof *v);
            if (!v) { free(added.ids); return h6_memFullErr; }
            d->items = v; d->cap = nc;
        }
        db_item *it = &d->items[d->n++];
        it->id = id; it->parent = container; it->state = 0;
        db_ids_add(&added, id);
    }
    db_sort(d);
    for (usize i = 0; i < added.n; i++) db_notify(d, added.ids[i], DB_N_ADDED);
    free(added.ids);
    db_redraw(d);
    return noErr;
}
/* numItems 0 (ou items NULL) tira todos os itens do contêiner; tirar um contêiner tira os descendentes */
OSStatus RemoveDataBrowserItems(void *browser, u64 container, unsigned long numItems, const u64 *items, u64 preSortProperty) {
    (void)preSortProperty;
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_ids gone = {0, 0, 0};
    if (!numItems || !items) db_flatten(d, container, 0, 0, &gone);
    else {
        for (unsigned long i = 0; i < numItems; i++) {
            if (!db_find(d, items[i])) { free(gone.ids); return db_errItemNotFound; }
        }
        for (unsigned long i = 0; i < numItems; i++) {
            db_ids_add(&gone, items[i]);
            db_flatten(d, items[i], 0, 0, &gone);
        }
    }
    int sel_changed = 0;
    usize w = 0;
    for (usize i = 0; i < d->n; i++) {
        int drop = 0;
        for (usize k = 0; k < gone.n && !drop; k++) drop = gone.ids[k] == d->items[i].id;
        if (drop) { if (d->items[i].state & DB_SELECTED) sel_changed = 1; continue; }
        d->items[w++] = d->items[i];
    }
    d->n = w;
    for (usize i = 0; i < gone.n; i++) {
        if (gone.ids[i] == d->anchor) d->anchor = 0;
        db_notify(d, gone.ids[i], DB_N_REMOVED);
    }
    if (sel_changed) db_notify(d, 0, DB_N_SELECTION_CHANGED);
    free(gone.ids);
    db_redraw(d);
    return noErr;
}
OSStatus GetDataBrowserItemCount(void *browser, u64 container, Boolean recurse, u32 state, unsigned long *numItems) {
    OSStatus err = noErr;
    if (!numItems) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_ids v = {0, 0, 0};
    if (recurse) db_flatten(d, container, 0, 0, &v);
    else for (usize i = 0; i < d->n; i++) if (d->items[i].parent == container) db_ids_add(&v, d->items[i].id);
    unsigned long c = 0;
    for (usize i = 0; i < v.n; i++) { db_item *it = db_find(d, v.ids[i]); if (it && db_state_match(it->state, state)) c++; }
    free(v.ids);
    *numItems = c;
    return noErr;
}
/* o Handle recebe os DataBrowserItemIDs (unsigned long), redimensionado ao número de itens */
OSStatus GetDataBrowserItems(void *browser, u64 container, Boolean recurse, u32 state, Handle items) {
    OSStatus err = noErr;
    if (!items) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_ids v = {0, 0, 0}, out = {0, 0, 0};
    if (recurse) db_flatten(d, container, 0, 0, &v);
    else for (usize i = 0; i < d->n; i++) if (d->items[i].parent == container) db_ids_add(&v, d->items[i].id);
    for (usize i = 0; i < v.n; i++) { db_item *it = db_find(d, v.ids[i]); if (it && db_state_match(it->state, state)) db_ids_add(&out, it->id); }
    free(v.ids);
    long need = (long)(out.n * sizeof(u64));
    SetHandleSize(items, need);
    if (GetHandleSize(items) != need) { free(out.ids); return h6_memFullErr; }
    if (need) memcpy(*items, out.ids, (usize)need);
    free(out.ids);
    return noErr;
}
OSStatus GetDataBrowserItemState(void *browser, u64 item, u32 *state) {
    OSStatus err = noErr;
    if (!state) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_item *it = db_find(d, item);
    if (!it) return db_errItemNotFound;
    *state = it->state;
    return noErr;
}
Boolean IsDataBrowserItemSelected(void *browser, u64 item) {
    db6 *d = db_of(browser, 0);
    db_item *it = d ? db_find(d, item) : 0;
    return it && (it->state & DB_SELECTED);
}
/* rola a vista até a linha do item (se ele está visível, isto é, com os contêineres de cima abertos) */
OSStatus RevealDataBrowserItem(void *browser, u64 item, u64 propertyID, u8 options) {
    (void)propertyID; (void)options;
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    if (!db_find(d, item)) return db_errItemNotFound;
    db_ids v = {0, 0, 0};
    db_flatten(d, 0, 0, 1, &v);
    for (usize i = 0; i < v.n; i++) {
        if (v.ids[i] != item) continue;
        h6_R b = h6_ns_bounds((id)browser);
        h6_R row = {b.x, b.y + (double)i * d->row_h, b.w, d->row_h};
        if (cx_responds(object_getClass((id)browser), sel_registerName("scrollRectToVisible:")))
            MSG(BOOL, (id)browser, "scrollRectToVisible:", row);
        break;
    }
    free(v.ids);
    return noErr;
}

/* ================================================================ seleção */
/* aplica o estado desejado (want[i] para d->items[i]): primeiro as desmarcações, depois as marcações, cada uma com a
 * sua notificação; no fim kDataBrowserSelectionSetChanged se algo mudou. Os IDs saem antes das notificações porque
 * o callback pode mexer nos itens. */
static void db_apply_selection(db6 *d, const u8 *want) {
    db_ids off = {0, 0, 0}, on = {0, 0, 0};
    for (usize i = 0; i < d->n; i++) {
        int cur = (d->items[i].state & DB_SELECTED) != 0;
        if (cur && !want[i]) { d->items[i].state &= ~DB_SELECTED; db_ids_add(&off, d->items[i].id); }
        else if (!cur && want[i]) { d->items[i].state |= DB_SELECTED; db_ids_add(&on, d->items[i].id); }
    }
    for (usize i = 0; i < off.n; i++) db_notify(d, off.ids[i], DB_N_DESELECTED);
    for (usize i = 0; i < on.n; i++) db_notify(d, on.ids[i], DB_N_SELECTED);
    if (off.n || on.n) { db_notify(d, 0, DB_N_SELECTION_CHANGED); db_redraw(d); }
    free(off.ids);
    free(on.ids);
}
static usize db_index(db6 *d, u64 id, int *ok) {
    for (usize i = 0; i < d->n; i++) if (d->items[i].id == id) { *ok = 1; return i; }
    *ok = 0;
    return 0;
}
/* DataBrowserSetOption: kDataBrowserItemsAdd 0, Assign 1, Toggle 2, Remove 3 */
static OSStatus db_select(db6 *d, unsigned long n, const u64 *items, u32 op) {
    if (op > 3) return paramErr;
    if (!d->n) return noErr;
    u8 *want = calloc(d->n, 1);
    if (!want) return h6_memFullErr;
    usize before = 0;
    for (usize i = 0; i < d->n; i++) { want[i] = (d->items[i].state & DB_SELECTED) != 0; before += want[i]; }
    if (op == 1) memset(want, 0, d->n);
    long last = -1;                                                /* último item citado que ficou marcado */
    for (unsigned long k = 0; k < n; k++) {
        int ok;
        usize i = db_index(d, items[k], &ok);
        if (!ok) continue;                                         /* IDs desconhecidos são ignorados */
        if (op == 0 || op == 1) want[i] = 1;
        else if (op == 2) want[i] = !want[i];
        else want[i] = 0;
        if (want[i]) last = (long)i;
    }
    if (d->sel_flags & DB_SEL_ONLY_ONE) {
        usize count = 0;
        for (usize i = 0; i < d->n; i++) count += want[i];
        if (count > 1) {
            long keep = last;
            for (usize i = 0; keep < 0 && i < d->n; i++) if (want[i]) keep = (long)i;
            memset(want, 0, d->n);
            if (keep >= 0) want[keep] = 1;
        }
    }
    if (d->sel_flags & DB_SEL_NEVER_EMPTY) {
        usize after = 0;
        for (usize i = 0; i < d->n; i++) after += want[i];
        if (before && !after) { free(want); return noErr; }        /* o conjunto não pode esvaziar */
    }
    db_apply_selection(d, want);
    free(want);
    return noErr;
}
OSStatus SetDataBrowserSelectedItems(void *browser, unsigned long numItems, const u64 *items, u32 operation) {
    OSStatus err = noErr;
    if (numItems && !items) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    return db_select(d, numItems, items, operation);
}
OSStatus SetDataBrowserSelectionFlags(void *browser, u32 selectionFlags) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->sel_flags = selectionFlags;
    if (selectionFlags & DB_SEL_ONLY_ONE) {                         /* a seleção atual passa a ter no máximo um item */
        u64 keep = 0;
        for (usize i = 0; i < d->n; i++) if (d->items[i].state & DB_SELECTED) { keep = d->items[i].id; break; }
        if (keep) db_select(d, 1, &keep, 1);
    }
    return noErr;
}
OSStatus GetDataBrowserSelectionFlags(void *browser, u32 *selectionFlags) {
    OSStatus err = noErr;
    if (!selectionFlags) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    *selectionFlags = d->sel_flags;
    return noErr;
}
/* primeiro e último item marcados na ordem da lista (kDataBrowserNoItem se não há seleção) */
OSStatus GetDataBrowserSelectionAnchor(void *browser, u64 *first, u64 *last) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    u64 f = 0, l = 0;
    db_ids v = {0, 0, 0};
    db_flatten(d, 0, 0, 0, &v);
    for (usize i = 0; i < v.n; i++) {
        db_item *it = db_find(d, v.ids[i]);
        if (!it || !(it->state & DB_SELECTED)) continue;
        if (!f) f = it->id;
        l = it->id;
    }
    free(v.ids);
    if (first) *first = f;
    if (last) *last = l;
    return noErr;
}

/* ================================================================ propriedades, colunas e geometria */
OSStatus SetDataBrowserPropertyFlags(void *browser, u64 property, u32 flags) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_col *c = db_col_get(d, property);
    if (!c) return h6_memFullErr;
    c->flags = flags;
    db_redraw(d);
    return noErr;
}
OSStatus GetDataBrowserPropertyFlags(void *browser, u64 property, u32 *flags) {
    OSStatus err = noErr;
    if (!flags) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_col *c = db_col_find(d, property, 0);
    if (!c) return db_errPropertyNotFound;
    *flags = c->flags;
    return noErr;
}
OSStatus SetDataBrowserSortProperty(void *browser, u64 property) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->sort_prop = property;
    db_sort(d);
    db_redraw(d);
    return noErr;
}
OSStatus SetDataBrowserTableViewColumnPosition(void *browser, u64 column, unsigned long position) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    if (!db_col_get(d, column)) return h6_memFullErr;
    usize from = 0;
    db_col_find(d, column, &from);
    usize to = position < d->ncol ? (usize)position : d->ncol - 1;
    db_col c = d->cols[from];
    if (to < from) for (usize i = from; i > to; i--) d->cols[i] = d->cols[i - 1];
    else for (usize i = from; i < to; i++) d->cols[i] = d->cols[i + 1];
    d->cols[to] = c;
    db_redraw(d);
    return noErr;
}
OSStatus GetDataBrowserTableViewColumnPosition(void *browser, u64 column, unsigned long *position) {
    OSStatus err = noErr;
    if (!position) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    usize pos = 0;
    if (!db_col_find(d, column, &pos)) return db_errPropertyNotFound;
    *position = pos;
    return noErr;
}
/* largura padrão: vale para todas as colunas */
OSStatus SetDataBrowserTableViewColumnWidth(void *browser, u16 width) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->col_w = width;
    for (usize i = 0; i < d->ncol; i++) d->cols[i].width = width;
    db_redraw(d);
    return noErr;
}
OSStatus GetDataBrowserTableViewColumnWidth(void *browser, u16 *width) {
    OSStatus err = noErr;
    if (!width) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    *width = d->col_w;
    return noErr;
}
OSStatus SetDataBrowserTableViewNamedColumnWidth(void *browser, u64 column, u16 width) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_col *c = db_col_get(d, column);
    if (!c) return h6_memFullErr;
    c->width = width;
    db_redraw(d);
    return noErr;
}
OSStatus GetDataBrowserTableViewNamedColumnWidth(void *browser, u64 column, u16 *width) {
    OSStatus err = noErr;
    if (!width) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    db_col *c = db_col_find(d, column, 0);
    if (!c) return db_errPropertyNotFound;
    *width = c->width;
    return noErr;
}
OSStatus GetDataBrowserTableViewRowHeight(void *browser, u16 *height) {
    OSStatus err = noErr;
    if (!height) return paramErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    *height = d->row_h;
    return noErr;
}
OSStatus SetDataBrowserTableViewGeometry(void *browser, Boolean variableWidthColumns, Boolean variableHeightRows) {
    OSStatus err = noErr;
    db6 *d = db_of(browser, &err);
    if (!d) return err;
    d->var_w = variableWidthColumns != 0;
    d->var_h = variableHeightRows != 0;
    return noErr;
}

/* ================================================================ desenho e clique (só em _CXHIView) */
static id db_attrs(int selected) {
    cx_class_t *dk = h6_cls("NSMutableDictionary"), *fk = h6_cls("NSFont"), *ck = h6_cls("NSColor");
    if (!dk) return 0;
    id a = MSG0(id, MSG0(id, (id)dk, "alloc"), "init");
    id f = fk ? MSG(id, (id)fk, "systemFontOfSize:", 12.0) : 0;
    id c = ck ? MSG0(id, (id)ck, selected ? "whiteColor" : "blackColor") : 0;
    if (a && f) MSG(void, a, "setObject:forKey:", f, NSFontAttributeName);
    if (a && c) MSG(void, a, "setObject:forKey:", c, NSForegroundColorAttributeName);
    return a;
}
static void db_draw(db6 *d, void *cg) {
    h6_R b = h6_ns_bounds((id)d->view);
    CGContextSetRGBFillColor(cg, 1, 1, 1, 1);
    CGContextFillRect(cg, b);
    db_ids v = {0, 0, 0};
    db_flatten(d, 0, 0, 1, &v);
    id plain = db_attrs(0), sel = db_attrs(1);
    SEL draw_sel = sel_registerName("drawInRect:withAttributes:");
    for (usize row = 0; row < v.n; row++) {
        db_item *it = db_find(d, v.ids[row]);
        if (!it) continue;
        u64 id_ = it->id;
        u32 st = it->state;
        double y = b.y + (double)row * d->row_h;
        if (y > b.y + b.h) break;
        h6_R rr = {b.x, y, b.w, d->row_h};
        if (st & DB_SELECTED) { CGContextSetRGBFillColor(cg, 0.0, 0.40, 0.86, 1); CGContextFillRect(cg, rr); }
        double x = b.x;
        for (usize ci = 0; ci < d->ncol; ci++) {
            db_col col = d->cols[ci];
            h6_R cell = {x, y, col.width, d->row_h};
            x += col.width;
            db_item_data data = {DB_DATA_MAGIC, id_, col.prop, 0, 0};
            OSStatus rc = d->cb.item_data ? ((db_item_data_fn)d->cb.item_data)(d->view, id_, col.prop, &data, 0) : db_errNotConfigured;
            double tx = cell.x + 4;
            if (rc == noErr && data.icon) {
                h6_R ir = {tx, cell.y + (cell.h - 16) / 2, 16, 16};
                PlotIconRefInContext((id)cg, &ir, 0, 0, 0, 0, data.icon);
                tx += 20;
            }
            if (rc == noErr && data.text) {
                h6_R tr = {tx, cell.y + 1, cell.x + cell.w - tx - 2, cell.h - 2};
                if (tr.w > 0) ((void (*)(id, SEL, h6_R, id))objc_msgSend)(data.text, draw_sel, tr, (st & DB_SELECTED) ? sel : plain);
            } else if (!data.icon && d->ccb.draw_item) {
                h6_Rect q = h6_to_qd(cell);
                ((db_draw_fn)d->ccb.draw_item)(d->view, id_, col.prop, st, &q, 32, 1);
            }
            if (data.text) objc_release(data.text);
        }
    }
    if (plain) objc_release(plain);
    if (sel) objc_release(sel);
    free(v.ids);
}
/* clique numa linha: Cmd alterna (kDataBrowserCmdTogglesSelection), Shift estende da âncora, sem modificador
 * seleciona só o item; fora das linhas tira a seleção */
static void db_click(db6 *d, h6_P p, u32 mods) {
    h6_R b = h6_ns_bounds((id)d->view);
    db_ids v = {0, 0, 0};
    db_flatten(d, 0, 0, 1, &v);
    double rowf = (p.y - b.y) / (d->row_h ? d->row_h : 1);
    long row = rowf < 0 ? -1 : (long)rowf;
    int cmd = (mods & 0x100) != 0, shift = (mods & 0x200) != 0;
    if (row < 0 || (usize)row >= v.n) {
        if (!cmd && !shift) db_select(d, 0, 0, 1);
        free(v.ids);
        return;
    }
    u64 id_ = v.ids[row];
    if (d->sel_flags & DB_SEL_ONLY_ONE) db_select(d, 1, &id_, 1);
    else if (shift && d->anchor) {
        long a = -1;
        for (usize i = 0; i < v.n; i++) if (v.ids[i] == d->anchor) a = (long)i;
        if (a < 0) db_select(d, 1, &id_, 1);
        else {
            long lo = a < row ? a : row, hi = a < row ? row : a;
            db_select(d, (unsigned long)(hi - lo + 1), &v.ids[lo], (d->sel_flags & DB_SEL_NO_DISJOINT) ? 1 : 0);
        }
    } else if (cmd && (d->sel_flags & DB_SEL_CMD_TOGGLES)) db_select(d, 1, &id_, (d->sel_flags & DB_SEL_NO_DISJOINT) ? 1 : 2);
    else if ((cmd || shift) || (d->sel_flags & DB_SEL_ALWAYS_EXTEND)) db_select(d, 1, &id_, (d->sel_flags & DB_SEL_NO_DISJOINT) ? 1 : 0);
    else db_select(d, 1, &id_, 1);
    if (!shift || !d->anchor) d->anchor = id_;
    free(v.ids);
}
static OSStatus db_draw_event(void *call, cc_event *ev, void *data) {
    (void)call;
    db6 *d = data;
    if (!d || !ev) return h6_eventNotHandledErr;
    if (ev->kind == 4) {
        void *cg = 0;
        if (GetEventParameter(ev, H6_kEventParamCGContextRef, H6_kEventParamCGContextRef, 0, sizeof cg, 0, &cg) != noErr || !cg)
            return h6_eventNotHandledErr;
        db_draw(d, cg);
        return noErr;
    }
    if (ev->kind == 13) {
        h6_P p = {0, 0};
        u32 mods = 0;
        if (GetEventParameter(ev, H6_kEventParamMouseLocation, H6_typeHIPoint, 0, sizeof p, 0, &p) != noErr) return h6_eventNotHandledErr;
        GetEventParameter(ev, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods);
        db_click(d, p, mods);
        return noErr;
    }
    return h6_eventNotHandledErr;
}

/*
 * mOS libSystem — HIToolbox (onda 6): Menu Manager do Carbon sobre o NSMenu do AppKit.
 *
 * MenuRef = o próprio NSMenu; os itens são os NSMenuItem (o índice do Carbon começa em 1, o do AppKit em 0).
 * O que o Carbon guarda por item e o NSMenuItem não tem (HICommand, refcon, atributos, marca, estilo, modificadores,
 * glifo, tecla virtual, ícone, fonte) fica nas propriedades do registro do menu (h6_rec, item = índice) com o criador
 * interno 'mOS6'. Inserir e apagar itens desloca essas propriedades (h6_prop_shift_items), junto com as propriedades
 * do app (Get/SetMenuItemProperty). O MenuID e os atributos do menu ficam no registro (id_num, attrs); o resto do
 * menu (tamanho calculado, ícone do título, MDEF, fonte, menu desativado) fica em ->ext.
 *
 * Barra de menus = [NSApp mainMenu]: cada item da raiz tem um menu como submenu. O mOS desenha o 1º item da raiz como o
 * menu do app, então os menus do Carbon entram depois dele. Escolher um item criado aqui manda kEventCommandProcess
 * (kHICommandFromMenu) ao alvo do menu, que sobe para a aplicação; sem tratador, os comandos padrão (sair, minimizar,
 * zoom, trazer para a frente, alternar janelas) fazem o que o tratador padrão do Carbon faz.
 */
#include "hitoolbox_onda6.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
u32 GetEventClass(cc_event *e);
u32 GetEventKind(cc_event *e);
OSStatus SetSystemUIMode(u32 mode, u32 opts);
void GetSystemUIMode(u32 *mode, u32 *opts);
void *CGImageRetain(void *img);
void CGImageRelease(void *img);
OSErr AcquireIconRef(void *ref);
OSErr ReleaseIconRef(void *ref);
void CGContextSetRGBFillColor(void *c, double r, double g, double b, double a);
void CGContextFillRect(void *c, h6_R r);
/* appkit_menupop.c: menu aberto agora e o pop-up que devolve o item escolhido sem mandar a ação */
int cx_menu_tracking_info(id *menu, int *hl, double frame[4], double *item_top, double *item_h);
id cx_menu_popup_choose(id menu, int pos, h6_P pt, int mode, double min_w, double font_size, id from_view);

/* ================================================================ constantes (Menus.h, Events.h, CarbonEvents.h) */
#define M6_CR 0x6d4f5336u                 /* 'mOS6': criador das propriedades internas */
#define M6_CMD 0x636d6420u                /* 'cmd ' MenuCommand */
#define M6_RCON 0x72636f6eu               /* 'rcon' URefCon */
#define M6_ATTR 0x61747472u               /* 'attr' MenuItemAttributes */
#define M6_MARK 0x6d61726bu               /* 'mark' */
#define M6_STYL 0x7374796cu               /* 'styl' Style */
#define M6_MODS 0x6d6f6473u               /* 'mods' modificadores do atalho */
#define M6_CKEY 0x636b6579u               /* 'ckey' caractere do atalho */
#define M6_VKEY 0x766b6579u               /* 'vkey' tecla virtual do atalho */
#define M6_GLYP 0x676c7970u               /* 'glyp' glifo do atalho */
#define M6_ICON 0x69636f6eu               /* 'icon' tipo + handle do ícone */
#define M6_FONT 0x666f6e74u               /* 'font' CTFontRef (retido) */

#define kMA_ExcludesMarkColumn (1u << 0)
#define kMA_Hidden (1u << 4)
#define kMIA_Disabled (1u << 0)
#define kMIA_IconDisabled (1u << 1)
#define kMIA_Hidden (1u << 5)
#define kMIA_Separator (1u << 6)
#define kMIA_SectionHeader (1u << 7)
#define kMIA_UseVirtualKey (1u << 10)
#define kMIA_IncludeInCmdKeyMatching (1u << 12)
#define kMenuShift (1u << 0)
#define kMenuOption (1u << 1)
#define kMenuControl (1u << 2)
#define kMenuNoCommand (1u << 3)
#define m6_checkMark 0x12
#define m6_diamondMark 0x13
#define m6_kInsertHierarchicalMenu (-1)
#define m6_menuUsesSystemDefErr (-5621)
/* EventModifiers do Carbon */
#define m6_cmdKey 0x0100u
#define m6_shiftKey 0x0200u
#define m6_optionKey 0x0800u
#define m6_controlKey 0x1000u
/* NSEventModifierFlags */
#define m6_NSShift (1ull << 17)
#define m6_NSControl (1ull << 18)
#define m6_NSOption (1ull << 19)
#define m6_NSCommand (1ull << 20)

#define M6_SEL "_cxCarbonMenuItemChosen:"

H6_PACK_BEGIN
typedef struct {
    u64 whichData;
    u8 *text;
    u16 mark, cmdKey;
    u32 cmdKeyGlyph, cmdKeyModifiers;
    u8 style, enabled, iconEnabled, filler1;
    i32 iconID;
    u32 iconType;
    void *iconHandle;
    u32 cmdID, encoding;
    i16 submenuID;
    void *submenuHandle;
    i32 fontID;
    void *refcon;
    u32 attr;
    id cfText;
    void *properties;
    u32 indent;
    u16 cmdVirtualKey;
    id attributedText;
    id font;
} m6_itemdata;                            /* MenuItemDataRec */
typedef struct {
    u32 defType;
    union { void *defProc; struct { id classID; void *initEvent; } view; } u;
} m6_defspec;                             /* MenuDefSpec */
typedef struct {
    u32 contentType;
    union { id tagCFString; u8 tagString[256]; struct { i16 id, index; } res; void *te; i16 res16; } u;
} m6_hmcontent;                           /* HMHelpContent */
typedef struct { i32 version; h6_Rect absHotRect; i16 tagSide; m6_hmcontent content[2]; } m6_hmrec;   /* HMHelpContentRec */
typedef struct { u16 what; unsigned long message; u32 when; h6_Point where; u16 modifiers; } m6_evrec;  /* EventRecord */
typedef struct { u32 version; u16 state; u32 attributes; double condensedTitleExtra; } m6_titleinfo;  /* HIThemeMenuTitleDrawInfo */
typedef struct { u32 type; void *h; } m6_icon;
H6_PACK_END

typedef struct {
    u8 size_ok, disabled, has_def;
    i16 w, h;
    u32 icon_type;
    void *icon;
    m6_defspec def;
    id font;
} m6_ext;

/* ================================================================ apoio */
static int resp(id o, const char *s) { return o && cx_responds(object_getClass(o), sel_registerName(s)); }
static id cls_obj(const char *n) { return (id)cx_class_named(n); }

static id app(void) {
    if (!NSApp) { id c = cls_obj("NSApplication"); if (c) MSG0(id, c, "sharedApplication"); }
    return NSApp;
}

static void icon_retain(u32 type, void *p) {
    if (!p) return;
    if (type == 6) AcquireIconRef(p);              /* kMenuIconRefType */
    else if (type == 7) CGImageRetain(p);          /* kMenuCGImageRefType */
    else if (type == 9) objc_retain((id)p);        /* kMenuIconResourceType (CFString) */
}
static void icon_release(u32 type, void *p) {
    if (!p) return;
    if (type == 6) ReleaseIconRef(p);
    else if (type == 7) CGImageRelease(p);
    else if (type == 9) objc_release((id)p);
}

static void m6_ext_free(void *p) {
    m6_ext *x = p;
    if (!x) return;
    objc_release(x->font);
    icon_release(x->icon_type, x->icon);
    if (x->has_def && x->def.defType == 1) objc_release(x->def.u.view.classID);
    free(x);
}

static h6_rec *mrec(void *m) { return h6_is_menu(m) ? h6_get(m, H6_K_MENU) : 0; }
static m6_ext *mext(h6_rec *r) {
    if (!r) return 0;
    if (!r->ext) { r->ext = calloc(1, sizeof(m6_ext)); if (r->ext) r->ext_free = m6_ext_free; }
    return r->ext;
}
static void size_dirty(h6_rec *r) { m6_ext *x = mext(r); if (x) x->size_ok = 0; }

static i64 mcount(id m) { return m ? MSG0(i64, m, "numberOfItems") : 0; }
static id mitem(id m, u32 i) { return m && i >= 1 && (i64)i <= mcount(m) ? MSG(id, m, "itemAtIndex:", (i64)(i - 1)) : 0; }
static i16 menu_id(id m) { h6_rec *r = m ? h6_find(m) : 0; return r ? (i16)r->id_num : 0; }
/* só um menu que passou pelo Carbon tem MenuID: o menu do app e os do Cocoa não casam com o ID 0 */
static int has_id(id m, i16 mid) { h6_rec *r = m ? h6_find(m) : 0; return r && r->kind == H6_K_MENU && (i16)r->id_num == mid; }

static u32 pget32(h6_rec *r, u32 i, u32 tag, u32 dflt) { u32 v = dflt; h6_prop_get(r, i, M6_CR, tag, sizeof v, 0, &v, 0); return v; }
static void pset32(h6_rec *r, u32 i, u32 tag, u32 v) { h6_prop_set(r, i, M6_CR, tag, sizeof v, &v); }
static int phas(h6_rec *r, u32 i, u32 tag) { return r && h6_prop_size(r, i, M6_CR, tag, 0, -1) == noErr; }
static void *pgetp(h6_rec *r, u32 i, u32 tag) { void *v = 0; h6_prop_get(r, i, M6_CR, tag, sizeof v, 0, &v, 0); return v; }
static void psetp(h6_rec *r, u32 i, u32 tag, void *v) { h6_prop_set(r, i, M6_CR, tag, sizeof v, &v); }

/* fonte retida guardada por item: troca soltando a antiga */
static void item_font_set(h6_rec *r, u32 i, id f) {
    id old = (id)pgetp(r, i, M6_FONT);
    objc_retain(f);
    if (f) psetp(r, i, M6_FONT, f); else h6_prop_remove(r, i, M6_CR, M6_FONT, 0);
    objc_release(old);
}
/* ícone retido guardado por item */
static void item_icon_set(h6_rec *r, u32 i, u32 type, void *h) {
    m6_icon old = {0, 0};
    h6_prop_get(r, i, M6_CR, M6_ICON, sizeof old, 0, &old, 0);
    icon_retain(type, h);
    if (type || h) { m6_icon n = {type, h}; h6_prop_set(r, i, M6_CR, M6_ICON, sizeof n, &n); }
    else h6_prop_remove(r, i, M6_CR, M6_ICON, 0);
    icon_release(old.type, old.h);
}
/* solta o que as propriedades internas dos itens [first, first+n) retêm (antes de apagar os itens) */
static void items_drop(h6_rec *r, u32 first, u32 n) {
    for (u32 i = first; i < first + n; i++) { item_font_set(r, i, 0); item_icon_set(r, i, 0, 0); }
}

/* a barra de menus do mOS sincroniza de novo quando o menu principal é trocado (o mesmo objeto basta) */
static void bar_dirty(void) {
    id a = app();
    id mm = a ? MSG0(id, a, "mainMenu") : 0;
    if (mm) MSG(void, a, "setMainMenu:", mm);
}

static id new_nsmenu(id title) {
    id c = cls_obj("NSMenu");
    if (!c) return 0;
    id m = MSG(id, MSG0(id, c, "alloc"), "initWithTitle:", title ? title : cx_str(""));
    /* o Carbon decide o estado de cada item (Enable/DisableMenuItem), não a validação do Cocoa */
    if (m) MSG(void, m, "setAutoenablesItems:", (BOOL)NO);
    return m;
}

/* raiz: [NSApp mainMenu]; criada com o item do menu do app na frente quando falta */
static id root_menu(int create) {
    id a = app();
    if (!a) return 0;
    id m = MSG0(id, a, "mainMenu");
    if (m || !create) return m;
    m = new_nsmenu(cx_str("MainMenu"));
    if (!m) return 0;
    id appm = new_nsmenu(cx_str(""));
    id it = MSG(id, MSG0(id, cls_obj("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", cx_str(""), (SEL)0, cx_str(""));
    if (it && appm) { MSG(void, it, "setSubmenu:", appm); MSG(void, m, "addItem:", it); }
    objc_release(it); objc_release(appm);
    MSG(void, a, "setMainMenu:", m);
    objc_release(m);
    return MSG0(id, a, "mainMenu");
}

/* menus hierárquicos da lista de menus (InsertMenu com kInsertHierarchicalMenu) */
static id m6_hier[64];
static int m6_nhier;
static i16 m6_hilite;                      /* HiliteMenu / FlashMenuBar */
static u8 m6_flash_all;
static id m6_popup;                        /* menu aberto por PopUpMenuSelect */
static id m6_dock_menu;                    /* SetApplicationDockTileMenu */

static int hier_index(id m) { for (int i = 0; i < m6_nhier; i++) if (m6_hier[i] == m) return i; return -1; }

/* ---------------------------------------------------------------- escolha de um item */
static void std_command(u32 cmd) {
    id a = app();
    if (!a) return;
    id w = MSG0(id, a, "keyWindow");
    if (!w) w = MSG0(id, a, "mainWindow");
    switch (cmd) {
    case 0x71756974u:                                                  /* 'quit' */
        MSG(void, a, "terminate:", (id)0); break;
    case 0x6d696e69u:                                                  /* 'mini' */
        if (resp(w, "performMiniaturize:")) MSG(void, w, "performMiniaturize:", (id)0);
        else if (resp(w, "miniaturize:")) MSG(void, w, "miniaturize:", (id)0);
        break;
    case 0x7a6f6f6du:                                                  /* 'zoom' */
        if (resp(w, "performZoom:")) MSG(void, w, "performZoom:", (id)0);
        else if (resp(w, "zoom:")) MSG(void, w, "zoom:", (id)0);
        break;
    case 0x66726e74u: case 0x62667274u:                                /* 'frnt' 'bfrt' */
        if (resp(a, "arrangeInFront:")) MSG(void, a, "arrangeInFront:", (id)0);
        break;
    case 0x726f7477u: {                                                /* 'rotw': a janela de trás vem para a frente */
        id ws = resp(a, "orderedWindows") ? MSG0(id, a, "orderedWindows") : 0;
        u64 n = ws ? MSG0(u64, ws, "count") : 0;
        if (n >= 2) MSG(void, MSG(id, ws, "objectAtIndex:", (u64)(n - 1)), "makeKeyAndOrderFront:", (id)0);
        break;
    }
    default: break;
    }
}

static void m6_chosen(id self, SEL sc, id sender) {
    (void)sc;
    id m = sender && resp(sender, "menu") ? MSG0(id, sender, "menu") : 0;
    if (!m) m = self;
    i64 pos = sender ? MSG(i64, m, "indexOfItem:", sender) : -1;
    if (pos < 0) return;
    h6_rec *r = mrec(m);
    h6_HICommand c;
    memset(&c, 0, sizeof c);
    c.attributes = H6_kHICommandFromMenu;
    c.commandID = pget32(r, (u32)pos + 1, M6_CMD, 0);
    c.menu.menuRef = m;
    c.menu.menuItemIndex = (u16)(pos + 1);
    if (h6_process_command(m, &c) == h6_eventNotHandledErr) std_command(c.commandID);
}

static void chosen_ensure(void) {
    static int done;
    if (done) return;
    cx_class_t *c = cx_class_named("NSMenu");
    if (!c) return;
    cx_add_method(c, M6_SEL, (void *)m6_chosen);
    done = 1;
}

/* ---------------------------------------------------------------- atalho, marca, atributos */
static u64 cocoa_mask(u32 mods) {
    u64 m = 0;
    if (!(mods & kMenuNoCommand)) m |= m6_NSCommand;
    if (mods & kMenuShift) m |= m6_NSShift;
    if (mods & kMenuOption) m |= m6_NSOption;
    if (mods & kMenuControl) m |= m6_NSControl;
    return m;
}
static u32 carbon_mods(u64 m) {
    u32 r = 0;
    if (!(m & m6_NSCommand)) r |= kMenuNoCommand;
    if (m & m6_NSShift) r |= kMenuShift;
    if (m & m6_NSOption) r |= kMenuOption;
    if (m & m6_NSControl) r |= kMenuControl;
    return r;
}
static u16 up(u16 c) { return c >= 'a' && c <= 'z' ? (u16)(c - 32) : c; }

static u16 item_key(id it, h6_rec *r, u32 idx) {
    if (phas(r, idx, M6_CKEY)) return (u16)pget32(r, idx, M6_CKEY, 0);
    id k = it ? MSG0(id, it, "keyEquivalent") : 0;
    if (!k || MSG0(u64, k, "length") == 0) return 0;
    return up(MSG(u16, k, "characterAtIndex:", (u64)0));
}
static u32 item_mods(id it, h6_rec *r, u32 idx) {
    if (phas(r, idx, M6_MODS)) return pget32(r, idx, M6_MODS, 0);
    if (!it || !item_key(it, r, idx)) return 0;
    return carbon_mods(MSG0(u64, it, "keyEquivalentModifierMask"));
}
/* o atalho do Carbon no NSMenuItem: letra minúscula (no Cocoa, maiúscula implica Shift) e a máscara */
static void apply_key(id it, h6_rec *r, u32 idx) {
    if (!it) return;
    u16 ch = (u16)pget32(r, idx, M6_CKEY, 0);
    if (!ch) { MSG(void, it, "setKeyEquivalent:", cx_str("")); return; }
    u16 c = ch >= 'A' && ch <= 'Z' ? (u16)(ch + 32) : ch;
    id s = MSG(id, cls_obj("NSString"), "stringWithCharacters:length:", (const u16 *)&c, (u64)1);
    MSG(void, it, "setKeyEquivalent:", s);
    MSG(void, it, "setKeyEquivalentModifierMask:", cocoa_mask(pget32(r, idx, M6_MODS, 0)));
}

static int is_sep(id it) { return it && resp(it, "isSeparatorItem") && MSG0(BOOL, it, "isSeparatorItem"); }
static int is_header(id it) { return it && resp(it, "isSectionHeader") && MSG0(BOOL, it, "isSectionHeader"); }

static u32 item_attrs(id it, h6_rec *r, u32 idx) {
    u32 a = pget32(r, idx, M6_ATTR, 0) & ~(kMIA_Disabled | kMIA_Hidden | kMIA_Separator | kMIA_SectionHeader);
    if (!it) return a;
    if (!MSG0(BOOL, it, "isEnabled")) a |= kMIA_Disabled;
    if (MSG0(BOOL, it, "isHidden")) a |= kMIA_Hidden;
    if (is_sep(it)) a |= kMIA_Separator;
    if (is_header(it)) a |= kMIA_SectionHeader;
    return a;
}

static u16 item_mark(id it, h6_rec *r, u32 idx) {
    if (phas(r, idx, M6_MARK)) return (u16)pget32(r, idx, M6_MARK, 0);
    i64 st = it ? MSG0(i64, it, "state") : 0;
    return st == 1 ? m6_checkMark : st == -1 ? m6_diamondMark : 0;
}
static void set_mark(id it, h6_rec *r, u32 idx, u16 mark) {
    pset32(r, idx, M6_MARK, mark);
    i64 st = mark == 0 ? 0 : mark == m6_diamondMark ? -1 : 1;   /* NSControlStateValueOff / Mixed / On */
    if (it) MSG(void, it, "setState:", st);
}

/* ---------------------------------------------------------------- criar, inserir, apagar */
static id new_item(id title, u32 attrs, id menu) {
    id c = cls_obj("NSMenuItem");
    if (!c) return 0;
    if (attrs & kMIA_Separator) return MSG0(id, c, "separatorItem");
    id it;
    if ((attrs & kMIA_SectionHeader) && resp(c, "sectionHeaderWithTitle:")) it = MSG(id, c, "sectionHeaderWithTitle:", title ? title : cx_str(""));
    else {
        chosen_ensure();
        it = MSG(id, MSG0(id, c, "alloc"), "initWithTitle:action:keyEquivalent:", title ? title : cx_str(""), sel_registerName(M6_SEL), cx_str(""));
        if (it) MSG(void, it, "setTarget:", menu);
    }
    if (!it) return 0;
    if (attrs & kMIA_Disabled) MSG(void, it, "setEnabled:", (BOOL)NO);
    if (attrs & kMIA_Hidden) MSG(void, it, "setHidden:", (BOOL)YES);
    return it;
}

/* insere depois do item `after` (0 = no começo); devolve o índice novo (1...) ou 0 */
static u32 insert_item(id m, h6_rec *r, u32 after, id title, u32 attrs, u32 cmd) {
    i64 n = mcount(m);
    if ((i64)after > n) after = (u32)n;
    id copy = title ? h6_cfstr(title) : 0;
    id it = new_item(copy, attrs, m);
    objc_release(copy);
    if (!it) return 0;
    MSG(void, m, "insertItem:atIndex:", it, (i64)after);
    objc_release(it);
    u32 idx = after + 1;
    h6_prop_shift_items(r, idx, 1);
    pset32(r, idx, M6_CMD, cmd);
    pset32(r, idx, M6_ATTR, attrs);
    size_dirty(r);
    return idx;
}

static void delete_items(id m, h6_rec *r, u32 first, u32 n) {
    items_drop(r, first, n);
    for (u32 k = 0; k < n; k++) MSG(void, m, "removeItemAtIndex:", (i64)(first - 1));
    h6_prop_shift_items(r, first, -(int)n);
    size_dirty(r);
}

/* troca o item por outro do tipo pedido (separador, cabeçalho ou normal) mantendo o resto */
static void retype_item(id m, h6_rec *r, u32 idx, u32 attrs) {
    id old = mitem(m, idx);
    if (!old) return;
    id title = MSG0(id, old, "title");
    objc_retain(title);
    id it = new_item(title, attrs, m);
    objc_release(title);
    if (!it) return;
    if (!(attrs & kMIA_Separator)) {
        id sub = MSG0(id, old, "submenu");
        if (sub) MSG(void, it, "setSubmenu:", sub);
        MSG(void, it, "setState:", MSG0(i64, old, "state"));
    }
    MSG(void, m, "removeItemAtIndex:", (i64)(idx - 1));
    MSG(void, m, "insertItem:atIndex:", it, (i64)(idx - 1));
    objc_release(it);
    apply_key(mitem(m, idx), r, idx);
}

/* ---------------------------------------------------------------- menus que têm este como submenu */
typedef struct { id target; id parents[32]; int np; id items[32]; int ni; } m6_par;
static void par_add(id *v, int *n, id o) { for (int i = 0; i < *n; i++) if (v[i] == o) return; if (*n < 32) v[(*n)++] = o; }
static void par_walk(id menu, m6_par *p, int depth) {
    if (!menu || depth > 8) return;
    i64 n = mcount(menu);
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, menu, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (!sub) continue;
        if (sub == p->target) { par_add(p->parents, &p->np, menu); par_add(p->items, &p->ni, it); }
        else par_walk(sub, p, depth + 1);
    }
}
static void find_parents(id m, m6_par *p) {
    memset(p, 0, sizeof *p);
    p->target = m;
    par_walk(root_menu(0), p, 0);
    for (int i = 0; i < m6_nhier; i++) par_walk(m6_hier[i], p, 1);
}

/* menu com o MenuID na barra (e nos submenus dela) e na lista hierárquica */
static id find_by_id(id menu, i16 mid, int depth) {
    if (!menu || depth > 8) return 0;
    i64 n = mcount(menu);
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, menu, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (!sub) continue;
        if (has_id(sub, mid)) return sub;
        id f = find_by_id(sub, mid, depth + 1);
        if (f) return f;
    }
    return 0;
}

/* n-ésimo item com o comando, no menu e nos submenus (em profundidade) */
static int find_cmd(id m, u32 cmd, u32 *count, u32 want, id *om, u16 *oi, int depth) {
    if (!m || depth > 8) return 0;
    h6_rec *r = h6_find(m);
    i64 n = mcount(m);
    for (i64 i = 0; i < n; i++) {
        if (r && phas(r, (u32)i + 1, M6_CMD) && pget32(r, (u32)i + 1, M6_CMD, 0) == cmd && ++*count == want) {
            if (om) *om = m;
            if (oi) *oi = (u16)(i + 1);
            return 1;
        }
        id it = MSG(id, m, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (sub && find_cmd(sub, cmd, count, want, om, oi, depth + 1)) return 1;
    }
    return 0;
}
static int find_cmd_any(id m, u32 cmd, u32 want, id *om, u16 *oi) {
    u32 count = 0;
    if (want == 0) want = 1;
    if (m) return find_cmd(m, cmd, &count, want, om, oi, 0);
    if (find_cmd(root_menu(0), cmd, &count, want, om, oi, 0)) return 1;
    for (int i = 0; i < m6_nhier; i++) if (find_cmd(m6_hier[i], cmd, &count, want, om, oi, 1)) return 1;
    return 0;
}

/* resultado de MenuSelect/PopUpMenuSelect: (MenuID << 16) | item */
static i32 choice_result(id item) {
    if (!item) return 0;
    id owner = MSG0(id, item, "menu");
    if (!owner) return 0;
    i64 pos = MSG(i64, owner, "indexOfItem:", item);
    if (pos < 0) return 0;
    return (i32)(((u32)(u16)menu_id(owner) << 16) | (u32)(u16)(pos + 1));
}

/* ================================================================ criar menus, a barra */
OSStatus CreateNewMenu(i16 menuID, u32 attrs, id *out) {
    if (!out) return paramErr;
    *out = 0;
    id m = new_nsmenu(cx_str(""));
    h6_rec *r = m ? h6_get(m, H6_K_MENU) : 0;
    if (!r) { objc_release(m); return h6_memFullErr; }
    r->id_num = menuID;
    r->attrs = attrs;
    if (attrs & kMA_ExcludesMarkColumn) MSG(void, m, "setShowsStateColumn:", (BOOL)NO);
    *out = m;
    return noErr;
}

OSStatus AppendMenuItemTextWithCFString(id m, id text, u32 attrs, u32 cmd, u16 *outNewItem);

/* menu Janela padrão: Minimizar, Zoom, (Alternar Janelas), Trazer Todas para a Frente e a lista das janelas */
OSStatus CreateStandardWindowMenu(u32 options, id *out) {
    if (!out) return paramErr;
    id m = 0;
    OSStatus rc = CreateNewMenu(0, 0, &m);
    if (rc) return rc;
    MSG(void, m, "setTitle:", cx_str("Janela"));
    h6_rec *r = mrec(m);
    u16 i = 0;
    AppendMenuItemTextWithCFString(m, cx_str("Minimizar"), 0, 0x6d696e69u, &i);
    pset32(r, i, M6_CKEY, 'M'); apply_key(mitem(m, i), r, i);
    AppendMenuItemTextWithCFString(m, cx_str("Zoom"), 0, 0x7a6f6f6du, 0);
    if (options & 1u) {                                                /* kWindowMenuIncludeRotate */
        AppendMenuItemTextWithCFString(m, cx_str("Alternar Janelas"), 0, 0x726f7477u, &i);
        pset32(r, i, M6_CKEY, '`'); apply_key(mitem(m, i), r, i);
    }
    AppendMenuItemTextWithCFString(m, 0, kMIA_Separator, 0, 0);
    AppendMenuItemTextWithCFString(m, cx_str("Trazer Todas para a Frente"), 0, 0x62667274u, 0);
    id a = app();
    if (resp(a, "setWindowsMenu:")) MSG(void, a, "setWindowsMenu:", m);   /* o AppKit põe a lista das janelas no fim */
    *out = m;
    return noErr;
}

id AcquireRootMenu(void) { return objc_retain(root_menu(1)); }

OSStatus SetRootMenu(id m) {
    if (!h6_is_menu(m)) return paramErr;
    id a = app();
    if (!a) return paramErr;
    MSG(void, a, "setMainMenu:", m);
    return noErr;
}

void InsertMenu(id m, i16 beforeID) {
    if (!h6_is_menu(m)) return;
    if (beforeID == m6_kInsertHierarchicalMenu) {
        if (hier_index(m) < 0 && m6_nhier < 64) m6_hier[m6_nhier++] = objc_retain(m);
        return;
    }
    id root = root_menu(1);
    if (!root) return;
    i64 n = mcount(root), pos = n;
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, root, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (sub == m) return;                                          /* já está na barra */
        if (beforeID && sub && pos == n && has_id(sub, beforeID)) pos = i;
    }
    if (pos == 0 && n > 0) pos = 1;                                    /* o 1º item é o menu do app */
    id it = MSG(id, MSG0(id, cls_obj("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:",
                MSG0(id, m, "title") ? MSG0(id, m, "title") : cx_str(""), (SEL)0, cx_str(""));
    if (!it) return;
    MSG(void, it, "setSubmenu:", m);
    h6_rec *r = mrec(m);
    m6_ext *x = mext(r);
    if (r && (r->attrs & kMA_Hidden)) MSG(void, it, "setHidden:", (BOOL)YES);
    if (x && x->disabled) MSG(void, it, "setEnabled:", (BOOL)NO);
    MSG(void, root, "insertItem:atIndex:", it, pos);
    objc_release(it);
}

void DeleteMenu(i16 menuID) {
    id root = root_menu(0);
    i64 n = mcount(root);
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, root, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (sub && has_id(sub, menuID)) { MSG(void, root, "removeItemAtIndex:", i); return; }
    }
    for (int i = 0; i < m6_nhier; i++) if (has_id(m6_hier[i], menuID)) {
        objc_release(m6_hier[i]);
        for (int k = i; k + 1 < m6_nhier; k++) m6_hier[k] = m6_hier[k + 1];
        m6_nhier--;
        return;
    }
}

/* tira todos os menus da barra (o menu do app, 1º item, é do sistema) e a lista hierárquica */
void ClearMenuBar(void) {
    id root = root_menu(0);
    while (mcount(root) > 1) MSG(void, root, "removeItemAtIndex:", mcount(root) - 1);
    for (int i = 0; i < m6_nhier; i++) objc_release(m6_hier[i]);
    m6_nhier = 0;
    m6_hilite = 0;
}

id GetMenuHandle(i16 menuID) {
    id f = find_by_id(root_menu(0), menuID, 0);
    if (f) return f;
    for (int i = 0; i < m6_nhier; i++) {
        if (has_id(m6_hier[i], menuID)) return m6_hier[i];
        f = find_by_id(m6_hier[i], menuID, 1);
        if (f) return f;
    }
    return 0;
}

void DrawMenuBar(void) { bar_dirty(); }
void InvalMenuBar(void) { bar_dirty(); }

/* o título realçado e o piscar ficam no estado do Menu Manager; a barra do mOS é desenhada pelo window server,
 * que não inverte títulos */
void HiliteMenu(i16 menuID) { m6_hilite = menuID; bar_dirty(); }
void FlashMenuBar(i16 menuID) {
    if (menuID == 0) m6_flash_all ^= 1;
    else m6_hilite = m6_hilite == menuID ? 0 : menuID;
    bar_dirty();
}

/* barra escondida = kUIModeAllHidden/AllSuppressed do SetSystemUIMode (appkit_carbon.c) */
void HideMenuBar(void) { SetSystemUIMode(3 /* kUIModeAllHidden */, 0); }
void ShowMenuBar(void) { SetSystemUIMode(0 /* kUIModeNormal */, 0); }
Boolean IsMenuBarVisible(void) {
    u32 mode = 0;
    GetSystemUIMode(&mode, 0);
    return mode != 3 && mode != 4;
}
static double bar_height(void) { id c = cls_obj("NSMenu"); return c ? MSG0(double, c, "menuBarHeight") : 24; }
short GetMBarHeight(void) { return IsMenuBarVisible() ? (short)bar_height() : 0; }
OSStatus GetThemeMenuBarHeight(i16 *out) { if (!out) return paramErr; *out = (i16)bar_height(); return noErr; }

/* folga entre o retângulo do título e o texto (a mesma de HIThemeDrawMenuTitle) */
OSStatus GetThemeMenuTitleExtra(i16 *outWidth, Boolean squished) { if (!outWidth) return paramErr; *outWidth = squished ? 6 : 12; return noErr; }

OSStatus HIThemeDrawMenuTitle(const h6_R *menuBar, const h6_R *title, const void *infop, void *ctx, u32 orient, h6_R *outLabel) {
    (void)menuBar; (void)orient;
    if (!title || !infop) return paramErr;
    const m6_titleinfo *info = infop;
    double extra = 12;
    if (info->attributes & 1u) {                                       /* kHIThemeMenuTitleDrawCondensed */
        extra = info->condensedTitleExtra;
        if (extra < 6) extra = 6;
        if (extra > 12) extra = 12;
    }
    if (ctx && info->state == 1) {                                     /* kThemeMenuSelected: a cor de seleção dos menus */
        CGContextSetRGBFillColor(ctx, 0.0, 0.40, 0.86, 1);
        CGContextFillRect(ctx, *title);
    }
    if (outLabel) {
        h6_R l = *title;
        double in = extra / 2;
        if (l.w > 2 * in) { l.x += in; l.w -= 2 * in; }
        *outLabel = l;
    }
    return noErr;
}

OSStatus SetApplicationDockTileMenu(id m) {
    if (m && !h6_is_menu(m)) return paramErr;
    /* fica com o menu (retido) como o Carbon; o Dock do mOS não mostra menu do app */
    objc_retain(m);
    objc_release(m6_dock_menu);
    m6_dock_menu = m;
    return noErr;
}

/* ================================================================ o menu */
Boolean IsValidMenu(id m) { return h6_is_menu(m) ? 1 : 0; }
i16 GetMenuID(id m) { return h6_is_menu(m) ? menu_id(m) : 0; }
void *GetMenuEventTarget(id m) { h6_rec *r = mrec(m); return r ? (void *)&r->tgt : 0; }

OSStatus GetMenuAttributes(id m, u32 *out) {
    h6_rec *r = mrec(m);
    if (!r || !out) return paramErr;
    *out = r->attrs;
    return noErr;
}
OSStatus ChangeMenuAttributes(id m, u32 set, u32 clear) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    u32 a = (r->attrs | set) & ~clear;
    r->attrs = a;
    MSG(void, m, "setShowsStateColumn:", (BOOL)((a & kMA_ExcludesMarkColumn) ? NO : YES));
    if ((set | clear) & kMA_Hidden) {
        m6_par p;
        find_parents(m, &p);
        for (int i = 0; i < p.ni; i++) MSG(void, p.items[i], "setHidden:", (BOOL)((a & kMA_Hidden) ? YES : NO));
    }
    size_dirty(r);
    return noErr;
}
OSStatus SetMenuExcludesMarkColumn(id m, Boolean excludes) {
    return ChangeMenuAttributes(m, excludes ? kMA_ExcludesMarkColumn : 0, excludes ? 0 : kMA_ExcludesMarkColumn);
}

OSStatus SetMenuTitleWithCFString(id m, id title) {
    if (!h6_is_menu(m)) return paramErr;
    id t = title ? h6_cfstr(title) : h6_str("");
    MSG(void, m, "setTitle:", t);
    m6_par p;
    find_parents(m, &p);
    for (int i = 0; i < p.ni; i++) MSG(void, p.items[i], "setTitle:", t);
    objc_release(t);
    return noErr;
}
OSStatus CopyMenuTitleAsCFString(id m, id *out) {
    if (!h6_is_menu(m) || !out) return paramErr;
    id t = MSG0(id, m, "title");
    *out = t ? h6_cfstr(t) : h6_str("");
    return noErr;
}

OSStatus SetMenuTitleIcon(id m, u32 type, void *icon) {
    m6_ext *x = mext(mrec(m));
    if (!x) return paramErr;
    if (type > 9) return paramErr;
    icon_retain(type, icon);
    icon_release(x->icon_type, x->icon);
    x->icon_type = icon ? type : 0;
    x->icon = icon;
    bar_dirty();
    return noErr;
}
OSStatus GetMenuTitleIcon(id m, u32 *outType, void **outIcon) {
    m6_ext *x = mext(mrec(m));
    if (!x) return paramErr;
    if (outType) *outType = x->icon_type;
    if (outIcon) *outIcon = x->icon;
    return noErr;
}

/* MDEF: o menu padrão do sistema dá menuUsesSystemDefErr; um MDEF próprio fica guardado, mas o mOS desenha
 * todos os menus com o seu desenho padrão */
OSStatus GetMenuDefinition(id m, m6_defspec *out) {
    m6_ext *x = mext(mrec(m));
    if (!x || !out) return paramErr;
    if (!x->has_def) return m6_menuUsesSystemDefErr;
    *out = x->def;
    return noErr;
}
OSStatus SetMenuDefinition(id m, const m6_defspec *spec) {
    m6_ext *x = mext(mrec(m));
    if (!x || !spec) return paramErr;
    if (spec->defType > 1) return paramErr;
    if (spec->defType == 1) objc_retain(spec->u.view.classID);
    if (x->has_def && x->def.defType == 1) objc_release(x->def.u.view.classID);
    x->def = *spec;
    x->has_def = 1;
    return noErr;
}

void CalcMenuSize(id m) {
    h6_rec *r = mrec(m);
    m6_ext *x = mext(r);
    if (!x) return;
    h6_S s = MSG0(h6_S, m, "size");
    x->w = (i16)s.w;
    x->h = (i16)s.h;
    x->size_ok = 1;
}
i16 GetMenuWidth(id m) { m6_ext *x = mext(mrec(m)); if (!x) return 0; if (!x->size_ok) CalcMenuSize(m); return x->w; }
i16 GetMenuHeight(id m) { m6_ext *x = mext(mrec(m)); if (!x) return 0; if (!x->size_ok) CalcMenuSize(m); return x->h; }
OSStatus InvalidateMenuSize(id m) { h6_rec *r = mrec(m); if (!r) return paramErr; size_dirty(r); return noErr; }
Boolean IsMenuSizeInvalid(id m) { m6_ext *x = mext(mrec(m)); return x && !x->size_ok; }

/* os menus do mOS são redesenhados inteiros a cada abertura: invalidar = recalcular o tamanho na próxima vez */
OSStatus InvalidateMenuItems(id m, u16 first, unsigned long n) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (first < 1 || (i64)first + (i64)n - 1 > mcount(m)) return h6_menuItemNotFoundErr;
    size_dirty(r);
    return noErr;
}

OSStatus HIMenuSetFont(id m, u16 idx, id font) {
    h6_rec *r = mrec(m);
    m6_ext *x = mext(r);
    if (!x) return paramErr;
    if (idx == 0) {
        objc_retain(font); objc_release(x->font); x->font = font;
        MSG(void, m, "setFont:", font);
    } else {
        if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
        item_font_set(r, idx, font);
    }
    size_dirty(r);
    return noErr;
}
OSStatus HIMenuCopyFont(id m, u16 idx, id *out) {
    h6_rec *r = mrec(m);
    m6_ext *x = mext(r);
    if (!x || !out) return paramErr;
    if (idx == 0) { *out = objc_retain(x->font); return noErr; }
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    *out = objc_retain((id)pgetp(r, idx, M6_FONT));
    return noErr;
}

OSStatus HIMenuCopyParents(id m, id *out) {
    if (!h6_is_menu(m) || !out) return paramErr;
    m6_par p;
    find_parents(m, &p);
    *out = 0;
    if (!p.np) return noErr;
    id a = cx_arr_new(cx_class_named("NSMutableArray"));
    if (!a) return h6_memFullErr;
    for (int i = 0; i < p.np; i++) cx_arr_add(a, p.parents[i]);
    *out = a;
    return noErr;
}

/* o menu é desenhado pela vista do próprio AppKit do mOS, não por um HIView do app: como um menu de MDEF, noErr e
 * vista nula */
OSStatus HIMenuGetContentView(id m, u32 type, void **out) {
    (void)type;
    if (!h6_is_menu(m) || !out) return paramErr;
    *out = 0;
    return noErr;
}

/* o AppKit do mOS não põe vistas dentro de itens de menu (sem -[NSMenuItem setView:]): nenhuma vista está num menu */
Boolean HIMenuItemViewGetEnclosingMenuItem(void *view, id *outMenu, u16 *outItem) {
    (void)view;
    if (outMenu) *outMenu = 0;
    if (outItem) *outItem = 0;
    return 0;
}
OSStatus HIMenuItemViewCancelMenuTracking(void *view, Boolean immediate, u32 reason) {
    (void)immediate; (void)reason;
    if (!view) return paramErr;
    return HIMenuItemViewGetEnclosingMenuItem(view, 0, 0) ? noErr : h6_menuNotFoundErr;
}

/* tipo do menu aberto agora: só vale com o menu na tela */
OSStatus GetMenuType(id m, u16 *out) {
    if (!h6_is_menu(m) || !out) return paramErr;
    id open = 0;
    if (!cx_menu_tracking_info(&open, 0, 0, 0, 0) || open != m) return h6_menuNotFoundErr;
    if (m == m6_popup) *out = 1;                                       /* kThemeMenuTypePopUp */
    else {
        m6_par p;
        find_parents(m, &p);
        *out = p.np && p.parents[0] == root_menu(0) ? 0 : 2;           /* PullDown / Hierarchical */
    }
    return noErr;
}

OSStatus CancelMenuTracking(id root, Boolean immediate, u32 reason) {
    (void)immediate; (void)reason;
    if (!h6_is_menu(root)) return paramErr;
    id open = 0;
    if (!cx_menu_tracking_info(&open, 0, 0, 0, 0)) return noErr;      /* nada aberto: nada a cancelar */
    if (open && open != root) MSG0(void, open, "cancelTracking");
    MSG0(void, root, "cancelTracking");
    return noErr;
}

/* ================================================================ itens */
u16 CountMenuItems(id m) { return h6_is_menu(m) ? (u16)mcount(m) : 0; }

OSStatus AppendMenuItemTextWithCFString(id m, id text, u32 attrs, u32 cmd, u16 *outNewItem) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    u32 idx = insert_item(m, r, (u32)mcount(m), text, attrs, cmd);
    if (!idx) return h6_memFullErr;
    if (outNewItem) *outNewItem = (u16)idx;
    return noErr;
}
OSStatus InsertMenuItemTextWithCFString(id m, id text, u16 after, u32 attrs, u32 cmd) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    return insert_item(m, r, after, text, attrs, cmd) ? noErr : h6_memFullErr;
}

void DeleteMenuItem(id m, u16 idx) {
    h6_rec *r = mrec(m);
    if (r && mitem(m, idx)) delete_items(m, r, idx, 1);
}
OSStatus DeleteMenuItems(id m, u16 first, unsigned long n) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (!n) return noErr;
    if (first < 1 || (i64)first + (i64)n - 1 > mcount(m)) return h6_menuItemNotFoundErr;
    delete_items(m, r, first, (u32)n);
    return noErr;
}

/* cópia de um NSMenuItem para outro menu */
static id clone_item(id src, id srcmenu, id dest) {
    id c = cls_obj("NSMenuItem");
    if (is_sep(src)) return MSG0(id, c, "separatorItem");
    if (is_header(src) && resp(c, "sectionHeaderWithTitle:")) return MSG(id, c, "sectionHeaderWithTitle:", MSG0(id, src, "title"));
    id t = MSG0(id, src, "title");
    SEL a = MSG0(SEL, src, "action");
    id k = MSG0(id, src, "keyEquivalent");
    id it = MSG(id, MSG0(id, c, "alloc"), "initWithTitle:action:keyEquivalent:", t ? t : cx_str(""), a, k ? k : cx_str(""));
    if (!it) return 0;
    id tg = MSG0(id, src, "target");
    MSG(void, it, "setTarget:", tg == srcmenu ? dest : tg);
    MSG(void, it, "setKeyEquivalentModifierMask:", MSG0(u64, src, "keyEquivalentModifierMask"));
    id sub = MSG0(id, src, "submenu");
    if (sub) MSG(void, it, "setSubmenu:", sub);
    MSG(void, it, "setState:", MSG0(i64, src, "state"));
    MSG(void, it, "setEnabled:", MSG0(BOOL, src, "isEnabled"));
    MSG(void, it, "setHidden:", MSG0(BOOL, src, "isHidden"));
    MSG(void, it, "setTag:", MSG0(i64, src, "tag"));
    id at = MSG0(id, src, "attributedTitle");
    if (at) MSG(void, it, "setAttributedTitle:", at);
    id img = MSG0(id, src, "image");
    if (img) MSG(void, it, "setImage:", img);
    id ro = MSG0(id, src, "representedObject");
    if (ro) MSG(void, it, "setRepresentedObject:", ro);
    if (resp(src, "indentationLevel")) MSG(void, it, "setIndentationLevel:", MSG0(i64, src, "indentationLevel"));
    return it;
}

OSStatus CopyMenuItems(id src, u16 first, unsigned long n, id dest, u16 after) {
    h6_rec *rs = mrec(src), *rd = mrec(dest);
    if (!rs || !rd) return paramErr;
    if (!n) return noErr;
    if (first < 1 || (i64)first + (i64)n - 1 > mcount(src)) return h6_menuItemNotFoundErr;
    if ((i64)after > mcount(dest)) after = (u16)mcount(dest);
    /* retrato antes de mexer (a origem pode ser o próprio destino) */
    id *items = calloc(n, sizeof(id));
    if (!items) return h6_memFullErr;
    for (unsigned long k = 0; k < n; k++) items[k] = objc_retain(mitem(src, (u32)(first + k)));
    h6_prop *snap = 0;
    for (h6_prop *p = rs->props; p; p = p->next) {
        if (p->item < first || p->item >= first + n) continue;
        h6_prop *q = malloc(sizeof *q + p->size);
        if (!q) continue;
        memcpy(q, p, sizeof *q + p->size);
        q->item = p->item - first;
        q->next = snap; snap = q;
    }
    for (unsigned long k = 0; k < n; k++) {
        id it = clone_item(items[k], src, dest);
        if (!it) continue;
        MSG(void, dest, "insertItem:atIndex:", it, (i64)(after + k));
        objc_release(it);
        h6_prop_shift_items(rd, (u32)(after + k + 1), 1);
    }
    while (snap) {
        h6_prop *q = snap; snap = q->next;
        u32 idx = (u32)after + 1 + q->item;
        if (q->creator == M6_CR && q->tag == M6_FONT) { id f = 0; memcpy(&f, q->data, sizeof f); item_font_set(rd, idx, f); }
        else if (q->creator == M6_CR && q->tag == M6_ICON) { m6_icon ic; memcpy(&ic, q->data, sizeof ic); item_icon_set(rd, idx, ic.type, ic.h); }
        else {
            h6_prop_set(rd, idx, q->creator, q->tag, q->size, q->data);
            if (q->attrs) h6_prop_attrs(rd, idx, q->creator, q->tag, q->attrs, 0, 0, 0);
        }
        free(q);
    }
    for (unsigned long k = 0; k < n; k++) objc_release(items[k]);
    free(items);
    size_dirty(rd);
    return noErr;
}

OSStatus SetMenuItemTextWithCFString(id m, u16 idx, id text) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    id t = text ? h6_cfstr(text) : h6_str("");
    MSG(void, it, "setTitle:", t);
    objc_release(t);
    size_dirty(r);
    return noErr;
}
OSStatus CopyMenuItemTextAsCFString(id m, u16 idx, id *out) {
    id it = mitem(m, idx);
    if (!h6_is_menu(m) || !out) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    id t = MSG0(id, it, "title");
    *out = t ? h6_cfstr(t) : h6_str("");
    return noErr;
}
OSStatus HIMenuSetAttributedItemText(id m, u16 idx, id text) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    MSG(void, it, "setAttributedTitle:", text);
    size_dirty(r);
    return noErr;
}

/* ---------------------------------------------------------------- ativação */
static void menu_enable(id m, int on) {
    m6_ext *x = mext(mrec(m));
    if (x) x->disabled = (u8)!on;
    m6_par p;
    find_parents(m, &p);
    for (int i = 0; i < p.ni; i++) MSG(void, p.items[i], "setEnabled:", (BOOL)(on ? YES : NO));
}
void EnableMenuItem(id m, u16 idx) {
    if (!h6_is_menu(m)) return;
    if (idx == 0) { menu_enable(m, 1); return; }
    id it = mitem(m, idx);
    if (it) MSG(void, it, "setEnabled:", (BOOL)YES);
}
void DisableMenuItem(id m, u16 idx) {
    if (!h6_is_menu(m)) return;
    if (idx == 0) { menu_enable(m, 0); return; }
    id it = mitem(m, idx);
    if (it) MSG(void, it, "setEnabled:", (BOOL)NO);
}
Boolean IsMenuItemEnabled(id m, u16 idx) {
    if (!h6_is_menu(m)) return 0;
    if (idx == 0) { m6_ext *x = mext(mrec(m)); return x && !x->disabled; }
    id it = mitem(m, idx);
    return it && MSG0(BOOL, it, "isEnabled") ? 1 : 0;
}
void DisableMenuCommand(id m, u32 cmd) {
    id om = 0;
    u16 oi = 0;
    if (m && !h6_is_menu(m)) return;
    if (find_cmd_any(m, cmd, 1, &om, &oi)) DisableMenuItem(om, oi);
}

/* ---------------------------------------------------------------- atributos */
OSStatus GetMenuItemAttributes(id m, u16 idx, u32 *out) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r || !out) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    *out = item_attrs(it, r, idx);
    return noErr;
}
OSStatus ChangeMenuItemAttributes(id m, u16 idx, u32 set, u32 clear) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    u32 old = item_attrs(it, r, idx), a = (old | set) & ~clear;
    pset32(r, idx, M6_ATTR, a);
    if ((old ^ a) & (kMIA_Separator | kMIA_SectionHeader)) { retype_item(m, r, idx, a); it = mitem(m, idx); }
    if (it) {
        MSG(void, it, "setEnabled:", (BOOL)((a & kMIA_Disabled) ? NO : YES));
        MSG(void, it, "setHidden:", (BOOL)((a & kMIA_Hidden) ? YES : NO));
    }
    size_dirty(r);
    return noErr;
}

/* ---------------------------------------------------------------- comando, refcon, submenu */
OSErr GetMenuItemCommandID(id m, u16 idx, u32 *out) {
    h6_rec *r = mrec(m);
    if (!r || !out) return paramErr;
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    *out = pget32(r, idx, M6_CMD, 0);
    return noErr;
}
OSErr SetMenuItemCommandID(id m, u16 idx, u32 cmd) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    pset32(r, idx, M6_CMD, cmd);
    return noErr;
}
OSStatus GetIndMenuItemWithCommandID(id m, u32 cmd, u32 index, id *outMenu, u16 *outIdx) {
    if (m && !h6_is_menu(m)) return paramErr;
    id om = 0;
    u16 oi = 0;
    if (!find_cmd_any(m, cmd, index, &om, &oi)) return h6_menuItemNotFoundErr;
    if (outMenu) *outMenu = om;
    if (outIdx) *outIdx = oi;
    return noErr;
}
OSErr GetMenuItemRefCon(id m, u16 idx, void **out) {
    h6_rec *r = mrec(m);
    if (!r || !out) return paramErr;
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    *out = pgetp(r, idx, M6_RCON);
    return noErr;
}
OSErr SetMenuItemRefCon(id m, u16 idx, void *refcon) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    psetp(r, idx, M6_RCON, refcon);
    return noErr;
}
OSStatus GetMenuItemHierarchicalMenu(id m, u16 idx, id *out) {
    id it = mitem(m, idx);
    if (!h6_is_menu(m) || !out) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    *out = MSG0(id, it, "submenu");
    return noErr;
}
OSStatus SetMenuItemHierarchicalMenu(id m, u16 idx, id sub) {
    id it = mitem(m, idx);
    if (!h6_is_menu(m) || (sub && !h6_is_menu(sub))) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    MSG(void, it, "setSubmenu:", sub);
    size_dirty(mrec(m));
    return noErr;
}

/* ---------------------------------------------------------------- atalho */
OSStatus GetMenuItemCommandKey(id m, u16 idx, Boolean virt, u16 *out) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r || !out) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    *out = virt ? (u16)pget32(r, idx, M6_VKEY, 0) : item_key(it, r, idx);
    return noErr;
}
OSStatus SetMenuItemCommandKey(id m, u16 idx, Boolean virt, u16 key) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    if (virt) {
        /* a tecla virtual casa pelo código da tecla (IsMenuKeyEvent/MenuEvent), com kMenuItemAttrUseVirtualKey */
        pset32(r, idx, M6_VKEY, key);
        pset32(r, idx, M6_ATTR, item_attrs(it, r, idx) | kMIA_UseVirtualKey);
    } else {
        if (!phas(r, idx, M6_MODS)) pset32(r, idx, M6_MODS, item_mods(it, r, idx));
        pset32(r, idx, M6_CKEY, key);
        apply_key(it, r, idx);
    }
    size_dirty(r);
    return noErr;
}
OSErr GetMenuItemModifiers(id m, u16 idx, u8 *out) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r || !out) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    *out = (u8)item_mods(it, r, idx);
    return noErr;
}
OSErr SetMenuItemModifiers(id m, u16 idx, u8 mods) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    if (!phas(r, idx, M6_CKEY)) pset32(r, idx, M6_CKEY, item_key(it, r, idx));
    pset32(r, idx, M6_MODS, mods);
    apply_key(it, r, idx);
    size_dirty(r);
    return noErr;
}
/* o glifo substitui o caractere na hora de mostrar o atalho; o menu do mOS mostra o caractere, o glifo fica no item */
OSErr SetMenuItemKeyGlyph(id m, u16 idx, i16 glyph) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (!mitem(m, idx)) return h6_menuItemNotFoundErr;
    pset32(r, idx, M6_GLYP, (u32)(u16)glyph);
    return noErr;
}

/* ---------------------------------------------------------------- marca, estilo, recuo, ícone, ajuda */
void SetItemMark(id m, u16 idx, i16 mark) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (r && it) set_mark(it, r, idx, (u16)mark);
}
void GetItemMark(id m, u16 idx, i16 *out) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (out) *out = r && it ? (i16)item_mark(it, r, idx) : 0;
}
void CheckMenuItem(id m, u16 idx, Boolean checked) { SetItemMark(m, idx, checked ? m6_checkMark : 0); }

/* o estilo QuickDraw (negrito, itálico...) fica no item e volta em CopyMenuItemData; o menu do mOS desenha o título
 * com a fonte do menu */
void SetItemStyle(id m, u16 idx, i16 style) {
    h6_rec *r = mrec(m);
    if (r && mitem(m, idx)) pset32(r, idx, M6_STYL, (u32)(u8)style);
}

OSStatus SetMenuItemIndent(id m, u16 idx, u32 indent) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    if (resp(it, "setIndentationLevel:")) MSG(void, it, "setIndentationLevel:", (i64)indent);
    size_dirty(r);
    return noErr;
}

OSErr SetMenuItemIconHandle(id m, u16 idx, u8 type, void *handle) {
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    if (type > 9) return paramErr;
    item_icon_set(r, idx, handle ? type : 0, handle);
    id img = 0;
    if (handle && type == 7) {                                         /* kMenuCGImageRefType: imagem do NSMenuItem */
        h6_S z = {0, 0};
        img = MSG(id, MSG0(id, cls_obj("NSImage"), "alloc"), "initWithCGImage:size:", handle, z);
    }
    MSG(void, it, "setImage:", img);
    objc_release(img);
    size_dirty(r);
    return noErr;
}

/* a dica do item: a primeira (kHMMinimumContentIndex) vira o toolTip do NSMenuItem */
OSStatus HMSetMenuItemHelpContent(id m, u16 idx, const m6_hmrec *content) {
    id it = mitem(m, idx);
    if (!h6_is_menu(m)) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    id tip = 0;
    if (content) {
        const m6_hmcontent *c = &content->content[0];
        if (c->contentType == 0x63667374u || c->contentType == 0x6366736cu) {   /* 'cfst' 'cfsl' */
            id s = c->u.tagCFString;
            tip = s ? h6_cfstr(s) : 0;
        } else if (c->contentType == 0x70737472u) tip = h6_pstr(c->u.tagString);   /* 'pstr' */
        else if (c->contentType != 0x6e6f6e65u) return paramErr;                   /* recursos STR#/TEXT/TE: não */
    }
    MSG(void, it, "setToolTip:", tip);
    objc_release(tip);
    return noErr;
}

/* ---------------------------------------------------------------- propriedades do item */
OSStatus GetMenuItemProperty(id m, u16 idx, u32 creator, u32 tag, unsigned long size, unsigned long *actual, void *buf) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (idx && !mitem(m, idx)) return h6_menuItemNotFoundErr;
    usize got = 0;
    OSStatus rc = h6_prop_get(r, idx, creator, tag, size, &got, buf, h6_menuPropertyNotFoundErr);
    if (rc == noErr && actual) *actual = got;
    return rc;
}
OSStatus SetMenuItemProperty(id m, u16 idx, u32 creator, u32 tag, unsigned long size, const void *data) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (idx && !mitem(m, idx)) return h6_menuItemNotFoundErr;
    return h6_prop_set(r, idx, creator, tag, size, data);
}
OSStatus RemoveMenuItemProperty(id m, u16 idx, u32 creator, u32 tag) {
    h6_rec *r = mrec(m);
    if (!r) return paramErr;
    if (idx && !mitem(m, idx)) return h6_menuItemNotFoundErr;
    return h6_prop_remove(r, idx, creator, tag, h6_menuPropertyNotFoundErr);
}

/* ---------------------------------------------------------------- CopyMenuItemData */
OSStatus CopyMenuItemData(id m, u32 item, Boolean isCommandID, m6_itemdata *d) {
    if (!d || (m && !h6_is_menu(m))) return paramErr;
    id om = m;
    u16 idx = (u16)item;
    if (isCommandID) { if (!find_cmd_any(m, item, 1, &om, &idx)) return h6_menuItemNotFoundErr; }
    else if (!m) return paramErr;
    h6_rec *r = mrec(om);
    id it = mitem(om, idx);
    if (!r) return paramErr;
    if (!it) return h6_menuItemNotFoundErr;
    u64 w = d->whichData;
    id title = MSG0(id, it, "title");
    u32 attrs = item_attrs(it, r, idx);
    if ((w & (1u << 0)) && d->text) h6_to_pstr(title ? title : cx_str(""), d->text, 256);
    if (w & (1u << 1)) d->mark = item_mark(it, r, idx);
    if (w & (1u << 2)) d->cmdKey = item_key(it, r, idx);
    if (w & (1u << 3)) d->cmdKeyGlyph = pget32(r, idx, M6_GLYP, 0);
    if (w & (1u << 4)) d->cmdKeyModifiers = item_mods(it, r, idx);
    if (w & (1u << 5)) d->style = (u8)pget32(r, idx, M6_STYL, 0);
    if (w & (1u << 6)) d->enabled = MSG0(BOOL, it, "isEnabled") ? 1 : 0;
    if (w & (1u << 7)) d->iconEnabled = (attrs & kMIA_IconDisabled) ? 0 : 1;
    if (w & (1u << 8)) d->iconID = 0;                                  /* sem ícone de recurso */
    if (w & (1u << 9)) {
        m6_icon ic = {0, 0};
        h6_prop_get(r, idx, M6_CR, M6_ICON, sizeof ic, 0, &ic, 0);
        d->iconType = ic.type;
        d->iconHandle = ic.h;
    }
    if (w & (1u << 10)) d->cmdID = pget32(r, idx, M6_CMD, 0);
    if (w & (1u << 11)) d->encoding = 0;                               /* kTextEncodingMacRoman */
    if (w & (1u << 12)) d->submenuID = menu_id(MSG0(id, it, "submenu"));
    if (w & (1u << 13)) d->submenuHandle = MSG0(id, it, "submenu");
    if (w & (1u << 14)) d->fontID = 0;                                 /* fonte do sistema */
    if (w & (1u << 15)) d->refcon = pgetp(r, idx, M6_RCON);
    if (w & (1u << 16)) d->attr = attrs;
    if (w & (1u << 17)) d->cfText = title ? h6_cfstr(title) : h6_str("");
    if (w & (1u << 19)) d->indent = resp(it, "indentationLevel") ? (u32)MSG0(i64, it, "indentationLevel") : 0;
    if (w & (1u << 20)) d->cmdVirtualKey = (u16)pget32(r, idx, M6_VKEY, 0);
    if (w & (1u << 21)) { id at = MSG0(id, it, "attributedTitle"); d->attributedText = at ? objc_retain(at) : 0; }
    if (w & (1u << 22)) d->font = objc_retain((id)pgetp(r, idx, M6_FONT));
    return noErr;
}

/* ================================================================ escolher: pop-up, MenuSelect, atalhos */
/* PopUpMenuSelect: o menu abre com o item popUpItem no ponto (global do Carbon, y para baixo); os eventos do menu
 * (BeginTracking, Opening, EnableItems, Closed, EndTracking) vão ao alvo do menu antes e depois */
i32 PopUpMenuSelect(id m, short top, short left, u16 popUpItem) {
    h6_rec *r = mrec(m);
    if (!r || !app()) return 0;
    if (h6_send_simple(m, H6_kEventClassMenu, 1) == -128) return 0;   /* userCanceledErr no BeginTracking */
    i32 res = 0;
    if (h6_send_simple(m, H6_kEventClassMenu, 4) != -128) {           /* kEventMenuOpening */
        h6_send_simple(m, H6_kEventClassMenu, 8);                      /* kEventMenuEnableItems */
        h6_P pt = {(double)left, h6_screen_h() - (double)top};
        m6_popup = m;
        id ch = cx_menu_popup_choose(m, popUpItem ? (int)popUpItem - 1 : -1, pt, 0 /* MP_PLACE_POSITION */, 0, 0, 0);
        m6_popup = 0;
        res = choice_result(ch);
        h6_send_simple(m, H6_kEventClassMenu, 5);                      /* kEventMenuClosed */
    }
    h6_send_simple(m, H6_kEventClassMenu, 2);                          /* kEventMenuEndTracking */
    return res;
}

/* MenuSelect: a barra do mOS é do window server, então o menu da raiz abre no ponto do clique e o usuário escolhe
 * nele; o título do menu escolhido fica realçado até HiliteMenu(0), como no Carbon */
i32 MenuSelect(h6_Point start) {
    id root = root_menu(0);
    if (!root || !app()) return 0;
    h6_P pt = {(double)start.h, h6_screen_h() - (double)start.v};
    id ch = cx_menu_popup_choose(root, -1, pt, 0, 0, 0, 0);
    i32 res = choice_result(ch);
    if (res) HiliteMenu((i16)(res >> 16));
    return res;
}

/* item cujo atalho casa com o caractere (ou o código da tecla, com kMenuItemAttrUseVirtualKey) e os modificadores */
static int key_match(id m, u16 ch, u32 code, u32 emods, u32 opts, id *om, u16 *oi, int depth) {
    if (!m || depth > 8) return 0;
    h6_rec *r = h6_find(m);
    u32 want = 0;
    if (!(emods & m6_cmdKey)) want |= kMenuNoCommand;
    if (emods & m6_shiftKey) want |= kMenuShift;
    if (emods & m6_optionKey) want |= kMenuOption;
    if (emods & m6_controlKey) want |= kMenuControl;
    i64 n = mcount(m);
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, m, "itemAtIndex:", i);
        u32 idx = (u32)i + 1;
        if (!it || is_sep(it)) continue;
        u32 a = item_attrs(it, r, idx);
        if ((a & kMIA_Hidden) && !(a & kMIA_IncludeInCmdKeyMatching)) continue;
        if ((a & kMIA_Disabled) && !(opts & 1u)) continue;             /* kMenuEventIncludeDisabledItems */
        int hit;
        if (a & kMIA_UseVirtualKey) hit = phas(r, idx, M6_VKEY) && pget32(r, idx, M6_VKEY, 0) == code;
        else { u16 k = item_key(it, r, idx); hit = k && up(k) == up(ch); }
        if (hit && item_mods(it, r, idx) == want) {
            if (om) *om = m;
            if (oi) *oi = (u16)idx;
            return 1;
        }
        id sub = MSG0(id, it, "submenu");
        if (sub && !(opts & 4u) && key_match(sub, ch, code, emods, opts, om, oi, depth + 1)) return 1;   /* DontCheckSubmenus */
    }
    return 0;
}

/* MenuEvent: tecla com Command num EventRecord → (MenuID << 16) | item, com o título realçado */
u32 MenuEvent(const m6_evrec *er) {
    if (!er || (er->what != 3 && er->what != 5)) return 0;            /* keyDown, autoKey */
    if (!(er->modifiers & m6_cmdKey)) return 0;
    id om = 0;
    u16 oi = 0;
    if (!key_match(root_menu(0), (u16)(er->message & 0xff), (u32)((er->message >> 8) & 0xff), er->modifiers, 0, &om, &oi, 0)) return 0;
    i16 mid = menu_id(om);
    HiliteMenu(mid);
    return ((u32)(u16)mid << 16) | oi;
}

Boolean IsMenuKeyEvent(id start, cc_event *e, u32 opts, id *outMenu, u16 *outItem) {
    if (!e || GetEventClass(e) != 0x6b657962u) return 0;              /* kEventClassKeyboard 'keyb' */
    u32 kind = GetEventKind(e);
    if (kind != 1 && kind != 2) return 0;                              /* kEventRawKeyDown / Repeat */
    if (start && !h6_is_menu(start)) return 0;
    u8 c8 = 0;
    u16 uni[8] = {0};
    u16 ch = 0;
    u32 code = 0, mods = 0;
    if (GetEventParameter(e, 0x6b636872u /* 'kchr' */, 0x54455854u /* typeChar */, 0, 1, 0, &c8) == noErr) ch = c8;
    else if (GetEventParameter(e, 0x6b756e69u /* 'kuni' */, 0x75747874u /* typeUnicodeText */, 0, sizeof uni, 0, uni) == noErr) ch = uni[0];
    GetEventParameter(e, 0x6b636f64u /* 'kcod' */, H6_typeUInt32, 0, sizeof code, 0, &code);
    GetEventParameter(e, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods);
    id om = 0;
    u16 oi = 0;
    if (!key_match(start ? start : root_menu(0), ch, code, mods, opts, &om, &oi, 0)) return 0;
    if (outMenu) *outMenu = om;
    if (outItem) *outItem = oi;
    return 1;
}

/* clique que abre menu de contexto: botão secundário, ou o primário com Control */
Boolean IsShowContextualMenuEvent(cc_event *e) {
    if (!e || GetEventClass(e) != 0x6d6f7573u || GetEventKind(e) != 1) return 0;   /* 'mous' kEventMouseDown */
    u16 button = 0;
    u32 mods = 0;
    GetEventParameter(e, 0x6d62746eu /* 'mbtn' */, 0x6d62746eu /* typeMouseButton */, 0, sizeof button, 0, &button);
    GetEventParameter(e, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods);
    return button == 2 || (button == 1 && (mods & m6_controlKey)) ? 1 : 0;
}

/* ================================================================ depuração: no stderr */
static void dput(const char *s) { write(2, s, strlen(s)); }
static void fcc(u32 v, char *o) {
    for (int k = 0; k < 4; k++) { u8 c = (u8)(v >> (24 - 8 * k)); o[k] = c >= 32 && c < 127 ? (char)c : '.'; }
    o[4] = 0;
}
static const char *cstr_or(id s) { const char *c = s ? cx_cstr(s) : 0; return c ? c : ""; }

void DebugPrintMenuItem(id m, u16 idx) {
    char b[512], cmd[5];
    h6_rec *r = mrec(m);
    id it = mitem(m, idx);
    if (!r || !it) { snprintf(b, sizeof b, "menu %p: item %u não existe\n", (void *)m, (unsigned)idx); dput(b); return; }
    fcc(pget32(r, idx, M6_CMD, 0), cmd);
    u16 k = item_key(it, r, idx);
    id sub = MSG0(id, it, "submenu");
    snprintf(b, sizeof b, "  item %u: \"%s\" comando '%s' tecla %c%s modificadores 0x%x marca 0x%x atributos 0x%x refcon %p%s",
             (unsigned)idx, is_sep(it) ? "-" : cstr_or(MSG0(id, it, "title")), cmd, k >= 32 && k < 127 ? (char)k : ' ',
             k ? "" : "(nenhuma)", (unsigned)item_mods(it, r, idx), (unsigned)item_mark(it, r, idx),
             (unsigned)item_attrs(it, r, idx), pgetp(r, idx, M6_RCON), MSG0(BOOL, it, "isEnabled") ? "" : " desativado");
    dput(b);
    if (sub) { snprintf(b, sizeof b, " submenu %p (MenuID %d)", (void *)sub, (int)menu_id(sub)); dput(b); }
    dput("\n");
}

void DebugPrintMenu(id m) {
    char b[512];
    h6_rec *r = mrec(m);
    if (!r) { snprintf(b, sizeof b, "%p não é um menu\n", (void *)m); dput(b); return; }
    u16 n = (u16)mcount(m);
    snprintf(b, sizeof b, "menu %p: MenuID %d, título \"%s\", %u itens, atributos 0x%x\n",
             (void *)m, (int)(i16)r->id_num, cstr_or(MSG0(id, m, "title")), (unsigned)n, (unsigned)r->attrs);
    dput(b);
    for (u16 i = 1; i <= n; i++) DebugPrintMenuItem(m, i);
}

void DebugPrintMenuList(void) {
    char b[256];
    id root = root_menu(0);
    i64 n = mcount(root);
    snprintf(b, sizeof b, "barra de menus %p: %d menus\n", (void *)root, (int)n);
    dput(b);
    for (i64 i = 0; i < n; i++) {
        id it = MSG(id, root, "itemAtIndex:", i);
        id sub = it ? MSG0(id, it, "submenu") : 0;
        if (sub) DebugPrintMenu(sub);
    }
    snprintf(b, sizeof b, "menus hierárquicos: %d\n", m6_nhier);
    dput(b);
    for (int i = 0; i < m6_nhier; i++) DebugPrintMenu(m6_hier[i]);
}

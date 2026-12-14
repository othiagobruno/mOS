/*
 * mOS libSystem — HIToolbox (onda 6): o que os arquivos hitoolbox_onda6_*.c compartilham.
 *
 * Modelo (o mesmo do resto do Carbon do mOS, appkit_carbon2.c):
 *   - WindowRef = o próprio NSWindow; MenuRef = o próprio NSMenu; ControlRef/HIViewRef = o próprio NSView;
 *   - HIObjectRef pode ser qualquer um desses ou um objeto só do Carbon (h6_rec "puro": HIObject de classe registrada
 *     com HIObjectRegisterSubclass sobre com.apple.hiobject, HIToolbarRef, HIToolbarItemRef, WindowGroupRef...).
 * Cada objeto tem um registro (h6_rec) numa tabela por endereço: alvo de eventos (EventTargetRef, com o mesmo layout
 * do alvo de carbon_events.c, então InstallEventHandler/SendEventToEventTarget funcionam nele), propriedades
 * (Get/SetWindowProperty, ControlProperty, MenuItemProperty), refcon, ID, comando, classe do HIObject e dados de
 * instância. Os registros dos objetos do AppKit nascem na primeira consulta.
 *
 * Coordenadas: o Carbon usa coordenadas globais com origem no canto de cima, à esquerda, e y para baixo (QuickDraw
 * Rect: top, left, bottom, right em SInt16; HIRect/CGRect em double). O AppKit usa origem embaixo, à esquerda.
 * h6_screen_h() é a altura da tela que converte uma na outra (a mesma conta de appkit_carbon2.c).
 */
#pragma once
#include "foundation.h"
#include "libc.h"
#include "carbon_core.h"

typedef int OSStatus;
typedef short OSErr;
typedef unsigned char Boolean;

#ifndef noErr
#define noErr 0
#endif
#ifndef paramErr
#define paramErr (-50)
#endif
#define h6_memFullErr (-108)
#define h6_eventNotHandledErr (-9874)
#define h6_errInvalidWindowRef (-5600)
#define h6_errWindowPropertyNotFound (-5604)
#define h6_errUnrecognizedWindowClass (-5605)
#define h6_errUnsupportedWindowAttributesForClass (-5601)
#define h6_errWindowDoesNotHaveProxy (-5602)
#define h6_errWindowRegionCodeInvalid (-30593)
#define h6_menuPropertyNotFoundErr (-5604)
#define h6_menuNotFoundErr (-5620)
#define h6_menuItemNotFoundErr (-5622)
#define h6_controlPropertyNotFoundErr (-5604)
#define h6_errUnknownControl (-30584)
#define h6_errDataNotSupported (-30581)
#define h6_errControlDoesntSupportFocus (-30582)
#define h6_errNoRootControl (-30586)
#define h6_errInvalidPartCode (-30588)
#define h6_errControlIsNotEmbedder (-30590)
#define h6_errItemNotControl (-30596)
/* HIObject.h */
#define h6_hiObjectClassExistsErr (-22080)
#define h6_hiObjectClassHasInstancesErr (-22081)
#define h6_hiObjectClassHasSubclassesErr (-22082)
#define h6_hiObjectClassIsAbstractErr (-22083)

/* QuickDraw: Rect e Point (SInt16, v antes de h) */
typedef struct { i16 top, left, bottom, right; } h6_Rect;
typedef struct { i16 v, h; } h6_Point;
/* CoreGraphics: CGPoint, CGSize, CGRect (= HIPoint, HISize, HIRect) */
typedef struct { double x, y; } h6_P;
typedef struct { double w, h; } h6_S;
typedef struct { double x, y, w, h; } h6_R;

/* alvo de eventos: mesmo layout do 'target' de carbon_events.c ({lista de tratadores, pai}) */
typedef struct h6_tgt { void *list; struct h6_tgt *parent; } h6_tgt;
void *GetApplicationEventTarget(void);
OSStatus SendEventToEventTarget(cc_event *ev, void *t);
OSStatus SendEventToEventTargetWithOptions(cc_event *ev, void *t, u32 opts);
typedef OSStatus (*h6_handler_fn)(void *call, cc_event *ev, void *data);
OSStatus InstallEventHandler(void *t, h6_handler_fn fn, u32 n, const cc_spec *types, void *data, void **out);
OSStatus RemoveEventHandler(void *h);
OSStatus SetEventParameter(cc_event *e, u32 name, u32 type, u64 size, const void *data);
OSStatus GetEventParameter(cc_event *e, u32 name, u32 type, u32 *out_type, u64 size, u64 *out_size, void *data);
double GetCurrentEventTime(void);

/* propriedades (creator, tag) por objeto; nos menus, também por item (item 0 = o menu) */
typedef struct h6_prop {
    struct h6_prop *next;
    u32 creator, tag, item, attrs;
    usize size;
    u8 data[];
} h6_prop;

enum { H6_AK = 0, H6_PURE = 1 };                       /* objeto do AppKit / só do Carbon */
enum { H6_K_OBJ = 0, H6_K_WIN, H6_K_VIEW, H6_K_MENU, H6_K_TOOLBAR, H6_K_TBITEM, H6_K_GROUP, H6_K_OTHER };

/* classe registrada com HIObjectRegisterSubclass */
typedef struct h6_class {
    struct h6_class *next;
    id class_id;                  /* CFStringRef (retido) */
    struct h6_class *base;        /* 0 = base de sistema (h6_class.sys_base) */
    int sys_base;                 /* 0 com.apple.hiobject, 1 com.apple.hiview, -1 tem base registrada */
    h6_handler_fn construct;      /* EventHandlerUPP (no mOS a UPP é o próprio ponteiro) */
    cc_spec *events;
    u32 nevents;
    void *construct_data;
    int instances, subclasses;
} h6_class;

#define H6_MAGIC 0x48364f42u      /* 'H6OB' */
typedef struct h6_rec {
    h6_tgt tgt;                   /* primeiro campo: o EventTargetRef do objeto é &rec->tgt */
    u32 magic;
    u8 pure, kind;
    u16 flags;
    void *key;                    /* o HIObjectRef (NSWindow/NSView/NSMenu, ou o próprio registro se puro) */
    h6_class *cls;                /* classe do HIObject (0 = classe padrão do tipo) */
    void **inst;                  /* dados de instância por nível de classe (do construct) */
    int ninst;
    void **handlers;              /* EventHandlerRefs instalados pelas classes */
    int nhandlers;
    h6_prop *props;
    int refs;                     /* contagem própria dos objetos puros */
    i64 refcon;                   /* WRefCon / ControlRefCon / item refcon */
    u32 cmd;                      /* HICommand */
    u32 id_sig; i32 id_num;       /* HIViewID / ControlID */
    u32 attrs, attrs_hi;          /* WindowAttributes / atributos do objeto */
    u32 features;
    u32 wclass;                   /* WindowClass / tipo do objeto */
    void *ext;                    /* dados próprios do tipo (cada arquivo define o seu) */
    void (*ext_free)(void *ext);
    struct h6_deleg *dlist;       /* HIObjectAddDelegate */
} h6_rec;
/* delegado de um HIObject: position 1 kHIDelegateBefore, 2 kHIDelegateAfter (0 kHIDelegateAll vale como antes) */
typedef struct h6_deleg { struct h6_deleg *next; void *obj; u32 position; } h6_deleg;

/* ---- registros */
h6_rec *h6_find(const void *ref);                  /* 0 se não há registro */
h6_rec *h6_get(void *ref, int kind);               /* cria o registro de um objeto do AppKit se faltar */
h6_rec *h6_new_pure(int kind, usize extra);        /* objeto só do Carbon; refs = 1; extra bytes zerados em ->ext */
void h6_forget(const void *ref);                   /* tira da tabela e libera o registro (não o objeto do AppKit) */
int h6_is_pure(const void *ref);
void *h6_retain(void *ref);                        /* CFRetain do HIObject (puro: conta própria; AppKit: objc_retain) */
void h6_release(void *ref);                        /* puro: no zero manda kEventHIObjectDestruct e libera */
/* percorre todos os registros de um tipo */
typedef int (*h6_each_fn)(h6_rec *r, void *ctx);
void h6_each(int kind, h6_each_fn fn, void *ctx);

/* ---- tipos do AppKit */
int h6_is_kind_of(const void *o, const char *cls);  /* o é ObjC e da classe cls (ou subclasse) */
int h6_is_window(const void *o);
int h6_is_view(const void *o);
int h6_is_menu(const void *o);
cx_class_t *h6_cls(const char *n);

/* ---- propriedades */
OSStatus h6_prop_set(h6_rec *r, u32 item, u32 creator, u32 tag, usize size, const void *data);
OSStatus h6_prop_get(h6_rec *r, u32 item, u32 creator, u32 tag, usize cap, usize *out_size, void *data, OSStatus notfound);
OSStatus h6_prop_size(h6_rec *r, u32 item, u32 creator, u32 tag, usize *out_size, OSStatus notfound);
OSStatus h6_prop_remove(h6_rec *r, u32 item, u32 creator, u32 tag, OSStatus notfound);
OSStatus h6_prop_attrs(h6_rec *r, u32 item, u32 creator, u32 tag, u32 set, u32 clear, u32 *out, OSStatus notfound);
/* itens de menu: um item removido/inserido desloca as propriedades dos itens seguintes */
void h6_prop_shift_items(h6_rec *r, u32 from, int delta);

/* ---- HIObject: classes e eventos */
h6_class *h6_class_find(id class_id);
void h6_class_link(h6_class *c);                 /* entra na lista de classes registradas */
void h6_class_unlink(h6_class *c);
/* kEventClassHIObject = 'hiob'; kEventHIObjectConstruct 1, Initialize 2, Destruct 3, IsEqual 4, PrintDebugInfo 5 */
#define H6_kEventClassHIObject 0x68696f62u   /* 'hiob' */
#define H6_kEventParamHIObjectInstance 0x68696f69u  /* 'hioi' */
#define H6_typeHIObjectRef 0x68696f62u        /* 'hiob' */
#define H6_typeVoidPtr 0x766f6964u            /* 'void' */
/* roda os construtores da cadeia de classes de cls sobre o registro r (já na tabela); 0 ou erro */
OSStatus h6_construct(h6_rec *r, h6_class *cls, cc_event *init);
/* manda um evento simples (classe, tipo) ao alvo do objeto, com o parâmetro '----' typeHIObjectRef = o objeto */
OSStatus h6_send_simple(void *ref, u32 cls, u32 kind);

/* ---- coordenadas e cadeias */
double h6_screen_h(void);
h6_R h6_ns_frame(id o);                          /* -frame (stret) */
h6_R h6_ns_bounds(id o);                         /* -bounds (stret) */
h6_R h6_from_qd(const h6_Rect *r);
h6_Rect h6_to_qd(h6_R r);
h6_R h6_global_from_cocoa(h6_R r);               /* retângulo de tela do AppKit → global do Carbon (y para baixo) */
h6_R h6_cocoa_from_global(h6_R r);
id h6_cfstr(id s);                               /* cópia retida de um CFString (0 → 0) */
id h6_str(const char *s);                        /* CFString novo retido */
id h6_pstr(const u8 *p);                         /* Str255 → CFString retido (MacRoman como Latin-1) */
void h6_to_pstr(id s, u8 *out, int cap);         /* CFString → Str255 (até cap-1 bytes) */
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id objc_msgSend_stret(id self, SEL op, ...);
extern id NSApp;

/* ---- janelas: registro próprio (ext do h6_rec de um NSWindow), usado por janelas, controles e diálogos */
typedef struct h6_win {
    u32 wclass;                   /* WindowClass */
    u32 attrs;                    /* WindowAttributes */
    u32 activation_scope;         /* WindowActivationScope */
    u32 modality;                 /* WindowModality */
    void *modal_parent;           /* janela-mãe da modalidade de documento */
    void *group;                  /* WindowGroupRef (h6_rec puro) */
    void *default_btn, *cancel_btn;   /* ControlRef */
    void *focus;                  /* ControlRef com o foco do teclado */
    void *root;                   /* ControlRef raiz (o contentView) */
    void *toolbar;                /* HIToolbarRef */
    int toolbar_visible;
    id alt_title;                 /* título alternativo (retido) */
    id proxy_url;                 /* ícone proxy (alias/FSRef/ícone) → URL representada (retido) */
    u32 proxy_type, proxy_creator;
    h6_S min_size, max_size;      /* SetWindowResizeLimits */
    int has_limits;
    h6_Point ideal;               /* SetWindowIdealUserState / estado ideal */
    h6_Rect user_state;           /* estado do usuário (zoom) */
    int has_user_state;
    int hilited, collapsed, modified, modal_depth;
    int screen_updates_disabled;
    void *sheet_parent;           /* janela de que esta é folha */
    double scale;                 /* fator de escala */
    i16 kind;                     /* GetWindowKind/SetWindowKind */
    int want_visible;             /* o programa mostrou a janela (IsWindowLatentVisible) */
} h6_win;
h6_win *h6_wininfo(void *window);                /* 0 se não é NSWindow */
void *h6_window_of_view(void *view);             /* NSWindow de um NSView (ou 0) */

/* ---- ABI: os headers do HIToolbox (CarbonEvents.h, Controls.h, MacWindows.h, Menus.h, HIView.h, HIDataBrowser.h,
 * HITheme.h, Dialogs.h, Events.h, MacHelp.h, TextServices.h...) envolvem tudo em #pragma pack(push, 2). Toda struct
 * desses headers copiada aqui vai entre H6_PACK_BEGIN / H6_PACK_END (ponteiro depois de UInt16 fica em offset par, e o
 * tamanho arredonda para 2). Tipos do CoreGraphics (HIRect, HIPoint, HISize) não são empacotados. */
#define H6_PACK_BEGIN _Pragma("pack(push, 2)")
#define H6_PACK_END _Pragma("pack(pop)")
H6_PACK_BEGIN
/* HICommand (CarbonEvents.h): 18 bytes; a união source vale também como control/window/hiObject no campo menuRef */
typedef struct { u32 attributes; u32 commandID; struct { void *menuRef; u16 menuItemIndex; } menu; } h6_HICommand;
H6_PACK_END
#define H6_kHICommandFromMenu 1u
#define H6_kHICommandFromControl 2u
#define H6_kHICommandFromWindow 4u

/* ---- vistas (ControlRef/HIViewRef = NSView): estado que o AppKit não guarda */
typedef struct h6_view {
    i32 value, min, max, viewsize;   /* valor das vistas que não são NSControl (e mínimo/máximo de todas) */
    int has_minmax;
    i16 hilite;                      /* ControlPartCode realçada (0 nenhuma, 255 inativa) */
    u32 ksig, kkind;                 /* ControlKind (assinatura 'appl' e tipo) */
    id title, text;                  /* retidos */
    void *action;                    /* ControlActionUPP: void (*)(ControlRef, ControlPartCode) */
    int disabled, inactive;
    int custom;                      /* _CXHIView: vista do próprio Carbon (raiz, HIObject sobre com.apple.hiview) */
    i16 focus_part;                  /* parte com o foco (0 nenhuma) */
    void *more;                      /* dados do arquivo que criou a vista (cada um sabe o seu tipo) */
    void (*more_free)(void *);
} h6_view;
h6_view *h6_viewinfo(void *view);              /* 0 se não é NSView */
/* moldura no sistema do Carbon: relativa à supervista, origem em cima à esquerda (converte quando a supervista do
 * AppKit não é invertida) */
h6_R h6_view_frame(void *view);
void h6_view_set_frame(void *view, h6_R r);
/* NSView invertido (_CXHIView) que manda kEventControlDraw / Click / Hit ao alvo do Carbon da vista */
id h6_hiview_new(h6_R frame);
int h6_is_hiview(const void *view);
/* kEventClassControl e alguns eventos */
#define H6_kEventClassControl 0x636e746cu   /* 'cntl' */
#define H6_kEventClassCommand 0x636d6473u   /* 'cmds' */
#define H6_kEventClassWindow 0x77696e64u    /* 'wind' */
#define H6_kEventClassMenu 0x6d656e75u      /* 'menu' */
#define H6_typeControlRef 0x6374726cu
#define H6_typeWindowRef 0x77696e64u
#define H6_typeMenuRef 0x6d656e75u
#define H6_typeHICommand 0x68636d64u        /* 'hcmd' */
#define H6_typeHIPoint 0x68697074u          /* 'hipt' */
#define H6_typeHIRect 0x68697263u           /* 'hirc' */
#define H6_typeQDRectangle 0x71647274u      /* 'qdrt' */
#define H6_typeUInt32 0x6d61676eu           /* 'magn' */
#define H6_typeSInt16 0x73686f72u           /* 'shor' */
#define H6_typeBoolean 0x626f6f6cu          /* 'bool' */
#define H6_typeCFStringRef 0x63667374u      /* 'cfst' */
#define H6_typeControlPartCode 0x63707274u  /* 'cprt' */
#define H6_kEventParamDirectObject 0x2d2d2d2du
#define H6_kEventParamCGContextRef 0x636e7478u   /* 'cntx' (typeCGContextRef também 'cntx') */
#define H6_kEventParamControlPart 0x63707274u    /* 'cprt' */
#define H6_kEventParamMouseLocation 0x6d6c6f63u  /* 'mloc' */
#define H6_kEventParamKeyModifiers 0x6b6d6f64u   /* 'kmod' */
/* manda um evento de controle ao alvo da vista; part < 0 = sem kEventParamControlPart */
OSStatus h6_control_event(void *view, u32 kind, i16 part, u32 opts);
/* kEventCommandProcess para o alvo dado (vista, janela, menu ou a aplicação quando 0) */
OSStatus h6_process_command(void *target_ref, const h6_HICommand *cmd);

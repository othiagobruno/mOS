/*
 * mOS libSystem — HIToolbox (onda 6): HIObject (HIObject.h, HIAccessibility.h) e o Event Manager clássico e de ligação
 *   com o CGEvent (Events.h, CarbonEvents.h).
 *   HIObject: classes registradas com HIObjectRegisterSubclass sobre com.apple.hiobject (objeto só do Carbon),
 *   com.apple.hiview (_CXHIView do núcleo) ou com.apple.hitoolbaritem (item de hitoolbox_onda6_toolbar.c); a cadeia
 *   de construtores e os dados de instância ficam no h6_rec (hitoolbox_onda6_core.c).
 *   Eventos clássicos: WaitNextEvent/EventAvail tiram do NSApp os eventos de mouse e de teclado e os devolvem como
 *   EventRecord sem despachar (quem chama trata, como no Carbon); os outros eventos do AppKit são despachados
 *   (sendEvent:) e a espera continua. PostEvent/FlushEvents usam uma fila própria, lida antes da do AppKit.
 *   Não há updateEvt nem activateEvt sintéticos: o window server do mOS redesenha as janelas e a ativação chega como
 *   kEventWindowActivated (hitoolbox_onda6_janelas.c).
 */
#include "hitoolbox_onda6.h"

unsigned TickCount(void);
void QuitApplicationEventLoop(void);
OSStatus HIToolbarItemCreate(id inIdentifier, u32 inOptions, void **outItem);   /* hitoolbox_onda6_toolbar.c */
void DisposeWindow(void *window);                                               /* hitoolbox_onda6_janelas.c */
OSStatus CollapseWindow(void *window, u8 collapse);
u8 IsWindowInStandardState(void *w, const h6_Point *ideal, h6_Rect *out);
OSStatus GetWindowIdealUserState(void *w, h6_Rect *out);
OSStatus SetWindowIdealUserState(void *w, const h6_Rect *in);
OSStatus GetWindowBounds(void *w, u32 code, h6_Rect *out);
OSStatus SetWindowBounds(void *w, u32 code, const h6_Rect *in);
h6_Rect *GetWindowStandardState(void *w, h6_Rect *rect);
void *GetUserFocusWindow(void);
typedef void (*h6_timer_fn)(void *timer, void *data);
OSStatus InstallEventLoopTimer(void *loop, double delay, double interval, h6_timer_fn fn, void *data, void **out);
OSStatus SetEventLoopTimerNextFireTime(void *t, double next);
/* CGEvent (cgevent.c) */
typedef struct { double x, y; } h6_cgpt;
u32 CGEventGetType(void *e);
u64 CGEventGetFlags(void *e);
void CGEventSetFlags(void *e, u64 f);
h6_cgpt CGEventGetLocation(void *e);
i64 CGEventGetIntegerValueField(void *e, u32 f);
void CGEventSetIntegerValueField(void *e, u32 f, i64 v);
void CGEventKeyboardGetUnicodeString(void *e, u64 max, u64 *len, u16 *out);
void CGEventKeyboardSetUnicodeString(void *e, u64 n, const u16 *s);
void *CGEventCreateMouseEvent(void *src, u32 type, h6_cgpt loc, u32 button);
void *CGEventCreateKeyboardEvent(void *src, u16 key, u8 down);
void *CGEventCreateScrollWheelEvent2(void *src, i32 units, u32 count, i32 w1, i32 w2, i32 w3);
u64 CGEventGetTimestamp(void *e);
void CGEventSetTimestamp(void *e, u64 t);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id d, const void *k, const void *v);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, const void *v);
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[], kCFTypeArrayCallBacks[];   /* cfcollections.c */
extern const void *kHIDelegateBeforeKey, *kHIDelegateAfterKey;

static int responds(id o, const char *sel) { return o && cx_responds(object_getClass(o), sel_registerName(sel)); }
static int str_is(id s, const char *c) { return s && MSG(BOOL, s, "isEqualToString:", cx_str(c)); }

/* ================================================================ HIObject: classes */
#define O_SYS_OBJECT 0
#define O_SYS_VIEW 1
#define O_SYS_TBITEM 2
static int sys_base_of(h6_class *c) {
    while (c && c->sys_base < 0) c = c->base;
    return c ? c->sys_base : O_SYS_OBJECT;
}
OSStatus HIObjectRegisterSubclass(id inClassID, id inBaseClassID, u32 inOptions, h6_handler_fn inConstructProc,
                                  u32 inNumEvents, const cc_spec *inEventList, void *inConstructData, h6_class **outClassRef) {
    (void)inOptions;
    if (!inClassID || !inConstructProc || (inNumEvents && !inEventList)) return paramErr;
    if (h6_class_find(inClassID) || str_is(inClassID, "com.apple.hiobject") || str_is(inClassID, "com.apple.hiview"))
        return h6_hiObjectClassExistsErr;
    h6_class *base = 0;
    int sys = O_SYS_OBJECT;
    if (inBaseClassID && !str_is(inBaseClassID, "com.apple.hiobject")) {
        if (str_is(inBaseClassID, "com.apple.hiview")) sys = O_SYS_VIEW;
        else if (str_is(inBaseClassID, "com.apple.hitoolbaritem")) sys = O_SYS_TBITEM;
        else if ((base = h6_class_find(inBaseClassID)) != 0) sys = -1;
        else return paramErr;     /* a classe base tem que existir antes */
    }
    h6_class *c = calloc(1, sizeof *c);
    if (!c) return h6_memFullErr;
    if (inNumEvents) {
        c->events = malloc(inNumEvents * sizeof *c->events);
        if (!c->events) { free(c); return h6_memFullErr; }
        memcpy(c->events, inEventList, inNumEvents * sizeof *c->events);
    }
    c->nevents = inNumEvents;
    c->class_id = h6_cfstr(inClassID);
    c->base = base;
    c->sys_base = sys;
    c->construct = inConstructProc;
    c->construct_data = inConstructData;
    if (base) base->subclasses++;
    h6_class_link(c);
    if (outClassRef) *outClassRef = c;
    return noErr;
}
static int class_live(h6_class *c) {
    if (!c) return 0;
    h6_class *k = c->class_id ? h6_class_find(c->class_id) : 0;
    return k == c;
}
OSStatus HIObjectUnregisterClass(h6_class *inClassRef) {
    if (!class_live(inClassRef)) return paramErr;
    if (inClassRef->instances > 0) return h6_hiObjectClassHasInstancesErr;
    if (inClassRef->subclasses > 0) return h6_hiObjectClassHasSubclassesErr;
    h6_class_unlink(inClassRef);
    if (inClassRef->base) inClassRef->base->subclasses--;
    if (inClassRef->class_id) objc_release(inClassRef->class_id);
    free(inClassRef->events);
    free(inClassRef);
    return noErr;
}

/* ================================================================ HIObject: criar */
#define O_kEventParamBounds 0x626f756eu              /* 'boun' */
#define O_kEventParamToolbarItemIdentifier 0x74626969u /* 'tbii' */
#define O_kEventParamAttributes 0x61747472u          /* 'attr' */
OSStatus HIObjectCreate(id inClassID, cc_event *inConstructData, void **outObject) {
    if (!inClassID || !outObject) return paramErr;
    *outObject = 0;
    h6_class *c = h6_class_find(inClassID);
    if (!c) {
        if (str_is(inClassID, "com.apple.hiobject")) return h6_hiObjectClassIsAbstractErr;
        if (str_is(inClassID, "com.apple.hiview")) {       /* HIView puro (vista do Carbon sem subclasse) */
            h6_R b = {0, 0, 0, 0};
            if (inConstructData) cc_event_get(inConstructData, O_kEventParamBounds, H6_typeHIRect, 0, sizeof b, 0, &b);
            id v = h6_hiview_new(b);
            if (!v) return h6_memFullErr;
            *outObject = v;
            return noErr;
        }
        return paramErr;
    }
    int sys = sys_base_of(c);
    h6_rec *r = 0;
    void *obj = 0;
    if (sys == O_SYS_VIEW) {
        h6_R b = {0, 0, 0, 0};
        if (inConstructData) cc_event_get(inConstructData, O_kEventParamBounds, H6_typeHIRect, 0, sizeof b, 0, &b);
        id v = h6_hiview_new(b);
        if (!v) return h6_memFullErr;
        obj = v;
        r = h6_get(v, H6_K_VIEW);
    } else if (sys == O_SYS_TBITEM) {
        id ident = 0;
        u32 opts = 0;
        if (inConstructData) {
            cc_event_get(inConstructData, O_kEventParamToolbarItemIdentifier, H6_typeCFStringRef, 0, sizeof ident, 0, &ident);
            cc_event_get(inConstructData, O_kEventParamAttributes, H6_typeUInt32, 0, sizeof opts, 0, &opts);
        }
        OSStatus rc = HIToolbarItemCreate(ident ? ident : cx_str(""), opts, &obj);
        if (rc) return rc;
        r = h6_find(obj);
    } else {
        r = h6_new_pure(H6_K_OBJ, 0);
        obj = r ? r->key : 0;
    }
    if (!r || !obj) return h6_memFullErr;
    OSStatus rc = h6_construct(r, c, inConstructData);
    if (rc) {
        if (sys == O_SYS_VIEW) { h6_forget(obj); objc_release((id)obj); }
        else h6_release(obj);
        return rc;
    }
    *outObject = obj;
    return noErr;
}

/* ================================================================ HIObject: classe e instância */
static h6_rec *orec(void *o) {
    if (!o) return 0;
    h6_rec *r = h6_find(o);
    if (r) return r;
    if (h6_is_window(o)) return h6_get(o, H6_K_WIN);
    if (h6_is_menu(o)) return h6_get(o, H6_K_MENU);
    if (h6_is_view(o)) return h6_get(o, H6_K_VIEW);
    return 0;
}
static const char *sys_class_name(h6_rec *r) {
    switch (r->kind) {
    case H6_K_VIEW: return "com.apple.hiview";
    case H6_K_TOOLBAR: return "com.apple.hitoolbar";
    case H6_K_TBITEM: return "com.apple.hitoolbaritem";
    case H6_K_WIN: return "com.apple.window";       /* nome do HIToolbox não conferido com o macOS */
    case H6_K_MENU: return "com.apple.HIMenu";      /* idem */
    default: return "com.apple.hiobject";
    }
}
id HIObjectCopyClassID(void *inObject) {
    h6_rec *r = orec(inObject);
    if (!r) return 0;
    if (r->cls && r->cls->class_id) return objc_retain(r->cls->class_id);
    return h6_str(sys_class_name(r));
}
u8 HIObjectIsOfClass(void *inObject, id inObjectClassID) {
    h6_rec *r = orec(inObject);
    if (!r || !inObjectClassID) return 0;
    if (str_is(inObjectClassID, "com.apple.hiobject")) return 1;
    for (h6_class *c = r->cls; c; c = c->base) if (MSG(BOOL, c->class_id, "isEqualToString:", inObjectClassID)) return 1;
    return str_is(inObjectClassID, sys_class_name(r));
}
void *HIObjectDynamicCast(void *inObject, id inClassID) {
    h6_rec *r = orec(inObject);
    if (!r || !r->cls || !inClassID) return 0;
    int k = 0;
    for (h6_class *c = r->cls; c; c = c->base, k++)
        if (MSG(BOOL, c->class_id, "isEqualToString:", inClassID)) {
            int idx = r->ninst - 1 - k;   /* h6_construct guarda da base (0) para a subclasse (ninst - 1) */
            return idx >= 0 && idx < r->ninst ? r->inst[idx] : 0;
        }
    return 0;
}
void *HIObjectGetEventTarget(void *inObject) { h6_rec *r = orec(inObject); return r ? (void *)&r->tgt : 0; }
typedef struct { const void *t; void *found; } tgtctx;
static int match_tgt(h6_rec *r, void *ctx) {
    tgtctx *c = ctx;
    if ((const void *)&r->tgt == c->t) { c->found = r->key; return 1; }
    return 0;
}
void *HIObjectFromEventTarget(void *inTarget) {
    if (!inTarget) return 0;
    tgtctx c = {inTarget, 0};
    h6_each(-1, match_tgt, &c);
    return c.found;
}
/* EventHandlerCallRef de carbon_events.c: {alvo, tratador, opções}; o construtor da classe recebe 0 */
void *HIObjectGetEventHandlerObject(void *inRef) { return inRef ? HIObjectFromEventTarget(*(void **)inRef) : 0; }
void HIObjectPrintDebugInfo(void *inObject) {
    h6_rec *r = orec(inObject);
    if (!r) { cx_fdprintf(2, "HIObject %p: not an HIObject\n", inObject); return; }
    id cid = HIObjectCopyClassID(inObject);
    cx_fdprintf(2, "HIObject %p class \"%s\" refs %d%s\n", inObject, cid ? cx_cstr(cid) : "", r->pure ? r->refs : 0,
                r->pure ? "" : " (AppKit)");
    if (cid) objc_release(cid);
    for (h6_deleg *d = r->dlist; d; d = d->next) cx_fdprintf(2, "  delegate %p %s\n", d->obj, d->position == 2 ? "after" : "before");
    h6_send_simple(inObject, H6_kEventClassHIObject, 5 /* kEventHIObjectPrintDebugInfo */);
}

/* ================================================================ HIObject: delegados */
OSStatus HIObjectAddDelegate(void *inObject, void *inDelegate, u32 inPosition) {
    h6_rec *r = orec(inObject);
    if (!r || !orec(inDelegate) || inDelegate == inObject) return paramErr;
    if (inPosition != 1 && inPosition != 2) return paramErr;     /* kHIDelegateAll só vale para remover */
    for (h6_deleg *d = r->dlist; d; d = d->next) if (d->obj == inDelegate && d->position == inPosition) return paramErr;
    h6_deleg *n = calloc(1, sizeof *n);
    if (!n) return h6_memFullErr;
    n->obj = inDelegate; n->position = inPosition;
    if (inPosition == 1) { n->next = r->dlist; r->dlist = n; }  /* antes: o mais novo fica na frente */
    else { h6_deleg **pp = &r->dlist; while (*pp) pp = &(*pp)->next; *pp = n; }   /* depois: o mais novo fica no fim */
    h6_retain(inDelegate);
    return noErr;
}
OSStatus HIObjectRemoveDelegate(void *inObject, void *inDelegate, u32 inPosition) {
    h6_rec *r = orec(inObject);
    if (!r || inPosition > 2) return paramErr;
    int removed = 0;
    for (h6_deleg **pp = &r->dlist; *pp;) {
        h6_deleg *d = *pp;
        if (d->obj == inDelegate && (inPosition == 0 || d->position == inPosition)) {
            *pp = d->next; free(d); removed++;
            h6_release(inDelegate);
            continue;
        }
        pp = &d->next;
    }
    return removed ? noErr : paramErr;
}
OSStatus HIObjectCopyDelegates(void *inObject, id *outDelegates) {
    h6_rec *r = orec(inObject);
    if (!r || !outDelegates) return paramErr;
    id d = CFDictionaryCreateMutable(0, 2, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return h6_memFullErr;
    id before = 0, after = 0;
    for (h6_deleg *x = r->dlist; x; x = x->next) {
        id *slot = x->position == 2 ? &after : &before;
        if (!*slot) *slot = CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks);
        if (*slot) CFArrayAppendValue(*slot, x->obj);
    }
    if (before) { CFDictionarySetValue(d, kHIDelegateBeforeKey, before); objc_release(before); }
    if (after) { CFDictionarySetValue(d, kHIDelegateAfterKey, after); objc_release(after); }
    *outDelegates = d;
    return noErr;
}

/* ================================================================ HIObject: acessibilidade e arquivo */
#define O_IGN_AX 0x0001u
#define O_IGN_ARCHIVE 0x0002u
#define O_AXCREATOR 0x68366178u   /* 'h6ax': propriedades privadas do mOS no registro */
u8 HIObjectIsAccessibilityIgnored(void *inObject) { h6_rec *r = orec(inObject); return r && (r->flags & O_IGN_AX); }
OSStatus HIObjectSetAccessibilityIgnored(void *inObject, u8 inIgnored) {
    h6_rec *r = orec(inObject);
    if (!r) return paramErr;
    if (inIgnored) r->flags |= O_IGN_AX; else r->flags &= ~O_IGN_AX;
    if (!r->pure && responds((id)inObject, "setAccessibilityElement:")) MSG(void, (id)inObject, "setAccessibilityElement:", (BOOL)!inIgnored);
    return noErr;
}
u8 HIObjectIsArchivingIgnored(void *inObject) { h6_rec *r = orec(inObject); return r && (r->flags & O_IGN_ARCHIVE); }
/* pais trocados na árvore de acessibilidade: guardados no objeto ('h6ax' 'cont'); os nulos voltam ao normal */
OSStatus HIObjectOverrideAccessibilityContainment(void *inHIObject, id inDesiredParent, id inDesiredWindow, id inDesiredTopLevelUIElement) {
    h6_rec *r = orec(inHIObject);
    if (!r) return paramErr;
    id old[3] = {0, 0, 0};
    usize sz = 0;
    if (h6_prop_get(r, 0, O_AXCREATOR, 0x636f6e74u, sizeof old, &sz, old, -1) == noErr)
        for (int i = 0; i < 3; i++) if (old[i]) objc_release(old[i]);
    if (!inDesiredParent && !inDesiredWindow && !inDesiredTopLevelUIElement) {
        h6_prop_remove(r, 0, O_AXCREATOR, 0x636f6e74u, -1);
        return noErr;
    }
    id v[3] = {inDesiredParent ? objc_retain(inDesiredParent) : 0, inDesiredWindow ? objc_retain(inDesiredWindow) : 0,
               inDesiredTopLevelUIElement ? objc_retain(inDesiredTopLevelUIElement) : 0};
    return h6_prop_set(r, 0, O_AXCREATOR, 0x636f6e74u, sizeof v, v);
}
/* atributos auxiliares por (identificador, nome): um dicionário no objeto ('h6ax' 'auxd'); dado nulo apaga */
OSStatus HIObjectSetAuxiliaryAccessibilityAttribute(void *inHIObject, u64 inIdentifier, id inAttributeName, id inAttributeData) {
    h6_rec *r = orec(inHIObject);
    if (!r || !inAttributeName) return paramErr;
    id dict = 0;
    if (h6_prop_get(r, 0, O_AXCREATOR, 0x61757864u, sizeof dict, 0, &dict, -1) != noErr || !dict) {
        if (!inAttributeData) return noErr;
        dict = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
        if (!dict) return h6_memFullErr;
        OSStatus rc = h6_prop_set(r, 0, O_AXCREATOR, 0x61757864u, sizeof dict, &dict);
        if (rc) { objc_release(dict); return rc; }
    }
    char key[320];
    const char *n = cx_cstr(inAttributeName);
    cx_snprintf(key, sizeof key, "%llu:%s", (unsigned long long)inIdentifier, n ? n : "");
    id k = cx_str(key);
    if (inAttributeData) CFDictionarySetValue(dict, k, inAttributeData);
    else MSG(void, dict, "removeObjectForKey:", k);
    return noErr;
}

/* ================================================================ tratador padrão */
#define O_kHICommandClose 0x636c6f73u      /* 'clos' */
#define O_kHICommandQuit 0x71756974u       /* 'quit' */
#define O_kHICommandHide 0x68696465u       /* 'hide' */
#define O_kHICommandAbout 0x61626f75u      /* 'abou' */
#define O_kHICommandMinimize 0x6d696e69u   /* 'mini' */
#define O_kHICommandZoom 0x7a6f6f6du       /* 'zoom' */
#define O_kHICommandShowAll 0x73686f61u    /* 'shoa' */
#define O_kHICommandHideOthers 0x6869646fu /* 'hido' */
static OSStatus zoom_window(void *w) {
    h6_Rect cur, target;
    if (GetWindowBounds(w, 33, &cur)) return paramErr;
    if (IsWindowInStandardState(w, 0, 0)) {
        if (GetWindowIdealUserState(w, &target)) return paramErr;
    } else {
        SetWindowIdealUserState(w, &cur);
        GetWindowStandardState(w, &target);
    }
    SetWindowBounds(w, 33, &target);
    cc_event *e = cc_event_new(H6_kEventClassWindow, 76 /* kEventWindowZoomed */, GetCurrentEventTime(), 0);
    h6_rec *r = h6_find(w);
    if (e && r) { void *v = w; cc_event_set(e, H6_kEventParamDirectObject, H6_typeWindowRef, sizeof v, &v); SendEventToEventTarget(e, &r->tgt); }
    if (e) cc_event_release(e);
    return noErr;
}
static OSStatus std_window(void *call, cc_event *ev, void *data) {
    (void)call;
    void *w = data;
    if (ev->cls == H6_kEventClassWindow && ev->kind == 72 /* kEventWindowClose */) { DisposeWindow(w); return noErr; }
    if (ev->cls == H6_kEventClassWindow && ev->kind == 75 /* kEventWindowZoom */) return zoom_window(w);
    if (ev->cls == H6_kEventClassCommand && ev->kind == 1 /* kEventCommandProcess */) {
        h6_HICommand cmd;
        if (cc_event_get(ev, H6_kEventParamDirectObject, H6_typeHICommand, 0, sizeof cmd, 0, &cmd)) return h6_eventNotHandledErr;
        if (cmd.commandID == O_kHICommandClose) {
            cc_event *e = cc_event_new(H6_kEventClassWindow, 72, GetCurrentEventTime(), 0);
            h6_rec *r = h6_find(w);
            if (!e || !r) { if (e) cc_event_release(e); return h6_eventNotHandledErr; }
            void *v = w;
            cc_event_set(e, H6_kEventParamDirectObject, H6_typeWindowRef, sizeof v, &v);
            SendEventToEventTarget(e, &r->tgt);
            cc_event_release(e);
            return noErr;
        }
        if (cmd.commandID == O_kHICommandMinimize) return CollapseWindow(w, 1) ? h6_eventNotHandledErr : noErr;
        if (cmd.commandID == O_kHICommandZoom) return zoom_window(w);
    }
    return h6_eventNotHandledErr;
}
static OSStatus std_app(void *call, cc_event *ev, void *data) {
    (void)call; (void)data;
    if (ev->cls != H6_kEventClassCommand || ev->kind != 1) return h6_eventNotHandledErr;
    h6_HICommand cmd;
    if (cc_event_get(ev, H6_kEventParamDirectObject, H6_typeHICommand, 0, sizeof cmd, 0, &cmd)) return h6_eventNotHandledErr;
    switch (cmd.commandID) {
    case O_kHICommandQuit: QuitApplicationEventLoop(); return noErr;
    case O_kHICommandHide: if (NSApp) MSG(void, NSApp, "hide:", (id)0); return noErr;
    case O_kHICommandHideOthers: if (NSApp) MSG(void, NSApp, "hideOtherApplications:", (id)0); return noErr;
    case O_kHICommandShowAll: if (NSApp) MSG(void, NSApp, "unhideAllApplications:", (id)0); return noErr;
    case O_kHICommandAbout: if (NSApp) MSG(void, NSApp, "orderFrontStandardAboutPanel:", (id)0); return noErr;
    default: return h6_eventNotHandledErr;
    }
}
static int g_app_std;
OSStatus InstallStandardEventHandler(void *inTarget) {
    if (!inTarget) return paramErr;
    if (inTarget == GetApplicationEventTarget()) {
        if (g_app_std) return noErr;
        static const cc_spec ev[] = {{H6_kEventClassCommand, 1}};
        OSStatus rc = InstallEventHandler(inTarget, std_app, 1, ev, 0, 0);
        if (!rc) g_app_std = 1;
        return rc;
    }
    void *o = HIObjectFromEventTarget(inTarget);
    h6_rec *r = o ? h6_find(o) : 0;
    if (!r) return paramErr;
    if (r->flags & 0x0004) return noErr;          /* já tem */
    if (r->kind == H6_K_WIN) {
        static const cc_spec ev[] = {{H6_kEventClassWindow, 72}, {H6_kEventClassWindow, 75}, {H6_kEventClassCommand, 1}};
        /* entra por baixo dos tratadores do programa: instalado agora, fica no fim da pilha depois dos próximos */
        OSStatus rc = InstallEventHandler(inTarget, std_window, 3, ev, o, 0);
        if (rc) return rc;
        h6_win *wi = h6_wininfo(o);
        if (wi) wi->attrs |= 1u << 25;            /* kWindowStandardHandlerAttribute */
    }
    /* vistas e menus: o comportamento padrão já está nos próprios objetos (núcleo, hitoolbox_onda6_menus.c) */
    r->flags |= 0x0004;
    return noErr;
}
OSStatus ProcessHICommand(const h6_HICommand *inCommand) {
    if (!inCommand) return paramErr;
    return h6_process_command(GetUserFocusWindow(), inCommand);
}

/* ================================================================ Event Manager clássico */
H6_PACK_BEGIN
typedef struct { u16 what; unsigned long message; u32 when; h6_Point where; u16 modifiers; } h6_EventRecord;
H6_PACK_END
enum { nullEvent = 0, mouseDown = 1, mouseUp = 2, keyDown = 3, keyUp = 4, autoKey = 5, updateEvt = 6, activateEvt = 8,
       osEvt = 15, kHighLevelEvent = 23 };
#define O_activeFlag 0x0001u
#define O_btnState 0x0080u
static u16 mods_from_ns(u64 ns) {
    u16 m = 0;
    if (ns & (1u << 20)) m |= 0x100;    /* cmdKey */
    if (ns & (1u << 17)) m |= 0x200;    /* shiftKey */
    if (ns & (1u << 16)) m |= 0x400;    /* alphaLock */
    if (ns & (1u << 19)) m |= 0x800;    /* optionKey */
    if (ns & (1u << 18)) m |= 0x1000;   /* controlKey */
    return m;
}
static h6_Point mouse_global(void) {
    h6_P p = MSG0(h6_P, (id)h6_cls("NSEvent"), "mouseLocation");
    h6_Point q;
    q.h = (i16)p.x; q.v = (i16)(h6_screen_h() - p.y);
    return q;
}
static u16 cur_mods(void) {
    u16 m = mods_from_ns(MSG0(u64, (id)h6_cls("NSEvent"), "modifierFlags"));
    if (!(MSG0(u64, (id)h6_cls("NSEvent"), "pressedMouseButtons") & 1)) m |= O_btnState;
    return m;
}
static void null_event(h6_EventRecord *e) {
    if (!e) return;
    e->what = nullEvent; e->message = 0; e->when = TickCount(); e->where = mouse_global(); e->modifiers = cur_mods();
}
/* fila do PostEvent */
#define O_QCAP 64
static h6_EventRecord g_q[O_QCAP];
static int g_qn;
static u16 g_sys_mask = 0xFFEF;     /* máscara do sistema: tudo menos keyUp, como no Mac */
OSErr PostEvent(u16 eventNum, u32 eventMsg) {
    if (eventNum > 15 || !(g_sys_mask & (1u << eventNum))) return 1;   /* evtNotEnb */
    if (g_qn == O_QCAP) { memmove(g_q, g_q + 1, (O_QCAP - 1) * sizeof *g_q); g_qn--; }   /* cheia: perde o mais velho */
    h6_EventRecord *e = &g_q[g_qn++];
    e->what = eventNum; e->message = eventMsg; e->when = TickCount(); e->where = mouse_global(); e->modifiers = cur_mods();
    return noErr;
}
static int q_take(u16 mask, h6_EventRecord *out, int remove) {
    for (int i = 0; i < g_qn; i++) if (mask & (1u << g_q[i].what)) {
        if (out) *out = g_q[i];
        if (remove) { memmove(g_q + i, g_q + i + 1, (usize)(g_qn - i - 1) * sizeof *g_q); g_qn--; }
        return 1;
    }
    return 0;
}
/* NSEvent → EventRecord; 0 se não é evento de mouse nem de teclado */
static int from_ns(id ev, h6_EventRecord *out) {
    if (!ev) return 0;
    u64 t = MSG0(u64, ev, "type");
    u16 what;
    switch (t) {
    case 1: case 3: case 25: what = mouseDown; break;
    case 2: case 4: case 26: what = mouseUp; break;
    case 10: what = MSG0(BOOL, ev, "isARepeat") ? autoKey : keyDown; break;
    case 11: what = keyUp; break;
    default: return 0;
    }
    out->what = what; out->message = 0; out->when = TickCount();
    out->modifiers = mods_from_ns(MSG0(u64, ev, "modifierFlags"));
    id w = MSG0(id, ev, "window");
    if (what == mouseDown || what == mouseUp) {
        h6_P p = MSG0(h6_P, ev, "locationInWindow");
        if (w) { h6_R f = h6_ns_frame(w); p.x += f.x; p.y += f.y; }
        out->where.h = (i16)p.x; out->where.v = (i16)(h6_screen_h() - p.y);
        if (what == mouseUp) out->modifiers |= O_btnState;
    } else {
        out->where = mouse_global();
        if (!(MSG0(u64, (id)h6_cls("NSEvent"), "pressedMouseButtons") & 1)) out->modifiers |= O_btnState;
        id ch = MSG0(id, ev, "characters");
        const char *c = ch ? cx_cstr(ch) : 0;
        u8 code = c && c[0] ? ((u8)c[0] < 0x80 ? (u8)c[0] : '?') : 0;
        out->message = (unsigned long)code | ((unsigned long)(MSG0(u16, ev, "keyCode") & 0xFF) << 8);
    }
    if (w && MSG0(BOOL, w, "isKeyWindow")) out->modifiers |= 0;   /* activeFlag só vale para activateEvt */
    return 1;
}
static id g_last_ns;              /* último NSEvent devolvido (DragWindow e companhia usam como evento corrente) */
id h6_last_nsevent(void) { return g_last_ns; }
static void keep_ns(id ev) {
    if (g_last_ns) objc_release(g_last_ns);
    g_last_ns = ev ? objc_retain(ev) : 0;
}
static id ns_next(double secs, int dequeue) {
    if (!NSApp) return 0;
    id until = MSG(id, (id)h6_cls("NSDate"), "dateWithTimeIntervalSinceNow:", secs > 0 ? secs : 0.0);
    return MSG(id, NSApp, "nextEventMatchingMask:untilDate:inMode:dequeue:", (u64)~0ull, until, cx_str("kCFRunLoopDefaultMode"), (BOOL)(dequeue != 0));
}
u8 WaitNextEvent(u16 eventMask, h6_EventRecord *theEvent, u32 sleep, void *mouseRgn) {
    (void)mouseRgn;
    h6_EventRecord tmp;
    h6_EventRecord *out = theEvent ? theEvent : &tmp;
    double deadline = GetCurrentEventTime() + sleep / 60.0;
    for (;;) {
        if (q_take(eventMask, out, 1)) return 1;
        double left = deadline - GetCurrentEventTime();
        id ev = ns_next(left, 1);
        if (!ev) break;
        h6_EventRecord r;
        if (from_ns(ev, &r) && (eventMask & (1u << r.what))) { keep_ns(ev); *out = r; return 1; }
        MSG(void, NSApp, "sendEvent:", ev);       /* o resto é do AppKit */
        if (left <= 0) break;
    }
    null_event(out);
    return 0;
}
u8 EventAvail(u16 eventMask, h6_EventRecord *theEvent) {
    h6_EventRecord tmp;
    h6_EventRecord *out = theEvent ? theEvent : &tmp;
    if (q_take(eventMask, out, 0)) return 1;
    id ev = ns_next(0, 0);
    h6_EventRecord r;
    if (ev && from_ns(ev, &r) && (eventMask & (1u << r.what))) { *out = r; return 1; }
    null_event(out);
    return 0;
}
/* tira da fila os eventos de whichMask até achar um de stopMask */
void FlushEvents(u16 whichMask, u16 stopMask) {
    for (int i = 0; i < g_qn;) {
        if (stopMask & (1u << g_q[i].what)) break;
        if (whichMask & (1u << g_q[i].what)) { memmove(g_q + i, g_q + i + 1, (usize)(g_qn - i - 1) * sizeof *g_q); g_qn--; continue; }
        i++;
    }
    if (!stopMask && NSApp) {          /* e os que já estão na fila do AppKit */
        u64 m = 0;
        if (whichMask & (1u << mouseDown)) m |= (1ull << 1) | (1ull << 3) | (1ull << 25);
        if (whichMask & (1u << mouseUp)) m |= (1ull << 2) | (1ull << 4) | (1ull << 26);
        if (whichMask & ((1u << keyDown) | (1u << autoKey))) m |= 1ull << 10;
        if (whichMask & (1u << keyUp)) m |= 1ull << 11;
        if (m) MSG(void, NSApp, "discardEventsMatchingMask:beforeEvent:", m, (id)0);
    }
}

/* ================================================================ EventRef ↔ EventRecord e CGEvent */
#define O_kEventClassMouse 0x6d6f7573u          /* 'mous' */
#define O_kEventClassKeyboard 0x6b657962u       /* 'keyb' */
#define O_kEventClassAppleEvent 0x65707063u     /* 'eppc' */
#define O_kEventParamMouseButton 0x6d62746eu    /* 'mbtn', typeMouseButton 'mbtn' */
#define O_kEventParamClickCount 0x63636e74u     /* 'ccnt' */
#define O_kEventParamKeyCode 0x6b636f64u        /* 'kcod' */
#define O_kEventParamKeyMacCharCodes 0x6b636872u /* 'kchr', typeChar 'TEXT' */
#define O_kEventParamKeyUnicodes 0x6b756e69u    /* 'kuni', typeUnicodeText 'utxt' */
#define O_kEventParamMouseWheelAxis 0x6d776178u /* 'mwax', typeMouseWheelAxis 'mwax' */
#define O_kEventParamMouseWheelDelta 0x6d77646cu /* 'mwdl', typeSInt32 'long' */
#define O_kEventParamAEEventClass 0x6576636cu   /* 'evcl', typeType 'type' */
#define O_kEventParamAEEventID 0x65767469u      /* 'evti' */
#define O_typeChar 0x54455854u
#define O_typeUnicodeText 0x75747874u
#define O_typeSInt32 0x6c6f6e67u
#define O_typeType 0x74797065u
u8 ConvertEventRefToEventRecord(cc_event *inEvent, h6_EventRecord *outEvent) {
    if (!outEvent) return 0;
    null_event(outEvent);
    if (!inEvent) return 0;
    h6_EventRecord e = *outEvent;
    h6_P p;
    u32 mods = 0;
    if (!cc_event_get(inEvent, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods)) e.modifiers = (u16)(mods & 0xFF00);
    if (inEvent->cls == O_kEventClassMouse && (inEvent->kind == 1 || inEvent->kind == 2)) {
        e.what = inEvent->kind == 1 ? mouseDown : mouseUp;
        if (!cc_event_get(inEvent, H6_kEventParamMouseLocation, H6_typeHIPoint, 0, sizeof p, 0, &p)) { e.where.h = (i16)p.x; e.where.v = (i16)p.y; }
        if (e.what == mouseUp) e.modifiers |= O_btnState;
    } else if (inEvent->cls == O_kEventClassKeyboard && inEvent->kind >= 1 && inEvent->kind <= 3) {
        e.what = inEvent->kind == 1 ? keyDown : inEvent->kind == 2 ? autoKey : keyUp;
        u32 code = 0;
        char ch = 0;
        cc_event_get(inEvent, O_kEventParamKeyCode, H6_typeUInt32, 0, sizeof code, 0, &code);
        cc_event_get(inEvent, O_kEventParamKeyMacCharCodes, O_typeChar, 0, sizeof ch, 0, &ch);
        e.message = (unsigned long)(u8)ch | ((unsigned long)(code & 0xFF) << 8);
        if (!(MSG0(u64, (id)h6_cls("NSEvent"), "pressedMouseButtons") & 1)) e.modifiers |= O_btnState;
    } else if (inEvent->cls == O_kEventClassAppleEvent && inEvent->kind == 1) {
        u32 cl = 0, idn = 0;
        cc_event_get(inEvent, O_kEventParamAEEventClass, O_typeType, 0, sizeof cl, 0, &cl);
        cc_event_get(inEvent, O_kEventParamAEEventID, O_typeType, 0, sizeof idn, 0, &idn);
        e.what = kHighLevelEvent; e.message = cl;
        memcpy(&e.where, &idn, sizeof e.where);   /* no evento de alto nível, where leva o ID do evento */
    } else if (inEvent->cls == H6_kEventClassWindow && (inEvent->kind == 5 || inEvent->kind == 6 || inEvent->kind == 1)) {
        void *w = 0;
        cc_event_get(inEvent, H6_kEventParamDirectObject, H6_typeWindowRef, 0, sizeof w, 0, &w);
        e.what = inEvent->kind == 1 ? updateEvt : activateEvt;
        e.message = (unsigned long)w;
        if (inEvent->kind == 5) e.modifiers |= O_activeFlag;
    } else return 0;
    *outEvent = e;
    return 1;
}
static u32 cg_to_carbon_mods(u64 f) {
    u32 m = 0;
    if (f & 0x10000) m |= 0x400; if (f & 0x20000) m |= 0x200; if (f & 0x40000) m |= 0x1000;
    if (f & 0x80000) m |= 0x800; if (f & 0x100000) m |= 0x100;
    return m;
}
static u64 carbon_to_cg_mods(u32 m) {
    u64 f = 0;
    if (m & 0x400) f |= 0x10000; if (m & 0x200) f |= 0x20000; if (m & 0x1000) f |= 0x40000;
    if (m & 0x800) f |= 0x80000; if (m & 0x100) f |= 0x100000;
    return f;
}
OSStatus CreateEventWithCGEvent(void *inAllocator, void *inEvent, u32 inAttributes, cc_event **outEvent) {
    (void)inAllocator;
    if (!inEvent || !outEvent) return paramErr;
    *outEvent = 0;
    u32 t = CGEventGetType(inEvent), cls, kind;
    u16 button = 0;
    switch (t) {
    case 1: cls = O_kEventClassMouse; kind = 1; button = 1; break;
    case 3: cls = O_kEventClassMouse; kind = 1; button = 2; break;
    case 25: cls = O_kEventClassMouse; kind = 1; button = 3; break;
    case 2: cls = O_kEventClassMouse; kind = 2; button = 1; break;
    case 4: cls = O_kEventClassMouse; kind = 2; button = 2; break;
    case 26: cls = O_kEventClassMouse; kind = 2; button = 3; break;
    case 5: cls = O_kEventClassMouse; kind = 5; break;
    case 6: cls = O_kEventClassMouse; kind = 6; button = 1; break;
    case 7: cls = O_kEventClassMouse; kind = 6; button = 2; break;
    case 27: cls = O_kEventClassMouse; kind = 6; button = 3; break;
    case 22: cls = O_kEventClassMouse; kind = 10; break;            /* kEventMouseWheelMoved */
    case 10: cls = O_kEventClassKeyboard; kind = CGEventGetIntegerValueField(inEvent, 8 /* kCGKeyboardEventAutorepeat */) ? 2 : 1; break;
    case 11: cls = O_kEventClassKeyboard; kind = 3; break;
    case 12: cls = O_kEventClassKeyboard; kind = 4; break;          /* kEventRawKeyModifiersChanged */
    default: return paramErr;
    }
    u64 ts = CGEventGetTimestamp(inEvent);
    cc_event *e = cc_event_new(cls, kind, ts ? (double)ts / 1e9 : GetCurrentEventTime(), inAttributes);
    if (!e) return h6_memFullErr;
    u32 mods = cg_to_carbon_mods(CGEventGetFlags(inEvent));
    cc_event_set(e, H6_kEventParamKeyModifiers, H6_typeUInt32, sizeof mods, &mods);
    if (cls == O_kEventClassMouse) {
        h6_cgpt l = CGEventGetLocation(inEvent);
        h6_P p = {l.x, l.y};
        cc_event_set(e, H6_kEventParamMouseLocation, H6_typeHIPoint, sizeof p, &p);
        if (button) cc_event_set(e, O_kEventParamMouseButton, O_kEventParamMouseButton, sizeof button, &button);
        if (kind == 1 || kind == 2) {
            u32 cc = (u32)CGEventGetIntegerValueField(inEvent, 1 /* kCGMouseEventClickState */);
            cc_event_set(e, O_kEventParamClickCount, H6_typeUInt32, sizeof cc, &cc);
        }
        if (kind == 10) {
            i32 d1 = (i32)CGEventGetIntegerValueField(inEvent, 11), d2 = (i32)CGEventGetIntegerValueField(inEvent, 12);
            u16 axis = d1 ? 1 : 0;                                  /* kEventMouseWheelAxisY 1, X 0 */
            i32 d = d1 ? d1 : d2;
            cc_event_set(e, O_kEventParamMouseWheelAxis, O_kEventParamMouseWheelAxis, sizeof axis, &axis);
            cc_event_set(e, O_kEventParamMouseWheelDelta, O_typeSInt32, sizeof d, &d);
        }
    } else if (kind != 4) {
        u32 code = (u32)CGEventGetIntegerValueField(inEvent, 9 /* kCGKeyboardEventKeycode */);
        cc_event_set(e, O_kEventParamKeyCode, H6_typeUInt32, sizeof code, &code);
        u16 uni[8];
        u64 n = 0;
        CGEventKeyboardGetUnicodeString(inEvent, 8, &n, uni);
        if (n) {
            cc_event_set(e, O_kEventParamKeyUnicodes, O_typeUnicodeText, n * 2, uni);
            char ch = uni[0] < 0x80 ? (char)uni[0] : '?';
            cc_event_set(e, O_kEventParamKeyMacCharCodes, O_typeChar, 1, &ch);
        }
    }
    *outEvent = e;
    return noErr;
}
/* o CGEvent do EventRef, montado dos parâmetros; NULL se não é evento de mouse nem de teclado */
void *CopyEventCGEvent(cc_event *inEvent) {
    if (!inEvent) return 0;
    u32 mods = 0;
    cc_event_get(inEvent, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods);
    void *cg = 0;
    if (inEvent->cls == O_kEventClassMouse) {
        h6_P p = {0, 0};
        u16 button = 1;
        cc_event_get(inEvent, H6_kEventParamMouseLocation, H6_typeHIPoint, 0, sizeof p, 0, &p);
        cc_event_get(inEvent, O_kEventParamMouseButton, O_kEventParamMouseButton, 0, sizeof button, 0, &button);
        h6_cgpt l = {p.x, p.y};
        u32 b = button == 2 ? 1 : button >= 3 ? 2 : 0;
        u32 t;
        switch (inEvent->kind) {
        case 1: t = b == 0 ? 1 : b == 1 ? 3 : 25; break;
        case 2: t = b == 0 ? 2 : b == 1 ? 4 : 26; break;
        case 5: t = 5; break;
        case 6: t = b == 0 ? 6 : b == 1 ? 7 : 27; break;
        case 10: {
            i32 d = 0;
            u16 axis = 1;
            cc_event_get(inEvent, O_kEventParamMouseWheelDelta, O_typeSInt32, 0, sizeof d, 0, &d);
            cc_event_get(inEvent, O_kEventParamMouseWheelAxis, O_kEventParamMouseWheelAxis, 0, sizeof axis, 0, &axis);
            cg = CGEventCreateScrollWheelEvent2(0, 1 /* kCGScrollEventUnitLine */, 2, axis ? d : 0, axis ? 0 : d, 0);
            t = 0;
            break;
        }
        default: return 0;
        }
        if (t) {
            cg = CGEventCreateMouseEvent(0, t, l, b);
            u32 cc = 0;
            if (cg && !cc_event_get(inEvent, O_kEventParamClickCount, H6_typeUInt32, 0, sizeof cc, 0, &cc)) CGEventSetIntegerValueField(cg, 1, cc);
        }
    } else if (inEvent->cls == O_kEventClassKeyboard && inEvent->kind >= 1 && inEvent->kind <= 3) {
        u32 code = 0;
        cc_event_get(inEvent, O_kEventParamKeyCode, H6_typeUInt32, 0, sizeof code, 0, &code);
        cg = CGEventCreateKeyboardEvent(0, (u16)code, inEvent->kind != 3);
        if (cg && inEvent->kind == 2) CGEventSetIntegerValueField(cg, 8, 1);
        u16 uni[8];
        u64 sz = 0;
        if (cg && !cc_event_get(inEvent, O_kEventParamKeyUnicodes, O_typeUnicodeText, 0, sizeof uni, (cc_size *)&sz, uni) && sz >= 2)
            CGEventKeyboardSetUnicodeString(cg, sz / 2 > 8 ? 8 : sz / 2, uni);
    } else return 0;
    if (cg) {
        CGEventSetFlags(cg, carbon_to_cg_mods(mods));
        CGEventSetTimestamp(cg, (u64)(inEvent->time * 1e9));
    }
    return cg;
}
/* Esc sem modificadores ou Command-ponto */
u8 IsUserCancelEventRef(cc_event *event) {
    if (!event || event->cls != O_kEventClassKeyboard || (event->kind != 1 && event->kind != 2)) return 0;
    u32 code = 0, mods = 0;
    char ch = 0;
    cc_event_get(event, O_kEventParamKeyCode, H6_typeUInt32, 0, sizeof code, 0, &code);
    cc_event_get(event, H6_kEventParamKeyModifiers, H6_typeUInt32, 0, sizeof mods, 0, &mods);
    cc_event_get(event, O_kEventParamKeyMacCharCodes, O_typeChar, 0, sizeof ch, 0, &ch);
    u32 m = mods & (0x100 | 0x200 | 0x800 | 0x1000);
    if ((code == 53 || ch == 0x1B) && m == 0) return 1;
    if ((code == 47 || ch == '.') && m == 0x100) return 1;
    return 0;
}

/* ================================================================ coalescência do mouse */
static int g_coalesce = 1;
u8 IsMouseCoalescingEnabled(void) { return g_coalesce != 0; }
OSStatus SetMouseCoalescingEnabled(u8 inNewState, u8 *outOldState) {
    if (outOldState) *outOldState = g_coalesce != 0;
    g_coalesce = inNewState != 0;
    id ns = (id)h6_cls("NSEvent");
    if (responds(ns, "setMouseCoalescingEnabled:")) MSG(void, ns, "setMouseCoalescingEnabled:", (BOOL)(inNewState != 0));
    return noErr;
}

/* ================================================================ temporizador de ociosidade */
typedef void (*h6_idle_fn)(void *timer, u16 message, void *data);
typedef struct { h6_idle_fn fn; void *data; double delay, interval, installed; int started; } idlet;
/* segundos desde o último evento de entrada que o app viu (o NSEvent corrente do NSApp) */
static double idle_seconds(idlet *it) {
    double now = GetCurrentEventTime(), last = it->installed;
    id ev = NSApp ? MSG0(id, NSApp, "currentEvent") : 0;
    if (ev) { double ts = MSG0(double, ev, "timestamp"); if (ts > last && ts <= now) last = ts; }
    return now - last;
}
static void idle_fire(void *timer, void *data) {
    idlet *it = data;
    double idle = idle_seconds(it);
    if (idle + 1e-3 < it->delay) {
        if (it->started) { it->started = 0; it->fn(timer, 3 /* kEventLoopIdleTimerStopped */, it->data); }
        SetEventLoopTimerNextFireTime(timer, it->delay - idle);
        return;
    }
    if (!it->started) { it->started = 1; it->fn(timer, 1 /* kEventLoopIdleTimerStarted */, it->data); }
    else it->fn(timer, 2 /* kEventLoopIdleTimerIdling */, it->data);
    /* sem intervalo, só confere a volta do usuário (para mandar o Stopped) */
    SetEventLoopTimerNextFireTime(timer, it->interval > 0 ? it->interval : 0.25);
}
OSStatus InstallEventLoopIdleTimer(void *inEventLoop, double inDelay, double inInterval, h6_idle_fn inTimerProc,
                                   void *inTimerData, void **outTimer) {
    if (!inTimerProc) return paramErr;
    idlet *it = calloc(1, sizeof *it);
    if (!it) return h6_memFullErr;
    it->fn = inTimerProc; it->data = inTimerData;
    it->delay = inDelay > 0 ? inDelay : 0; it->interval = inInterval;
    it->installed = GetCurrentEventTime();
    /* o disparo é sempre agendado à mão (intervalo 0 no temporizador de baixo) */
    OSStatus rc = InstallEventLoopTimer(inEventLoop, it->delay, 0, idle_fire, it, outTimer);
    if (rc) free(it);
    return rc;
}

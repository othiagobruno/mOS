/*
 * mOS libSystem — SPI de preferências do CoreFoundation (_CFPreferences*WithContainer, _CFXPreferences*, suítes,
 * lista de aplicativos) sobre o CFPreferences de prefs.c.
 *
 * Contêiner: no macOS um app em sandbox lê e grava as preferências em ~/Library/Containers/<id>/Data. O mOS não
 * tem contêineres de sandbox: todo processo usa ~/Library/Preferences. Por isso as variantes "WithContainer"
 * fazem o mesmo que a função pública sem contêiner (o argumento só escolheria a pasta, que é uma só).
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id NSHomeDirectory(void);
id CFPreferencesCopyAppValue(id key, id app);
void CFPreferencesSetAppValue(id key, id value, id app);
u8 CFPreferencesAppSynchronize(id app);
id CFPreferencesCopyValue(id key, id app, id user, id host);
void CFPreferencesSetValue(id key, id value, id app, id user, id host);
u8 CFPreferencesSynchronize(id app, id user, id host);
id CFPreferencesCopyKeyList(id app, id user, id host);
id CFPreferencesCopyMultiple(id keys, id app, id user, id host);
void CFPreferencesSetMultiple(id set, id remove, id app, id user, id host);
u8 CFPreferencesGetAppBooleanValue(id key, id app, u8 *valid);
long CFPreferencesGetAppIntegerValue(id key, id app, u8 *valid);
void CFPreferencesRemoveSuitePreferencesFromApp(id app, id suite);
void CFPreferencesFlushCaches(void);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
struct cfp_dirent { u64 d_ino; u64 d_seekoff; u16 d_reclen; u16 d_namlen; u8 d_type; char d_name[1024]; };

/* ---- variantes com contêiner */
id _CFPreferencesCopyAppValueWithContainer(id key, id app, id container) { (void)container; return CFPreferencesCopyAppValue(key, app); }
id _CFPreferencesCopyAppValueWithContainerAndConfiguration(id key, id app, id container, id config) {
    (void)container; (void)config;
    return CFPreferencesCopyAppValue(key, app);
}
void _CFPreferencesSetAppValueWithContainer(id key, id value, id app, id container) { (void)container; CFPreferencesSetAppValue(key, value, app); }
void _CFPreferencesSetAppValueWithContainerAndConfiguration(id key, id value, id app, id container, id config) {
    (void)container; (void)config;
    CFPreferencesSetAppValue(key, value, app);
}
u8 _CFPreferencesAppSynchronizeWithContainer(id app, id container) { (void)container; return CFPreferencesAppSynchronize(app); }
id _CFPreferencesCopyValueWithContainer(id key, id app, id user, id host, id container) { (void)container; return CFPreferencesCopyValue(key, app, user, host); }
void _CFPreferencesSetValueWithContainer(id key, id value, id app, id user, id host, id container) {
    (void)container;
    CFPreferencesSetValue(key, value, app, user, host);
}
u8 _CFPreferencesSynchronizeWithContainer(id app, id user, id host, id container) { (void)container; return CFPreferencesSynchronize(app, user, host); }
id _CFPreferencesCopyKeyListWithContainer(id app, id user, id host, id container) { (void)container; return CFPreferencesCopyKeyList(app, user, host); }
id _CFPreferencesCopyMultipleWithContainer(id keys, id app, id user, id host, id container) {
    (void)container;
    return CFPreferencesCopyMultiple(keys, app, user, host);
}
void _CFPreferencesSetMultipleWithContainer(id set, id remove, id app, id user, id host, id container) {
    (void)container;
    CFPreferencesSetMultiple(set, remove, app, user, host);
}
u8 _CFPreferencesGetAppBooleanValueWithContainer(id key, id app, id container, u8 *valid) { (void)container; return CFPreferencesGetAppBooleanValue(key, app, valid); }
long _CFPreferencesGetAppIntegerValueWithContainer(id key, id app, id container, u8 *valid) { (void)container; return CFPreferencesGetAppIntegerValue(key, app, valid); }
/* o cache de prefs.c confere o arquivo a cada leitura: ler sem cache é esvaziar o cache e ler */
id _CFPreferencesCopyValueNoCache(id key, id app, id user, id host) {
    CFPreferencesFlushCaches();
    return CFPreferencesCopyValue(key, app, user, host);
}
/* há valor para a chave no domínio do app (em qualquer nível da busca) */
u8 _CFPreferencesHasAppValue(id key, id app) {
    id v = CFPreferencesCopyAppValue(key, app);
    if (v) objc_release(v);
    return v != 0;
}
/* um valor de preferência como booleano, com as regras do CFPreferencesGetAppBooleanValue:
 * número (≠ 0), ou texto "YES"/"true"/"1" (sem diferenciar maiúsculas) */
u8 _CFPreferencesGetBooleanValueWithValue(id v, u8 *valid) {
    if (valid) *valid = 0;
    if (!v) return 0;
    if (cx_is_str(v)) {
        const char *s = cx_cstr(v);
        if (!strcasecmp(s, "yes") || !strcasecmp(s, "true") || !strcmp(s, "1")) { if (valid) *valid = 1; return 1; }
        if (!strcasecmp(s, "no") || !strcasecmp(s, "false") || !strcmp(s, "0")) { if (valid) *valid = 1; return 0; }
        return 0;
    }
    if (MSG(BOOL, v, "respondsToSelector:", sel_registerName("boolValue"))) { if (valid) *valid = 1; return MSG0(BOOL, v, "boolValue"); }
    return 0;
}

/* ---- suítes (a lista fica na chave NSUserDefaultsSuites do domínio do app, como em fdn_cfextra.c) */
void CFPreferencesAddSuitePreferencesToApp(id app, id suite) {
    if (!suite) return;
    id key = cx_str("NSUserDefaultsSuites");
    id cur = CFPreferencesCopyAppValue(key, app);
    id m = cur ? MSG0(id, cur, "mutableCopy") : objc_retain(MSG0(id, (id)cx_class_named("NSMutableArray"), "array"));
    if (!MSG(BOOL, m, "containsObject:", suite)) {
        MSG(void, m, "addObject:", suite);
        CFPreferencesSetAppValue(key, m, app);
        CFPreferencesAppSynchronize(app);
    }
    objc_release(m);
    if (cur) objc_release(cur);
}
void _CFPreferencesAddSuitePreferencesToAppWithContainer(id app, id suite, id container) { (void)container; CFPreferencesAddSuitePreferencesToApp(app, suite); }
void _CFPreferencesRemoveSuitePreferencesFromAppWithContainer(id app, id suite, id container) {
    (void)container;
    CFPreferencesRemoveSuitePreferencesFromApp(app, suite);
}

/* ---- domínios existentes: os .plist da pasta de preferências do usuário (ou de /Library, para kCFPreferencesAnyUser) */
id CFPreferencesCopyApplicationList(id user, id host) {
    (void)host;
    char dir[1024];
    const char *u = user ? cx_cstr(user) : "";
    if (!strcmp(u, "kCFPreferencesAnyUser")) snprintf(dir, sizeof dir, "/Library/Preferences");
    else {
        id h = NSHomeDirectory();
        snprintf(dir, sizeof dir, "%s/Library/Preferences", h ? cx_cstr(h) : "");
    }
    id out = CFArrayCreateMutable(0, 0, 0);
    void *d = opendir(dir);
    if (!d) return out;
    struct cfp_dirent *e;
    while ((e = (struct cfp_dirent *)readdir(d))) {
        size_t n = strlen(e->d_name);
        if (n <= 6 || strcmp(e->d_name + n - 6, ".plist") || e->d_name[0] == '.') continue;
        char name[1024];
        memcpy(name, e->d_name, n - 6);
        name[n - 6] = 0;
        id s = CFStringCreateWithCString(0, name, 0x08000100u);
        if (s) { CFArrayAppendValue(out, s); objc_release(s); }
    }
    closedir(d);
    return out;
}
id _CFPreferencesCopyApplicationListWithContainer(id user, id host, id container) { (void)container; return CFPreferencesCopyApplicationList(user, host); }

/* ---- NSUserDefaults por trás do CF */
/* o domínio de registro (valores padrão, só em memória) é o do NSUserDefaults padrão */
void _CFXPreferencesRegisterDefaultValues(id defaults) {
    if (!defaults) return;
    id ud = MSG0(id, (id)cx_class_named("NSUserDefaults"), "standardUserDefaults");
    if (ud) MSG(void, ud, "registerDefaults:", defaults);
}
/* domínio do app inteiro como dicionário (+1), juntando as chaves do usuário */
id _CFPrefsCopyAppDictionary(id app) {
    id keys = CFPreferencesCopyKeyList(app, cx_str("kCFPreferencesCurrentUser"), cx_str("kCFPreferencesAnyHost"));
    id d = keys ? CFPreferencesCopyMultiple(keys, app, cx_str("kCFPreferencesCurrentUser"), cx_str("kCFPreferencesAnyHost")) : 0;
    if (keys) objc_release(keys);
    return d ? d : objc_retain(MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary"));
}
id _CFPrefsCopyAppDictionaryWithContainer(id app, id container) { (void)container; return _CFPrefsCopyAppDictionary(app); }

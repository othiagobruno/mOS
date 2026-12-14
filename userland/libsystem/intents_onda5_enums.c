/*
 * mOS libSystem — Intents (onda 5): as funções de nome de enum que o Intents.framework exporta sem header.
 *
 * Cada enum público do Intents (INAccountType, INAlarmPeriod, INCarSignalOptions...) tem, no framework, um conjunto de
 * funções C que o próprio framework e os binários que o usam chamam para ir e vir entre o valor da fachada (o enum do
 * header), o valor do protobuf interno (o "backing type", int32) e o texto:
 *   NSString *XGetName(X v)                 o nome do valor ("checking"), ou o nome do valor desconhecido
 *   NSString *XGetLocalizedName(X v, loc)   o nome para o usuário; nil para o valor desconhecido
 *   int32_t   XGetBackingType(X v)          o valor do protobuf; 0x7fffffff quando não há
 *   BOOL      XHasBackingType(X v)
 *   X         XGetFacadeType(BOOL has, int32_t b)
 *   X         XWithString(NSString *s)      o inverso de GetName
 *   ...IntentResponseCodeGetName            o nome do código ("INSendMessageIntentResponseCodeSuccess")
 * As famílias de opções (bits) têm GetNames/GetLocalizedNames (NSArray), WithNames, Add/Remove/Contains/Enumerate
 * BackingType; os enums de texto (INFileType, INDeviceType...: NSString) têm GetBackingType, GetFacadeObject e
 * ValueAsString. As assinaturas e os valores das tabelas foram medidos chamando as funções do framework do macOS no
 * host (entrada e saída, sem olhar o código), e as tabelas guardam só os números e os textos dos nomes.
 *
 * O nome localizado: o mOS não tem as tabelas de localização do Intents. GetLocalizedName devolve a forma em inglês
 * que o macOS mostra quando não há tradução, o nome separado em palavras minúsculas ("whenIs" -> "when is"; siglas
 * ficam: "GIF"). O parâmetro do localizador (INStringLocalizer) não muda nada aqui.
 */
#include "foundation.h"
#include "libc.h"

extern cx_class_t NSConstantString_c __asm__("__CFConstantStringClassReference");
static id cls(const char *n) { return (id)cx_class_named(n); }

typedef struct { long v; int name, back; unsigned char has; } g5_ent_t;     /* name: índice em G5_S, -1 = nil */
typedef struct { int b; long f; } g5_fac_t;
typedef struct { int name; long v; } g5_with_t;
typedef struct {
    const g5_ent_t *e; int n, fallback, back_def; unsigned char has_def;
    const g5_fac_t *fac; int nfac; long fac_def, fac_nohas;
    const g5_with_t *w; int nw; long with_def, with_nil;
} g5_enum_t;
typedef struct { int bit, name, back; } g5_opt_t;
typedef struct { const g5_opt_t *o; int n; } g5_opts_t;
typedef struct { int str, back, value; } g5_sent_t;
typedef struct { const g5_sent_t *e; int n; } g5_senum_t;

static id g5_str(int i);
static int g5_eq(id s, int i);
static id g5_name(const g5_enum_t *d, long v);
static id g5_localized(const g5_enum_t *d, long v);
static int g5_back(const g5_enum_t *d, long v);
static BOOL g5_has(const g5_enum_t *d, long v);
static long g5_facade(const g5_enum_t *d, BOOL has, int b);
static long g5_with(const g5_enum_t *d, id s);
static id g5o_names(const g5_opts_t *d, unsigned long o, int localized);
static unsigned long g5o_with(const g5_opts_t *d, id names);
static void g5o_add(const g5_opts_t *d, unsigned long *o, int t, int on);
static BOOL g5o_contains(const g5_opts_t *d, unsigned long o, int t);
static void g5o_enum(const g5_opts_t *d, unsigned long o, void *block);
static int g5s_back(const g5_senum_t *d, id s);
static id g5s_facade(const g5_senum_t *d, BOOL has, int b);
static id g5s_value(const g5_senum_t *d, id s);

#include "intents_onda5_enums.inc"

static id g5_str(int i) { return i < 0 ? 0 : (id)&G5_S[i]; }
static int g5_eq(id s, int i) {
    if (!s || i < 0 || !cx_is_str(s)) return 0;
    const char *c = cx_cstr(s);
    return c && !strcmp(c, G5_S[i].s);
}
static const g5_ent_t *g5_find(const g5_enum_t *d, long v) {
    for (int i = 0; i < d->n; i++) if (d->e[i].v == v) return &d->e[i];
    return 0;
}
static id g5_name(const g5_enum_t *d, long v) {
    const g5_ent_t *e = g5_find(d, v);
    return g5_str(e ? e->name : d->fallback);
}
/* "howLongUntil" -> "how long until"; uma sigla ("GIF", "HDRPhoto" -> "HDR photo") fica em maiúsculas */
static id g5_words(const char *n) {
    char b[160];
    size_t o = 0;
    for (size_t i = 0; n[i] && o + 2 < sizeof b; i++) {
        char c = n[i];
        int up = c >= 'A' && c <= 'Z';
        int next_low = n[i + 1] >= 'a' && n[i + 1] <= 'z';
        int prev_low = i && ((n[i - 1] >= 'a' && n[i - 1] <= 'z') || (n[i - 1] >= '0' && n[i - 1] <= '9'));
        int prev_up = i && n[i - 1] >= 'A' && n[i - 1] <= 'Z';
        if (up && i && (prev_low || (prev_up && next_low))) b[o++] = ' ';
        b[o++] = c;
    }
    b[o] = 0;
    /* palavra de uma maiúscula seguida de minúsculas vira minúscula; sigla (2+ maiúsculas) fica */
    for (size_t i = 0; i < o;) {
        size_t j = i;
        while (j < o && b[j] != ' ') j++;
        int ups = 0;
        for (size_t k = i; k < j; k++) ups += b[k] >= 'A' && b[k] <= 'Z';
        if (ups == 1 && b[i] >= 'A' && b[i] <= 'Z') b[i] = (char)(b[i] + 32);
        i = j + 1;
    }
    return cx_str(b);
}
static id g5_localized(const g5_enum_t *d, long v) {
    const g5_ent_t *e = g5_find(d, v);
    if (!e || e->name < 0 || e->name == d->fallback) return 0;
    return g5_words(G5_S[e->name].s);
}
static int g5_back(const g5_enum_t *d, long v) { const g5_ent_t *e = g5_find(d, v); return e ? e->back : d->back_def; }
static BOOL g5_has(const g5_enum_t *d, long v) { const g5_ent_t *e = g5_find(d, v); return e ? e->has : d->has_def; }
static long g5_facade(const g5_enum_t *d, BOOL has, int b) {
    if (!has) return d->fac_nohas;
    for (int i = 0; i < d->nfac; i++) if (d->fac[i].b == b) return d->fac[i].f;
    return d->fac_def;
}
static long g5_with(const g5_enum_t *d, id s) {
    if (!s) return d->with_nil;
    for (int i = 0; i < d->nw; i++) if (g5_eq(s, d->w[i].name)) return d->w[i].v;
    return d->with_def;
}

/* ---------------------------------------------------------------- opções (bits) */
static id g5o_names(const g5_opts_t *d, unsigned long o, int localized) {
    id a = MSG0(id, cls("NSMutableArray"), "array");
    for (int i = 0; i < d->n; i++)
        if (o & (1ul << d->o[i].bit)) MSG(void, a, "addObject:", localized ? g5_words(G5_S[d->o[i].name].s) : g5_str(d->o[i].name));
    return MSG(id, cls("NSArray"), "arrayWithArray:", a);
}
static unsigned long g5o_with(const g5_opts_t *d, id names) {
    unsigned long o = 0;
    u64 n = names ? MSG0(u64, names, "count") : 0;
    for (u64 k = 0; k < n; k++) {
        id s = MSG(id, names, "objectAtIndex:", k);
        for (int i = 0; i < d->n; i++) if (g5_eq(s, d->o[i].name)) o |= 1ul << d->o[i].bit;
    }
    return o;
}
static void g5o_add(const g5_opts_t *d, unsigned long *o, int t, int on) {
    if (!o) return;
    for (int i = 0; i < d->n; i++)
        if (d->o[i].back == t) { if (on) *o |= 1ul << d->o[i].bit; else *o &= ~(1ul << d->o[i].bit); }
}
static BOOL g5o_contains(const g5_opts_t *d, unsigned long o, int t) {
    for (int i = 0; i < d->n; i++) if (d->o[i].back == t && (o & (1ul << d->o[i].bit))) return YES;
    return NO;
}
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, int); } g5_blk_t;
static void g5o_enum(const g5_opts_t *d, unsigned long o, void *block) {
    if (!block) return;
    for (int i = 0; i < d->n; i++) if (o & (1ul << d->o[i].bit)) ((g5_blk_t *)block)->invoke(block, d->o[i].back);
}

/* ---------------------------------------------------------------- enums de texto */
static int g5s_back(const g5_senum_t *d, id s) {
    for (int i = 0; s && i < d->n; i++) if (g5_eq(s, d->e[i].str)) return d->e[i].back;
    return 0x7fffffff;
}
static id g5s_facade(const g5_senum_t *d, BOOL has, int b) {
    if (!has) return 0;
    for (int i = 0; i < d->n; i++) if (d->e[i].back == b) return g5_str(d->e[i].str);
    return 0;
}
static id g5s_value(const g5_senum_t *d, id s) {
    if (!s) return 0;
    for (int i = 0; i < d->n; i++) if (g5_eq(s, d->e[i].str)) return g5_str(d->e[i].value);
    char b[48];
    snprintf(b, sizeof b, "(unknown: %d)", 0x7fffffff);                 /* texto sem valor no protobuf, como o macOS */
    return cx_str(b);
}

/* ---------------------------------------------------------------- constantes inteiras sem header */
/* códigos e motivos que o framework acrescenta aos enums públicos (os valores do Intents.framework do macOS) */
const long _INAddMediaIntentResponseCodeFailureAlreadyInLibrary = 1000;
const long _INAddMediaMediaItemUnsupportedReasonAppNotConfigured = 1000;
const long _INAddMediaMediaItemUnsupportedReasonAppNotAvailable = 1001;
const long _INAddMediaMediaItemUnsupportedReasonAppAccountFailure = 1002;
const long _INAddMediaMediaItemUnsupportedReasonAppDoesntSupportIntent = 1003;
const long _INAddMediaMediaItemUnsupportedReasonAlreadyInLibrary = 1004;
const long _INAddMediaMediaItemUnsupportedReasonCloudSyncOff = 1005;
const long _INAddMediaMediaItemUnsupportedReasonGetNowplayingFailure = 1006;
const long _INCallAudioRouteHeySiriAudioRoute = 1000;
const long _INEditMessageIntentResponseCodeFailureNotAMemberOfConversation = 1000;
const long _INEditMessageIntentResponseCodeFailureScreenTimeRestrictionEnabled = 1001;
const long _INEditMessageIntentResponseCodeFailureDownTimeRestrictionEnabled = 1002;
const long _INIntentResponseCustomCode = 100;
const long _INMessageReactionTypeTapbackLikedReaction = 1000;
const long _INMessageReactionTypeTapbackDislikedReaction = 1001;
const long _INMessageReactionTypeTapbackEmphasizedReaction = 1002;
const long _INMessageReactionTypeTapbackLovedReaction = 1003;
const long _INMessageReactionTypeTapbackQuestionedReaction = 1004;
const long _INMessageReactionTypeTapbackLaughedReaction = 1005;
const long _INMessageReactionTypeDroppedSticker = 1006;
const long _INMessageReactionTypeTapbackSticker = 1007;
const long _INMessageReactionTypeTapbackGeneratedEmoji = 1008;
const long _INMessageReactionTypeCustomAcknowledgement = 1009;
const long _INPlayMediaMediaItemUnsupportedReasonNotDownloadedForOffline = 1000;
const long _INPlayMediaMediaItemUnsupportedReasonAppNotConfigured = 1001;
const long _INPlayMediaMediaItemUnsupportedReasonAppNotAvailable = 1002;
const long _INPlayMediaMediaItemUnsupportedReasonAppAccountFailure = 1003;
const long _INPlayMediaMediaItemUnsupportedReasonAppDoesntSupportIntent = 1004;
const long _INPlayMediaMediaItemUnsupportedReasonMsLimitReached = 1005;
const long _INPlayMediaMediaItemUnsupportedReasonMediaPlaybackDisabled = 1006;
const long _INPlayMediaMediaItemUnsupportedReasonPlaybackDeviceNotFound = 1007;
const long _INPlayMediaMediaItemUnsupportedReasonEmptyLibrary = 1008;
const long _INPlayMediaMediaItemUnsupportedReasonCreateRadioFailed = 1009;
const long _INPlayMediaMediaItemUnsupportedReasonUnsupportedPlaybackQueueLocation = 1010;
const long _INPlayMediaMediaItemUnsupportedReasonUnsupportedPlaybackQueueLocationWithLiveRadio = 1011;
const long _INPlayMediaMediaItemUnsupportedReasonStillLoadingCloudLibrary = 1012;
const long _INPlayMediaMediaItemUnsupportedReasonItunesAccountError = 1013;
const long _INSearchForMediaMediaItemUnsupportedReasonAppNotConfigured = 1000;
const long _INSearchForMediaMediaItemUnsupportedReasonAppNotAvailable = 1001;
const long _INSearchForMediaMediaItemUnsupportedReasonAppAccountFailure = 1002;
const long _INSearchForMediaMediaItemUnsupportedReasonAppDoesntSupportIntent = 1003;
const long _INSearchForMessagesIntentResponseCodeFailureScreenTimeRestrictionEnabled = 1000;
const long _INSendMessageIntentResponseCodeFailureMessageAttachmentError = 1000;
const long _INSendMessageIntentResponseCodeFailureMessageLocationNotAllowed = 1001;
const long _INSendMessageIntentResponseCodeFailureScreenTimeRestrictionEnabled = 1002;
const long _INSendMessageIntentResponseCodeFailureNotAMemberOfConversation = 1003;
const long _INSendMessageIntentResponseCodeFailureMessageLocationAuthorizationNotDetermined = 1004;
const long _INSendMessageIntentResponseCodeFailureMessagePreciseLocationNotAuthorized = 1005;
const long _INSendMessageRecipientUnsupportedReasonScreenTimeRestrictionEnabled = 1000;
const long _INSendMessageRecipientUnsupportedReasonNotAMemberOfConversation = 1001;
const long _INSendMessageRecipientUnsupportedReasonDownTimeRestrictionEnabled = 1002;
const long _INSendMessageRecipientUnsupportedReasonBlocked = 1003;
const long _INStartCallContactUnsupportedReasonForeignEmergencyDisambiguation = 1000;
const long _INStartCallIntentConfirmationReasonHasRestrictedContacts = 1000;
const long _INStartCallIntentResponseCodeFailureScreenTimeRestrictionEnabled = 1000;
const long _INStartCallIntentResponseCodeFailureDownTimeRestrictionEnabled = 1001;
const long _INStickerTypeMemoji = 1000;
const long _INStickerTypeAppBased = 1001;
const long _INStickerTypeGenerated = 1002;
const long _INStickerTypeCustom = 1003;
const long _INUnsendMessagesIntentResponseCodeFailureNotAMemberOfConversation = 1000;
const long _INUnsendMessagesIntentResponseCodeFailureScreenTimeRestrictionEnabled = 1001;
const long _INUnsendMessagesIntentResponseCodeFailureDownTimeRestrictionEnabled = 1002;
const long _INUpdateMediaAffinityMediaItemUnsupportedReasonAppNotConfigured = 1000;
const long _INUpdateMediaAffinityMediaItemUnsupportedReasonAppNotAvailable = 1001;
const long _INUpdateMediaAffinityMediaItemUnsupportedReasonAppAccountFailure = 1002;
const long _INUpdateMediaAffinityMediaItemUnsupportedReasonAppDoesntSupportIntent = 1003;

/* Os dois casos de falha de INSendMessageIntentResponseCode que o framework exporta com nome próprio (medidos). */
const long INSendMessageIntentResponseCodeFailureMessageAttachmentError = 1000;
const long INSendMessageIntentResponseCodeFailureMessageLocationNotAllowed = 1001;

/* ---------------------------------------------------------------- funções auxiliares medidas no host */
/* As extensões de arquivo de definição de intenção, na ordem do framework. */
id INSchemaFileExtensions(void) {
    id a = MSG0(id, cls("NSMutableArray"), "array");
    MSG(void, a, "addObject:", cx_str("intentdefinition"));
    MSG(void, a, "addObject:", cx_str("intentdefinitioninternal"));
    return MSG(id, cls("NSArray"), "arrayWithArray:", a);
}

/* Distância de edição do framework, medida no host (3000 pares aleatórios e os casos de borda): a programação dinâmica
 * de Levenshtein (inserção, remoção e troca valem 1, sem transposição) em unidades UTF-16, com maiúscula diferente de
 * minúscula, mas com a primeira linha começando em 0, 0, 1, 2... em vez de 0, 1, 2, 3...: um caractere a mais no começo
 * do segundo texto não conta ("a" e "ba" dão 0). Texto vazio ou nil devolve o tamanho do outro. */
long INEditDistanceBetweenStrings(id a, id b) {
    u64 n = a ? MSG0(u64, a, "length") : 0, m = b ? MSG0(u64, b, "length") : 0;
    if (!n) return (long)m;
    if (!m) return (long)n;
    long *row = (long *)malloc((m + 1) * sizeof(long));
    unsigned short *bs = (unsigned short *)malloc(m * sizeof(unsigned short));
    if (!row || !bs) { free(row); free(bs); return -1; }
    for (u64 j = 0; j < m; j++) bs[j] = MSG(unsigned short, b, "characterAtIndex:", j);
    row[0] = 0;
    for (u64 j = 1; j <= m; j++) row[j] = (long)j - 1;
    for (u64 i = 1; i <= n; i++) {
        unsigned short ca = MSG(unsigned short, a, "characterAtIndex:", i - 1);
        long diag = row[0];
        row[0] = (long)i;
        for (u64 j = 1; j <= m; j++) {
            long up = row[j];
            long best = diag + (ca == bs[j - 1] ? 0 : 1);
            if (up + 1 < best) best = up + 1;
            if (row[j - 1] + 1 < best) best = row[j - 1] + 1;
            row[j] = best;
            diag = up;
        }
    }
    long r = row[m];
    free(row);
    free(bs);
    return r;
}

/* INVocabularyStringType -> o nome da constante e o nome do slot de sincronização; valor sem caso: nil. */
typedef struct { long v; const char *nome, *slot; } g5_vst_t;
static const g5_vst_t G5_VST[] = {
    {1, "INVocabularyStringTypeContactName", "ContactNameType"},
    {2, "INVocabularyStringTypeContactGroupName", "ContactGroupNameType"},
    {100, "INVocabularyStringTypePhotoTag", "PhotoTagsType"},
    {101, "INVocabularyStringTypePhotoAlbumName", "PhotoAlbumNameType"},
    {200, "INVocabularyStringTypeWorkoutActivityName", "HealthActivityNameType"},
    {300, "INVocabularyStringTypeCarProfileName", "CarProfileNameType"},
    {301, "INVocabularyStringTypeCarName", "CarNameType"},
    {400, "INVocabularyStringTypePaymentsOrganizationName", "PaymentsOrganizationNameType"},
    {401, "INVocabularyStringTypePaymentsAccountNickname", "PaymentsAccountNicknameType"},
    {500, "INVocabularyStringTypeNotebookItemTitle", "NotebookItemTitleType"},
    {501, "INVocabularyStringTypeNotebookItemGroupName", "NotebookItemGroupNameType"},
    {700, "INVocabularyStringTypeMediaPlaylistTitle", "PlaylistTitleType"},
    {701, "INVocabularyStringTypeMediaMusicArtistName", "MusicArtistNameType"},
    {702, "INVocabularyStringTypeMediaAudiobookTitle", "AudiobookTitleType"},
    {703, "INVocabularyStringTypeMediaAudiobookAuthorName", "AudiobookAuthorNameType"},
    {704, "INVocabularyStringTypeMediaShowTitle", "ShowTitleType"},
};
static const g5_vst_t *g5_vst(long v) {
    for (u64 i = 0; i < sizeof G5_VST / sizeof G5_VST[0]; i++) if (G5_VST[i].v == v) return &G5_VST[i];
    return 0;
}
id _INStringFromVocabularyStringType(long v) { const g5_vst_t *e = g5_vst(v); return e ? cx_str(e->nome) : 0; }
id _INSyncSlotFromVocabularyStringType(long v) { const g5_vst_t *e = g5_vst(v); return e ? cx_str(e->slot) : 0; }

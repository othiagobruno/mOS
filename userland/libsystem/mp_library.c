/*
 * mOS — MediaPlayer: biblioteca de mídia e tocador de música.
 *
 *  - MPMediaEntity / MPMediaItem / MPMediaItemCollection / MPMediaPlaylist: entidades guardam as propriedades num
 *    dicionário com as chaves MPMediaItemProperty* / MPMediaPlaylistProperty*; os getters (title, artist,
 *    playbackDuration, persistentID...) leem a chave correspondente. valueForProperty:, objectForKeyedSubscript: e
 *    enumerateValuesForProperties:usingBlock: funcionam sobre o mesmo dicionário.
 *  - MPMediaLibrary: a biblioteca local do mOS fica em memória (itens e playlists). O mOS não tem serviço de catálogo
 *    nem de nuvem de música, então addItemWithProductID: devolve MPErrorCloudServiceCapabilityMissing. A autorização
 *    começa em NotDetermined e vira Authorized em requestAuthorization:. getPlaylistWithUUID:creationMetadata: acha a
 *    playlist pelo UUID ou a cria com os metadados. cx_mp_library_add_item() é a porta interna para quem indexa mídia.
 *  - MPMediaQuery / MPMediaPropertyPredicate / MPMediaQuerySection: filtragem real sobre os itens da biblioteca
 *    (EqualTo e Contains; MPMediaItemPropertyMediaType compara como máscara de bits, como no iOS), agrupamento pelas
 *    propriedades de persistentID do agrupamento e seções pela inicial do título.
 *  - MPMusicPlayerController (systemMusicPlayer, applicationMusicPlayer, applicationQueuePlayer): fila, índice,
 *    estado, repetição, embaralhamento, tempo e taxa. Item com assetURL toca por AVPlayer. Filas de loja (store IDs,
 *    play parameters) não resolvem itens no mOS: prepareToPlayWithCompletionHandler: devolve
 *    MPErrorCloudServiceCapabilityMissing. As notificações só saem entre begin/endGeneratingPlaybackNotifications.
 *  - MPMusicPlayerControllerQueue / MutableQueue / descritores de fila / MPMusicPlayerPlayParameters.
 *  - MPNowPlayingInfoLanguageOption(+Group), MPContentItem e MPMediaItemAnimatedArtwork.
 * Código original do mOS (MIT).
 */
#include "foundation.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
double cx_now(void);
u32 arc4random(void);
int strcmp(const char *a, const char *b);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
#define BLK_FN(b) (((void **)(b))[2])
#define NSNotFound 0x7fffffffffffffffLL

/* chaves (mp_consts.c e as básicas que já existiam no libSystem) */
extern const id MPMediaEntityPropertyPersistentID, MPMediaItemPropertyPersistentID, MPMediaItemPropertyMediaType,
    MPMediaItemPropertyTitle, MPMediaItemPropertyAlbumTitle, MPMediaItemPropertyAlbumPersistentID, MPMediaItemPropertyArtist,
    MPMediaItemPropertyArtistPersistentID, MPMediaItemPropertyAlbumArtist, MPMediaItemPropertyAlbumArtistPersistentID,
    MPMediaItemPropertyGenre, MPMediaItemPropertyGenrePersistentID, MPMediaItemPropertyComposer, MPMediaItemPropertyComposerPersistentID,
    MPMediaItemPropertyPlaybackDuration, MPMediaItemPropertyAlbumTrackNumber, MPMediaItemPropertyAlbumTrackCount,
    MPMediaItemPropertyDiscNumber, MPMediaItemPropertyDiscCount, MPMediaItemPropertyArtwork, MPMediaItemPropertyIsExplicit,
    MPMediaItemPropertyLyrics, MPMediaItemPropertyIsCompilation, MPMediaItemPropertyReleaseDate, MPMediaItemPropertyBeatsPerMinute,
    MPMediaItemPropertyComments, MPMediaItemPropertyAssetURL, MPMediaItemPropertyIsCloudItem, MPMediaItemPropertyHasProtectedAsset,
    MPMediaItemPropertyPodcastTitle, MPMediaItemPropertyPodcastPersistentID, MPMediaItemPropertyPlayCount, MPMediaItemPropertySkipCount,
    MPMediaItemPropertyRating, MPMediaItemPropertyLastPlayedDate, MPMediaItemPropertyUserGrouping, MPMediaItemPropertyBookmarkTime,
    MPMediaItemPropertyDateAdded, MPMediaItemPropertyPlaybackStoreID, MPMediaItemPropertyIsPreorder,
    MPMediaPlaylistPropertyPersistentID, MPMediaPlaylistPropertyCloudGlobalID, MPMediaPlaylistPropertyName,
    MPMediaPlaylistPropertyPlaylistAttributes, MPMediaPlaylistPropertySeedItems, MPMediaPlaylistPropertyDescriptionText,
    MPMediaPlaylistPropertyAuthorDisplayName, MPErrorDomain, MPMediaLibraryDidChangeNotification,
    MPMediaPlaybackIsPreparedToPlayDidChangeNotification, MPMusicPlayerControllerNowPlayingItemDidChangeNotification,
    MPMusicPlayerControllerPlaybackStateDidChangeNotification, MPMusicPlayerControllerQueueDidChangeNotification,
    MPMusicPlayerControllerVolumeDidChangeNotification;

enum { MPErrorCloudServiceCapabilityMissing = 2, MPErrorNotFound = 4 };
enum { ST_STOPPED, ST_PLAYING, ST_PAUSED, ST_INTERRUPTED, ST_SEEK_FWD, ST_SEEK_BACK };
enum { REP_DEFAULT, REP_NONE, REP_ONE, REP_ALL };
enum { SHUF_DEFAULT, SHUF_OFF, SHUF_SONGS, SHUF_ALBUMS };
enum { G_TITLE, G_ALBUM, G_ARTIST, G_ALBUM_ARTIST, G_COMPOSER, G_GENRE, G_PLAYLIST, G_PODCAST };
#define MT_MUSIC 1
#define MT_PODCAST 2
#define MT_AUDIOBOOK 4

#define CLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
CLASS(MPMediaEntity) CLASS(MPMediaItem) CLASS(MPMediaItemCollection) CLASS(MPMediaPlaylist) CLASS(MPMediaPlaylistCreationMetadata)
CLASS(MPMediaLibrary) CLASS(MPMediaPredicate) CLASS(MPMediaPropertyPredicate) CLASS(MPMediaQuery) CLASS(MPMediaQuerySection)
CLASS(MPMusicPlayerController) CLASS(MPMusicPlayerApplicationController) CLASS(MPMusicPlayerControllerQueue)
CLASS(MPMusicPlayerControllerMutableQueue) CLASS(MPMusicPlayerQueueDescriptor) CLASS(MPMusicPlayerMediaItemQueueDescriptor)
CLASS(MPMusicPlayerStoreQueueDescriptor) CLASS(MPMusicPlayerPlayParameters) CLASS(MPMusicPlayerPlayParametersQueueDescriptor)
CLASS(MPNowPlayingInfoLanguageOption) CLASS(MPNowPlayingInfoLanguageOptionGroup) CLASS(MPContentItem) CLASS(MPMediaItemAnimatedArtwork)

typedef struct { cx_class_t *isa; id props; } ent_t;                    /* MPMediaEntity, MPMediaItem */
typedef struct { cx_class_t *isa; id props; id items; } coll_t;         /* MPMediaItemCollection, MPMediaPlaylist */
typedef struct { cx_class_t *isa; id name, author, desc; } meta_t;
typedef struct { cx_class_t *isa; id items, playlists, modified; int gen; } lib_t;
typedef struct { cx_class_t *isa; id prop, value; i64 cmp; } pred_t;
typedef struct { cx_class_t *isa; id preds; i64 grouping; } query_t;
typedef struct { cx_class_t *isa; id title; u64 loc, len; } sect_t;
typedef struct {
    cx_class_t *isa;
    id queue, original;            /* fila atual (embaralhada ou não) e a ordem de origem */
    u64 index;
    i64 state, saved_state, repeat, shuffle;
    double time, rate, started;    /* tempo do item até `started` (cx_now), taxa corrente */
    float volume;
    BOOL prepared, store_queue;
    int gen;
    id av;                         /* AVPlayer do item atual (quando há assetURL) */
} player_t;
typedef struct { cx_class_t *isa; id items; } pq_t;
typedef struct { cx_class_t *isa; id query, coll, start, starts, ends, store, start_id, params, start_params; } qd_t;
typedef struct { cx_class_t *isa; id dict; } pp_t;
typedef struct { cx_class_t *isa; u64 type; id tag, chars, name, ident; BOOL autom; } lo_t;
typedef struct { cx_class_t *isa; id options, def; BOOL empty; } log_t;
typedef struct { cx_class_t *isa; id ident, title, subtitle, artwork; float progress; BOOL streaming, expl, container, playable; } ci_t;
typedef struct { cx_class_t *isa; id artwork_id; void *preview, *video; } aa_t;
typedef struct { i64 value; i32 timescale; u32 flags; i64 epoch; } cmt_t;

#define ENT(o) ((ent_t *)(o))
#define COL(o) ((coll_t *)(o))
#define META(o) ((meta_t *)(o))
#define LIB(o) ((lib_t *)(o))
#define PRED(o) ((pred_t *)(o))
#define QRY(o) ((query_t *)(o))
#define SECT(o) ((sect_t *)(o))
#define PL(o) ((player_t *)(o))
#define PQ(o) ((pq_t *)(o))
#define QD(o) ((qd_t *)(o))
#define PP(o) ((pp_t *)(o))
#define LO(o) ((lo_t *)(o))
#define LOG(o) ((log_t *)(o))
#define CI(o) ((ci_t *)(o))
#define AA(o) ((aa_t *)(o))

static id cls(const char *n) { return (id)cx_class_named(n); }
static void setobj(id *s, id v) { if (*s == v) return; if (v) objc_retain(v); if (*s) objc_release(*s); *s = v; }
static void setcopy(id *s, id v) { id c = v ? MSG0(id, v, "copy") : 0; setobj(s, c); if (c) objc_release(c); }
static u64 cnt(id a) { return a ? MSG0(u64, a, "count") : 0; }
static id at(id a, u64 i) { return MSG(id, a, "objectAtIndex:", i); }
static id new_marr(void) { return MSG0(id, MSG0(id, cls("NSMutableArray"), "alloc"), "init"); }
static id new_mdict(void) { return MSG0(id, MSG0(id, cls("NSMutableDictionary"), "alloc"), "init"); }
static id mp_error(i64 code) { return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", MPErrorDomain, code, (id)0); }
static BOOL same(id a, id b) { return a == b || (a && b && MSG(BOOL, a, "isEqual:", b)); }
static void super_dealloc(id s, SEL c) { IMP d = class_getMethodImplementation(cx_class_named("NSObject"), c); if (d) ((void (*)(id, SEL))d)(s, c); }
static id empty_arr(void) { return MSG0(id, cls("NSArray"), "array"); }

/* ================================================================ MPMediaEntity */
static id ent_props(id s) { if (!ENT(s)->props) ENT(s)->props = new_mdict(); return ENT(s)->props; }
static id ent_value(id s, SEL c, id key) { (void)c; return key && ENT(s)->props ? MSG(id, ENT(s)->props, "objectForKey:", key) : 0; }
static void ent_put(id s, id key, id v) {
    if (!key) return;
    if (v) MSG(void, ent_props(s), "setObject:forKey:", v, key);
    else MSG(void, ent_props(s), "removeObjectForKey:", key);
}
static u64 ent_u64(id s, id key) { id v = ent_value(s, 0, key); return v ? MSG0(u64, v, "unsignedLongLongValue") : 0; }
static u64 ent_pid(id s, SEL c) { (void)c; u64 v = ent_u64(s, MPMediaEntityPropertyPersistentID); return v ? v : ent_u64(s, MPMediaItemPropertyPersistentID); }
static void ent_enumerate(id s, SEL c, id props, void *blk) {
    (void)c;
    if (!props || !blk) return;
    id all = MSG0(id, props, "allObjects");
    BOOL stop = NO;
    for (u64 i = 0, n = cnt(all); i < n && !stop; i++) {
        id k = at(all, i), v = ent_value(s, 0, k);
        if (v) ((void (*)(void *, id, id, BOOL *))BLK_FN(blk))(blk, k, v, &stop);
    }
}
static BOOL ent_can_filter(id k, SEL c, id prop) {
    (void)k; (void)c;
    const id f[] = {MPMediaEntityPropertyPersistentID, MPMediaItemPropertyPersistentID, MPMediaItemPropertyMediaType, MPMediaItemPropertyTitle,
        MPMediaItemPropertyAlbumPersistentID, MPMediaItemPropertyArtist, MPMediaItemPropertyArtistPersistentID, MPMediaItemPropertyAlbumArtist,
        MPMediaItemPropertyAlbumArtistPersistentID, MPMediaItemPropertyGenre, MPMediaItemPropertyGenrePersistentID, MPMediaItemPropertyComposer,
        MPMediaItemPropertyComposerPersistentID, MPMediaItemPropertyIsCompilation, MPMediaItemPropertyIsCloudItem,
        MPMediaItemPropertyHasProtectedAsset, MPMediaItemPropertyPodcastTitle, MPMediaItemPropertyPodcastPersistentID,
        MPMediaItemPropertyPlayCount, MPMediaPlaylistPropertyPersistentID, MPMediaPlaylistPropertyCloudGlobalID,
        MPMediaPlaylistPropertyName, MPMediaPlaylistPropertyPlaylistAttributes};
    for (u32 i = 0; i < sizeof f / sizeof f[0]; i++) if (same(f[i], prop)) return YES;
    return NO;
}
static BOOL yes_c(id k, SEL c) { (void)k; (void)c; return YES; }
static void ent_encode(id s, SEL c, id coder) { (void)c; MSG(void, coder, "encodeObject:forKey:", ENT(s)->props, cx_str("MPMediaEntityProperties")); }
static id ent_init_coder(id s, SEL c, id coder) {
    (void)c;
    id d = MSG(id, coder, "decodeObjectForKey:", cx_str("MPMediaEntityProperties"));
    if (d) { id m = MSG0(id, d, "mutableCopy"); setobj(&ENT(s)->props, m); objc_release(m); }
    return s;
}
static void ent_dealloc(id s, SEL c) { setobj(&ENT(s)->props, 0); super_dealloc(s, c); }

/* getters de MPMediaItem: seletor -> chave e tipo */
enum { T_OBJ, T_U64, T_DBL, T_BOOL, T_INT };
typedef struct { const char *sel; const id *key; int type; } prop_map_t;
static const prop_map_t k_item_props[] = {
    {"mediaType", &MPMediaItemPropertyMediaType, T_U64}, {"title", &MPMediaItemPropertyTitle, T_OBJ},
    {"albumTitle", &MPMediaItemPropertyAlbumTitle, T_OBJ}, {"albumPersistentID", &MPMediaItemPropertyAlbumPersistentID, T_U64},
    {"artist", &MPMediaItemPropertyArtist, T_OBJ}, {"artistPersistentID", &MPMediaItemPropertyArtistPersistentID, T_U64},
    {"albumArtist", &MPMediaItemPropertyAlbumArtist, T_OBJ}, {"albumArtistPersistentID", &MPMediaItemPropertyAlbumArtistPersistentID, T_U64},
    {"genre", &MPMediaItemPropertyGenre, T_OBJ}, {"genrePersistentID", &MPMediaItemPropertyGenrePersistentID, T_U64},
    {"composer", &MPMediaItemPropertyComposer, T_OBJ}, {"composerPersistentID", &MPMediaItemPropertyComposerPersistentID, T_U64},
    {"playbackDuration", &MPMediaItemPropertyPlaybackDuration, T_DBL}, {"albumTrackNumber", &MPMediaItemPropertyAlbumTrackNumber, T_U64},
    {"albumTrackCount", &MPMediaItemPropertyAlbumTrackCount, T_U64}, {"discNumber", &MPMediaItemPropertyDiscNumber, T_U64},
    {"discCount", &MPMediaItemPropertyDiscCount, T_U64}, {"artwork", &MPMediaItemPropertyArtwork, T_OBJ},
    {"isExplicitItem", &MPMediaItemPropertyIsExplicit, T_BOOL}, {"lyrics", &MPMediaItemPropertyLyrics, T_OBJ},
    {"isCompilation", &MPMediaItemPropertyIsCompilation, T_BOOL}, {"releaseDate", &MPMediaItemPropertyReleaseDate, T_OBJ},
    {"beatsPerMinute", &MPMediaItemPropertyBeatsPerMinute, T_U64}, {"comments", &MPMediaItemPropertyComments, T_OBJ},
    {"assetURL", &MPMediaItemPropertyAssetURL, T_OBJ}, {"isCloudItem", &MPMediaItemPropertyIsCloudItem, T_BOOL},
    {"hasProtectedAsset", &MPMediaItemPropertyHasProtectedAsset, T_BOOL}, {"podcastTitle", &MPMediaItemPropertyPodcastTitle, T_OBJ},
    {"podcastPersistentID", &MPMediaItemPropertyPodcastPersistentID, T_U64}, {"playCount", &MPMediaItemPropertyPlayCount, T_U64},
    {"skipCount", &MPMediaItemPropertySkipCount, T_U64}, {"rating", &MPMediaItemPropertyRating, T_U64},
    {"lastPlayedDate", &MPMediaItemPropertyLastPlayedDate, T_OBJ}, {"userGrouping", &MPMediaItemPropertyUserGrouping, T_OBJ},
    {"bookmarkTime", &MPMediaItemPropertyBookmarkTime, T_DBL}, {"dateAdded", &MPMediaItemPropertyDateAdded, T_OBJ},
    {"playbackStoreID", &MPMediaItemPropertyPlaybackStoreID, T_OBJ}, {"isPreorder", &MPMediaItemPropertyIsPreorder, T_BOOL},
};
#define N_ITEM_PROPS (sizeof k_item_props / sizeof k_item_props[0])
static id key_for_sel(SEL c) { for (u32 i = 0; i < N_ITEM_PROPS; i++) if (!strcmp(k_item_props[i].sel, c)) return *k_item_props[i].key; return 0; }
static id item_get_obj(id s, SEL c) { return ent_value(s, 0, key_for_sel(c)); }
static u64 item_get_u64(id s, SEL c) { id v = ent_value(s, 0, key_for_sel(c)); return v ? MSG0(u64, v, "unsignedLongLongValue") : 0; }
static double item_get_dbl(id s, SEL c) { id v = ent_value(s, 0, key_for_sel(c)); return v ? MSG0(double, v, "doubleValue") : 0; }
static BOOL item_get_bool(id s, SEL c) { id v = ent_value(s, 0, key_for_sel(c)); return v ? MSG0(BOOL, v, "boolValue") : NO; }

static id grouping_pid_prop(i64 g) {
    switch (g) {
    case G_ALBUM: return MPMediaItemPropertyAlbumPersistentID;
    case G_ARTIST: return MPMediaItemPropertyArtistPersistentID;
    case G_ALBUM_ARTIST: return MPMediaItemPropertyAlbumArtistPersistentID;
    case G_COMPOSER: return MPMediaItemPropertyComposerPersistentID;
    case G_GENRE: return MPMediaItemPropertyGenrePersistentID;
    case G_PLAYLIST: return MPMediaPlaylistPropertyPersistentID;
    case G_PODCAST: return MPMediaItemPropertyPodcastPersistentID;
    default: return MPMediaItemPropertyPersistentID;
    }
}
static id grouping_title_prop(i64 g) {
    switch (g) {
    case G_ALBUM: return MPMediaItemPropertyAlbumTitle;
    case G_ARTIST: return MPMediaItemPropertyArtist;
    case G_ALBUM_ARTIST: return MPMediaItemPropertyAlbumArtist;
    case G_COMPOSER: return MPMediaItemPropertyComposer;
    case G_GENRE: return MPMediaItemPropertyGenre;
    case G_PLAYLIST: return MPMediaPlaylistPropertyName;
    case G_PODCAST: return MPMediaItemPropertyPodcastTitle;
    default: return MPMediaItemPropertyTitle;
    }
}
static id item_pid_prop_for_grouping(id k, SEL c, i64 g) { (void)k; (void)c; return grouping_pid_prop(g); }
static id item_title_prop_for_grouping(id k, SEL c, i64 g) { (void)k; (void)c; return grouping_title_prop(g); }

/* ================================================================ MPMediaItemCollection / MPMediaPlaylist */
static id coll_init_items(id s, SEL c, id items) { (void)c; id m = items ? MSG0(id, items, "mutableCopy") : new_marr(); setobj(&COL(s)->items, m); objc_release(m); return s; }
static id coll_with_items(id k, SEL c, id items) { return objc_autorelease(coll_init_items(MSG0(id, k, "alloc"), c, items)); }
static id coll_items(id s, SEL c) { (void)c; return COL(s)->items ? COL(s)->items : empty_arr(); }
static id coll_rep(id s, SEL c) { (void)c; return cnt(COL(s)->items) ? at(COL(s)->items, 0) : 0; }
static u64 coll_count(id s, SEL c) { (void)c; return cnt(COL(s)->items); }
static u64 coll_types(id s, SEL c) {
    (void)c;
    u64 t = 0;
    for (u64 i = 0, n = cnt(COL(s)->items); i < n; i++) t |= ent_u64(at(COL(s)->items, i), MPMediaItemPropertyMediaType);
    return t;
}
static void coll_dealloc(id s, SEL c) { setobj(&COL(s)->items, 0); ent_dealloc(s, c); }
static u64 pl_pid(id s, SEL c) { (void)c; return ent_u64(s, MPMediaPlaylistPropertyPersistentID); }
static id pl_cloud(id s, SEL c) { (void)c; return ent_value(s, 0, MPMediaPlaylistPropertyCloudGlobalID); }
static id pl_name(id s, SEL c) { (void)c; return ent_value(s, 0, MPMediaPlaylistPropertyName); }
static u64 pl_attrs(id s, SEL c) { (void)c; return ent_u64(s, MPMediaPlaylistPropertyPlaylistAttributes); }
static id pl_seeds(id s, SEL c) { (void)c; return ent_value(s, 0, MPMediaPlaylistPropertySeedItems); }
static id pl_desc(id s, SEL c) { (void)c; return ent_value(s, 0, MPMediaPlaylistPropertyDescriptionText); }
static id pl_author(id s, SEL c) { (void)c; return ent_value(s, 0, MPMediaPlaylistPropertyAuthorDisplayName); }
static id g_library;
static void lib_touch(void);
/* o mOS não tem catálogo de loja: o produto não pode ser resolvido */
static void pl_add_product(id s, SEL c, id product, void *blk) { (void)s; (void)c; (void)product; if (blk) ((void (*)(void *, id))BLK_FN(blk))(blk, mp_error(MPErrorCloudServiceCapabilityMissing)); }
static void pl_add_items(id s, SEL c, id items, void *blk) {
    (void)c;
    if (!COL(s)->items) COL(s)->items = new_marr();
    if (items) MSG(void, COL(s)->items, "addObjectsFromArray:", items);
    lib_touch();
    if (blk) ((void (*)(void *, id))BLK_FN(blk))(blk, (id)0);
}

/* ================================================================ MPMediaPlaylistCreationMetadata */
static id meta_init(id s, SEL c, id name) { (void)c; setcopy(&META(s)->name, name); return s; }
static id meta_name(id s, SEL c) { (void)c; return META(s)->name; }
/* null_resettable: sem valor, o autor é o nome do processo */
static id meta_author(id s, SEL c) { (void)c; return META(s)->author ? META(s)->author : MSG0(id, MSG0(id, cls("NSProcessInfo"), "processInfo"), "processName"); }
static void meta_set_author(id s, SEL c, id v) { (void)c; setcopy(&META(s)->author, v); }
static id meta_desc(id s, SEL c) { (void)c; return META(s)->desc; }
static void meta_set_desc(id s, SEL c, id v) { (void)c; setcopy(&META(s)->desc, v); }
static void meta_dealloc(id s, SEL c) { setobj(&META(s)->name, 0); setobj(&META(s)->author, 0); setobj(&META(s)->desc, 0); super_dealloc(s, c); }

/* ================================================================ MPMediaLibrary */
static i64 g_auth;   /* MPMediaLibraryAuthorizationStatus */
static id lib_default(id k, SEL c) {
    (void)k; (void)c;
    if (!g_library) {
        g_library = cx_alloc_instance(&MPMediaLibrary_c);
        LIB(g_library)->items = new_marr();
        LIB(g_library)->playlists = new_marr();
        LIB(g_library)->modified = objc_retain(MSG0(id, cls("NSDate"), "date"));
    }
    return g_library;
}
static void lib_touch(void) {
    id l = lib_default(0, 0);
    setobj(&LIB(l)->modified, MSG0(id, cls("NSDate"), "date"));
    if (LIB(l)->gen > 0) cx_post(cx_note(MPMediaLibraryDidChangeNotification, l, 0));
}
static id lib_modified(id s, SEL c) { (void)c; return LIB(s)->modified; }
static void lib_begin(id s, SEL c) { (void)c; LIB(s)->gen++; }
static void lib_end(id s, SEL c) { (void)c; if (LIB(s)->gen > 0) LIB(s)->gen--; }
static i64 lib_auth(id k, SEL c) { (void)k; (void)c; return g_auth; }
static void lib_request_auth(id k, SEL c, void *blk) {
    (void)k; (void)c;
    if (!g_auth) g_auth = 3;   /* Authorized: a biblioteca é a local do mOS, sem dados de serviço */
    if (blk) ((void (*)(void *, i64))BLK_FN(blk))(blk, g_auth);
}
static void lib_add_product(id s, SEL c, id product, void *blk) {
    (void)s; (void)c; (void)product;
    if (blk) ((void (*)(void *, id, id))BLK_FN(blk))(blk, empty_arr(), mp_error(MPErrorCloudServiceCapabilityMissing));
}
static u64 new_pid(void) { return ((u64)arc4random() << 32 | arc4random()) | 1; }
static id uuid_key(void) { return cx_str("MPMediaPlaylistUUID"); }
static void lib_get_playlist(id s, SEL c, id uuid, id meta, void *blk) {
    (void)c;
    id found = 0;
    for (u64 i = 0, n = cnt(LIB(s)->playlists); i < n && !found; i++) {
        id p = at(LIB(s)->playlists, i);
        if (same(ent_value(p, 0, uuid_key()), uuid)) found = p;
    }
    id err = 0;
    if (!found && meta && uuid) {
        found = cx_alloc_instance(&MPMediaPlaylist_c);
        COL(found)->items = new_marr();
        ent_put(found, uuid_key(), uuid);
        ent_put(found, MPMediaPlaylistPropertyPersistentID, cx_num_i((i64)new_pid()));
        ent_put(found, MPMediaPlaylistPropertyName, META(meta)->name);
        ent_put(found, MPMediaPlaylistPropertyAuthorDisplayName, meta_author(meta, 0));
        ent_put(found, MPMediaPlaylistPropertyDescriptionText, META(meta)->desc);
        ent_put(found, MPMediaPlaylistPropertyPlaylistAttributes, cx_num_i(1));   /* OnTheGo: criada no aparelho */
        MSG(void, LIB(s)->playlists, "addObject:", found);
        objc_release(found);
        lib_touch();
    } else if (!found) err = mp_error(MPErrorNotFound);
    if (blk) ((void (*)(void *, id, id))BLK_FN(blk))(blk, found, err);
}
static void lib_encode(id s, SEL c, id coder) { (void)s; (void)c; (void)coder; }
static id lib_init_coder(id s, SEL c, id coder) { (void)c; (void)coder; objc_release(s); return objc_retain(lib_default(0, 0)); }

/* porta interna: quem indexa mídia no mOS publica um item (dicionário de MPMediaItemProperty*) */
id cx_mp_library_add_item(id props) {
    id l = lib_default(0, 0);
    id it = cx_alloc_instance(&MPMediaItem_c);
    ENT(it)->props = props ? MSG0(id, props, "mutableCopy") : new_mdict();
    if (!ent_u64(it, MPMediaItemPropertyPersistentID)) ent_put(it, MPMediaItemPropertyPersistentID, cx_num_i((i64)new_pid()));
    if (!ent_value(it, 0, MPMediaItemPropertyDateAdded)) ent_put(it, MPMediaItemPropertyDateAdded, MSG0(id, cls("NSDate"), "date"));
    MSG(void, LIB(l)->items, "addObject:", it);
    objc_release(it);
    lib_touch();
    return it;
}

/* ================================================================ predicados */
static id pred_make(id k, SEL c, id value, id prop, i64 cmp) {
    (void)c;
    id p = cx_alloc_instance((cx_class_t *)k);
    setcopy(&PRED(p)->prop, prop);
    setcopy(&PRED(p)->value, value);
    PRED(p)->cmp = cmp;
    return objc_autorelease(p);
}
static id pred_eq(id k, SEL c, id value, id prop) { return pred_make(k, c, value, prop, 0); }
static id pred_prop(id s, SEL c) { (void)c; return PRED(s)->prop; }
static id pred_value(id s, SEL c) { (void)c; return PRED(s)->value; }
static i64 pred_cmp(id s, SEL c) { (void)c; return PRED(s)->cmp; }
static BOOL pred_isequal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), &MPMediaPropertyPredicate_c)) return NO;
    return same(PRED(s)->prop, PRED(o)->prop) && same(PRED(s)->value, PRED(o)->value) && PRED(s)->cmp == PRED(o)->cmp;
}
static u64 pred_hash(id s, SEL c) { (void)c; return (PRED(s)->prop ? MSG0(u64, PRED(s)->prop, "hash") : 0) ^ (u64)PRED(s)->cmp; }
static void pred_dealloc(id s, SEL c) { setobj(&PRED(s)->prop, 0); setobj(&PRED(s)->value, 0); super_dealloc(s, c); }
static void pred_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", PRED(s)->prop, cx_str("property"));
    MSG(void, coder, "encodeObject:forKey:", PRED(s)->value, cx_str("value"));
    MSG(void, coder, "encodeInteger:forKey:", PRED(s)->cmp, cx_str("comparisonType"));
}
static id pred_init_coder(id s, SEL c, id coder) {
    (void)c;
    setobj(&PRED(s)->prop, MSG(id, coder, "decodeObjectForKey:", cx_str("property")));
    setobj(&PRED(s)->value, MSG(id, coder, "decodeObjectForKey:", cx_str("value")));
    PRED(s)->cmp = MSG(i64, coder, "decodeIntegerForKey:", cx_str("comparisonType"));
    return s;
}
static int lower(int ch) { return ch >= 'A' && ch <= 'Z' ? ch + 32 : ch; }
/* Contains sem distinção de maiúsculas (ASCII; os outros bytes de UTF-8 comparam exatos) */
static BOOL str_contains(id hay, id needle) {
    const char *h = MSG0(const char *, hay, "UTF8String"), *n = MSG0(const char *, needle, "UTF8String");
    if (!h || !n) return NO;
    if (!*n) return YES;
    for (; *h; h++) {
        const char *a = h, *b = n;
        while (*a && *b && lower((u8)*a) == lower((u8)*b)) { a++; b++; }
        if (!*b) return YES;
    }
    return NO;
}
static BOOL pred_match(id p, id ent) {
    if (!cx_is_subclass(object_getClass(p), &MPMediaPropertyPredicate_c)) return YES;
    id v = ent_value(ent, 0, PRED(p)->prop), want = PRED(p)->value;
    if (same(PRED(p)->prop, MPMediaItemPropertyMediaType) && want) {
        u64 m = MSG0(u64, want, "unsignedLongLongValue");
        return (v ? MSG0(u64, v, "unsignedLongLongValue") : 0) & m ? YES : NO;
    }
    if (PRED(p)->cmp == 1 && v && want && cx_is_str(v) && cx_is_str(want)) return str_contains(v, want);
    if (!want) return v == 0;
    return same(v, want);
}

/* ================================================================ MPMediaQuery */
static id query_init_preds(id s, SEL c, id preds) {
    (void)c;
    id m = MSG0(id, MSG0(id, cls("NSMutableSet"), "alloc"), "init");
    if (preds) MSG(void, m, "unionSet:", preds);
    setobj(&QRY(s)->preds, m); objc_release(m);
    return s;
}
static id query_init(id s, SEL c) { return query_init_preds(s, c, 0); }
static id query_preds(id s, SEL c) { (void)c; return cnt(QRY(s)->preds) ? QRY(s)->preds : 0; }
static void query_set_preds(id s, SEL c, id v) { query_init_preds(s, c, v); }
static void query_add(id s, SEL c, id p) { (void)c; if (p) MSG(void, QRY(s)->preds, "addObject:", p); }
static void query_remove(id s, SEL c, id p) { (void)c; if (p) MSG(void, QRY(s)->preds, "removeObject:", p); }
static i64 query_grouping(id s, SEL c) { (void)c; return QRY(s)->grouping; }
static void query_set_grouping(id s, SEL c, i64 g) { (void)c; QRY(s)->grouping = g; }
static BOOL query_match(id s, id ent) {
    id all = MSG0(id, QRY(s)->preds, "allObjects");
    for (u64 i = 0, n = cnt(all); i < n; i++) if (!pred_match(at(all, i), ent)) return NO;
    return YES;
}
static id query_items(id s, SEL c) {
    (void)c;
    id lib = lib_default(0, 0), out = MSG0(id, cls("NSMutableArray"), "array");
    for (u64 i = 0, n = cnt(LIB(lib)->items); i < n; i++) { id it = at(LIB(lib)->items, i); if (query_match(s, it)) MSG(void, out, "addObject:", it); }
    return out;
}
static id query_collections(id s, SEL c) {
    id out = MSG0(id, cls("NSMutableArray"), "array");
    if (QRY(s)->grouping == G_PLAYLIST) {
        id lib = lib_default(0, 0);
        for (u64 i = 0, n = cnt(LIB(lib)->playlists); i < n; i++) { id p = at(LIB(lib)->playlists, i); if (query_match(s, p)) MSG(void, out, "addObject:", p); }
        return out;
    }
    id items = query_items(s, c), key = grouping_pid_prop(QRY(s)->grouping);
    id keys = MSG0(id, cls("NSMutableArray"), "array"), groups = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    for (u64 i = 0, n = cnt(items); i < n; i++) {
        id it = at(items, i), k = ent_value(it, 0, key);
        if (!k) k = cx_num_i(0);
        id g = MSG(id, groups, "objectForKey:", k);
        if (!g) { g = MSG0(id, cls("NSMutableArray"), "array"); MSG(void, groups, "setObject:forKey:", g, k); MSG(void, keys, "addObject:", k); }
        MSG(void, g, "addObject:", it);
    }
    for (u64 i = 0, n = cnt(keys); i < n; i++) {
        id col = coll_with_items((id)&MPMediaItemCollection_c, 0, MSG(id, groups, "objectForKey:", at(keys, i)));
        MSG(void, out, "addObject:", col);
    }
    return out;
}
/* seções pela inicial (A..Z; o resto vai para "#") do título do agrupamento, na ordem da lista */
static id sections_of(id list, id title_prop, BOOL collections) {
    id out = MSG0(id, cls("NSMutableArray"), "array");
    char cur = 0;
    id sec = 0;
    for (u64 i = 0, n = cnt(list); i < n; i++) {
        id e = at(list, i);
        if (collections && !cx_is_subclass(object_getClass(e), &MPMediaPlaylist_c)) e = coll_rep(e, 0);
        id t = e ? ent_value(e, 0, title_prop) : 0;
        const char *u = t && cx_is_str(t) ? MSG0(const char *, t, "UTF8String") : 0;
        char ch = u && *u ? (char)lower((u8)*u) : '#';
        ch = ch >= 'a' && ch <= 'z' ? (char)(ch - 32) : '#';
        if (!sec || ch != cur) {
            sec = cx_alloc_instance(&MPMediaQuerySection_c);
            char buf[2] = {ch, 0};
            SECT(sec)->title = objc_retain(cx_str(buf));
            SECT(sec)->loc = i;
            MSG(void, out, "addObject:", sec);
            objc_release(sec);
            cur = ch;
        }
        SECT(sec)->len++;
    }
    return out;
}
static id query_item_sections(id s, SEL c) { return sections_of(query_items(s, c), MPMediaItemPropertyTitle, NO); }
static id query_coll_sections(id s, SEL c) { return sections_of(query_collections(s, c), grouping_title_prop(QRY(s)->grouping), YES); }
static id query_copy(id s, SEL c, void *zone) {
    (void)zone;
    id q = query_init_preds(cx_alloc_instance(object_getClass(s)), c, QRY(s)->preds);
    QRY(q)->grouping = QRY(s)->grouping;
    return q;
}
static void query_dealloc(id s, SEL c) { setobj(&QRY(s)->preds, 0); super_dealloc(s, c); }
static void query_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", QRY(s)->preds, cx_str("filterPredicates"));
    MSG(void, coder, "encodeInteger:forKey:", QRY(s)->grouping, cx_str("groupingType"));
}
static id query_init_coder(id s, SEL c, id coder) {
    query_init_preds(s, c, MSG(id, coder, "decodeObjectForKey:", cx_str("filterPredicates")));
    QRY(s)->grouping = MSG(i64, coder, "decodeIntegerForKey:", cx_str("groupingType"));
    return s;
}
static id query_make(id k, i64 grouping, id prop, id value) {
    id q = query_init(cx_alloc_instance((cx_class_t *)k), 0);
    QRY(q)->grouping = grouping;
    if (prop) query_add(q, 0, pred_make((id)&MPMediaPropertyPredicate_c, 0, value, prop, 0));
    return objc_autorelease(q);
}
static id q_albums(id k, SEL c) { (void)c; return query_make(k, G_ALBUM, MPMediaItemPropertyMediaType, cx_num_i(MT_MUSIC)); }
static id q_artists(id k, SEL c) { (void)c; return query_make(k, G_ARTIST, MPMediaItemPropertyMediaType, cx_num_i(MT_MUSIC)); }
static id q_songs(id k, SEL c) { (void)c; return query_make(k, G_TITLE, MPMediaItemPropertyMediaType, cx_num_i(MT_MUSIC)); }
static id q_playlists(id k, SEL c) { (void)c; return query_make(k, G_PLAYLIST, 0, 0); }
static id q_podcasts(id k, SEL c) { (void)c; return query_make(k, G_PODCAST, MPMediaItemPropertyMediaType, cx_num_i(MT_PODCAST)); }
static id q_audiobooks(id k, SEL c) { (void)c; return query_make(k, G_TITLE, MPMediaItemPropertyMediaType, cx_num_i(MT_AUDIOBOOK)); }
static id q_compilations(id k, SEL c) { (void)c; return query_make(k, G_ALBUM, MPMediaItemPropertyIsCompilation, cx_num_i(1)); }
static id q_composers(id k, SEL c) { (void)c; return query_make(k, G_COMPOSER, MPMediaItemPropertyMediaType, cx_num_i(MT_MUSIC)); }
static id q_genres(id k, SEL c) { (void)c; return query_make(k, G_GENRE, MPMediaItemPropertyMediaType, cx_num_i(MT_MUSIC)); }

/* ================================================================ MPMediaQuerySection */
static id sect_title(id s, SEL c) { (void)c; return SECT(s)->title; }
typedef struct { u64 loc, len; } nsrange_t;
static nsrange_t sect_range(id s, SEL c) { (void)c; nsrange_t r = {SECT(s)->loc, SECT(s)->len}; return r; }
static id sect_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }   /* imutável */
static void sect_dealloc(id s, SEL c) { setobj(&SECT(s)->title, 0); super_dealloc(s, c); }
static void sect_encode(id s, SEL c, id coder) {
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", SECT(s)->title, cx_str("title"));
    MSG(void, coder, "encodeInteger:forKey:", (i64)SECT(s)->loc, cx_str("location"));
    MSG(void, coder, "encodeInteger:forKey:", (i64)SECT(s)->len, cx_str("length"));
}
static id sect_init_coder(id s, SEL c, id coder) {
    (void)c;
    setobj(&SECT(s)->title, MSG(id, coder, "decodeObjectForKey:", cx_str("title")));
    SECT(s)->loc = (u64)MSG(i64, coder, "decodeIntegerForKey:", cx_str("location"));
    SECT(s)->len = (u64)MSG(i64, coder, "decodeIntegerForKey:", cx_str("length"));
    return s;
}

/* ================================================================ descritores de fila */
static id qd_init_query(id s, SEL c, id q) { (void)c; setcopy(&QD(s)->query, q); return s; }
static id qd_init_coll(id s, SEL c, id col) { (void)c; setobj(&QD(s)->coll, col); return s; }
static id qd_query(id s, SEL c) { (void)c; return QD(s)->query; }
static id qd_coll(id s, SEL c) { (void)c; return QD(s)->coll; }
static id qd_start(id s, SEL c) { (void)c; return QD(s)->start; }
static void qd_set_start(id s, SEL c, id v) { (void)c; setobj(&QD(s)->start, v); }
static void qd_time(id *dict, id key, double t) { if (!key) return; if (!*dict) *dict = new_mdict(); MSG(void, *dict, "setObject:forKey:", cx_num_d(t), key); }
static id item_key(id item) { return item ? cx_num_i((i64)ent_pid(item, 0)) : 0; }
static void qd_set_start_item(id s, SEL c, double t, id item) { (void)c; qd_time(&QD(s)->starts, item_key(item), t); }
static void qd_set_end_item(id s, SEL c, double t, id item) { (void)c; qd_time(&QD(s)->ends, item_key(item), t); }
static id qd_init_store(id s, SEL c, id ids) { (void)c; setcopy(&QD(s)->store, ids); return s; }
static id qd_store(id s, SEL c) { (void)c; return QD(s)->store; }
static void qd_set_store(id s, SEL c, id v) { (void)c; setcopy(&QD(s)->store, v); }
static id qd_start_id(id s, SEL c) { (void)c; return QD(s)->start_id; }
static void qd_set_start_id(id s, SEL c, id v) { (void)c; setcopy(&QD(s)->start_id, v); }
static void qd_set_start_store(id s, SEL c, double t, id sid) { (void)c; qd_time(&QD(s)->starts, sid, t); }
static void qd_set_end_store(id s, SEL c, double t, id sid) { (void)c; qd_time(&QD(s)->ends, sid, t); }
static id qd_init_params(id s, SEL c, id q) { (void)c; setcopy(&QD(s)->params, q); return s; }
static id qd_params(id s, SEL c) { (void)c; return QD(s)->params; }
static void qd_set_params(id s, SEL c, id v) { (void)c; setcopy(&QD(s)->params, v); }
static id qd_start_params(id s, SEL c) { (void)c; return QD(s)->start_params; }
static void qd_set_start_params(id s, SEL c, id v) { (void)c; setobj(&QD(s)->start_params, v); }
static id pp_key(id p) { return p && PP(p)->dict ? MSG(id, PP(p)->dict, "objectForKey:", cx_str("id")) : 0; }
static void qd_set_start_pp(id s, SEL c, double t, id p) { (void)c; qd_time(&QD(s)->starts, pp_key(p), t); }
static void qd_set_end_pp(id s, SEL c, double t, id p) { (void)c; qd_time(&QD(s)->ends, pp_key(p), t); }
static void qd_dealloc(id s, SEL c) {
    qd_t *d = QD(s);
    setobj(&d->query, 0); setobj(&d->coll, 0); setobj(&d->start, 0); setobj(&d->starts, 0); setobj(&d->ends, 0);
    setobj(&d->store, 0); setobj(&d->start_id, 0); setobj(&d->params, 0); setobj(&d->start_params, 0);
    super_dealloc(s, c);
}
/* itens que um descritor resolve no mOS (só os de mídia local; store e play parameters não têm catálogo) */
static id qd_items(id d, BOOL *store) {
    *store = NO;
    if (!d) return empty_arr();
    if (cx_is_subclass(object_getClass(d), &MPMusicPlayerMediaItemQueueDescriptor_c)) {
        if (QD(d)->coll) return coll_items(QD(d)->coll, 0);
        if (QD(d)->query) return query_items(QD(d)->query, 0);
        return empty_arr();
    }
    *store = YES;
    return empty_arr();
}
static id pp_init_dict(id s, SEL c, id d) {
    (void)c;
    if (!d || !MSG(id, d, "objectForKey:", cx_str("id")) || !MSG(id, d, "objectForKey:", cx_str("kind"))) { objc_release(s); return 0; }
    setcopy(&PP(s)->dict, d);
    return s;
}
static id pp_dict(id s, SEL c) { (void)c; return PP(s)->dict; }
static void pp_dealloc(id s, SEL c) { setobj(&PP(s)->dict, 0); super_dealloc(s, c); }

/* ================================================================ MPMusicPlayerController */
static id g_sys_player, g_app_player, g_queue_player;
static void pl_note(id s, id name) { if (PL(s)->gen > 0) cx_post(cx_note(name, s, 0)); }
static id pl_item(id s) { return PL(s)->index < cnt(PL(s)->queue) ? at(PL(s)->queue, PL(s)->index) : 0; }
static double pl_elapsed(id s) {
    player_t *p = PL(s);
    double t = p->time;
    if (p->state == ST_PLAYING || p->state == ST_SEEK_FWD || p->state == ST_SEEK_BACK) t += (cx_now() - p->started) * p->rate;
    return t < 0 ? 0 : t;
}
static void pl_freeze(id s) { PL(s)->time = pl_elapsed(s); PL(s)->started = cx_now(); }
static void pl_set_state(id s, i64 st) { if (PL(s)->state == st) return; pl_freeze(s); PL(s)->state = st; pl_note(s, MPMusicPlayerControllerPlaybackStateDidChangeNotification); }
static void av_drop(id s) { if (PL(s)->av) { MSG0(void, PL(s)->av, "pause"); setobj(&PL(s)->av, 0); } }
static void av_seek(id av, double t) {
    cmt_t ct = {(i64)(t * 600.0), 600, 1, 0};
    ((void (*)(id, SEL, cmt_t))objc_msgSend)(av, sel_registerName("seekToTime:"), ct);
}
static void av_load(id s) {
    av_drop(s);
    id it = pl_item(s), url = it ? ent_value(it, 0, MPMediaItemPropertyAssetURL) : 0;
    if (!url || !cls("AVPlayer")) return;
    id av = MSG(id, cls("AVPlayer"), "playerWithURL:", url);
    if (!av) return;
    setobj(&PL(s)->av, av);
    ((void (*)(id, SEL, float))objc_msgSend)(av, sel_registerName("setVolume:"), PL(s)->volume);
    if (PL(s)->time > 0) av_seek(av, PL(s)->time);
}
static void pl_changed_item(id s) {
    PL(s)->time = 0; PL(s)->started = cx_now(); PL(s)->prepared = NO;
    BOOL playing = PL(s)->state == ST_PLAYING;
    av_load(s);
    if (playing && PL(s)->av) MSG0(void, PL(s)->av, "play");
    pl_note(s, MPMusicPlayerControllerNowPlayingItemDidChangeNotification);
}
static void shuffle_arr(id a) {
    for (u64 n = cnt(a); n > 1; n--) { u64 j = arc4random() % n; MSG(void, a, "exchangeObjectAtIndex:withObjectAtIndex:", n - 1, j); }
}
/* MPMusicShuffleModeAlbums: embaralha a ordem dos álbuns e mantém as faixas de cada álbum juntas */
static void shuffle_albums(id a) {
    id keys = MSG0(id, cls("NSMutableArray"), "array"), groups = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    for (u64 i = 0, n = cnt(a); i < n; i++) {
        id it = at(a, i), k = ent_value(it, 0, MPMediaItemPropertyAlbumPersistentID);
        if (!k) k = cx_num_i(0);
        id g = MSG(id, groups, "objectForKey:", k);
        if (!g) { g = MSG0(id, cls("NSMutableArray"), "array"); MSG(void, groups, "setObject:forKey:", g, k); MSG(void, keys, "addObject:", k); }
        MSG(void, g, "addObject:", it);
    }
    shuffle_arr(keys);
    MSG0(void, a, "removeAllObjects");
    for (u64 i = 0, n = cnt(keys); i < n; i++) { id g = MSG(id, groups, "objectForKey:", at(keys, i)); MSG(void, a, "addObjectsFromArray:", g); }
}
static void pl_apply_order(id s) {
    player_t *p = PL(s);
    id cur = pl_item(s);
    id q = p->original ? MSG0(id, p->original, "mutableCopy") : new_marr();
    if (p->shuffle == SHUF_SONGS) shuffle_arr(q);
    else if (p->shuffle == SHUF_ALBUMS) shuffle_albums(q);
    setobj(&p->queue, q); objc_release(q);
    p->index = 0;
    if (cur) { u64 i = MSG(u64, q, "indexOfObjectIdenticalTo:", cur); if ((i64)i != NSNotFound) p->index = i; }
}
static void pl_set_items(id s, id items, BOOL store) {
    player_t *p = PL(s);
    id m = items ? MSG0(id, items, "mutableCopy") : new_marr();
    setobj(&p->original, m); objc_release(m);
    p->store_queue = store;
    p->index = 0;
    pl_apply_order(s);
    p->index = 0;
    pl_note(s, MPMusicPlayerControllerQueueDidChangeNotification);
    pl_changed_item(s);
}
static id pl_make(cx_class_t *k) {
    id s = cx_alloc_instance(k);
    PL(s)->queue = new_marr(); PL(s)->original = new_marr();
    PL(s)->rate = 1.0; PL(s)->volume = 1.0f; PL(s)->started = cx_now();
    return s;
}
static id pl_system(id k, SEL c) { (void)k; (void)c; if (!g_sys_player) g_sys_player = pl_make(&MPMusicPlayerController_c); return g_sys_player; }
static id pl_app(id k, SEL c) { (void)k; (void)c; if (!g_app_player) g_app_player = pl_make(&MPMusicPlayerController_c); return g_app_player; }
static id pl_queue_player(id k, SEL c) { (void)k; (void)c; if (!g_queue_player) g_queue_player = pl_make(&MPMusicPlayerApplicationController_c); return g_queue_player; }
static i64 pl_state(id s, SEL c) { (void)c; return PL(s)->state; }
static i64 pl_repeat(id s, SEL c) { (void)c; return PL(s)->repeat; }
static void pl_set_repeat(id s, SEL c, i64 v) { (void)c; PL(s)->repeat = v; }
static i64 pl_shuffle(id s, SEL c) { (void)c; return PL(s)->shuffle; }
static void pl_set_shuffle(id s, SEL c, i64 v) { (void)c; if (PL(s)->shuffle == v) return; PL(s)->shuffle = v; pl_apply_order(s); pl_note(s, MPMusicPlayerControllerQueueDidChangeNotification); }
static float pl_volume(id s, SEL c) { (void)c; return PL(s)->volume; }
static void pl_set_volume(id s, SEL c, float v) {
    (void)c;
    v = v < 0 ? 0 : v > 1 ? 1 : v;
    PL(s)->volume = v;
    if (PL(s)->av) ((void (*)(id, SEL, float))objc_msgSend)(PL(s)->av, sel_registerName("setVolume:"), v);
    pl_note(s, MPMusicPlayerControllerVolumeDidChangeNotification);
}
static id pl_now(id s, SEL c) { (void)c; return pl_item(s); }
static void pl_set_now(id s, SEL c, id item) {
    (void)c;
    if (!item) { av_drop(s); PL(s)->index = cnt(PL(s)->queue); pl_set_state(s, ST_STOPPED); pl_note(s, MPMusicPlayerControllerNowPlayingItemDidChangeNotification); return; }
    u64 i = MSG(u64, PL(s)->queue, "indexOfObject:", item);
    if ((i64)i == NSNotFound) { id one = MSG(id, cls("NSArray"), "arrayWithObject:", item); pl_set_items(s, one, NO); return; }
    PL(s)->index = i;
    pl_changed_item(s);
}
static u64 pl_index(id s, SEL c) { (void)c; return pl_item(s) ? PL(s)->index : (u64)NSNotFound; }
static void pl_queue_query(id s, SEL c, id q) { (void)c; pl_set_items(s, q ? query_items(q, 0) : 0, NO); }
static void pl_queue_coll(id s, SEL c, id col) { (void)c; pl_set_items(s, col ? coll_items(col, 0) : 0, NO); }
static void pl_queue_store(id s, SEL c, id ids) { (void)c; (void)ids; pl_set_items(s, 0, YES); }
static void pl_queue_desc(id s, SEL c, id d) {
    (void)c;
    BOOL store;
    id items = qd_items(d, &store);
    pl_set_items(s, items, store);
    if (d && QD(d)->start) { u64 i = MSG(u64, PL(s)->queue, "indexOfObject:", QD(d)->start); if ((i64)i != NSNotFound) { PL(s)->index = i; pl_changed_item(s); } }
    id it = pl_item(s), k = it ? item_key(it) : 0, t = k && QD(d)->starts ? MSG(id, QD(d)->starts, "objectForKey:", k) : 0;
    if (t) { PL(s)->time = MSG0(double, t, "doubleValue"); if (PL(s)->av) av_seek(PL(s)->av, PL(s)->time); }
}
static void pl_insert(id s, id d, BOOL front) {
    BOOL store;
    id items = qd_items(d, &store);
    if (store) PL(s)->store_queue = YES;
    u64 n = cnt(items);
    if (!n) return;
    BOOL was_empty = pl_item(s) == 0;
    u64 pos = front ? (pl_item(s) ? PL(s)->index + 1 : 0) : cnt(PL(s)->queue);
    for (u64 i = 0; i < n; i++) {
        MSG(void, PL(s)->queue, "insertObject:atIndex:", at(items, i), pos + i);
        MSG(void, PL(s)->original, "addObject:", at(items, i));
    }
    pl_note(s, MPMusicPlayerControllerQueueDidChangeNotification);
    if (was_empty) { PL(s)->index = 0; pl_changed_item(s); }
}
static void pl_prepend(id s, SEL c, id d) { (void)c; pl_insert(s, d, YES); }
static void pl_append(id s, SEL c, id d) { (void)c; pl_insert(s, d, NO); }
static BOOL pl_do_prepare(id s) {
    if (!pl_item(s)) return NO;
    if (!PL(s)->prepared) {
        if (!PL(s)->av) av_load(s);
        PL(s)->prepared = YES;
        pl_note(s, MPMediaPlaybackIsPreparedToPlayDidChangeNotification);
    }
    return YES;
}
static void pl_prepare(id s, SEL c) { (void)c; pl_do_prepare(s); }
static void pl_prepare_done(id s, SEL c, void *blk) {
    (void)c;
    id err = 0;
    if (!pl_do_prepare(s)) err = mp_error(PL(s)->store_queue ? MPErrorCloudServiceCapabilityMissing : MPErrorNotFound);
    if (blk) ((void (*)(void *, id))BLK_FN(blk))(blk, err);
}
static BOOL pl_prepared(id s, SEL c) { (void)c; return PL(s)->prepared; }
/* fim do item: avança respeitando a repetição (chamado ao consultar o tempo, já que o mOS não avisa o fim) */
static void pl_check_end(id s) {
    id it = pl_item(s);
    if (!it || PL(s)->state != ST_PLAYING) return;
    id dv = ent_value(it, 0, MPMediaItemPropertyPlaybackDuration);
    double dur = dv ? MSG0(double, dv, "doubleValue") : 0;
    if (dur <= 0 || pl_elapsed(s) < dur) return;
    if (PL(s)->repeat == REP_ONE) { PL(s)->time = 0; PL(s)->started = cx_now(); if (PL(s)->av) av_seek(PL(s)->av, 0); return; }
    if (PL(s)->index + 1 < cnt(PL(s)->queue)) { PL(s)->index++; pl_changed_item(s); return; }
    if (PL(s)->repeat == REP_ALL && cnt(PL(s)->queue)) { PL(s)->index = 0; pl_changed_item(s); return; }
    av_drop(s); PL(s)->time = 0; pl_set_state(s, ST_STOPPED);
}
static void pl_play(id s, SEL c) {
    (void)c;
    if (!pl_do_prepare(s)) return;
    if (PL(s)->state == ST_SEEK_FWD || PL(s)->state == ST_SEEK_BACK) PL(s)->rate = 1.0;
    pl_set_state(s, ST_PLAYING);
    if (PL(s)->av) { MSG0(void, PL(s)->av, "play"); ((void (*)(id, SEL, float))objc_msgSend)(PL(s)->av, sel_registerName("setRate:"), (float)PL(s)->rate); }
}
static void pl_pause(id s, SEL c) { (void)c; if (PL(s)->av) MSG0(void, PL(s)->av, "pause"); if (pl_item(s)) pl_set_state(s, ST_PAUSED); }
static void pl_stop(id s, SEL c) {
    (void)c;
    if (PL(s)->av) { MSG0(void, PL(s)->av, "pause"); av_seek(PL(s)->av, 0); }
    pl_set_state(s, ST_STOPPED);
    PL(s)->time = 0;
}
static double pl_time(id s, SEL c) { (void)c; pl_check_end(s); return pl_elapsed(s); }
static void pl_set_time(id s, SEL c, double t) { (void)c; PL(s)->time = t < 0 ? 0 : t; PL(s)->started = cx_now(); if (PL(s)->av) av_seek(PL(s)->av, PL(s)->time); }
static float pl_rate(id s, SEL c) { (void)c; i64 st = PL(s)->state; return st == ST_PLAYING || st == ST_SEEK_FWD || st == ST_SEEK_BACK ? (float)PL(s)->rate : 0.0f; }
static void pl_set_rate(id s, SEL c, float r) {
    (void)c;
    pl_freeze(s);
    if (r == 0.0f) { pl_pause(s, 0); return; }
    PL(s)->rate = r;
    if (PL(s)->state != ST_PLAYING) pl_play(s, 0);
    else if (PL(s)->av) ((void (*)(id, SEL, float))objc_msgSend)(PL(s)->av, sel_registerName("setRate:"), r);
}
static void pl_seek(id s, double rate, i64 st) {
    if (!pl_item(s)) return;
    pl_freeze(s);
    if (PL(s)->state != ST_SEEK_FWD && PL(s)->state != ST_SEEK_BACK) PL(s)->saved_state = PL(s)->state;
    PL(s)->rate = rate;
    pl_set_state(s, st);
}
static void pl_seek_fwd(id s, SEL c) { (void)c; pl_seek(s, 2.0, ST_SEEK_FWD); }
static void pl_seek_back(id s, SEL c) { (void)c; pl_seek(s, -2.0, ST_SEEK_BACK); }
static void pl_end_seek(id s, SEL c) {
    (void)c;
    if (PL(s)->state != ST_SEEK_FWD && PL(s)->state != ST_SEEK_BACK) return;
    pl_freeze(s);
    PL(s)->rate = 1.0;
    if (PL(s)->av) av_seek(PL(s)->av, PL(s)->time);
    pl_set_state(s, PL(s)->saved_state);
}
static void pl_next(id s, SEL c) {
    (void)c;
    u64 n = cnt(PL(s)->queue);
    if (PL(s)->index + 1 < n) PL(s)->index++;
    else if (PL(s)->repeat == REP_ALL && n) PL(s)->index = 0;
    else { PL(s)->index = n; av_drop(s); pl_set_state(s, ST_STOPPED); pl_note(s, MPMusicPlayerControllerNowPlayingItemDidChangeNotification); return; }
    pl_changed_item(s);
}
static void pl_prev(id s, SEL c) { (void)c; if (PL(s)->index > 0 && PL(s)->index <= cnt(PL(s)->queue)) PL(s)->index--; pl_changed_item(s); }
static void pl_beginning(id s, SEL c) { (void)c; pl_set_time(s, 0, 0); }
static void pl_begin_notes(id s, SEL c) { (void)c; PL(s)->gen++; }
static void pl_end_notes(id s, SEL c) { (void)c; if (PL(s)->gen > 0) PL(s)->gen--; }
static void pl_open_desc(id s, SEL c, id d) { (void)c; pl_queue_desc(s, 0, d); pl_play(s, 0); }

/* MPMusicPlayerApplicationController: transação na fila */
static id pq_make(cx_class_t *k, id items) { id q = cx_alloc_instance(k); PQ(q)->items = items ? MSG0(id, items, "mutableCopy") : new_marr(); return q; }
static id pq_items(id s, SEL c) { (void)c; return MSG0(id, MSG0(id, PQ(s)->items, "copy"), "autorelease"); }
static void pq_insert(id s, SEL c, id d, id after) {
    (void)c;
    BOOL store;
    id items = qd_items(d, &store);
    u64 pos = 0;
    if (after) { u64 i = MSG(u64, PQ(s)->items, "indexOfObject:", after); pos = (i64)i == NSNotFound ? cnt(PQ(s)->items) : i + 1; }
    for (u64 i = 0, n = cnt(items); i < n; i++) MSG(void, PQ(s)->items, "insertObject:atIndex:", at(items, i), pos + i);
}
static void pq_remove(id s, SEL c, id item) { (void)c; if (item) MSG(void, PQ(s)->items, "removeObject:", item); }
static void pq_dealloc(id s, SEL c) { setobj(&PQ(s)->items, 0); super_dealloc(s, c); }
static void pl_transaction(id s, SEL c, void *tx, void *done) {
    (void)c;
    id cur = pl_item(s);
    id mq = pq_make(&MPMusicPlayerControllerMutableQueue_c, PL(s)->queue);
    if (tx) ((void (*)(void *, id))BLK_FN(tx))(tx, mq);
    id items = PQ(mq)->items;
    setobj(&PL(s)->queue, items);
    id orig = MSG0(id, items, "mutableCopy"); setobj(&PL(s)->original, orig); objc_release(orig);
    u64 i = cur ? MSG(u64, items, "indexOfObjectIdenticalTo:", cur) : (u64)NSNotFound;
    pl_note(s, MPMusicPlayerControllerQueueDidChangeNotification);
    if ((i64)i != NSNotFound) PL(s)->index = i;
    else { PL(s)->index = 0; pl_changed_item(s); }
    id q = pq_make(&MPMusicPlayerControllerQueue_c, items);
    if (done) ((void (*)(void *, id, id))BLK_FN(done))(done, q, (id)0);
    objc_release(q);
    objc_release(mq);
}

/* ================================================================ MPNowPlayingInfoLanguageOption(+Group) */
static id lo_init(id s, SEL c, u64 type, id tag, id chars, id name, id ident) {
    (void)c;
    LO(s)->type = type;
    setcopy(&LO(s)->tag, tag); setcopy(&LO(s)->chars, chars); setcopy(&LO(s)->name, name); setcopy(&LO(s)->ident, ident);
    return s;
}
/* só a opção automática que o sistema cria responde YES; a do inicializador público é sempre NO (medido no macOS) */
static BOOL lo_auto_legible(id s, SEL c) { (void)c; return LO(s)->autom && LO(s)->type == 1; }
static BOOL lo_auto_audible(id s, SEL c) { (void)c; return LO(s)->autom && LO(s)->type == 0; }
static u64 lo_type(id s, SEL c) { (void)c; return LO(s)->type; }
static id lo_tag(id s, SEL c) { (void)c; return LO(s)->tag; }
static id lo_chars(id s, SEL c) { (void)c; return LO(s)->chars; }
static id lo_name(id s, SEL c) { (void)c; return LO(s)->name; }
static id lo_ident(id s, SEL c) { (void)c; return LO(s)->ident; }
static void lo_dealloc(id s, SEL c) { setobj(&LO(s)->tag, 0); setobj(&LO(s)->chars, 0); setobj(&LO(s)->name, 0); setobj(&LO(s)->ident, 0); super_dealloc(s, c); }
static id log_init(id s, SEL c, id opts, id def, BOOL empty) { (void)c; setcopy(&LOG(s)->options, opts); setobj(&LOG(s)->def, def); LOG(s)->empty = empty; return s; }
static id log_options(id s, SEL c) { (void)c; return LOG(s)->options ? LOG(s)->options : empty_arr(); }
static id log_default(id s, SEL c) { (void)c; return LOG(s)->def; }
static BOOL log_empty(id s, SEL c) { (void)c; return LOG(s)->empty; }
static void log_dealloc(id s, SEL c) { setobj(&LOG(s)->options, 0); setobj(&LOG(s)->def, 0); super_dealloc(s, c); }

/* ================================================================ MPContentItem */
static id ci_init(id s, SEL c, id ident) { (void)c; setcopy(&CI(s)->ident, ident); return s; }
static id ci_ident(id s, SEL c) { (void)c; return CI(s)->ident; }
static id ci_title(id s, SEL c) { (void)c; return CI(s)->title; }
static void ci_set_title(id s, SEL c, id v) { (void)c; setcopy(&CI(s)->title, v); }
static id ci_subtitle(id s, SEL c) { (void)c; return CI(s)->subtitle; }
static void ci_set_subtitle(id s, SEL c, id v) { (void)c; setcopy(&CI(s)->subtitle, v); }
static id ci_artwork(id s, SEL c) { (void)c; return CI(s)->artwork; }
static void ci_set_artwork(id s, SEL c, id v) { (void)c; setobj(&CI(s)->artwork, v); }
static float ci_progress(id s, SEL c) { (void)c; return CI(s)->progress; }
static void ci_set_progress(id s, SEL c, float v) { (void)c; CI(s)->progress = v < 0 ? 0 : v > 1 ? 1 : v; }
#define CI_BOOL(f) static BOOL ci_##f(id s, SEL c) { (void)c; return CI(s)->f; } static void ci_set_##f(id s, SEL c, BOOL v) { (void)c; CI(s)->f = v; }
CI_BOOL(streaming) CI_BOOL(expl) CI_BOOL(container) CI_BOOL(playable)
static void ci_dealloc(id s, SEL c) { setobj(&CI(s)->ident, 0); setobj(&CI(s)->title, 0); setobj(&CI(s)->subtitle, 0); setobj(&CI(s)->artwork, 0); super_dealloc(s, c); }

/* ================================================================ MPMediaItemAnimatedArtwork */
static id aa_init(id s, SEL c, id aid, void *preview, void *video) {
    (void)c;
    setcopy(&AA(s)->artwork_id, aid);
    AA(s)->preview = preview ? _Block_copy(preview) : 0;
    AA(s)->video = video ? _Block_copy(video) : 0;
    return s;
}
static id aa_id(id s, SEL c) { (void)c; return AA(s)->artwork_id; }
static void aa_dealloc(id s, SEL c) {
    if (AA(s)->preview) _Block_release(AA(s)->preview);
    if (AA(s)->video) _Block_release(AA(s)->video);
    setobj(&AA(s)->artwork_id, 0);
    super_dealloc(s, c);
}
/* quem mostra a arte (a área de trabalho) pede a prévia e o vídeo com o tamanho em pixels */
typedef struct { double w, h; } mpsz_t;
void cx_mp_animated_artwork_request(id art, mpsz_t size, void *preview_done, void *video_done) {
    if (!art) return;
    if (AA(art)->preview && preview_done) ((void (*)(void *, mpsz_t, void *))BLK_FN(AA(art)->preview))(AA(art)->preview, size, preview_done);
    if (AA(art)->video && video_done) ((void (*)(void *, mpsz_t, void *))BLK_FN(AA(art)->video))(AA(art)->video, size, video_done);
}

/* ================================================================ registro */
void cx_mp_library_init(void) {
    cx_class_t *ob = cx_class_named("NSObject");
#define DEF(k, sup, sz) if (!cx_class_named(#k)) cx_define_class(&k##_c, &k##_m, #k, sup, (u32)(sz))
#define M(k, s, f) cx_add_method(&k##_c, s, (void *)(f))
#define CM(k, s, f) cx_add_cmethod(&k##_c, s, (void *)(f))
    DEF(MPMediaEntity, ob, sizeof(ent_t) - 8);
    DEF(MPMediaItem, &MPMediaEntity_c, 0);
    DEF(MPMediaItemCollection, &MPMediaEntity_c, sizeof(coll_t) - sizeof(ent_t));
    DEF(MPMediaPlaylist, &MPMediaItemCollection_c, 0);
    DEF(MPMediaPlaylistCreationMetadata, ob, sizeof(meta_t) - 8);
    DEF(MPMediaLibrary, ob, sizeof(lib_t) - 8);
    DEF(MPMediaPredicate, ob, sizeof(pred_t) - 8);
    DEF(MPMediaPropertyPredicate, &MPMediaPredicate_c, 0);
    DEF(MPMediaQuery, ob, sizeof(query_t) - 8);
    DEF(MPMediaQuerySection, ob, sizeof(sect_t) - 8);
    DEF(MPMusicPlayerController, ob, sizeof(player_t) - 8);
    DEF(MPMusicPlayerApplicationController, &MPMusicPlayerController_c, 0);
    DEF(MPMusicPlayerControllerQueue, ob, sizeof(pq_t) - 8);
    DEF(MPMusicPlayerControllerMutableQueue, &MPMusicPlayerControllerQueue_c, 0);
    DEF(MPMusicPlayerQueueDescriptor, ob, sizeof(qd_t) - 8);
    DEF(MPMusicPlayerMediaItemQueueDescriptor, &MPMusicPlayerQueueDescriptor_c, 0);
    DEF(MPMusicPlayerStoreQueueDescriptor, &MPMusicPlayerQueueDescriptor_c, 0);
    DEF(MPMusicPlayerPlayParametersQueueDescriptor, &MPMusicPlayerQueueDescriptor_c, 0);
    DEF(MPMusicPlayerPlayParameters, ob, sizeof(pp_t) - 8);
    DEF(MPNowPlayingInfoLanguageOption, ob, sizeof(lo_t) - 8);
    DEF(MPNowPlayingInfoLanguageOptionGroup, ob, sizeof(log_t) - 8);
    DEF(MPContentItem, ob, sizeof(ci_t) - 8);
    DEF(MPMediaItemAnimatedArtwork, ob, sizeof(aa_t) - 8);

    CM(MPMediaEntity, "canFilterByProperty:", ent_can_filter); CM(MPMediaEntity, "supportsSecureCoding", yes_c);
    M(MPMediaEntity, "valueForProperty:", ent_value); M(MPMediaEntity, "objectForKeyedSubscript:", ent_value);
    M(MPMediaEntity, "enumerateValuesForProperties:usingBlock:", ent_enumerate); M(MPMediaEntity, "persistentID", ent_pid);
    M(MPMediaEntity, "encodeWithCoder:", ent_encode); M(MPMediaEntity, "initWithCoder:", ent_init_coder); M(MPMediaEntity, "dealloc", ent_dealloc);
    for (u32 i = 0; i < N_ITEM_PROPS; i++) {
        void *f = k_item_props[i].type == T_OBJ ? (void *)item_get_obj : k_item_props[i].type == T_DBL ? (void *)item_get_dbl
                : k_item_props[i].type == T_BOOL ? (void *)item_get_bool : (void *)item_get_u64;
        cx_add_method(&MPMediaItem_c, k_item_props[i].sel, f);
    }
    M(MPMediaItem, "isExplicit", item_get_bool);   /* nome antigo do getter de isExplicitItem */
    CM(MPMediaItem, "persistentIDPropertyForGroupingType:", item_pid_prop_for_grouping);
    CM(MPMediaItem, "titlePropertyForGroupingType:", item_title_prop_for_grouping);
    CM(MPMediaItemCollection, "collectionWithItems:", coll_with_items);
    M(MPMediaItemCollection, "initWithItems:", coll_init_items); M(MPMediaItemCollection, "items", coll_items);
    M(MPMediaItemCollection, "representativeItem", coll_rep); M(MPMediaItemCollection, "count", coll_count);
    M(MPMediaItemCollection, "mediaTypes", coll_types); M(MPMediaItemCollection, "dealloc", coll_dealloc);
    M(MPMediaPlaylist, "persistentID", pl_pid); M(MPMediaPlaylist, "cloudGlobalID", pl_cloud); M(MPMediaPlaylist, "name", pl_name);
    M(MPMediaPlaylist, "playlistAttributes", pl_attrs); M(MPMediaPlaylist, "seedItems", pl_seeds);
    M(MPMediaPlaylist, "descriptionText", pl_desc); M(MPMediaPlaylist, "authorDisplayName", pl_author);
    M(MPMediaPlaylist, "addItemWithProductID:completionHandler:", pl_add_product); M(MPMediaPlaylist, "addMediaItems:completionHandler:", pl_add_items);
    M(MPMediaPlaylistCreationMetadata, "initWithName:", meta_init); M(MPMediaPlaylistCreationMetadata, "name", meta_name);
    M(MPMediaPlaylistCreationMetadata, "authorDisplayName", meta_author); M(MPMediaPlaylistCreationMetadata, "setAuthorDisplayName:", meta_set_author);
    M(MPMediaPlaylistCreationMetadata, "descriptionText", meta_desc); M(MPMediaPlaylistCreationMetadata, "setDescriptionText:", meta_set_desc);
    M(MPMediaPlaylistCreationMetadata, "dealloc", meta_dealloc);

    CM(MPMediaLibrary, "defaultMediaLibrary", lib_default); CM(MPMediaLibrary, "authorizationStatus", lib_auth);
    CM(MPMediaLibrary, "requestAuthorization:", lib_request_auth); CM(MPMediaLibrary, "supportsSecureCoding", yes_c);
    M(MPMediaLibrary, "lastModifiedDate", lib_modified); M(MPMediaLibrary, "beginGeneratingLibraryChangeNotifications", lib_begin);
    M(MPMediaLibrary, "endGeneratingLibraryChangeNotifications", lib_end); M(MPMediaLibrary, "addItemWithProductID:completionHandler:", lib_add_product);
    M(MPMediaLibrary, "getPlaylistWithUUID:creationMetadata:completionHandler:", lib_get_playlist);
    M(MPMediaLibrary, "encodeWithCoder:", lib_encode); M(MPMediaLibrary, "initWithCoder:", lib_init_coder);

    CM(MPMediaPredicate, "supportsSecureCoding", yes_c);
    CM(MPMediaPropertyPredicate, "predicateWithValue:forProperty:", pred_eq);
    CM(MPMediaPropertyPredicate, "predicateWithValue:forProperty:comparisonType:", pred_make);
    M(MPMediaPropertyPredicate, "property", pred_prop); M(MPMediaPropertyPredicate, "value", pred_value);
    M(MPMediaPropertyPredicate, "comparisonType", pred_cmp); M(MPMediaPropertyPredicate, "isEqual:", pred_isequal);
    M(MPMediaPropertyPredicate, "hash", pred_hash); M(MPMediaPropertyPredicate, "dealloc", pred_dealloc);
    M(MPMediaPropertyPredicate, "encodeWithCoder:", pred_encode); M(MPMediaPropertyPredicate, "initWithCoder:", pred_init_coder);

    M(MPMediaQuery, "init", query_init); M(MPMediaQuery, "initWithFilterPredicates:", query_init_preds);
    M(MPMediaQuery, "filterPredicates", query_preds); M(MPMediaQuery, "setFilterPredicates:", query_set_preds);
    M(MPMediaQuery, "addFilterPredicate:", query_add); M(MPMediaQuery, "removeFilterPredicate:", query_remove);
    M(MPMediaQuery, "items", query_items); M(MPMediaQuery, "collections", query_collections);
    M(MPMediaQuery, "groupingType", query_grouping); M(MPMediaQuery, "setGroupingType:", query_set_grouping);
    M(MPMediaQuery, "itemSections", query_item_sections); M(MPMediaQuery, "collectionSections", query_coll_sections);
    M(MPMediaQuery, "copyWithZone:", query_copy); M(MPMediaQuery, "dealloc", query_dealloc);
    M(MPMediaQuery, "encodeWithCoder:", query_encode); M(MPMediaQuery, "initWithCoder:", query_init_coder);
    CM(MPMediaQuery, "supportsSecureCoding", yes_c);
    CM(MPMediaQuery, "albumsQuery", q_albums); CM(MPMediaQuery, "artistsQuery", q_artists); CM(MPMediaQuery, "songsQuery", q_songs);
    CM(MPMediaQuery, "playlistsQuery", q_playlists); CM(MPMediaQuery, "podcastsQuery", q_podcasts);
    CM(MPMediaQuery, "audiobooksQuery", q_audiobooks); CM(MPMediaQuery, "compilationsQuery", q_compilations);
    CM(MPMediaQuery, "composersQuery", q_composers); CM(MPMediaQuery, "genresQuery", q_genres);
    M(MPMediaQuerySection, "title", sect_title); M(MPMediaQuerySection, "range", sect_range);
    M(MPMediaQuerySection, "copyWithZone:", sect_copy); M(MPMediaQuerySection, "dealloc", sect_dealloc);
    M(MPMediaQuerySection, "encodeWithCoder:", sect_encode); M(MPMediaQuerySection, "initWithCoder:", sect_init_coder);
    CM(MPMediaQuerySection, "supportsSecureCoding", yes_c);

    M(MPMusicPlayerMediaItemQueueDescriptor, "initWithQuery:", qd_init_query); M(MPMusicPlayerMediaItemQueueDescriptor, "initWithItemCollection:", qd_init_coll);
    M(MPMusicPlayerMediaItemQueueDescriptor, "query", qd_query); M(MPMusicPlayerMediaItemQueueDescriptor, "itemCollection", qd_coll);
    M(MPMusicPlayerMediaItemQueueDescriptor, "startItem", qd_start); M(MPMusicPlayerMediaItemQueueDescriptor, "setStartItem:", qd_set_start);
    M(MPMusicPlayerMediaItemQueueDescriptor, "setStartTime:forItem:", qd_set_start_item); M(MPMusicPlayerMediaItemQueueDescriptor, "setEndTime:forItem:", qd_set_end_item);
    M(MPMusicPlayerStoreQueueDescriptor, "initWithStoreIDs:", qd_init_store); M(MPMusicPlayerStoreQueueDescriptor, "storeIDs", qd_store);
    M(MPMusicPlayerStoreQueueDescriptor, "setStoreIDs:", qd_set_store); M(MPMusicPlayerStoreQueueDescriptor, "startItemID", qd_start_id);
    M(MPMusicPlayerStoreQueueDescriptor, "setStartItemID:", qd_set_start_id);
    M(MPMusicPlayerStoreQueueDescriptor, "setStartTime:forItemWithStoreID:", qd_set_start_store); M(MPMusicPlayerStoreQueueDescriptor, "setEndTime:forItemWithStoreID:", qd_set_end_store);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "initWithPlayParametersQueue:", qd_init_params);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "playParametersQueue", qd_params); M(MPMusicPlayerPlayParametersQueueDescriptor, "setPlayParametersQueue:", qd_set_params);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "startItemPlayParameters", qd_start_params);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "setStartItemPlayParameters:", qd_set_start_params);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "setStartTime:forItemWithPlayParameters:", qd_set_start_pp);
    M(MPMusicPlayerPlayParametersQueueDescriptor, "setEndTime:forItemWithPlayParameters:", qd_set_end_pp);
    M(MPMusicPlayerQueueDescriptor, "dealloc", qd_dealloc);
    M(MPMusicPlayerPlayParameters, "initWithDictionary:", pp_init_dict); M(MPMusicPlayerPlayParameters, "dictionary", pp_dict);
    M(MPMusicPlayerPlayParameters, "dealloc", pp_dealloc);

    CM(MPMusicPlayerController, "systemMusicPlayer", pl_system); CM(MPMusicPlayerController, "iPodMusicPlayer", pl_system);
    CM(MPMusicPlayerController, "applicationMusicPlayer", pl_app); CM(MPMusicPlayerController, "applicationQueuePlayer", pl_queue_player);
    M(MPMusicPlayerController, "playbackState", pl_state);
    M(MPMusicPlayerController, "repeatMode", pl_repeat); M(MPMusicPlayerController, "setRepeatMode:", pl_set_repeat);
    M(MPMusicPlayerController, "shuffleMode", pl_shuffle); M(MPMusicPlayerController, "setShuffleMode:", pl_set_shuffle);
    M(MPMusicPlayerController, "volume", pl_volume); M(MPMusicPlayerController, "setVolume:", pl_set_volume);
    M(MPMusicPlayerController, "nowPlayingItem", pl_now); M(MPMusicPlayerController, "setNowPlayingItem:", pl_set_now);
    M(MPMusicPlayerController, "indexOfNowPlayingItem", pl_index);
    M(MPMusicPlayerController, "setQueueWithQuery:", pl_queue_query); M(MPMusicPlayerController, "setQueueWithItemCollection:", pl_queue_coll);
    M(MPMusicPlayerController, "setQueueWithStoreIDs:", pl_queue_store); M(MPMusicPlayerController, "setQueueWithDescriptor:", pl_queue_desc);
    M(MPMusicPlayerController, "prependQueueDescriptor:", pl_prepend); M(MPMusicPlayerController, "appendQueueDescriptor:", pl_append);
    M(MPMusicPlayerController, "prepareToPlayWithCompletionHandler:", pl_prepare_done);
    M(MPMusicPlayerController, "prepareToPlay", pl_prepare); M(MPMusicPlayerController, "isPreparedToPlay", pl_prepared);
    M(MPMusicPlayerController, "play", pl_play); M(MPMusicPlayerController, "pause", pl_pause); M(MPMusicPlayerController, "stop", pl_stop);
    M(MPMusicPlayerController, "currentPlaybackTime", pl_time); M(MPMusicPlayerController, "setCurrentPlaybackTime:", pl_set_time);
    M(MPMusicPlayerController, "currentPlaybackRate", pl_rate); M(MPMusicPlayerController, "setCurrentPlaybackRate:", pl_set_rate);
    M(MPMusicPlayerController, "beginSeekingForward", pl_seek_fwd); M(MPMusicPlayerController, "beginSeekingBackward", pl_seek_back);
    M(MPMusicPlayerController, "endSeeking", pl_end_seek);
    M(MPMusicPlayerController, "skipToNextItem", pl_next); M(MPMusicPlayerController, "skipToPreviousItem", pl_prev);
    M(MPMusicPlayerController, "skipToBeginning", pl_beginning);
    M(MPMusicPlayerController, "beginGeneratingPlaybackNotifications", pl_begin_notes);
    M(MPMusicPlayerController, "endGeneratingPlaybackNotifications", pl_end_notes);
    M(MPMusicPlayerController, "openToPlayQueueDescriptor:", pl_open_desc);
    M(MPMusicPlayerApplicationController, "performQueueTransaction:completionHandler:", pl_transaction);
    M(MPMusicPlayerControllerQueue, "items", pq_items); M(MPMusicPlayerControllerQueue, "dealloc", pq_dealloc);
    M(MPMusicPlayerControllerMutableQueue, "insertQueueDescriptor:afterItem:", pq_insert);
    M(MPMusicPlayerControllerMutableQueue, "removeItem:", pq_remove);

    M(MPNowPlayingInfoLanguageOption, "initWithType:languageTag:characteristics:displayName:identifier:", lo_init);
    M(MPNowPlayingInfoLanguageOption, "isAutomaticLegibleLanguageOption", lo_auto_legible);
    M(MPNowPlayingInfoLanguageOption, "isAutomaticAudibleLanguageOption", lo_auto_audible);
    M(MPNowPlayingInfoLanguageOption, "languageOptionType", lo_type); M(MPNowPlayingInfoLanguageOption, "languageTag", lo_tag);
    M(MPNowPlayingInfoLanguageOption, "languageOptionCharacteristics", lo_chars); M(MPNowPlayingInfoLanguageOption, "displayName", lo_name);
    M(MPNowPlayingInfoLanguageOption, "identifier", lo_ident); M(MPNowPlayingInfoLanguageOption, "dealloc", lo_dealloc);
    M(MPNowPlayingInfoLanguageOptionGroup, "initWithLanguageOptions:defaultLanguageOption:allowEmptySelection:", log_init);
    M(MPNowPlayingInfoLanguageOptionGroup, "languageOptions", log_options); M(MPNowPlayingInfoLanguageOptionGroup, "defaultLanguageOption", log_default);
    M(MPNowPlayingInfoLanguageOptionGroup, "allowEmptySelection", log_empty); M(MPNowPlayingInfoLanguageOptionGroup, "dealloc", log_dealloc);

    M(MPContentItem, "initWithIdentifier:", ci_init); M(MPContentItem, "identifier", ci_ident);
    M(MPContentItem, "title", ci_title); M(MPContentItem, "setTitle:", ci_set_title);
    M(MPContentItem, "subtitle", ci_subtitle); M(MPContentItem, "setSubtitle:", ci_set_subtitle);
    M(MPContentItem, "artwork", ci_artwork); M(MPContentItem, "setArtwork:", ci_set_artwork);
    M(MPContentItem, "playbackProgress", ci_progress); M(MPContentItem, "setPlaybackProgress:", ci_set_progress);
    M(MPContentItem, "isStreamingContent", ci_streaming); M(MPContentItem, "setStreamingContent:", ci_set_streaming);
    M(MPContentItem, "isExplicitContent", ci_expl); M(MPContentItem, "setExplicitContent:", ci_set_expl);
    M(MPContentItem, "isContainer", ci_container); M(MPContentItem, "setContainer:", ci_set_container);
    M(MPContentItem, "isPlayable", ci_playable); M(MPContentItem, "setPlayable:", ci_set_playable);
    M(MPContentItem, "dealloc", ci_dealloc);

    M(MPMediaItemAnimatedArtwork, "initWithArtworkID:previewImageRequestHandler:videoAssetFileURLRequestHandler:", aa_init);
    M(MPMediaItemAnimatedArtwork, "artworkID", aa_id); M(MPMediaItemAnimatedArtwork, "dealloc", aa_dealloc);
#undef DEF
#undef M
#undef CM
}

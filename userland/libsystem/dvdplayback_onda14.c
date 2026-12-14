/*
 * mOS libSystem — DVDPlayback.framework (API C do reprodutor de DVD) com o comportamento medido no macOS sem leitor de
 * DVD: a biblioteca inicializa, as funções que pedem o leitor (DVDHasMedia, DVDOpenMediaVolume, região do leitor)
 * devolvem kDVDErrorNotSupportedFunction, e uma pasta VIDEO_TS de verdade abre por DVDOpenMediaFile: o VIDEO_TS.IFO
 * (VMG) é lido e dá o número de títulos, os capítulos de cada título (TT_SRPT), o padrão de vídeo, o tamanho nativo,
 * a região do disco, os fluxos de áudio/legenda do menu e um ID único do disco. Título, capítulo, ângulo, fluxos,
 * volume, mudo, bookmarks e callbacks de evento guardam estado de verdade. O mOS não tem decodificador MPEG-2 nem
 * renderizador de vídeo: DVDPlay sem janela dá kDVDErrorUnassignedGrafPort e com janela kDVDErrorMissingGraphicsDevice,
 * como no macOS 27 (que também não tem mais o renderizador). Os códigos e a ordem das verificações seguem o que o
 * DVDPlayback do macOS devolve nas mesmas chamadas.
 */
#include "foundation.h"
#include "libc.h"

typedef int OSStatus;
typedef u8 Boolean;
typedef struct { u8 b[80]; } FSRef;
typedef struct { double x, y; } CGPoint_;
typedef struct { double x, y, w, h; } CGRect_;

int FSRefMakePath(const FSRef *ref, u8 *path, u32 max);
u8 CFURLGetFileSystemRepresentation(id url, u8 resolve, u8 *buf, long max);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
id CFRetain(id o);
typedef struct {
    int32_t st_dev; uint16_t st_mode, st_nlink; uint64_t st_ino; uint32_t st_uid, st_gid; int32_t st_rdev;
    long ts[8];
    int64_t st_size, st_blocks; int32_t st_blksize; uint32_t st_flags, st_gen; int32_t lspare; int64_t qspare[2];
} dvd_stat_t;
int stat(const char *p, void *st);

enum {
    kDVDErrorUnknown = -70001, kDVDErrorInitializingLib = -70002, kDVDErrorUninitializedLib = -70003,
    kDVDErrorNotAllowedDuringPlayback = -70004, kDVDErrorUnassignedGrafPort = -70005, kDVDErrorAlreadyPlaying = -70006,
    kDVDErrorNoFatalErrCallBack = -70007, kDVDErrorIsAlreadySleeping = -70008, kDVDErrorDontNeedWakeup = -70009,
    kDVDErrorTimeOutOfRange = -70010, kDVDErrorUserActionNoOp = -70011, kDVDErrorMissingDrive = -70012,
    kDVDErrorNotSupportedConfiguration = -70013, kDVDErrorNotSupportedFunction = -70014, kDVDErrorNoValidMedia = -70015,
    kDVDErrorWrongParam = -70016, kDVDErrorMissingGraphicsDevice = -70017, kDVDErrorGraphicsDevice = -70018,
    kDVDErrorPlaybackOpen = -70019, kDVDErrorInvalidRegionCode = -70020, kDVDErrorRgnMgrInstall = -70021,
    kDVDErrorMismatchedRegionCode = -70022, kDVDErrorNoMoreRegionSets = -70023, kDVDErrordRegionCodeUninitialized = -70024,
    kDVDErrorAuthentification = -70025, kDVDErrorOutOfVideoMemory = -70026, kDVDErrorNoAudioOutputDevice = -70027,
    kDVDErrorSystem = -70028, kDVDErrorNavigation = -70029, kDVDErrorInvalidBookmarkVersion = -70030,
    kDVDErrorInvalidBookmarkSize = -70031, kDVDErrorInvalidBookmarkForMedia = -70032,
    kDVDErrorNoValidBookmarkForLastPlay = -70033, kDVDErrorDisplayAuthentification = -70034,
};
enum { paramErr = -50 };
enum { kDVDStateUnknown, kDVDStatePlaying, kDVDStatePlayingStill, kDVDStatePaused, kDVDStateStopped, kDVDStateScanning,
       kDVDStateIdle, kDVDStatePlayingSlow };
enum { kDVDMenuTitle, kDVDMenuRoot, kDVDMenuSubPicture, kDVDMenuAudio, kDVDMenuAngle, kDVDMenuPTT, kDVDMenuNone };
enum { kDVDTimeCodeUninitialized, kDVDTimeCodeElapsedSeconds, kDVDTimeCodeRemainingSeconds, kDVDTimeCodeTitleDurationSeconds,
       kDVDTimeCodeChapterElapsedSeconds, kDVDTimeCodeChapterRemainingSeconds, kDVDTimeCodeChapterDurationSeconds };
enum { kDVDAspectRatioUninitialized, kDVDAspectRatio4x3, kDVDAspectRatio4x3PanAndScan, kDVDAspectRatio16x9, kDVDAspectRatioLetterBox };
enum { kDVDFormatUninitialized, kDVDFormatNTSC, kDVDFormatPAL };
enum { kDVDAudioModeProLogic = 1, kDVDAudioModeSPDIF = 2 };
enum { kDVDAudioUnknownFormat, kDVDAudioAC3Format, kDVDAudioMPEG1Format, kDVDAudioMPEG2Format, kDVDAudioPCMFormat,
       kDVDAudioDTSFormat, kDVDAudioSDDSFormat };
enum { kDVDRegionCodeUninitialized = 0xff };
enum { kDVDEventTitle = 1, kDVDEventPTT = 2, kDVDEventAngle = 4, kDVDEventAudioStream = 5, kDVDEventSubpictureStream = 6,
       kDVDEventDisplayMode = 7, kDVDEventDomain = 8, kDVDEventPlayback = 11, kDVDEventVideoStandard = 12,
       kDVDEventScanSpeed = 14, kDVDEventMenuCalled = 15, kDVDEventTitleTime = 20, kDVDEventError = 24 };
enum { kDVDSTOPDomain = 4, kDVDFPDomain = 0 };
#define LANG_UNINIT 0x3f3f2020u        /* '??  ' */
#define LANG_NOPREF 0x2a2a2020u        /* '**  ' */

typedef void (*dvd_fatal_cb)(OSStatus err, void *ref);
typedef void (*dvd_event_cb)(u32 code, unsigned long v1, unsigned long v2, void *ref);

#define MAX_TITLES 99
#define MAX_CBS 32
typedef struct { dvd_event_cb fn; void *ref; u32 codes[32]; u32 ncodes; int used; } dvd_cb_t;
static struct {
    int init, sleeping, media, is_volume;
    char path[1024], volname[256];
    u16 ntitles, chapters[MAX_TITLES], angles[MAX_TITLES];
    u8 region, standard, aspect, uid[8];
    u16 naudio, nsub;
    u8 audio_attr[8][8];
    u16 sub_lang[32];
    u16 title, chapter, angle, audio, subpic;
    int subpic_on, muted, state, scan_rate, scan_dir, web;
    u16 volume;
    u32 time_rate, window_id, display, spdif, audio_mode;
    void *window_ref;
    CGRect_ bounds;
    int aspect_set;
    u32 def_audio_lang, def_audio_ext, def_sub_lang, def_sub_ext, def_menu_lang;
    dvd_fatal_cb fatal; void *fatal_ref;
    dvd_cb_t cbs[MAX_CBS];
    u8 last_bm[100]; int has_last_bm;
    u32 elapsed;
} D;

static void reset_media(void) {
    D.media = D.is_volume = 0; D.path[0] = D.volname[0] = 0; D.ntitles = 0;
    memset(D.chapters, 0, sizeof D.chapters); memset(D.angles, 0, sizeof D.angles);
    D.region = 0; D.standard = 0; D.aspect = 0; memset(D.uid, 0, 8); D.naudio = D.nsub = 0;
    D.title = D.chapter = D.angle = D.audio = D.subpic = 0; D.state = kDVDStateUnknown; D.elapsed = 0;
}
static void fire(u32 code, unsigned long v1, unsigned long v2) {
    for (int i = 0; i < MAX_CBS; i++) {
        dvd_cb_t *c = &D.cbs[i];
        if (!c->used || !c->fn) continue;
        for (u32 k = 0; k < c->ncodes; k++) if (c->codes[k] == code) { c->fn(code, v1, v2, c->ref); break; }
    }
}
#define NEED_INIT() do { if (!D.init) return kDVDErrorUninitializedLib; } while (0)
#define NEED_MEDIA() do { NEED_INIT(); if (!D.media) return kDVDErrorNoValidMedia; } while (0)

/* ------------------------------------------------------------ leitura do VIDEO_TS.IFO */
static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u16 be16(const u8 *p) { return (u16)(p[0] << 8 | p[1]); }
static int is_dir(const char *p) { dvd_stat_t st; return stat(p, &st) == 0 && (st.st_mode & 0170000) == 0040000; }
static int exists(const char *p) { dvd_stat_t st; return stat(p, &st) == 0; }
/* o caminho dado pode ser a pasta VIDEO_TS ou o próprio VIDEO_TS.IFO; devolve o caminho do IFO */
static int ifo_path(const char *in, char *out, size_t cap) {
    size_t n = strlen(in);
    while (n > 1 && in[n - 1] == '/') n--;
    if (n >= 4 && !strncasecmp(in + n - 4, ".IFO", 4)) { snprintf(out, cap, "%.*s", (int)n, in); return exists(out); }
    snprintf(out, cap, "%.*s/VIDEO_TS.IFO", (int)n, in);
    return exists(out);
}
static OSStatus parse_ifo(const char *ifo) {
    int fd = open(ifo, 0);
    if (fd < 0) return kDVDErrorNoValidMedia;
    u8 *b = malloc(2048 * 4);
    ssize_t n = b ? read(fd, b, 2048) : -1;
    if (n < 0x200 || memcmp(b, "DVDVIDEO-VMG", 12)) { close(fd); free(b); return kDVDErrorNoValidMedia; }
    D.region = b[0x23];
    D.standard = (b[0x100] >> 4) & 3;                     /* 0 NTSC, 1 PAL */
    D.aspect = (b[0x100] >> 2) & 3;                       /* 0 4:3, 3 16:9 */
    D.naudio = be16(b + 0x102); if (D.naudio > 8) D.naudio = 8;
    memcpy(D.audio_attr, b + 0x104, sizeof D.audio_attr);
    D.nsub = be16(b + 0x154); if (D.nsub > 32) D.nsub = 32;
    for (u16 i = 0; i < D.nsub && 0x156 + i * 6 + 4 <= 0x200; i++) D.sub_lang[i] = be16(b + 0x156 + i * 6 + 2);
    /* ID único: FNV-1a de 64 bits sobre o setor do VMG (o macOS também deriva o ID dos IFO) */
    u64 h = 1469598103934665603ull;
    for (ssize_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull;
    for (int i = 0; i < 8; i++) D.uid[i] = (u8)(h >> (56 - 8 * i));
    u32 srpt = be32(b + 0xC4);
    D.ntitles = 0;
    if (srpt && lseek(fd, (off_t)srpt * 2048, 0) == (off_t)srpt * 2048 && read(fd, b, 2048 * 4) >= 8) {
        u16 nt = be16(b);
        if (nt > MAX_TITLES) nt = MAX_TITLES;
        for (u16 i = 0; i < nt && 8 + (i + 1) * 12 <= 2048 * 4; i++) {
            const u8 *e = b + 8 + i * 12;
            D.angles[i] = e[1];
            D.chapters[i] = be16(e + 2);
        }
        D.ntitles = nt;
    }
    close(fd);
    free(b);
    return 0;
}
static OSStatus open_path(const char *p, int volume) {
    char ifo[1100];
    if (!ifo_path(p, ifo, sizeof ifo)) return kDVDErrorNoValidMedia;
    if (D.media) reset_media();
    OSStatus e = parse_ifo(ifo);
    if (e) return e;
    D.media = 1; D.is_volume = volume;
    snprintf(D.path, sizeof D.path, "%s", p);
    D.volname[0] = 0;
    if (volume) {                                          /* nome do volume = último componente do caminho */
        size_t n = strlen(p);
        while (n > 1 && p[n - 1] == '/') n--;
        size_t s = n;
        while (s > 0 && p[s - 1] != '/') s--;
        snprintf(D.volname, sizeof D.volname, "%.*s", (int)(n - s), p + s);
    }
    D.state = kDVDStateUnknown;
    fire(kDVDEventDomain, kDVDFPDomain, 0);
    return 0;
}
static int url_path(id url, char *out, long cap) { return url && CFURLGetFileSystemRepresentation(url, 1, (u8 *)out, cap); }
static int ref_path(FSRef *r, char *out, u32 cap) { return r && FSRefMakePath(r, (u8 *)out, cap) == 0; }

/* ------------------------------------------------------------ ciclo de vida */
OSStatus DVDInitialize(void) {
    if (D.init) return kDVDErrorInitializingLib;
    memset(&D, 0, sizeof D);
    D.init = 1; D.volume = 128; D.time_rate = 900; D.audio_mode = kDVDAudioModeProLogic; D.scan_rate = 1;
    D.def_audio_lang = D.def_sub_lang = D.def_menu_lang = LANG_NOPREF;
    return 0;
}
OSStatus DVDDispose(void) { if (D.init) { reset_media(); D.init = 0; } return 0; }
OSStatus DVDSleep(void) { NEED_INIT(); if (D.sleeping) return kDVDErrorIsAlreadySleeping; D.sleeping = 1; return 0; }
OSStatus DVDWakeUp(void) { NEED_INIT(); if (!D.sleeping) return kDVDErrorDontNeedWakeup; D.sleeping = 0; return 0; }
OSStatus DVDIdle(void) { NEED_INIT(); return 0; }
OSStatus DVDUpdateVideo(void) { NEED_INIT(); return 0; }
OSStatus DVDSetFatalErrorCallBack(dvd_fatal_cb fn, void *ref) { NEED_INIT(); D.fatal = fn; D.fatal_ref = ref; return 0; }
OSStatus DVDEnableWebAccess(Boolean on) { NEED_INIT(); D.web = on != 0; return 0; }

/* ------------------------------------------------------------ mídia */
OSStatus DVDIsValidMediaURL(id url, Boolean *out) {
    NEED_INIT();
    if (!out) return paramErr;
    *out = 0;
    char p[1024], ifo[1100];
    if (!url_path(url, p, sizeof p) || !exists(p)) return paramErr;
    if (!ifo_path(p, ifo, sizeof ifo)) return kDVDErrorNotSupportedFunction;
    char sig[12];
    int fd = open(ifo, 0);
    *out = fd >= 0 && read(fd, sig, 12) == 12 && !memcmp(sig, "DVDVIDEO-VMG", 12);
    if (fd >= 0) close(fd);
    return 0;
}
OSStatus DVDIsValidMediaRef(FSRef *ref, Boolean *out) {
    NEED_INIT();
    char p[1024];
    if (!out || !ref_path(ref, p, sizeof p)) return paramErr;
    id u = (id)MSG(id, (id)cx_class_named("NSURL"), "fileURLWithPath:", cx_str(p));
    return DVDIsValidMediaURL(u, out);
}
/* o mOS não tem leitor de DVD: as perguntas sobre o disco no leitor dão "função não suportada", como no macOS sem leitor */
OSStatus DVDHasMedia(Boolean *out) {
    NEED_INIT();
    if (D.media) { if (out) *out = 1; return 0; }
    if (out) *out = 0;
    return kDVDErrorNotSupportedFunction;
}
OSStatus DVDOpenMediaFileWithURL(id url) {
    NEED_INIT();
    char p[1024];
    if (!url_path(url, p, sizeof p) || !exists(p)) return paramErr;
    return open_path(p, 0);
}
OSStatus DVDOpenMediaFile(FSRef *ref) {
    NEED_INIT();
    char p[1024];
    if (!ref_path(ref, p, sizeof p)) return paramErr;
    return open_path(p, 0);
}
/* volume: só um volume montado com VIDEO_TS (imagem de disco); volume de leitor óptico não existe no mOS */
static OSStatus open_volume(const char *p) {
    char v[1100];
    snprintf(v, sizeof v, "%s/VIDEO_TS", p);
    if (!is_dir(v)) return kDVDErrorNotSupportedFunction;
    OSStatus e = open_path(v, 1);
    if (!e) {
        size_t n = strlen(p);
        while (n > 1 && p[n - 1] == '/') n--;
        size_t s = n;
        while (s > 0 && p[s - 1] != '/') s--;
        snprintf(D.volname, sizeof D.volname, "%.*s", (int)(n - s), p + s);
    }
    return e;
}
OSStatus DVDOpenMediaVolumeWithURL(id url) {
    NEED_INIT();
    char p[1024];
    if (!url_path(url, p, sizeof p) || !exists(p)) return paramErr;
    return open_volume(p);
}
OSStatus DVDOpenMediaVolume(FSRef *ref) {
    NEED_INIT();
    char p[1024];
    if (!ref_path(ref, p, sizeof p)) return paramErr;
    return open_volume(p);
}
OSStatus DVDCloseMediaFile(void) { NEED_INIT(); if (D.media && !D.is_volume) { reset_media(); fire(kDVDEventDomain, kDVDSTOPDomain, 0); } return 0; }
OSStatus DVDCloseMediaVolume(void) { NEED_INIT(); if (D.media && D.is_volume) { reset_media(); fire(kDVDEventDomain, kDVDSTOPDomain, 0); } return 0; }
OSStatus DVDGetMediaUniqueID(u8 *out) { NEED_MEDIA(); if (!out) return paramErr; memcpy(out, D.uid, 8); return 0; }
OSStatus DVDGetMediaVolumeName(char **out) {
    NEED_MEDIA();
    if (!out) return paramErr;
    static char nm[256];                                    /* o DVDPlayback devolve memória dele, válida até a próxima chamada */
    snprintf(nm, sizeof nm, "%s", D.volname);
    *out = nm;
    return 0;
}
OSStatus DVDGetMediaVolumeCFName(id *out) {
    NEED_MEDIA();
    if (!out) return paramErr;
    *out = CFStringCreateWithCString(0, D.volname, 0x08000100);
    return 0;
}
OSStatus DVDGetDiscRegionCode(u32 *out) { NEED_MEDIA(); if (!out) return paramErr; *out = D.region; return 0; }
/* região do leitor: sem leitor não há o que ler nem mudar */
OSStatus DVDGetDriveRegionCode(u32 *code, int16_t *left) {
    NEED_INIT();
    (void)left;
    if (code) *code = kDVDRegionCodeUninitialized;
    return kDVDErrorNotSupportedFunction;
}
OSStatus DVDSetDriveRegionCode(u32 code, void *auth) { NEED_INIT(); (void)code; (void)auth; return kDVDErrorNotSupportedFunction; }

/* ------------------------------------------------------------ vídeo */
OSStatus DVDIsSupportedDisplay(u32 disp, Boolean *out) { NEED_INIT(); (void)disp; if (!out) return paramErr; *out = 1; return 0; }
OSStatus DVDSwitchToDisplay(u32 disp, Boolean *out) { NEED_INIT(); D.display = disp; if (out) *out = 1; return 0; }
OSStatus DVDSetVideoDisplay(u32 disp) { NEED_INIT(); D.display = disp; return 0; }
OSStatus DVDGetVideoDisplay(u32 *out) { NEED_INIT(); if (!out) return paramErr; *out = D.display; return 0; }
OSStatus DVDSetVideoWindowID(u32 wid) { NEED_INIT(); D.window_id = wid; return 0; }
OSStatus DVDGetVideoWindowID(u32 *out) { NEED_INIT(); if (!out) return paramErr; *out = D.window_id; return 0; }
OSStatus DVDSetVideoWindowRef(void *w) { NEED_INIT(); D.window_ref = w; return 0; }
OSStatus DVDGetVideoWindowRef(void **out) { NEED_INIT(); if (!out) return paramErr; *out = D.window_ref; return 0; }
OSStatus DVDSetVideoCGBounds(CGRect_ *r) { NEED_INIT(); if (!r) return paramErr; D.bounds = *r; return 0; }
OSStatus DVDGetVideoCGBounds(CGRect_ *r) { NEED_INIT(); if (!r) return paramErr; *r = D.bounds; return 0; }
OSStatus DVDGetNativeVideoSize(u16 *w, u16 *h) {
    NEED_INIT();
    if (w) *w = 720;
    if (h) *h = D.media && D.standard == 1 ? 576 : 480;
    return 0;
}
OSStatus DVDGetFormatStandard(u16 *out) {
    NEED_INIT();
    if (!out) return paramErr;
    *out = D.media ? (D.standard == 1 ? kDVDFormatPAL : kDVDFormatNTSC) : kDVDFormatNTSC;
    return 0;
}
OSStatus DVDGetAspectRatio(u16 *out) {
    NEED_MEDIA();
    if (!out) return paramErr;
    *out = D.aspect_set ? (u16)D.aspect_set : (D.aspect == 3 ? kDVDAspectRatio16x9 : kDVDAspectRatio4x3);
    return 0;
}
OSStatus DVDSetAspectRatio(u16 r) {
    NEED_MEDIA();
    if (r < kDVDAspectRatio4x3 || r > kDVDAspectRatioLetterBox) return kDVDErrorWrongParam;
    D.aspect_set = r;
    fire(kDVDEventDisplayMode, r, 0);
    return 0;
}

/* ------------------------------------------------------------ reprodução */
/* sem decodificador MPEG-2 nem renderizador no mOS: a reprodução não começa (os mesmos erros do macOS 27) */
OSStatus DVDPlay(void) {
    NEED_INIT();
    if (!D.window_id && !D.window_ref) return kDVDErrorUnassignedGrafPort;
    if (!D.media) return kDVDErrorNoValidMedia;
    if (D.fatal) D.fatal(kDVDErrorMissingGraphicsDevice, D.fatal_ref);
    fire(kDVDEventError, (unsigned long)(long)kDVDErrorMissingGraphicsDevice, 0);
    return kDVDErrorMissingGraphicsDevice;
}
static int playing(void) { return D.state == kDVDStatePlaying || D.state == kDVDStateScanning || D.state == kDVDStatePlayingSlow; }
OSStatus DVDPause(void) {
    NEED_INIT();
    if (playing()) { D.state = kDVDStatePaused; fire(kDVDEventPlayback, kDVDStatePaused, 0); }
    return 0;
}
OSStatus DVDResume(void) {
    NEED_INIT();
    if (D.state != kDVDStatePaused) return kDVDErrorNoValidMedia;
    D.state = kDVDStatePlaying;
    fire(kDVDEventPlayback, kDVDStatePlaying, 0);
    return 0;
}
OSStatus DVDStop(void) {
    NEED_INIT();
    if (D.state != kDVDStateUnknown && D.state != kDVDStateStopped) { D.state = kDVDStateStopped; fire(kDVDEventPlayback, kDVDStateStopped, 0); }
    return 0;
}
OSStatus DVDGetState(int *out) { NEED_INIT(); if (!out) return paramErr; *out = D.state; return 0; }
OSStatus DVDIsPlaying(Boolean *out) { NEED_MEDIA(); if (!out) return paramErr; *out = playing(); return 0; }
OSStatus DVDIsPaused(Boolean *out) { NEED_MEDIA(); if (!out) return paramErr; *out = D.state == kDVDStatePaused; return 0; }
OSStatus DVDScan(int16_t rate, int8_t dir) {
    NEED_MEDIA();
    if (!playing()) return kDVDErrorUserActionNoOp;
    D.scan_rate = rate; D.scan_dir = dir;
    D.state = rate == 1 && dir == 0 ? kDVDStatePlaying : (rate < 0 ? kDVDStatePlayingSlow : kDVDStateScanning);
    fire(kDVDEventScanSpeed, (unsigned long)(long)rate, (unsigned long)dir);
    return 0;
}
OSStatus DVDGetScanRate(int16_t *rate, int8_t *dir) {
    NEED_INIT();
    if (rate) *rate = (int16_t)D.scan_rate;
    if (dir) *dir = (int8_t)D.scan_dir;
    return 0;
}
OSStatus DVDStepFrame(int8_t dir) { NEED_MEDIA(); (void)dir; return D.state == kDVDStatePaused ? 0 : kDVDErrorUserActionNoOp; }
OSStatus DVDSetTime(int16_t code, u32 t, u16 frames) {
    NEED_MEDIA();
    (void)frames;
    if (code != kDVDTimeCodeElapsedSeconds && code != kDVDTimeCodeChapterElapsedSeconds) return kDVDErrorWrongParam;
    if (!D.title) return kDVDErrorTimeOutOfRange;           /* fora de um título não há linha do tempo */
    D.elapsed = t;
    fire(kDVDEventTitleTime, t, 0);
    return 0;
}
OSStatus DVDGetTime(int16_t code, u32 *t, u16 *frames) {
    NEED_MEDIA();
    if (code < kDVDTimeCodeElapsedSeconds || code > kDVDTimeCodeChapterDurationSeconds) return kDVDErrorWrongParam;
    if (t) *t = code == kDVDTimeCodeElapsedSeconds || code == kDVDTimeCodeChapterElapsedSeconds ? D.elapsed : 0;
    if (frames) *frames = 0;
    return 0;
}
OSStatus DVDSetTimeEventRate(u32 ms) { NEED_INIT(); if (!ms) return kDVDErrorWrongParam; D.time_rate = ms; return 0; }
OSStatus DVDGetTimeEventRate(u32 *ms) { NEED_INIT(); if (!ms) return paramErr; *ms = D.time_rate; return 0; }

/* ------------------------------------------------------------ áudio */
OSStatus DVDIsMuted(Boolean *out) { NEED_INIT(); if (!out) return paramErr; *out = (u8)D.muted; return 0; }
OSStatus DVDMute(Boolean m) { NEED_INIT(); D.muted = m != 0; return 0; }
OSStatus DVDSetAudioVolume(u16 v) { NEED_INIT(); D.volume = v > 255 ? 255 : v; return 0; }
OSStatus DVDGetAudioVolume(u16 *v) { NEED_INIT(); if (!v) return paramErr; *v = D.volume; return 0; }
OSStatus DVDGetAudioVolumeInfo(u16 *mn, u16 *cur, u16 *mx) {
    NEED_INIT();
    if (mn) *mn = 0;
    if (cur) *cur = D.volume;
    if (mx) *mx = 255;
    return 0;
}
OSStatus DVDGetAudioOutputModeCapabilities(int *out) { NEED_INIT(); if (!out) return paramErr; *out = kDVDAudioModeProLogic; return 0; }
OSStatus DVDSetAudioOutputMode(int m) {
    NEED_INIT();
    if (m != kDVDAudioModeProLogic) return kDVDErrorNotSupportedConfiguration;   /* sem saída S/PDIF no mOS */
    D.audio_mode = (u32)m;
    return 0;
}
OSStatus DVDGetAudioOutputMode(int *out) { NEED_INIT(); if (out) *out = (int)D.audio_mode; return D.media ? 0 : kDVDErrorNoValidMedia; }
OSStatus DVDGetSPDIFDataOutDeviceCount(u32 *n) { NEED_INIT(); if (!n) return paramErr; *n = 0; return 0; }
OSStatus DVDGetSPDIFDataOutDeviceCFName(u32 i, id *out) { NEED_INIT(); (void)i; if (out) *out = 0; return kDVDErrorWrongParam; }
OSStatus DVDSetSPDIFDataOutDevice(u32 i) { NEED_INIT(); (void)i; return kDVDErrorWrongParam; }
OSStatus DVDGetSPDIFDataOutDevice(u32 *i) { NEED_INIT(); if (!i) return paramErr; *i = D.spdif; return kDVDErrorNotSupportedConfiguration; }
static OSStatus audio_format(u32 s, u16 *fmt, u32 *bits, u32 *rate, u32 *ch) {
    if (s >= D.naudio) return kDVDErrorWrongParam;
    const u8 *a = D.audio_attr[s];
    static const u16 cod[8] = {kDVDAudioAC3Format, kDVDAudioUnknownFormat, kDVDAudioMPEG1Format, kDVDAudioMPEG2Format,
                               kDVDAudioPCMFormat, kDVDAudioUnknownFormat, kDVDAudioDTSFormat, kDVDAudioSDDSFormat};
    if (fmt) *fmt = cod[a[0] >> 5];
    if (bits) *bits = 16 + 4 * ((a[1] >> 6) & 3);
    if (rate) *rate = ((a[1] >> 4) & 3) == 1 ? 96000 : 48000;
    if (ch) *ch = (a[1] & 7) + 1u;
    return 0;
}
OSStatus DVDGetAudioStreamFormat(u16 *fmt, u32 *bits, u32 *rate, u32 *ch) { NEED_MEDIA(); return audio_format(D.audio, fmt, bits, rate, ch); }
OSStatus DVDGetAudioStreamFormatByStream(u32 s, u16 *fmt, u32 *bits, u32 *rate, u32 *ch) { NEED_MEDIA(); return audio_format(s ? s - 1 : 0, fmt, bits, rate, ch); }
static u32 lang4(u16 two) { return two ? ((u32)two << 16) | 0x2020u : LANG_UNINIT; }
OSStatus DVDGetNumAudioStreams(u16 *n) { NEED_MEDIA(); if (!n) return paramErr; *n = D.naudio; return 0; }
OSStatus DVDSetAudioStream(u16 s) {
    NEED_MEDIA();
    if (!s || s > D.naudio) return kDVDErrorWrongParam;
    D.audio = (u16)(s - 1);
    fire(kDVDEventAudioStream, s, 0);
    return 0;
}
OSStatus DVDGetAudioStream(u16 *s) { NEED_MEDIA(); if (!s) return paramErr; *s = D.naudio ? (u16)(D.audio + 1) : 0; return 0; }
OSStatus DVDGetAudioLanguageCode(u32 *code, u32 *ext) {
    NEED_MEDIA();
    if (code) *code = D.naudio ? lang4(be16(D.audio_attr[D.audio] + 2)) : LANG_UNINIT;
    if (ext) *ext = D.naudio ? D.audio_attr[D.audio][5] : 0;
    return 0;
}
OSStatus DVDGetAudioLanguageCodeByStream(u16 s, u32 *code, u32 *ext) {
    NEED_MEDIA();
    if (!s || s > D.naudio) return kDVDErrorWrongParam;
    if (code) *code = lang4(be16(D.audio_attr[s - 1] + 2));
    if (ext) *ext = D.audio_attr[s - 1][5];
    return 0;
}
OSStatus DVDSetDefaultAudioLanguageCode(u32 code, u32 ext) { NEED_INIT(); D.def_audio_lang = code; D.def_audio_ext = ext; return 0; }

/* ------------------------------------------------------------ legendas (subpicture) */
OSStatus DVDDisplaySubPicture(Boolean on) { NEED_MEDIA(); D.subpic_on = on != 0; fire(kDVDEventSubpictureStream, D.subpic + 1u, on); return 0; }
OSStatus DVDIsDisplayingSubPicture(Boolean *out) { NEED_MEDIA(); if (!out) return paramErr; *out = (u8)D.subpic_on; return 0; }
OSStatus DVDGetNumSubPictureStreams(u16 *n) { NEED_MEDIA(); if (!n) return paramErr; *n = D.nsub; return 0; }
OSStatus DVDSetSubPictureStream(u16 s) {
    NEED_MEDIA();
    if (!s || s > D.nsub) return kDVDErrorWrongParam;
    D.subpic = (u16)(s - 1);
    fire(kDVDEventSubpictureStream, s, (unsigned long)D.subpic_on);
    return 0;
}
OSStatus DVDGetSubPictureStream(u16 *s) { NEED_MEDIA(); if (!s) return paramErr; *s = D.nsub ? (u16)(D.subpic + 1) : 0; return 0; }
OSStatus DVDGetSubPictureLanguageCode(u32 *code, u32 *ext) {
    NEED_MEDIA();
    if (code) *code = D.nsub ? lang4(D.sub_lang[D.subpic]) : LANG_UNINIT;
    if (ext) *ext = 0;
    return 0;
}
OSStatus DVDGetSubPictureLanguageCodeByStream(u16 s, u32 *code, u32 *ext) {
    NEED_MEDIA();
    if (!s || s > D.nsub) return kDVDErrorWrongParam;
    if (code) *code = lang4(D.sub_lang[s - 1]);
    if (ext) *ext = 0;
    return 0;
}
OSStatus DVDSetDefaultSubPictureLanguageCode(u32 code, u32 ext) { NEED_INIT(); D.def_sub_lang = code; D.def_sub_ext = ext; return 0; }
OSStatus DVDSetDefaultMenuLanguageCode(u32 code) { NEED_INIT(); D.def_menu_lang = code; return 0; }
OSStatus DVDGetMenuLanguageCode(u32 *code) {
    NEED_MEDIA();
    if (!code) return paramErr;
    *code = D.def_menu_lang == LANG_NOPREF ? LANG_UNINIT : D.def_menu_lang;
    return 0;
}

/* ------------------------------------------------------------ títulos, capítulos, ângulos */
OSStatus DVDGetNumTitles(u16 *n) { NEED_MEDIA(); if (!n) return paramErr; *n = D.ntitles; return 0; }
OSStatus DVDGetNumChapters(u16 t, u16 *n) {
    NEED_MEDIA();
    if (!n) return paramErr;
    if (!t || t > D.ntitles) { *n = 0; return kDVDErrorWrongParam; }
    *n = D.chapters[t - 1];
    return 0;
}
OSStatus DVDSetTitle(u16 t) {
    NEED_MEDIA();
    if (!t || t > D.ntitles) return kDVDErrorWrongParam;
    D.title = t; D.chapter = D.chapters[t - 1] ? 1 : 0; D.angle = 1; D.elapsed = 0;
    fire(kDVDEventTitle, t, 0);
    fire(kDVDEventPTT, D.chapter, 0);
    return 0;
}
OSStatus DVDGetTitle(u16 *t) { NEED_MEDIA(); if (!t) return paramErr; *t = D.title; return 0; }
static u16 cur_title(void) { return D.title ? D.title : (D.ntitles ? 1 : 0); }
OSStatus DVDSetChapter(u16 c) {
    NEED_MEDIA();
    u16 t = cur_title();
    if (!t || !c || c > D.chapters[t - 1]) return kDVDErrorWrongParam;
    if (!D.title) { D.title = t; fire(kDVDEventTitle, t, 0); }
    D.chapter = c; D.elapsed = 0;
    fire(kDVDEventPTT, c, 0);
    return 0;
}
OSStatus DVDGetChapter(u16 *c) { NEED_MEDIA(); if (!c) return paramErr; *c = D.chapter; return 0; }
OSStatus DVDHasNextChapter(Boolean *out) { NEED_MEDIA(); if (!out) return paramErr; u16 t = cur_title(); *out = t && D.chapter < D.chapters[t - 1]; return 0; }
OSStatus DVDHasPreviousChapter(Boolean *out) { NEED_MEDIA(); if (!out) return paramErr; *out = D.chapter > 1; return 0; }
OSStatus DVDNextChapter(void) {
    NEED_MEDIA();
    u16 t = cur_title();
    if (!t || D.chapter >= D.chapters[t - 1]) return kDVDErrorUserActionNoOp;
    return DVDSetChapter((u16)(D.chapter + 1));
}
OSStatus DVDPreviousChapter(void) { NEED_MEDIA(); if (D.chapter <= 1) return kDVDErrorUserActionNoOp; return DVDSetChapter((u16)(D.chapter - 1)); }
OSStatus DVDGetNumAngles(u16 *n) { NEED_MEDIA(); if (!n) return paramErr; *n = D.title ? D.angles[D.title - 1] : 0; return 0; }
OSStatus DVDSetAngle(u16 a) {
    NEED_MEDIA();
    if (!D.title || !a || a > D.angles[D.title - 1]) return kDVDErrorWrongParam;
    D.angle = a;
    fire(kDVDEventAngle, a, 0);
    return 0;
}
OSStatus DVDGetAngle(u16 *a) { NEED_MEDIA(); if (!a) return paramErr; *a = D.title ? D.angle : 0; return 0; }

/* ------------------------------------------------------------ menus e botões: sem a máquina virtual do DVD rodando
 * (não há reprodução), não há menu nem botão na tela; as ações viram "nada a fazer", como no macOS sem reprodução */
OSStatus DVDHasMenu(u32 menu, Boolean *out) { NEED_MEDIA(); (void)menu; if (!out) return paramErr; *out = 0; return 0; }
OSStatus DVDIsOnMenu(Boolean *on, u32 *menu) { NEED_MEDIA(); if (on) *on = 0; if (menu) *menu = kDVDMenuNone; return 0; }
OSStatus DVDGoToMenu(u32 menu) { NEED_MEDIA(); (void)menu; return kDVDErrorUserActionNoOp; }
OSStatus DVDReturnToTitle(void) { NEED_MEDIA(); return kDVDErrorUserActionNoOp; }
OSStatus DVDGoBackOneLevel(void) { NEED_MEDIA(); return kDVDErrorUserActionNoOp; }
OSStatus DVDDoUserNavigation(u32 nav) { NEED_MEDIA(); (void)nav; return kDVDErrorUserActionNoOp; }
OSStatus DVDDoMenuCGClick(CGPoint_ *pt, int32_t *idx) { NEED_MEDIA(); (void)pt; if (idx) *idx = -1; return kDVDErrorUserActionNoOp; }
OSStatus DVDDoMenuCGMouseOver(CGPoint_ *pt, int32_t *idx) { NEED_MEDIA(); (void)pt; if (idx) *idx = -1; return kDVDErrorUserActionNoOp; }
OSStatus DVDDoButtonActivate(int32_t idx) { NEED_MEDIA(); (void)idx; return kDVDErrorWrongParam; }
OSStatus DVDGetButtoninfo(u32 *n, u32 *sel, u32 *forced, u32 *uoff, u32 *nuser) {
    NEED_MEDIA();
    if (n) *n = 0;
    if (sel) *sel = 0;
    if (forced) *forced = 0;
    if (uoff) *uoff = 0;
    if (nuser) *nuser = 0;
    return 0;
}
OSStatus DVDGetButtonPosition(u32 idx, CGRect_ *r, u32 *act) { NEED_MEDIA(); (void)idx; (void)r; (void)act; return kDVDErrorWrongParam; }
OSStatus DVDGetGPRMValue(u32 i, u32 *v) { NEED_MEDIA(); if (i > 15 || !v) return kDVDErrorWrongParam; *v = 0; return 0; }

/* ------------------------------------------------------------ bookmarks: 100 bytes (o tamanho que o DVDPlayback usa) */
#define BM_SIZE 100
typedef struct { u8 magic[4]; u32 version; u8 uid[8]; u16 title, chapter, angle, audio, subpic; u32 elapsed; } bm_t;
static void make_bm(u8 *out) {
    memset(out, 0, BM_SIZE);
    bm_t b = {{'m', 'D', 'V', 'B'}, 1, {0}, D.title, D.chapter, D.angle, D.audio, D.subpic, D.elapsed};
    memcpy(b.uid, D.uid, 8);
    memcpy(out, &b, sizeof b);
}
static OSStatus use_bm(const u8 *in, u32 n) {
    if (n != BM_SIZE) return kDVDErrorInvalidBookmarkSize;
    bm_t b;
    memcpy(&b, in, sizeof b);
    if (memcmp(b.magic, "mDVB", 4) || b.version != 1) return kDVDErrorInvalidBookmarkVersion;
    if (memcmp(b.uid, D.uid, 8) || b.title > D.ntitles) return kDVDErrorInvalidBookmarkForMedia;
    D.title = b.title; D.chapter = b.chapter; D.angle = b.angle; D.audio = b.audio; D.subpic = b.subpic; D.elapsed = b.elapsed;
    if (D.title) { fire(kDVDEventTitle, D.title, 0); fire(kDVDEventPTT, D.chapter, 0); }
    return 0;
}
OSStatus DVDGetBookmark(void *out, u32 *io) {
    NEED_MEDIA();
    if (!io) return paramErr;
    if (!out) { *io = BM_SIZE; return 0; }
    if (*io < BM_SIZE) { *io = BM_SIZE; return kDVDErrorInvalidBookmarkSize; }
    make_bm(out);
    *io = BM_SIZE;
    return 0;
}
OSStatus DVDGotoBookmark(void *in, u32 n) { NEED_MEDIA(); if (!in) return paramErr; return use_bm(in, n); }
OSStatus DVDSetLastPlayBookmark(void *in, u32 n) {
    NEED_MEDIA();
    if (!in) return paramErr;
    if (n != BM_SIZE) return kDVDErrorInvalidBookmarkSize;
    memcpy(D.last_bm, in, BM_SIZE);
    D.has_last_bm = 1;
    return 0;
}
OSStatus DVDGetLastPlayBookmark(void *out, u32 *io) {
    NEED_MEDIA();
    if (!io) return paramErr;
    if (!D.has_last_bm || memcmp(D.last_bm + 8, D.uid, 8)) return kDVDErrorNoValidBookmarkForLastPlay;
    if (!out) { *io = BM_SIZE; return 0; }
    if (*io < BM_SIZE) { *io = BM_SIZE; return kDVDErrorInvalidBookmarkSize; }
    memcpy(out, D.last_bm, BM_SIZE);
    *io = BM_SIZE;
    return 0;
}
OSStatus DVDClearLastPlayBookmark(void) { NEED_INIT(); D.has_last_bm = 0; return 0; }

/* ------------------------------------------------------------ callbacks de evento */
OSStatus DVDRegisterEventCallBack(dvd_event_cb fn, u32 *codes, u32 n, void *ref, void **out) {
    NEED_INIT();
    if (!fn || !codes || !n || !out || n > 32) return paramErr;
    for (int i = 0; i < MAX_CBS; i++) {
        dvd_cb_t *c = &D.cbs[i];
        if (c->used) continue;
        c->used = 1; c->fn = fn; c->ref = ref; c->ncodes = n;
        memcpy(c->codes, codes, n * sizeof *codes);
        *out = c;
        return 0;
    }
    return kDVDErrorSystem;
}
static dvd_cb_t *cb_of(void *ref) {
    for (int i = 0; i < MAX_CBS; i++) if ((void *)&D.cbs[i] == ref && D.cbs[i].used) return &D.cbs[i];
    return 0;
}
OSStatus DVDUnregisterEventCallBack(void *ref) {
    NEED_INIT();
    dvd_cb_t *c = cb_of(ref);
    if (!c) return kDVDErrorWrongParam;
    memset(c, 0, sizeof *c);
    return 0;
}
Boolean DVDIsRegisteredEventCallBack(void *ref) { return D.init && cb_of(ref) != 0; }

/*
 * mOS libSystem — ShazamKit: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o ShazamKit do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(SHErrorDomain, "com.apple.ShazamKit")
K(SHMediaItemAppleMusicID, "sh_appleMusicID")
K(SHMediaItemAppleMusicURL, "sh_appleMusicURL")
K(SHMediaItemArtist, "sh_artist")
K(SHMediaItemArtworkURL, "sh_artworkURL")
K(SHMediaItemConfidence, "sh_confidence")
K(SHMediaItemCreationDate, "sh_creationDate")
K(SHMediaItemExplicitContent, "sh_explicitContent")
K(SHMediaItemFrequencySkew, "sh_frequencySkew")
K(SHMediaItemFrequencySkewRanges, "sh_frequencySkewRanges")
K(SHMediaItemGenres, "sh_genres")
K(SHMediaItemISRC, "sh_isrc")
K(SHMediaItemMatchOffset, "sh_matchOffset")
K(SHMediaItemShazamID, "sh_shazamID")
K(SHMediaItemSubtitle, "sh_subtitle")
K(SHMediaItemTimeRanges, "sh_timeRanges")
K(SHMediaItemTitle, "sh_title")
K(SHMediaItemVideoURL, "sh_videoURL")
K(SHMediaItemWebURL, "sh_webURL")

/*
 * mOS libSystem — ImageIO: as chaves CFString do SDK público (CGImageProperties.h, CGImageSource.h,
 * CGImageDestination.h, CGImageAnimation.h, CGImageMetadata.h) que o imageio_cf.inc ainda não exportava.
 * Gerado da lista do MacOSX.sdk menos o que o libSystem já tinha (docs/graficos-texto-imagens.md).
 *
 * Valores: os do ImageIO da Apple. Nas propriedades de um grupo ({Exif}, {GPS}, {IPTC}, {DNG}, {CIFF}, {PNG},
 * {TIFF}, {MakerCanon}, {MakerNikon}, {8BIM}...) o texto é o nome do campo sem o prefixo do grupo (o nome da tag EXIF,
 * do campo IIM/XMP do IPTC, da tag DNG), com as exceções do ImageIO: GPS DestLat/DestLong/GPSVersion, ExifVersion,
 * DNGVersion, "Caption/Abstract", "Writer/Editor" e os Ci* do contato IPTC. Opções e chaves fora dos grupos valem o
 * próprio nome, como o ImageIO faz com as suas.
 * O leitor de EXIF (iio_exif.inc) preenche {Exif}, {TIFF} e {GPS} com estes mesmos textos.
 */
#include "foundation.h"

extern char iiok_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } iiok_cfconst_t;
#define K(var, text) \
    static iiok_cfconst_t var##_s = {iiok_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_s;

K(kCGImagePropertyPNGTransparency, "Transparency")

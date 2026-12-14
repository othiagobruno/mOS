/*
 * mOS libSystem — MediaToolbox: nomes legíveis de tipos e subtipos de mídia (MTFormatNames.h) e o registro dos leitores
 * de formato profissionais (MTProfessionalVideoWorkflow.h).
 *
 * MTCopyLocalizedNameForMediaType/SubType devolvem o nome do formato no idioma do sistema (o mOS fala pt-BR). Como no
 * macOS, o subtipo só tem nome dentro do tipo de mídia certo ('c608' é "CEA 608" em legendas ocultas, não em texto) e
 * o código sem nome conhecido volta como as quatro letras do próprio código ("vp09", "raw "). Os nomes de codec são os
 * nomes públicos dos formatos; a tabela é do mOS.
 */
#include "foundation.h"

id objc_retain(id o);

static id fourcc_str(u32 c) {
    char b[5];
    for (int i = 0; i < 4; i++) {
        char ch = (char)(c >> (24 - 8 * i));
        b[i] = ch >= 0x20 && ch < 0x7f ? ch : '?';
    }
    b[4] = 0;
    return cx_str(b);
}
#define FC(a, b, c, d) ((u32)(a) << 24 | (u32)(b) << 16 | (u32)(c) << 8 | (u32)(d))

static const struct { u32 type; const char *name; } tipos[] = {
    {FC('v', 'i', 'd', 'e'), "Vídeo"}, {FC('s', 'o', 'u', 'n'), "Som"}, {FC('t', 'e', 'x', 't'), "Texto"},
    {FC('c', 'l', 'c', 'p'), "Legendas Ocultas"}, {FC('s', 'b', 't', 'l'), "Legenda"},
    {FC('t', 'm', 'c', 'd'), "Código de Tempo"}, {FC('m', 'e', 't', 'a'), "Metadados"}, {FC('m', 'u', 'x', 'x'), "Muxed"},
    {FC('s', 'd', 's', 'm'), "MPEG-4 SDSM"}, {FC('o', 'd', 's', 'm'), "MPEG-4 ODSM"},
};

#define VIDE FC('v', 'i', 'd', 'e')
#define SOUN FC('s', 'o', 'u', 'n')
static const struct { u32 type, sub; const char *name; } subtipos[] = {
    /* vídeo */
    {VIDE, FC('a', 'v', 'c', '1'), "H.264"}, {VIDE, FC('a', 'v', 'c', '3'), "H.264 (parâmetros no fluxo)"},
    {VIDE, FC('h', 'v', 'c', '1'), "HEVC"}, {VIDE, FC('h', 'e', 'v', '1'), "HEVC (parâmetros no fluxo)"},
    {VIDE, FC('m', 'u', 'x', 'a'), "HEVC com Alfa"}, {VIDE, FC('d', 'v', 'h', '1'), "Dolby Vision HEVC"},
    {VIDE, FC('m', 'p', '4', 'v'), "Vídeo MPEG-4"}, {VIDE, FC('m', 'p', '2', 'v'), "Vídeo MPEG-2"},
    {VIDE, FC('h', '2', '6', '3'), "H.263"}, {VIDE, FC('j', 'p', 'e', 'g'), "Foto - JPEG"},
    {VIDE, FC('m', 'j', 'p', '2'), "JPEG 2000"}, {VIDE, FC('p', 'n', 'g', ' '), "PNG"}, {VIDE, FC('t', 'i', 'f', 'f'), "TIFF"},
    {VIDE, FC('a', 'p', 'c', 'n'), "Apple ProRes 422"}, {VIDE, FC('a', 'p', 'c', 'h'), "Apple ProRes 422 HQ"},
    {VIDE, FC('a', 'p', 'c', 's'), "Apple ProRes 422 LT"}, {VIDE, FC('a', 'p', 'c', 'o'), "Apple ProRes 422 Proxy"},
    {VIDE, FC('a', 'p', '4', 'h'), "Apple ProRes 4444"}, {VIDE, FC('a', 'p', '4', 'x'), "Apple ProRes 4444 XQ"},
    {VIDE, FC('a', 'p', 'r', 'n'), "Apple ProRes RAW"}, {VIDE, FC('a', 'p', 'r', 'h'), "Apple ProRes RAW HQ"},
    {VIDE, FC('i', 'c', 'o', 'd'), "Apple Intermediate Codec"},
    {VIDE, FC('d', 'v', 'c', ' '), "DV/DVCPRO - NTSC"}, {VIDE, FC('d', 'v', 'c', 'p'), "DV - PAL"},
    {VIDE, FC('c', 'v', 'i', 'd'), "Cinepak"}, {VIDE, FC('S', 'V', 'Q', '3'), "Sorenson Video 3"},
    {VIDE, FC('r', 'l', 'e', ' '), "Animação"}, {VIDE, FC('s', 'm', 'c', ' '), "Gráficos"}, {VIDE, FC('r', 'p', 'z', 'a'), "Vídeo"},
    {VIDE, FC('8', 'B', 'P', 'S'), "RGB planar"},
    {VIDE, FC('2', 'v', 'u', 'y'), "Y'CbCr 4:2:2 de 8 bits (Cb Y'0 Cr Y'1)"},
    {VIDE, FC('v', '2', '1', '0'), "Y'CbCr 4:2:2 de 10 bits"},
    {VIDE, FC('B', 'G', 'R', 'A'), "BGRA de 32 bits sem compressão"},
    {VIDE, FC('b', '1', '6', 'g'), "Cinza de 16 bits sem compressão"},
    /* som */
    {SOUN, FC('a', 'a', 'c', ' '), "MPEG-4 AAC"}, {SOUN, FC('p', 'a', 'a', 'c'), "MPEG-4 AAC"},
    {SOUN, FC('a', 'a', 'c', 'h'), "MPEG-4 HE AAC"}, {SOUN, FC('a', 'a', 'c', 'p'), "MPEG-4 HE AAC V2"},
    {SOUN, FC('a', 'a', 'c', 'l'), "MPEG-4 AAC Low Delay"}, {SOUN, FC('a', 'a', 'c', 'e'), "MPEG-4 AAC Enhanced Low Delay"},
    {SOUN, FC('a', 'a', 'c', 'f'), "MPEG-4 AAC Enhanced Low Delay with SBR"},
    {SOUN, FC('a', 'a', 'c', 'g'), "MPEG-4 AAC Enhanced Low Delay V2"}, {SOUN, FC('a', 'a', 'c', 's'), "MPEG Surround"},
    {SOUN, FC('u', 's', 'a', 'c'), "xHE-AAC"},
    {SOUN, FC('.', 'm', 'p', '1'), "MPEG Layer 1"}, {SOUN, FC('.', 'm', 'p', '2'), "MPEG Layer 2"},
    {SOUN, FC('.', 'm', 'p', '3'), "MPEG Layer 3"},
    {SOUN, FC('l', 'p', 'c', 'm'), "PCM Linear"}, {SOUN, FC('a', 'l', 'a', 'c'), "Apple Lossless"},
    {SOUN, FC('a', 'c', '-', '3'), "Dolby Digital"}, {SOUN, FC('p', 'a', 'c', '3'), "Dolby Digital"},
    {SOUN, FC('e', 'c', '-', '3'), "Dolby Digital Plus"}, {SOUN, FC('o', 'p', 'u', 's'), "Opus"},
    {SOUN, FC('f', 'l', 'a', 'c'), "FLAC"}, {SOUN, FC('a', 'p', 'a', 'c'), "APAC"}, {SOUN, FC('i', 'l', 'b', 'c'), "iLBC"},
    {SOUN, FC('i', 'm', 'a', '4'), "IMA 4:1"}, {SOUN, FC('u', 'l', 'a', 'w'), "μ-Law 2:1"}, {SOUN, FC('a', 'l', 'a', 'w'), "A-Law 2:1"},
    {SOUN, FC('s', 'a', 'm', 'r'), "AMR Narrowband"}, {SOUN, FC('s', 'a', 'w', 'b'), "AMR Wideband"},
    {SOUN, FC('Q', 'c', 'l', 'p'), "Qualcomm PureVoice"}, {SOUN, FC('Q', 'D', 'M', '2'), "QDesign Music 2"},
    {SOUN, FC('M', 'A', 'C', '3'), "MACE 3:1"}, {SOUN, FC('M', 'A', 'C', '6'), "MACE 6:1"},
    /* texto, legendas, código de tempo e metadados */
    {FC('t', 'e', 'x', 't'), FC('t', 'e', 'x', 't'), "Texto do QuickTime"}, {FC('t', 'e', 'x', 't'), FC('t', 'x', '3', 'g'), "Texto 3GPP"},
    {FC('c', 'l', 'c', 'p'), FC('c', '6', '0', '8'), "CEA 608"}, {FC('c', 'l', 'c', 'p'), FC('c', '7', '0', '8'), "CEA 708"},
    {FC('s', 'b', 't', 'l'), FC('t', 'x', '3', 'g'), "Legenda"},
    {FC('t', 'm', 'c', 'd'), FC('t', 'm', 'c', 'd'), "Código de Tempo"},
    {FC('m', 'e', 't', 'a'), FC('m', 'e', 'b', 'x'), "Metadados Programados"},
};

id MTCopyLocalizedNameForMediaType(u32 mediaType) {
    for (unsigned i = 0; i < sizeof tipos / sizeof tipos[0]; i++)
        if (tipos[i].type == mediaType) return objc_retain(cx_str(tipos[i].name));
    return objc_retain(fourcc_str(mediaType));
}
id MTCopyLocalizedNameForMediaSubType(u32 mediaType, u32 mediaSubType) {
    for (unsigned i = 0; i < sizeof subtipos / sizeof subtipos[0]; i++)
        if (subtipos[i].type == mediaType && subtipos[i].sub == mediaSubType) return objc_retain(cx_str(subtipos[i].name));
    return objc_retain(fourcc_str(mediaSubType));
}

/* Os leitores de formato profissionais (MXF e afins) são pacotes da Apple instalados com apps profissionais; o mOS
 * não tem nenhum, então não há leitor a registrar e o AVAsset segue com os formatos que o mOS lê (como no macOS sem
 * esses pacotes). O mesmo vale para VTRegisterProfessionalVideoWorkflowVideoDecoders (openbot_vt.c). */
void MTRegisterProfessionalVideoWorkflowFormatReaders(void) {}

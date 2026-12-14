/*
 * mOS — o que o overlay Swift do MusicUnderstanding (../MusicUnderstandingOnda9*.swift) precisa e o módulo AVFoundation
 * do mOS ainda não declara: o -URL do AVURLAsset (userland/libsystem/avfaudio.c). Fica numa categoria do AVAsset com
 * nome privado; o overlay só chama depois de -respondsToSelector:@selector(URL), como num AVAsset que não é de URL.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <AVFoundation_mos.h>

NS_ASSUME_NONNULL_BEGIN

@interface AVAsset (MOSMusicUnderstandingURL)
@property (nonatomic, readonly, copy, nullable) NSURL *URL __attribute__((swift_name("__mosMUURL")));
@end

NS_ASSUME_NONNULL_END

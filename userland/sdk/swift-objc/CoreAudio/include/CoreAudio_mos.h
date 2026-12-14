/*
 * mOS — os tipos do CoreAudioTypes que o overlay Swift do CoreAudio (../CoreAudio.swift) usa, com o nome e o layout
 * da Apple: AudioBuffer { mNumberChannels, mDataByteSize, mData } (16 bytes) e AudioBufferList { mNumberBuffers,
 * mBuffers[1] } de tamanho variável. São structs com nome (struct AudioBuffer), como no SDK, para o Swift mangar
 * So11AudioBufferV / So15AudioBufferListV, os nomes que os apps importam.
 * Só o overlay Swift lê este cabeçalho: os apps foram compilados contra o SDK da Apple.
 */
#pragma once
#include <stdint.h>

#pragma clang assume_nonnull begin

struct AudioBuffer {
    uint32_t mNumberChannels;
    uint32_t mDataByteSize;
    void *_Nullable mData;
};
typedef struct AudioBuffer AudioBuffer;

struct AudioBufferList {
    uint32_t mNumberBuffers;
    AudioBuffer mBuffers[1];
};
typedef struct AudioBufferList AudioBufferList;

#pragma clang assume_nonnull end

/* onda 11: tipos e funções do HAL para as classes AudioHardware* (CoreAudio_onda11.h) */
#include "CoreAudio_onda11.h"

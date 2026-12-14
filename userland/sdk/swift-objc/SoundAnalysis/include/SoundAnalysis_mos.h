/*
 * mOS — a parte ObjC/C do SoundAnalysis que o overlay Swift (../SoundAnalysisOnda7.swift) usa: o CMTime/CMTimeRange do
 * CoreMedia_mos.h (So6CMTimea / So11CMTimeRangea nos nomes mangled, os mesmos do SDK). O libSystem do mOS não tem as
 * classes SN* (não há classificador de som); só o overlay Swift lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>
#include <CoreMedia_mos.h>

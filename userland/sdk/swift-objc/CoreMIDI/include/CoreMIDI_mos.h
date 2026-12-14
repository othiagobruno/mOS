/*
 * mOS — a parte C do CoreMIDI que o overlay Swift (../*.swift) usa, com os nomes, o layout (pack 4) e os tipos do
 * MIDIServices.h do SDK da Apple, para os nomes mangled saírem iguais ($sSo10MIDIPacketV8CoreMIDIE...,
 * $sSo13MIDIEventListV8CoreMIDIE...). As funções são as do libSystem do mOS (coremidi.c). Só o overlay Swift lê este
 * cabeçalho: os apps foram compilados contra o SDK da Apple. Declara só o que o overlay usa.
 */
#pragma once
#include <MacTypes.h>
#include <CoreFoundation/CoreFoundation.h>

typedef UInt64 MIDITimeStamp;
typedef SInt32 MIDIUniqueID;

typedef CF_ENUM(SInt32, MIDIProtocolID) {
    kMIDIProtocol_1_0 = 1,
    kMIDIProtocol_2_0 = 2,
};

#pragma pack(push, 4)
struct MIDIEventPacket {
    MIDITimeStamp timeStamp;
    UInt32 wordCount;
    UInt32 words[64];
};
typedef struct MIDIEventPacket MIDIEventPacket;

struct MIDIEventList {
    MIDIProtocolID protocol;
    UInt32 numPackets;
    MIDIEventPacket packet[1];
};
typedef struct MIDIEventList MIDIEventList;

struct MIDIPacket {
    MIDITimeStamp timeStamp;
    UInt16 length;
    UInt8 data[256];
};
typedef struct MIDIPacket MIDIPacket;

struct MIDIPacketList {
    UInt32 numPackets;
    MIDIPacket packet[1];
};
typedef struct MIDIPacketList MIDIPacketList;
#pragma pack(pop)

extern MIDIPacket *MIDIPacketListInit(MIDIPacketList *pktlist);
extern MIDIPacket *MIDIPacketListAdd(MIDIPacketList *pktlist, unsigned long listSize, MIDIPacket *curPacket,
                                     MIDITimeStamp time, unsigned long nData, const UInt8 *data);
extern MIDIEventPacket *MIDIEventListInit(MIDIEventList *evtlist, MIDIProtocolID protocol);
extern MIDIEventPacket *MIDIEventListAdd(MIDIEventList *evtlist, unsigned long listSize, MIDIEventPacket *curPacket,
                                         MIDITimeStamp time, unsigned long wordCount, const UInt32 *words);

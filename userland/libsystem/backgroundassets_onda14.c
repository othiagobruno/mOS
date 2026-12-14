/*
 * mOS libSystem — BackgroundAssets (onda 14): as prioridades de download (BADownloaderPriority, um NSInteger que o
 * Swift importa como BADownload.Priority). Os valores são os do BackgroundAssets do macOS (lidos do framework no Mac):
 * mínima -1000, padrão 0, máxima 1000. O overlay Swift (userland/sdk/swift-objc/BackgroundAssets) usa a padrão e a
 * máxima no download dos pacotes de recursos; os apps ObjC as leem direto.
 */

const long BADownloaderPriorityMin = -1000;
const long BADownloaderPriorityDefault = 0;
const long BADownloaderPriorityMax = 1000;

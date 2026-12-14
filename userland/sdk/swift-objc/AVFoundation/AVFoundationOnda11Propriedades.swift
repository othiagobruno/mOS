// mOS — onda 11: o resto das propriedades assíncronas do AVFoundation (AVPartialAsyncProperty), com os nomes do
// SDK da Apple. Cada propriedade lê o getter ObjC do libSystem (avfaudio.c, avmetadata.c, avcomposition.c). Quando o
// libSystem ainda não tem o getter (só depois de -respondsToSelector:), a propriedade devolve o que o macOS devolve
// para um arquivo local sem essa informação: listas vazias, nil, taxa e volume 1, transformação identidade, tempo
// inválido (CMTime.invalid), ou o valor derivado do que o asset já sabe (tipo de mídia, taxa de quadros, tamanho do
// arquivo). As classes que o libSystem não define (AVMovie, AVFragmentedAsset...) não chegam a ter instância no mOS.
import Foundation
@_exported import AVFoundation.Onda11
import CoreMedia
import CoreGraphics

// ---------------------------------------------------------------- ajudantes

@inline(__always)
internal func _avmosTem(_ o: NSObject, _ sel: String) -> Bool { o.responds(to: Selector(sel)) }

internal func _avmosLista<T: AnyObject>(_ a: NSArray?, _: T.Type) -> [T] {
    guard let a = a else { return [] }
    return [AnyObject]._unconditionallyBridgeFromObjectiveC(a).map { unsafeDowncast($0, to: T.self) }
}

internal func _avmosStrings<T: RawRepresentable>(_ a: NSArray?, _: T.Type) -> [T] where T.RawValue == NSString {
    guard let a = a else { return [] }
    return [AnyObject]._unconditionallyBridgeFromObjectiveC(a).compactMap { o in
        (o as? NSString).flatMap { T(rawValue: $0) }
    }
}

@inline(__always)
internal func _avmosS(_ ns: NSString?) -> String? { ns.map { String._unconditionallyBridgeFromObjectiveC($0) } }

@inline(__always)
internal func _avmosURL(_ u: NSURL?) -> URL? { u.map { URL._unconditionallyBridgeFromObjectiveC($0) } }

extension AVMetadataExtraAttributeKey: Hashable {
    public static func == (a: AVMetadataExtraAttributeKey, b: AVMetadataExtraAttributeKey) -> Bool {
        a.rawValue.isEqual(b.rawValue)
    }
    public func hash(into h: inout Hasher) { h.combine(rawValue.hash) }
}

/// O tamanho em bytes do arquivo de um AVURLAsset local (nil fora de arquivo local).
internal func _avmosBytesDoArquivo(_ asset: AVAsset) -> Int64? {
    guard asset.isKind(of: AVURLAsset.self) else { return nil }
    guard let url = _avmosURL(unsafeDowncast(asset, to: AVURLAsset.self).url), url.isFileURL,
          let at = try? FileManager.default.attributesOfItem(atPath: url.path),
          let n = at[.size] as? NSNumber else { return nil }
    return n.int64Value
}

/// A fatia do arquivo que cabe a uma faixa: os bytes do arquivo divididos pela duração das faixas.
internal func _avmosBytesDaFaixa(_ t: AVAssetTrack) -> Int64? {
    guard _avmosTem(t, "asset"), let asset = t.value(forKey: "asset") as? AVAsset,
          let total = _avmosBytesDoArquivo(asset) else { return nil }
    let faixas = _avmosLista(asset.tracks as NSArray, AVAssetTrack.self)
    let soma = faixas.reduce(0.0) { $0 + max(0, CMTimeGetSeconds($1.timeRange.duration)) }
    let minha = max(0, CMTimeGetSeconds(t.timeRange.duration))
    if soma > 0, minha.isFinite, soma.isFinite { return Int64(Double(total) * minha / soma) }
    return faixas.isEmpty ? total : total / Int64(faixas.count)
}

internal func _avmosTipoDeMidia(_ t: AVAssetTrack) -> String {
    guard _avmosTem(t, "mediaType") else { return "" }
    return _avmosS(t.mediaType.rawValue) ?? ""
}

// ---------------------------------------------------------------- AVAsset

extension AVPartialAsyncProperty where Root: AVAsset {
    public static var preferredRate: AVAsyncProperty<Root, Float> {
        AVAsyncProperty(key: "preferredRate") { _avmosTem($0, "preferredRate") ? $0.preferredRate : 1.0 }
    }

    public static var preferredVolume: AVAsyncProperty<Root, Float> {
        AVAsyncProperty(key: "preferredVolume") { _avmosTem($0, "preferredVolume") ? $0.preferredVolume : 1.0 }
    }

    public static var preferredTransform: AVAsyncProperty<Root, CGAffineTransform> {
        AVAsyncProperty(key: "preferredTransform") {
            _avmosTem($0, "preferredTransform") ? $0.preferredTransform : CGAffineTransform(a: 1, b: 0, c: 0, d: 1, tx: 0, ty: 0)
        }
    }

    /// Só faz sentido em transmissão ao vivo; num arquivo é inválido, como no macOS.
    public static var minimumTimeOffsetFromLive: AVAsyncProperty<Root, CMTime> {
        AVAsyncProperty(key: "minimumTimeOffsetFromLive") {
            _avmosTem($0, "minimumTimeOffsetFromLive") ? $0.minimumTimeOffsetFromLive : CMTime.invalid
        }
    }

    public static var providesPreciseDurationAndTiming: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "providesPreciseDurationAndTiming") {
            _avmosTem($0, "providesPreciseDurationAndTiming") ? $0.providesPreciseDurationAndTiming : false
        }
    }

    public static var trackGroups: AVAsyncProperty<Root, [AVAssetTrackGroup]> {
        AVAsyncProperty(key: "trackGroups") {
            _avmosTem($0, "trackGroups") ? _avmosLista($0.trackGroups as NSArray, AVAssetTrackGroup.self) : []
        }
    }

    /// O item de metadado de data de criação, procurado no commonMetadata quando o libSystem não tem o getter.
    public static var creationDate: AVAsyncProperty<Root, AVMetadataItem?> {
        AVAsyncProperty(key: "creationDate") { a in
            if _avmosTem(a, "creationDate") { return a.creationDate }
            guard _avmosTem(a, "commonMetadata") else { return nil }
            return _avmosLista(a.commonMetadata as NSArray, AVMetadataItem.self).first {
                _avmosS($0.commonKey?.rawValue) == "creationDate"
            }
        }
    }

    public static var lyrics: AVAsyncProperty<Root, String?> {
        AVAsyncProperty(key: "lyrics") { _avmosTem($0, "lyrics") ? _avmosS($0.lyrics) : nil }
    }

    public static var commonMetadata: AVAsyncProperty<Root, [AVMetadataItem]> {
        AVAsyncProperty(key: "commonMetadata") {
            _avmosTem($0, "commonMetadata") ? _avmosLista($0.commonMetadata as NSArray, AVMetadataItem.self) : []
        }
    }

    public static var metadata: AVAsyncProperty<Root, [AVMetadataItem]> {
        AVAsyncProperty(key: "metadata") {
            _avmosTem($0, "metadata") ? _avmosLista($0.metadata as NSArray, AVMetadataItem.self) : []
        }
    }

    public static var availableMetadataFormats: AVAsyncProperty<Root, [AVMetadataFormat]> {
        AVAsyncProperty(key: "availableMetadataFormats") {
            _avmosTem($0, "availableMetadataFormats")
                ? _avmosStrings($0.availableMetadataFormats as NSArray, AVMetadataFormat.self) : []
        }
    }

    public static var availableChapterLocales: AVAsyncProperty<Root, [Locale]> {
        AVAsyncProperty(key: "availableChapterLocales") { a in
            guard _avmosTem(a, "availableChapterLocales") else { return [] }
            return [AnyObject]._unconditionallyBridgeFromObjectiveC(a.availableChapterLocales as NSArray).compactMap {
                ($0 as? NSLocale).map { Locale(identifier: _avmosS($0.localeIdentifier) ?? "") }
            }
        }
    }

    public static var availableMediaCharacteristicsWithMediaSelectionOptions: AVAsyncProperty<Root, [AVMediaCharacteristic]> {
        AVAsyncProperty(key: "availableMediaCharacteristicsWithMediaSelectionOptions") {
            _avmosTem($0, "availableMediaCharacteristicsWithMediaSelectionOptions")
                ? _avmosStrings($0.availableMediaCharacteristicsWithMediaSelectionOptions as NSArray, AVMediaCharacteristic.self)
                : []
        }
    }

    public static var allMediaSelections: AVAsyncProperty<Root, [AVMediaSelection]> {
        AVAsyncProperty(key: "allMediaSelections") {
            _avmosTem($0, "allMediaSelections") ? _avmosLista($0.allMediaSelections as NSArray, AVMediaSelection.self) : []
        }
    }

    public static var hasProtectedContent: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "hasProtectedContent") { _avmosTem($0, "hasProtectedContent") ? $0.hasProtectedContent : false }
    }

    public static var canContainFragments: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "canContainFragments") { _avmosTem($0, "canContainFragments") ? $0.canContainFragments : false }
    }

    public static var containsFragments: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "containsFragments") { _avmosTem($0, "containsFragments") ? $0.containsFragments : false }
    }

    /// Só existe em arquivo fragmentado; nos outros é inválido, como no macOS.
    public static var overallDurationHint: AVAsyncProperty<Root, CMTime> {
        AVAsyncProperty(key: "overallDurationHint") {
            _avmosTem($0, "overallDurationHint") ? $0.overallDurationHint : CMTime.invalid
        }
    }

    /// Sem o getter, o que o libSystem consegue tocar ele também lê, exporta e compõe.
    public static var isExportable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "exportable") { _avmosTem($0, "isExportable") ? $0.isExportable : $0.isPlayable }
    }

    public static var isReadable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "readable") { _avmosTem($0, "isReadable") ? $0.isReadable : $0.isPlayable }
    }

    public static var isComposable: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "composable") { _avmosTem($0, "isComposable") ? $0.isComposable : $0.isPlayable }
    }

    /// O mOS não tem a fototeca nem AirPlay: falso, como num Mac sem esses serviços.
    public static var isCompatibleWithSavedPhotosAlbum: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "compatibleWithSavedPhotosAlbum") {
            _avmosTem($0, "isCompatibleWithSavedPhotosAlbum") ? $0.isCompatibleWithSavedPhotosAlbum : false
        }
    }

    public static var isCompatibleWithAirPlayVideo: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "compatibleWithAirPlayVideo") {
            _avmosTem($0, "isCompatibleWithAirPlayVideo") ? $0.isCompatibleWithAirPlayVideo : false
        }
    }

    /// Os arquivos do asset: o próprio arquivo de um AVURLAsset local.
    public static var constituentFileURLs: AVAsyncProperty<Root, [URL]> {
        AVAsyncProperty(key: "constituentFileURLs") { a in
            guard a.isKind(of: AVURLAsset.self) else { return [] }
            guard let u = _avmosURL(unsafeDowncast(a, to: AVURLAsset.self).url) else { return [] }
            return u.isFileURL ? [u] : []
        }
    }
}

// ---------------------------------------------------------------- AVURLAsset e as subclasses com faixas tipadas

extension AVPartialAsyncProperty where Root: AVURLAsset {
    public static var tracks: AVAsyncProperty<Root, [AVAssetTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVAssetTrack.self) }
    }

    public static var sidecarURL: AVAsyncProperty<Root, URL?> {
        AVAsyncProperty(key: "sidecarURL") { _avmosTem($0, "sidecarURL") ? _avmosURL($0.sidecarURL) : nil }
    }

    /// Variantes só existem em HLS; o mOS toca arquivos: lista vazia.
    public static var variants: AVAsyncProperty<Root, [AVAssetVariant]> {
        AVAsyncProperty(key: "variants") {
            _avmosTem($0, "variants") ? _avmosLista($0.variants as NSArray, AVAssetVariant.self) : []
        }
    }
}

extension AVPartialAsyncProperty where Root: AVComposition {
    public static var tracks: AVAsyncProperty<Root, [AVCompositionTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVCompositionTrack.self) }
    }
}

extension AVPartialAsyncProperty where Root: AVMutableComposition {
    public static var tracks: AVAsyncProperty<Root, [AVMutableCompositionTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVMutableCompositionTrack.self) }
    }
}

extension AVPartialAsyncProperty where Root: AVMovie {
    public static var tracks: AVAsyncProperty<Root, [AVMovieTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVMovieTrack.self) }
    }
}

extension AVPartialAsyncProperty where Root: AVMutableMovie {
    public static var tracks: AVAsyncProperty<Root, [AVMutableMovieTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVMutableMovieTrack.self) }
    }
}

extension AVPartialAsyncProperty where Root: AVFragmentedAsset {
    public static var tracks: AVAsyncProperty<Root, [AVFragmentedAssetTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVFragmentedAssetTrack.self) }
    }
}

extension AVPartialAsyncProperty where Root: AVFragmentedMovie {
    public static var tracks: AVAsyncProperty<Root, [AVFragmentedMovieTrack]> {
        AVAsyncProperty(key: "tracks") { _avmosLista($0.tracks as NSArray, AVFragmentedMovieTrack.self) }
    }
}

// ---------------------------------------------------------------- AVAssetTrack

extension AVPartialAsyncProperty where Root: AVAssetTrack {
    public static var isSelfContained: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "selfContained") { _avmosTem($0, "isSelfContained") ? $0.isSelfContained : true }
    }

    /// Sem o getter: a fatia do arquivo local que cabe à faixa (pela duração).
    public static var totalSampleDataLength: AVAsyncProperty<Root, Int64> {
        AVAsyncProperty(key: "totalSampleDataLength") { t in
            if _avmosTem(t, "totalSampleDataLength") { return Int64(t.totalSampleDataLength) }
            return _avmosBytesDaFaixa(t) ?? 0
        }
    }

    /// Sem o getter: as características que o tipo de mídia da faixa implica.
    public static var mediaCharacteristics: AVAsyncProperty<Root, [AVMediaCharacteristic]> {
        AVAsyncProperty(key: "mediaCharacteristics") { t in
            if _avmosTem(t, "mediaCharacteristics") {
                return _avmosStrings(t.mediaCharacteristics as NSArray, AVMediaCharacteristic.self)
            }
            switch _avmosTipoDeMidia(t) {
            case "vide": return [AVMediaCharacteristic(rawValue: "AVMediaCharacteristicVisual"),
                                 AVMediaCharacteristic(rawValue: "AVMediaCharacteristicFrameBased")]
            case "soun": return [AVMediaCharacteristic(rawValue: "AVMediaCharacteristicAudible")]
            case "sbtl", "text", "clcp": return [AVMediaCharacteristic(rawValue: "AVMediaCharacteristicLegible")]
            case "auxv": return [AVMediaCharacteristic(rawValue: "AVMediaCharacteristicVisual")]
            default: return []
            }
        }
    }

    /// Sem o getter: os bits da fatia do arquivo pela duração da faixa.
    public static var estimatedDataRate: AVAsyncProperty<Root, Float> {
        AVAsyncProperty(key: "estimatedDataRate") { t in
            if _avmosTem(t, "estimatedDataRate") { return t.estimatedDataRate }
            let s = CMTimeGetSeconds(t.timeRange.duration)
            guard let b = _avmosBytesDaFaixa(t), s.isFinite, s > 0 else { return 0 }
            return Float(Double(b) * 8 / s)
        }
    }

    public static var languageCode: AVAsyncProperty<Root, String?> {
        AVAsyncProperty(key: "languageCode") { _avmosTem($0, "languageCode") ? _avmosS($0.languageCode) : nil }
    }

    public static var extendedLanguageTag: AVAsyncProperty<Root, String?> {
        AVAsyncProperty(key: "extendedLanguageTag") { _avmosTem($0, "extendedLanguageTag") ? _avmosS($0.extendedLanguageTag) : nil }
    }

    public static var preferredVolume: AVAsyncProperty<Root, Float> {
        AVAsyncProperty(key: "preferredVolume") { _avmosTem($0, "preferredVolume") ? $0.preferredVolume : 1.0 }
    }

    public static var hasAudioSampleDependencies: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "hasAudioSampleDependencies") {
            _avmosTem($0, "hasAudioSampleDependencies") ? $0.hasAudioSampleDependencies : false
        }
    }

    /// Sem o getter: um quadro na taxa nominal, na escala de tempo da faixa; sem taxa, inválido.
    public static var minFrameDuration: AVAsyncProperty<Root, CMTime> {
        AVAsyncProperty(key: "minFrameDuration") { t in
            if _avmosTem(t, "minFrameDuration") { return t.minFrameDuration }
            let fps = Double(t.nominalFrameRate)
            guard fps > 0 else { return CMTime.invalid }
            let escala = t.naturalTimeScale > 0 ? t.naturalTimeScale : 600
            return CMTimeMakeWithSeconds(1.0 / fps, escala)
        }
    }

    public static var requiresFrameReordering: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "requiresFrameReordering") {
            _avmosTem($0, "requiresFrameReordering") ? $0.requiresFrameReordering : false
        }
    }

    public static var segments: AVAsyncProperty<Root, [AVAssetTrackSegment]> {
        AVAsyncProperty(key: "segments") {
            _avmosTem($0, "segments") ? _avmosLista($0.segments as NSArray, AVAssetTrackSegment.self) : []
        }
    }

    public static var commonMetadata: AVAsyncProperty<Root, [AVMetadataItem]> {
        AVAsyncProperty(key: "commonMetadata") {
            _avmosTem($0, "commonMetadata") ? _avmosLista($0.commonMetadata as NSArray, AVMetadataItem.self) : []
        }
    }

    public static var metadata: AVAsyncProperty<Root, [AVMetadataItem]> {
        AVAsyncProperty(key: "metadata") {
            _avmosTem($0, "metadata") ? _avmosLista($0.metadata as NSArray, AVMetadataItem.self) : []
        }
    }

    public static var availableMetadataFormats: AVAsyncProperty<Root, [AVMetadataFormat]> {
        AVAsyncProperty(key: "availableMetadataFormats") {
            _avmosTem($0, "availableMetadataFormats")
                ? _avmosStrings($0.availableMetadataFormats as NSArray, AVMetadataFormat.self) : []
        }
    }

    public static var availableTrackAssociationTypes: AVAsyncProperty<Root, [AVAssetTrack.AssociationType]> {
        AVAsyncProperty(key: "availableTrackAssociationTypes") {
            _avmosTem($0, "availableTrackAssociationTypes")
                ? _avmosStrings($0.availableTrackAssociationTypes as NSArray, AVAssetTrack.AssociationType.self) : []
        }
    }

    /// O mOS não tem AVSampleCursor: falso, como numa faixa que não oferece cursores.
    public static var canProvideSampleCursors: AVAsyncProperty<Root, Bool> {
        AVAsyncProperty(key: "canProvideSampleCursors") {
            _avmosTem($0, "canProvideSampleCursors") ? $0.canProvideSampleCursors : false
        }
    }
}

// ---------------------------------------------------------------- AVMetadataItem

extension AVPartialAsyncProperty where Root: AVMetadataItem {
    public static var value: AVAsyncProperty<Root, (NSCopying & NSObjectProtocol)?> {
        AVAsyncProperty(key: "value") { $0.value }
    }

    public static var stringValue: AVAsyncProperty<Root, String?> {
        AVAsyncProperty(key: "stringValue") { _avmosS($0.stringValue) }
    }

    public static var numberValue: AVAsyncProperty<Root, NSNumber?> {
        AVAsyncProperty(key: "numberValue") { $0.numberValue }
    }

    public static var dateValue: AVAsyncProperty<Root, Date?> {
        AVAsyncProperty(key: "dateValue") { $0.dateValue.map { Date._unconditionallyBridgeFromObjectiveC($0) } }
    }

    public static var dataValue: AVAsyncProperty<Root, Data?> {
        AVAsyncProperty(key: "dataValue") { $0.dataValue.map { Data._unconditionallyBridgeFromObjectiveC($0) } }
    }

    public static var extraAttributes: AVAsyncProperty<Root, [AVMetadataExtraAttributeKey: Any]?> {
        AVAsyncProperty(key: "extraAttributes") { $0.extraAttributes.map { [AVMetadataExtraAttributeKey: Any]._unconditionallyBridgeFromObjectiveC($0) } }
    }
}

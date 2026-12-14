// mOS — overlay Swift do Cinematic (onda 13): o ativo cinemático (as trilhas de vídeo, disparidade e metadados), a
// composição feita dele, a configuração de pré-processamento e o áudio espacial do ativo.
//
// Como as trilhas são reconhecidas: a trilha de metadados cinemáticos é a de metadados cujo format description tem um
// identificador com "cinematic" (sem diferenciar caixa); a de tempos de quadro é a que, entre elas, tem "timing" no
// identificador (sem uma assim, a própria trilha de metadados). A de disparidade é a trilha de vídeo de formato de
// disparidade ou profundidade ('hdis', 'fdis', 'hdep', 'fdep') ou, sem isso, a de vídeo desligada; a principal é a
// primeira de vídeo ligada. Sem as três, o ativo não é cinemático (CNCinematicError.incomplete, como no macOS 27.2).
// Enquanto o AVAssetTrack do libSystem não tiver -formatDescriptions, vale só a parte estrutural: duas trilhas de
// vídeo (uma ligada, outra desligada) e uma trilha de metadados.
import AVFoundation
import CoreMedia
import Foundation

internal func _cnTexto(_ ns: NSString?) -> String {
    return ns.map { String._unconditionallyBridgeFromObjectiveC($0) } ?? ""
}

internal func _cnTipoDeMidia(_ t: AVAssetTrack) -> String {
    return _cnTexto(t.mediaType.rawValue)
}

internal func _cnLista<T: AnyObject>(_ a: NSArray?, _: T.Type) -> [T] {
    guard let a = a else {
        return []
    }
    return [AnyObject]._unconditionallyBridgeFromObjectiveC(a).map { unsafeDowncast($0, to: T.self) }
}

internal func _cnFaixas(_ asset: AVAsset) -> [AVAssetTrack] {
    return _cnLista(asset.tracks as NSArray, AVAssetTrack.self)
}

internal func _cnFormatos(_ t: AVAssetTrack) -> [CMFormatDescription] {
    guard t.responds(to: Selector(("formatDescriptions"))) else {
        return []
    }
    return [AnyObject]._unconditionallyBridgeFromObjectiveC(t.formatDescriptions).map {
        unsafeBitCast($0, to: CMFormatDescription.self)
    }
}

internal func _cnIdentificadores(_ t: AVAssetTrack) -> [String] {
    var saida: [String] = []
    for f in _cnFormatos(t) {
        guard let ids = CMMetadataFormatDescriptionGetIdentifiers(f) else {
            continue
        }
        for o in [AnyObject]._unconditionallyBridgeFromObjectiveC(unsafeBitCast(ids, to: NSArray.self)) {
            if let s = o as? NSString {
                saida.append(_cnTexto(s).lowercased())
            }
        }
    }
    return saida
}

internal let _cnSubtiposDisparidade: Set<FourCharCode> = [0x6864_6973, 0x6664_6973, 0x6864_6570, 0x6664_6570]

// os papéis das trilhas do ativo cinemático
internal struct _CNTrilhas {
    var video: AVAssetTrack
    var disparidade: AVAssetTrack
    var metadados: AVAssetTrack
    var tempos: AVAssetTrack
    var outrasCinematicas: [AVAssetTrack]
}

internal func _cnReconhecer(_ asset: AVAsset) -> _CNTrilhas? {
    let trilhas = _cnFaixas(asset)
    let videos = trilhas.filter { _cnTipoDeMidia($0) == "vide" }
    let metas = trilhas.filter { _cnTipoDeMidia($0) == "meta" }
    let comFormato = metas.contains { !_cnFormatos($0).isEmpty }
    var cinematicas = metas
    if comFormato {
        cinematicas = metas.filter { _cnIdentificadores($0).contains { $0.contains("cinematic") } }
    }
    guard let primeiraMeta = cinematicas.first(where: { t in !_cnIdentificadores(t).contains { $0.contains("timing") } })
            ?? cinematicas.first else {
        return nil
    }
    let tempos = cinematicas.first { t in _cnIdentificadores(t).contains { $0.contains("timing") } } ?? primeiraMeta
    let porFormato = videos.first { t in
        _cnFormatos(t).contains { _cnSubtiposDisparidade.contains(CMFormatDescriptionGetMediaSubType($0)) }
    }
    guard let disparidade = porFormato ?? videos.first(where: { !$0.isEnabled }),
          let video = videos.first(where: { $0 !== disparidade && $0.isEnabled }) ?? videos.first(where: { $0 !== disparidade })
    else {
        return nil
    }
    let outras = cinematicas.filter { $0 !== primeiraMeta && $0 !== tempos }
    return _CNTrilhas(video: video, disparidade: disparidade, metadados: primeiraMeta, tempos: tempos,
                      outrasCinematicas: outras)
}

// MARK: - configuração de pré-processamento

@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
public class CNAssetPreprocessConfiguration {
    internal var _referenciar = false
    internal let _destino: URL

    public init(destinationAssetURL: URL) {
        _destino = destinationAssetURL
    }

    // padrão false (medido no macOS 27.2): o ativo de destino copia as amostras em vez de apontar para o original
    public var referenceSourceAssetTracks: Bool {
        get {
            return _referenciar
        }
        set {
            _referenciar = newValue
        }
    }

    public var destinationAssetURL: URL {
        return _destino
    }
}

// MARK: - ativo cinemático

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNAssetInfo {
    final public let asset: AVAsset
    internal let _trilhas: _CNTrilhas

    internal init(_asset: AVAsset, trilhas: _CNTrilhas) {
        asset = _asset
        _trilhas = trilhas
    }

    public init(asset: AVAsset) async throws {
        guard let t = _cnReconhecer(asset) else {
            throw _cnErro(.incomplete)
        }
        self.asset = asset
        _trilhas = t
    }

    public class func isCinematic(asset: AVAsset) async -> Bool {
        return _cnReconhecer(asset) != nil
    }

    public var allCinematicTracks: [AVAssetTrack] {
        var lista = [_trilhas.video, _trilhas.disparidade, _trilhas.metadados]
        for t in [_trilhas.tempos] + _trilhas.outrasCinematicas where !lista.contains(where: { $0 === t }) {
            lista.append(t)
        }
        return lista
    }

    public var cinematicVideoTrack: AVAssetTrack {
        return _trilhas.video
    }

    public var cinematicDisparityTrack: AVAssetTrack {
        return _trilhas.disparidade
    }

    public var cinematicMetadataTrack: AVAssetTrack {
        return _trilhas.metadados
    }

    public var timeRange: CMTimeRange {
        return _trilhas.video.timeRange
    }

    public var naturalSize: CGSize {
        return _trilhas.video.naturalSize
    }

    // o tamanho depois da transformação preferida (largura e altura trocam numa rotação de 90°)
    public var preferredSize: CGSize {
        let t = _trilhas.video.preferredTransform
        let s = _trilhas.video.naturalSize
        let w = s.width * t.a + s.height * t.c
        let h = s.width * t.b + s.height * t.d
        return CGSize(width: abs(w), height: abs(h))
    }

    public var preferredTransform: CGAffineTransform {
        return _trilhas.video.preferredTransform
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension CNAssetInfo {
    public var frameTimingTrack: AVAssetTrack {
        return _trilhas.tempos
    }

    public var videoCompositionTracks: [AVAssetTrack] {
        return [_trilhas.video, _trilhas.disparidade]
    }

    public var videoCompositionTrackIDs: [CMPersistentTrackID] {
        return videoCompositionTracks.map { $0.trackID }
    }

    public var sampleDataTrackIDs: [CMPersistentTrackID] {
        var ids: [CMPersistentTrackID] = []
        for t in [_trilhas.metadados, _trilhas.tempos] + _trilhas.outrasCinematicas where !ids.contains(t.trackID) {
            ids.append(t.trackID)
        }
        return ids
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
extension CNAssetInfo {
    // -2 (medido no macOS 27.2): o valor que o framework usa para "sem limite próprio"
    public static var defaultResourceDownloadTimeout: TimeInterval {
        return -2.0
    }

    public class func cinematicCapability(for asset: AVAsset) async -> CNCinematicCapability {
        return _cnReconhecer(asset) != nil ? .renderable : .none
    }

    // o renderizador do mOS (CinematicOnda13Render.swift) roda na CPU e não depende de recursos baixados
    public static func resourceStatus(for versions: Set<CNCinematicResourceVersion> = []) -> CNResourceStatus {
        return .ready
    }

    // o ativo reconhecido já tem as trilhas que o renderizador lê: não há o que pré-processar
    public var isPreprocessed: Bool {
        return true
    }

    public var cinematicCapability: CNCinematicCapability {
        return .renderable
    }

    public var resourceStatus: CNResourceStatus {
        return .ready
    }
}

// MARK: - composição

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNCompositionInfo: CNAssetInfo {
    // trilhas da composição na ordem de allCinematicTracks da origem
    internal let _destinos: [AVMutableCompositionTrack]

    internal init(composicao: AVMutableComposition, trilhas: _CNTrilhas, destinos: [AVMutableCompositionTrack]) {
        _destinos = destinos
        super.init(_asset: composicao, trilhas: trilhas)
    }

    // insere o intervalo de cada trilha cinemática da origem na trilha correspondente da composição
    public func insertTimeRange(_ timeRange: CMTimeRange, of cinematicAssetInfo: CNAssetInfo, at startTime: CMTime) throws {
        let origens = cinematicAssetInfo.allCinematicTracks
        guard origens.count == _destinos.count else {
            throw _cnErro(.incompatible)
        }
        for (o, d) in zip(origens, _destinos) {
            try d.insertTimeRange(timeRange, of: o, at: startTime)
        }
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
extension AVMutableComposition {
    // uma trilha na composição para cada trilha cinemática, com os IDs a partir do preferido; um ID ocupado faz a
    // composição escolher outro (kCMPersistentTrackID_Invalid = 0 deixa a escolha toda para ela)
    public func addTracks(for cinematicAssetInfo: CNAssetInfo, preferredStartingTrackID: CMPersistentTrackID) -> CNCompositionInfo {
        let origens = cinematicAssetInfo.allCinematicTracks
        var destinos: [AVMutableCompositionTrack] = []
        var papeis: [AVAssetTrack] = []
        for (i, o) in origens.enumerated() {
            let id = preferredStartingTrackID == 0 ? 0 : preferredStartingTrackID + CMPersistentTrackID(i)
            if let d = addMutableTrack(withMediaType: o.mediaType, preferredTrackID: id) {
                destinos.append(d)
                papeis.append(d)
            }
        }
        let t = cinematicAssetInfo._trilhas
        func papel(_ x: AVAssetTrack) -> AVAssetTrack {
            guard let i = origens.firstIndex(where: { $0 === x }), i < papeis.count else {
                return x
            }
            return papeis[i]
        }
        let novas = _CNTrilhas(video: papel(t.video), disparidade: papel(t.disparidade), metadados: papel(t.metadados),
                               tempos: papel(t.tempos), outrasCinematicas: t.outrasCinematicas.map(papel))
        return CNCompositionInfo(composicao: self, trilhas: novas, destinos: destinos)
    }
}

// MARK: - áudio espacial

internal let _cnSubtipoAPAC: FourCharCode = 0x6170_6163 // 'apac' (Apple Positional Audio Codec)

internal func _cnTrilhaEspacial(_ asset: AVAsset) -> AVAssetTrack? {
    return _cnFaixas(asset).first { t in
        _cnTipoDeMidia(t) == "soun" && _cnFormatos(t).contains { CMFormatDescriptionGetMediaSubType($0) == _cnSubtipoAPAC }
    }
}

// AudioChannelLayout de ambissônica de 1ª ordem (kAudioChannelLayoutTag_HOA_ACN_SN3D | 4 canais), 32 bytes
internal func _cnLayoutAmbissonico() -> Data {
    var b = [UInt8](repeating: 0, count: 32)
    let tag: UInt32 = (190 << 16) | 4
    for i in 0..<4 {
        b[i] = UInt8(truncatingIfNeeded: tag >> (8 * UInt32(i)))
    }
    return Data(b)
}

@_hasMissingDesignatedInitializers
@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
public class CNAssetSpatialAudioInfo {
    internal let _trilha: AVAssetTrack
    internal let _taxa: Double

    public static var isSupported: Bool {
        return true
    }

    public class func assetContainsSpatialAudio(asset: AVAsset) async -> Bool {
        return _cnTrilhaEspacial(asset) != nil
    }

    public class func checkIfContainsSpatialAudio(asset: AVAsset, completionHandler: @escaping (Bool) -> Void) {
        completionHandler(_cnTrilhaEspacial(asset) != nil)
    }

    // sem trilha de áudio espacial (APAC): unsupported, como no macOS 27.2
    public init(asset: AVAsset) async throws {
        guard let t = _cnTrilhaEspacial(asset) else {
            throw _cnErro(.unsupported)
        }
        _trilha = t
        var taxa = 48000.0
        for f in _cnFormatos(t) {
            if let asbd = CMAudioFormatDescriptionGetStreamBasicDescription(f), asbd.pointee.mSampleRate > 0 {
                taxa = asbd.pointee.mSampleRate
            }
        }
        _taxa = taxa
    }

    public var defaultSpatialAudioTrack: AVAssetTrack {
        return _trilha
    }

    public var defaultRenderingStyle: CNSpatialAudioRenderingStyle {
        return .cinematic
    }

    public var defaultEffectIntensity: Float32 {
        return 1.0
    }

    // estilo (u32) e intensidade (f32), little-endian, para gravar junto do ativo editado
    public var spatialAudioMixMetadata: Data {
        var b: [UInt8] = []
        let estilo = UInt32(defaultRenderingStyle.rawValue)
        let intensidade = defaultEffectIntensity.bitPattern
        for v in [estilo, intensidade] {
            for i in 0..<4 {
                b.append(UInt8(truncatingIfNeeded: v >> (8 * UInt32(i))))
            }
        }
        return Data(b)
    }

    // O AVAudioMix do libSystem só aplica ganho por trilha: o estilo e a intensidade viram o volume da trilha
    // espacial (o estilo padrão em volume cheio; os de fundo e os de primeiro plano, a parcela que a intensidade dá).
    public func audioMix(effectIntensity: Float32, renderingStyle: CNSpatialAudioRenderingStyle) -> AVAudioMix {
        let k = min(max(effectIntensity, 0), 1)
        let volume: Float
        switch renderingStyle {
        case .standard:
            volume = 1
        case .cinematicBackgroundStem, .studioBackgroundStem, .inFrameBackgroundStem:
            volume = 1 - k
        case .cinematicForegroundStem, .studioForegroundStem, .inFrameForegroundStem:
            volume = k
        default:
            volume = 1
        }
        let p = AVMutableAudioMixInputParameters(track: _trilha)
        p.setVolume(volume, at: .zero)
        let mix = AVMutableAudioMix()
        mix.inputParameters = [p]
        return mix
    }

    private func _pcm(_ canais: Int, _ layout: Data?) -> [String: Any] {
        var d: [String: Any] = [
            "AVFormatIDKey": Int(0x6c70_636d), // 'lpcm'
            "AVSampleRateKey": _taxa,
            "AVNumberOfChannelsKey": canais,
            "AVLinearPCMBitDepthKey": 32,
            "AVLinearPCMIsFloatKey": true,
            "AVLinearPCMIsNonInterleaved": false,
            "AVLinearPCMIsBigEndianKey": false,
        ]
        if let l = layout {
            d["AVChannelLayoutKey"] = l
        }
        return d
    }

    // leitura em PCM float: estéreo, ou os 4 canais ambissônicos do conteúdo espacial
    public func assetReaderOutputSettings(for contentType: CNSpatialAudioContentType) -> [String: Any] {
        return contentType == .spatial ? _pcm(4, _cnLayoutAmbissonico()) : _pcm(2, nil)
    }

    // escrita: AAC estéreo, ou APAC com o layout ambissônico
    public func assetWriterInputSettings(for contentType: CNSpatialAudioContentType) -> [String: Any] {
        if contentType == .spatial {
            return ["AVFormatIDKey": Int(_cnSubtipoAPAC), "AVSampleRateKey": _taxa, "AVNumberOfChannelsKey": 4,
                    "AVChannelLayoutKey": _cnLayoutAmbissonico()]
        }
        return ["AVFormatIDKey": Int(0x6161_6320), "AVSampleRateKey": _taxa, "AVNumberOfChannelsKey": 2]
    }
}

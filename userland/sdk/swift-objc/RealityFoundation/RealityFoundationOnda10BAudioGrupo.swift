// mOS — RealityFoundation, onda 10 (grupo B): grupos de áudio. AudioFileGroupResource sorteia um dos arquivos a
// cada reprodução (como o macOS faz com as variações de um som); AudioPlaybackGroupController toca vários pares
// (recurso, entidade) juntos, sobre um AudioPlaybackController por par.
import Foundation

@MainActor @preconcurrency public class AudioFileGroupResource: AudioResource {
    final public let resources: [AudioFileResource]

    /// um grupo vazio não tem o que tocar: o macOS recusa
    @_disfavoredOverload public init(_ resources: [AudioFileResource]) throws {
        guard !resources.isEmpty else { throw _RKErro("AudioFileGroupResource: o grupo precisa de ao menos um AudioFileResource") }
        self.resources = resources
        super.init()
    }

    /// cada reprodução sorteia uma das variações
    override internal var _rkFonte: _RKFonteAudio? { resources.randomElement()?._fonte }
    override internal var _rkRepetir: Bool { resources.contains { $0._repetir } }

    nonisolated public static func == (lhs: AudioFileGroupResource, rhs: AudioFileGroupResource) -> Bool { lhs === rhs }
}

extension AudioFileGroupResource: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
}

@preconcurrency @MainActor public class AudioPlaybackGroupController {
    final public let resourcesAndEntities: [(AudioResource, Entity)]
    nonisolated internal let _rkID: UInt64
    internal let _controles: [AudioPlaybackController]
    internal var _velocidade: Double = 1
    internal var _ganho: Audio.Decibel = 0

    internal init(_pares: [(AudioResource, Entity)]) {
        resourcesAndEntities = _pares
        _rkID = _rkNovoID()
        _controles = _pares.map { $0.1.prepareAudio($0.0) }
    }

    public func play() { for c in _controles { c.play() } }

    public func pause() { for c in _controles { c.pause() } }

    public func stop() { for c in _controles { c.stop() } }

    public var isPlaying: Bool { _controles.contains { $0.isPlaying } }

    public var speed: Double {
        get { _velocidade }
        set {
            _velocidade = Swift.max(0, newValue)
            for c in _controles { c.speed = _velocidade }
        }
    }

    /// o ganho do grupo vale para todos os controladores
    public var gain: Audio.Decibel {
        get { _ganho }
        set {
            _ganho = newValue
            for c in _controles { c.gain = newValue }
        }
    }

    public func fade(to newValue: Audio.Decibel, duration: TimeInterval) {
        _ganho = newValue
        for c in _controles { c.fade(to: newValue, duration: duration) }
    }

    public func seek(to time: Duration) { for c in _controles { c.seek(to: time) } }
}

extension AudioPlaybackGroupController: Identifiable {
    public var id: UInt64 { _rkID }

    public typealias ID = UInt64
}

extension AudioPlaybackGroupController: Sendable {}

extension Audio {
    @MainActor public static func prepareAudio(_ resourcesAndEntities: [(AudioResource, Entity)]) throws -> AudioPlaybackGroupController {
        AudioPlaybackGroupController(_pares: resourcesAndEntities)
    }

    @discardableResult
    @MainActor public static func playAudio(_ resourcesAndEntities: [(AudioResource, Entity)]) throws -> AudioPlaybackGroupController {
        let g = AudioPlaybackGroupController(_pares: resourcesAndEntities)
        g.play()
        return g
    }
}

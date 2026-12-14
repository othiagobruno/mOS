// mOS — NowPlaying.framework (Swift, macOS 27): os comandos de mídia, o instantâneo da reprodução e a MediaSession.
// A sessão que pede para ser a primária do app publica o conteúdo e o estado no MPNowPlayingInfoCenter do libSystem e
// liga os seus comandos ao MPRemoteCommandCenter (userland/libsystem/mediaplayer.c), que é por onde chegam as teclas de
// mídia e o controle da área de trabalho. O representável é observado (Observation): quando o conteúdo, o instantâneo
// ou os comandos mudam, a publicação é refeita. Como no macOS, sessões com o mesmo id são a mesma sessão de mídia.
// tools/build-frameworks-objc.sh

import Foundation
import Observation

// MARK: - comandos

public struct MediaCommand {
    public enum FeedbackStatus: CaseIterable, Sendable {
        case positive
        case neutral
        case negative
    }

    public enum RepeatMode: CaseIterable, Sendable {
        case off
        case one
        case all
    }

    public enum ShuffleMode: CaseIterable, Sendable {
        case off
        case items
        case collections
    }

    enum _Tipo {
        case play(() async throws -> Void)
        case pause(() async throws -> Void)
        case stop(() async throws -> Void)
        case togglePlayPause(() async throws -> Void)
        case next(() async throws -> Void)
        case previous(() async throws -> Void)
        case skipForward([TimeInterval], (TimeInterval) async throws -> Void)
        case skipBackward([TimeInterval], (TimeInterval) async throws -> Void)
        case seekToPosition((TimeInterval) async throws -> Void)
        case seekForward(() async throws -> Void, () async throws -> Void)
        case seekBackward(() async throws -> Void, () async throws -> Void)
        case changePlaybackRate([Float], (Float) async throws -> Void)
        case changeRepeatMode(RepeatMode, [RepeatMode]?, (RepeatMode) async throws -> Void)
        case changeShuffleMode(ShuffleMode, [ShuffleMode]?, (ShuffleMode) async throws -> Void)
        case feedback(String?, String?, FeedbackStatus, (FeedbackStatus) async throws -> Void)
    }
    let _tipo: _Tipo
    var _ligado: Bool = true

    init(_ t: _Tipo) { _tipo = t }

    /// uma cópia do comando, ligado ou desligado (desligado aparece no controle do sistema, mas não responde)
    public func enabled(_ isEnabled: Bool) -> MediaCommand {
        var c = self
        c._ligado = isEnabled
        return c
    }

    public static func play(_ action: @escaping () async throws -> Void) -> MediaCommand { MediaCommand(.play(action)) }
    public static func pause(_ action: @escaping () async throws -> Void) -> MediaCommand { MediaCommand(.pause(action)) }
    public static func stop(_ action: @escaping () async throws -> Void) -> MediaCommand { MediaCommand(.stop(action)) }
    public static func togglePlayPause(_ action: @escaping () async throws -> Void) -> MediaCommand {
        MediaCommand(.togglePlayPause(action))
    }
    public static func next(_ action: @escaping () async throws -> Void) -> MediaCommand { MediaCommand(.next(action)) }
    public static func previous(_ action: @escaping () async throws -> Void) -> MediaCommand {
        MediaCommand(.previous(action))
    }
    public static func skipForward(preferredIntervals: [TimeInterval] = [10],
                                   _ action: @escaping (TimeInterval) async throws -> Void) -> MediaCommand {
        MediaCommand(.skipForward(preferredIntervals, action))
    }
    public static func skipBackward(preferredIntervals: [TimeInterval] = [10],
                                    _ action: @escaping (TimeInterval) async throws -> Void) -> MediaCommand {
        MediaCommand(.skipBackward(preferredIntervals, action))
    }
    public static func seekToPosition(_ action: @escaping (TimeInterval) async throws -> Void) -> MediaCommand {
        MediaCommand(.seekToPosition(action))
    }
    public static func seekForward(beginAction: @escaping () async throws -> Void,
                                   endAction: @escaping () async throws -> Void) -> MediaCommand {
        MediaCommand(.seekForward(beginAction, endAction))
    }
    public static func seekBackward(beginAction: @escaping () async throws -> Void,
                                    endAction: @escaping () async throws -> Void) -> MediaCommand {
        MediaCommand(.seekBackward(beginAction, endAction))
    }
    public static func changePlaybackRate(supported: [Float], _ action: @escaping (Float) async throws -> Void) -> MediaCommand {
        MediaCommand(.changePlaybackRate(supported, action))
    }
    public static func changeRepeatMode(current: MediaCommand.RepeatMode, supported: [MediaCommand.RepeatMode]? = nil,
                                        _ action: @escaping (MediaCommand.RepeatMode) async throws -> Void) -> MediaCommand {
        MediaCommand(.changeRepeatMode(current, supported, action))
    }
    public static func changeShuffleMode(current: MediaCommand.ShuffleMode, supported: [MediaCommand.ShuffleMode]? = nil,
                                         _ action: @escaping (MediaCommand.ShuffleMode) async throws -> Void) -> MediaCommand {
        MediaCommand(.changeShuffleMode(current, supported, action))
    }
    public static func feedback(title: String? = nil, shortTitle: String? = nil, status: MediaCommand.FeedbackStatus = .neutral,
                                _ action: @escaping (MediaCommand.FeedbackStatus) async throws -> Void) -> MediaCommand {
        MediaCommand(.feedback(title, shortTitle, status, action))
    }
}

// MARK: - instantâneo da reprodução

public struct MediaPlaybackSnapshot: Sendable {
    public enum PlaybackState: Sendable {
        case stopped
        case playing(rate: Float = 1.0)
        case paused
        case buffering
        case interrupted
    }

    let _estado: PlaybackState
    let _taxaPadrao: Float
    let _decorrido: TimeInterval?
    let _instante: Date?

    public init(state: MediaPlaybackSnapshot.PlaybackState, defaultPlaybackRate: Float = 1.0,
                elapsedTime: TimeInterval? = nil, timestamp: Date? = nil) {
        _estado = state
        _taxaPadrao = defaultPlaybackRate
        _decorrido = elapsedTime
        _instante = timestamp
    }
}

extension MediaPlaybackSnapshot.PlaybackState: Equatable {
    public static func == (lhs: MediaPlaybackSnapshot.PlaybackState, rhs: MediaPlaybackSnapshot.PlaybackState) -> Bool {
        switch (lhs, rhs) {
        case (.stopped, .stopped), (.paused, .paused), (.buffering, .buffering), (.interrupted, .interrupted): return true
        case let (.playing(a), .playing(b)): return a == b
        default: return false
        }
    }
}

extension MediaPlaybackSnapshot: Equatable {
    public static func == (lhs: MediaPlaybackSnapshot, rhs: MediaPlaybackSnapshot) -> Bool {
        lhs._estado == rhs._estado && lhs._taxaPadrao == rhs._taxaPadrao && lhs._decorrido == rhs._decorrido
            && lhs._instante == rhs._instante
    }
}

// MARK: - erros

public enum MediaSessionError: Error {
    case internalFailure
    case sessionInvalidated
    case invalidState
}

// MARK: - o representável

@MainActor public protocol MediaSessionRepresentable: Identifiable {
    var id: String { get }
    var content: (any MediaContentRepresentable)? { get }
    var playbackSnapshot: MediaPlaybackSnapshot? { get }
    var commands: [MediaCommand] { get }
}

// MARK: - a sessão

/// as sessões vivas do processo e o id da primária (uma por app, como no macOS)
@MainActor final class _CentroSessoes {
    static let shared = _CentroSessoes()
    var primaria: String?
    /// observadores das sessões vivas (fracos): avisam a mudança de isApplicationPrimary
    var avisos: [ObjectIdentifier: () -> Void] = [:]
    /// os alvos ligados no MPRemoteCommandCenter pela sessão primária
    var alvos: [(MPRemoteCommand, Any)] = []
    /// quem publicou por último: só ele limpa a publicação ao sair
    var publicador: ObjectIdentifier?

    func tornarPrimaria(_ id: String) {
        guard primaria != id else { return }
        primaria = id
        for a in avisos.values { a() }
    }

    func soltarAlvos() {
        for (c, t) in alvos { c.removeTarget(t) }
        alvos.removeAll()
    }

    func limparPublicacao() {
        soltarAlvos()
        let npc = MPNowPlayingInfoCenter.default()
        npc.nowPlayingInfo = nil
        npc.playbackState = 0
        publicador = nil
    }
}

@MainActor public class MediaSession<Representable>: Identifiable where Representable: MediaSessionRepresentable {
    public final let id: String
    let _representavel: Representable
    let _registro = ObservationRegistrar()

    public var isApplicationPrimary: Bool {
        _registro.access(self, keyPath: \.isApplicationPrimary)
        return _CentroSessoes.shared.primaria == id
    }

    /// no Mac toda sessão pode virar a primária do app
    public var canBecomeApplicationPrimary: Bool {
        _registro.access(self, keyPath: \.canBecomeApplicationPrimary)
        return true
    }

    /// a primária do sistema é do iPhone; no Mac quem decide é o "tocando agora" a partir da primária do app
    public var isSystemPrimary: Bool {
        _registro.access(self, keyPath: \.isSystemPrimary)
        return isApplicationPrimary
    }

    public init(_ representable: Representable) {
        _representavel = representable
        id = representable.id
        let chave = ObjectIdentifier(self)
        _CentroSessoes.shared.avisos[chave] = { [weak self] in
            guard let self else { return }
            self._registro.withMutation(of: self, keyPath: \.isApplicationPrimary) {}
            if self.isApplicationPrimary { self._publicar() }
        }
    }

    public func requestToBecomeApplicationPrimary() async throws {
        _CentroSessoes.shared.tornarPrimaria(id)
        _publicar()
    }

    /// no Mac não há primária de sistema separada da do app: a sessão vira a primária do app
    public func requestToBecomeSystemPrimary() async throws {
        try await requestToBecomeApplicationPrimary()
    }

    /// isolado no ator principal: a sessão sai do centro e, se era ela que publicava, o "tocando agora" fica vazio
    isolated deinit {
        let chave = ObjectIdentifier(self)
        let c = _CentroSessoes.shared
        c.avisos[chave] = nil
        if c.publicador == chave { c.limparPublicacao() }
    }

    // MARK: publicação

    func _publicar() {
        guard isApplicationPrimary else { return }
        let c = _CentroSessoes.shared
        let rep = _representavel
        // lê o representável sob observação: qualquer mudança refaz a publicação
        let (conteudo, foto, comandos) = withObservationTracking {
            (rep.content, rep.playbackSnapshot, rep.commands)
        } onChange: { [weak self] in
            Task { @MainActor in self?._publicar() }
        }
        c.publicador = ObjectIdentifier(self)
        let npc = MPNowPlayingInfoCenter.default()
        npc.nowPlayingInfo = MediaSession._dicionario(conteudo, foto) as NSDictionary
        npc.playbackState = MediaSession._estado(foto)
        c.soltarAlvos()
        let rcc = MPRemoteCommandCenter.shared()
        for cmd in comandos { _ligar(cmd, rcc, c) }
    }

    static func _estado(_ f: MediaPlaybackSnapshot?) -> Int {
        guard let f else { return 0 }
        switch f._estado {
        case .playing, .buffering: return 1
        case .paused: return 2
        case .stopped: return 3
        case .interrupted: return 4
        }
    }

    static func _dicionario(_ conteudo: (any MediaContentRepresentable)?, _ f: MediaPlaybackSnapshot?) -> [String: Any] {
        var d: [String: Any] = [:]
        if let conteudo {
            d["MPNowPlayingInfoPropertyExternalContentIdentifier"] = conteudo.id
            d["MPNowPlayingInfoPropertyMediaType"] = conteudo.type == .video ? 2 : 1
            switch conteudo.duration {
            case .finite(let t)?: d["playbackDuration"] = t
            case .live?: d["MPNowPlayingInfoPropertyIsLiveStream"] = true
            default: break
            }
            if let g = conteudo.genre { d["genre"] = g }
            if let e = conteudo.isExplicit { d["isExplicit"] = e }
            if let x = conteudo.isExcludedFromSuggestions { d["MPNowPlayingInfoPropertyExcludeFromSuggestions"] = x }
            switch conteudo {
            case let m as MusicContent:
                d["title"] = m.songTitle; d["artist"] = m.artistName; d["albumTitle"] = m.albumName
                if let c = m.composer { d["composer"] = c }
                if let i = m.isrc { d["MPNowPlayingInfoPropertyInternationalStandardRecordingCode"] = i }
            case let b as BookContent:
                d["title"] = b.title; d["artist"] = b.authorName
                if let n = b.narratorName { d["albumArtist"] = n }
                if let ch = b.chapter {
                    d["MPNowPlayingInfoPropertyChapterNumber"] = ch.current
                    d["MPNowPlayingInfoPropertyChapterCount"] = ch.total
                }
            case let p as PodcastContent:
                d["title"] = p.episodeTitle; d["artist"] = p.showName; d["podcastTitle"] = p.showName
                if let r = p.releaseDate { d["releaseDate"] = r }
            case let r as RadioContent:
                d["title"] = r.stationName
                if let p = r.programName { d["artist"] = p }
            case let t as TVShowContent:
                d["title"] = t.episodeTitle; d["albumTitle"] = t.showName
            case let m as MovieContent:
                d["title"] = m.title
            case let h as HomeMediaContent:
                d["title"] = h.sourceName
                if let c = h.contentDescription { d["artist"] = c }
            case let g as GenericContent:
                d["title"] = g.title
                if let s = g.subtitle { d["artist"] = s }
            default: break
            }
        }
        if let f {
            var taxa: Float = 0
            if case .playing(let r) = f._estado { taxa = r }
            d["MPNowPlayingInfoPropertyPlaybackRate"] = taxa
            d["MPNowPlayingInfoPropertyDefaultPlaybackRate"] = f._taxaPadrao
            if var t = f._decorrido {
                // o instantâneo vale no seu timestamp; o "tocando agora" conta a partir de agora
                if let i = f._instante, taxa != 0 { t += Date().timeIntervalSince(i) * Double(taxa) }
                d["MPNowPlayingInfoPropertyElapsedPlaybackTime"] = max(0, t)
            }
        }
        return d
    }

    func _ligar(_ cmd: MediaCommand, _ rcc: MPRemoteCommandCenter, _ c: _CentroSessoes) {
        func liga(_ alvo: MPRemoteCommand, _ h: @escaping (MPRemoteCommandEvent) -> Void) {
            alvo.isEnabled = cmd._ligado
            let t = alvo.addTarget { ev in
                h(ev)
                return 0   // MPRemoteCommandHandlerStatusSuccess: a ação roda numa tarefa
            }
            c.alvos.append((alvo, t))
        }
        func roda(_ f: @escaping () async throws -> Void) { Task { @MainActor in try? await f() } }
        switch cmd._tipo {
        case .play(let a): liga(rcc.playCommand) { _ in roda(a) }
        case .pause(let a): liga(rcc.pauseCommand) { _ in roda(a) }
        case .stop(let a): liga(rcc.stopCommand) { _ in roda(a) }
        case .togglePlayPause(let a): liga(rcc.togglePlayPauseCommand) { _ in roda(a) }
        case .next(let a): liga(rcc.nextTrackCommand) { _ in roda(a) }
        case .previous(let a): liga(rcc.previousTrackCommand) { _ in roda(a) }
        case .skipForward(let iv, let a):
            rcc.skipForwardCommand.preferredIntervals = iv.map { NSNumber(value: $0) } as NSArray
            liga(rcc.skipForwardCommand) { ev in
                let i = (ev as? MPSkipIntervalCommandEvent)?.interval ?? iv.first ?? 10
                roda { try await a(i) }
            }
        case .skipBackward(let iv, let a):
            rcc.skipBackwardCommand.preferredIntervals = iv.map { NSNumber(value: $0) } as NSArray
            liga(rcc.skipBackwardCommand) { ev in
                let i = (ev as? MPSkipIntervalCommandEvent)?.interval ?? iv.first ?? 10
                roda { try await a(i) }
            }
        case .seekToPosition(let a):
            liga(rcc.changePlaybackPositionCommand) { ev in
                guard let p = (ev as? MPChangePlaybackPositionCommandEvent)?.positionTime else { return }
                roda { try await a(p) }
            }
        case .seekForward(let ini, let fim):
            liga(rcc.seekForwardCommand) { ev in roda((ev as? MPSeekCommandEvent)?.type == 1 ? fim : ini) }
        case .seekBackward(let ini, let fim):
            liga(rcc.seekBackwardCommand) { ev in roda((ev as? MPSeekCommandEvent)?.type == 1 ? fim : ini) }
        case .changePlaybackRate(let taxas, let a):
            rcc.changePlaybackRateCommand.supportedPlaybackRates = taxas.map { NSNumber(value: $0) } as NSArray
            liga(rcc.changePlaybackRateCommand) { ev in
                guard let r = (ev as? MPChangePlaybackRateCommandEvent)?.playbackRate else { return }
                roda { try await a(r) }
            }
        case .changeRepeatMode(let atual, let aceitos, let a):
            // MPRepeatType: 0 desligado, 1 uma, 2 todas
            let todos: [MediaCommand.RepeatMode] = [.off, .one, .all]
            rcc.changeRepeatModeCommand.currentRepeatType = todos.firstIndex(of: atual) ?? 0
            liga(rcc.changeRepeatModeCommand) { ev in
                guard let t = (ev as? MPChangeRepeatModeCommandEvent)?.repeatType, todos.indices.contains(t) else { return }
                let m = todos[t]
                if let aceitos, !aceitos.contains(m) { return }
                roda { try await a(m) }
            }
        case .changeShuffleMode(let atual, let aceitos, let a):
            // MPShuffleType: 0 desligado, 1 itens, 2 coleções
            let todos: [MediaCommand.ShuffleMode] = [.off, .items, .collections]
            rcc.changeShuffleModeCommand.currentShuffleType = todos.firstIndex(of: atual) ?? 0
            liga(rcc.changeShuffleModeCommand) { ev in
                guard let t = (ev as? MPChangeShuffleModeCommandEvent)?.shuffleType, todos.indices.contains(t) else { return }
                let m = todos[t]
                if let aceitos, !aceitos.contains(m) { return }
                roda { try await a(m) }
            }
        case .feedback(let titulo, _, let status, let a):
            // gostei/não gostei do MediaPlayer: o evento negativo desfaz a avaliação (volta ao neutro)
            rcc.likeCommand.isActive = status == .positive
            rcc.dislikeCommand.isActive = status == .negative
            if let titulo { rcc.likeCommand.localizedTitle = titulo as NSString }
            liga(rcc.likeCommand) { ev in
                let s: MediaCommand.FeedbackStatus = (ev as? MPFeedbackCommandEvent)?.isNegative == true ? .neutral : .positive
                roda { try await a(s) }
            }
            liga(rcc.dislikeCommand) { ev in
                let s: MediaCommand.FeedbackStatus = (ev as? MPFeedbackCommandEvent)?.isNegative == true ? .neutral : .negative
                roda { try await a(s) }
            }
        }
    }
}

extension MediaSession: Observation.Observable {}

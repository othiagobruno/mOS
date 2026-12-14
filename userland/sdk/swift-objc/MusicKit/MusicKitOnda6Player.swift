// mOS — overlay Swift do MusicKit: MusicPlayer, a fila (MusicPlayer.Queue e ApplicationMusicPlayer.Queue com
// Entries), o estado (MusicPlayer.State), as transições e os dois tocadores (ApplicationMusicPlayer e
// SystemMusicPlayer), com as assinaturas do MusicKit.swiftinterface do SDK; o código é do mOS.
//
// A fila e o estado são de verdade: entradas, entrada atual, inserção, repetição, aleatório, taxa, tempo e as
// notificações de mudança (objectWillChange do Combine e o registro do Observation). O catálogo do Apple Music só
// toca com a conta autorizada e o fluxo protegido (FairPlay), que o mOS não tem nem decifra: prepareToPlay() e
// play() terminam com MusicTokenRequestError.permissionDenied, o erro documentado de acesso não concedido.
import Foundation
import Combine
import Observation

// MARK: - MusicPlayer

public class MusicPlayer {
    final public let state: MusicPlayer.State
    internal var _preparado = false
    internal var _tempo: TimeInterval = 0
    internal var _estadoAntesDaBusca: MusicPlayer.PlaybackStatus = .stopped

    internal init() {
        state = MusicPlayer.State()
    }

    /// a fila deste tocador (ApplicationMusicPlayer e SystemMusicPlayer guardam a sua)
    internal var _fila: MusicPlayer.Queue? { nil }

    public var isPreparedToPlay: Bool { _preparado }

    /// Prepara a entrada atual: exige acesso ao Apple Music e o fluxo do catálogo.
    public func prepareToPlay() async throws {
        try await _mkPermitirReproducao()
        _preparado = true
    }

    public func play() async throws {
        if !_preparado { try await prepareToPlay() }
        state._mudar(status: .playing)
    }

    public func pause() {
        switch state.playbackStatus {
        case .playing, .seekingForward, .seekingBackward: state._mudar(status: .paused)
        default: break
        }
    }

    public func stop() {
        state._mudar(status: .stopped)
        _tempo = 0
        _preparado = false
    }

    public var playbackTime: TimeInterval {
        get { _tempo }
        set { _tempo = max(0, newValue) }
    }

    public func beginSeekingForward() {
        let s = state.playbackStatus
        guard s == .playing || s == .paused else { return }
        _estadoAntesDaBusca = s
        state._mudar(status: .seekingForward)
    }

    public func beginSeekingBackward() {
        let s = state.playbackStatus
        guard s == .playing || s == .paused else { return }
        _estadoAntesDaBusca = s
        state._mudar(status: .seekingBackward)
    }

    public func endSeeking() {
        let s = state.playbackStatus
        guard s == .seekingForward || s == .seekingBackward else { return }
        state._mudar(status: _estadoAntesDaBusca)
    }

    /// Passa para a próxima entrada da fila (com a repetição do estado).
    public func skipToNextEntry() async throws {
        guard let f = _fila else { return }
        f._avancar(repetir: state.repeatMode == .all)
        _tempo = 0
        _preparado = false
    }

    public func restartCurrentEntry() {
        _tempo = 0
    }

    /// Volta para a entrada anterior (ou para o começo da atual, depois de alguns segundos tocados).
    public func skipToPreviousEntry() async throws {
        guard let f = _fila else { return }
        if _tempo > 3 { _tempo = 0; return }
        f._recuar(repetir: state.repeatMode == .all)
        _tempo = 0
        _preparado = false
    }
}

/// O catálogo só toca com o acesso concedido; sem ele (o caso do mOS) o erro é o de permissão negada. Com acesso, a
/// assinatura precisa tocar o catálogo, e o fluxo protegido do serviço não é decifrado aqui.
internal func _mkPermitirReproducao() async throws {
    guard MusicAuthorization.currentStatus == .authorized else { throw MusicTokenRequestError.permissionDenied }
    let assinatura = try await MusicSubscription.current
    guard assinatura.canPlayCatalogContent else { throw MusicSubscription.Error.permissionDenied }
    throw MusicTokenRequestError.permissionDenied
}

// MARK: - Fila

extension MusicPlayer {
    public class Queue: Combine.ObservableObject, ExpressibleByArrayLiteral {
        internal var _entradas: [MusicPlayer.Queue.Entry]
        internal var _indice: Int?
        internal var _historico = true
        internal let _mudanca = PassthroughSubject<Void, Never>()
        internal let _registro = ObservationRegistrar()

        required public init<S, PlayableMusicItemType>(for playableItems: S, startingAt startPlayableItem: S.Element? = nil)
            where S: Sequence, PlayableMusicItemType: PlayableMusicItem, PlayableMusicItemType == S.Element {
            let itens = Array(playableItems)
            _entradas = itens.map { MusicPlayer.Queue.Entry($0) }
            if let s = startPlayableItem { _indice = itens.firstIndex { $0.id == s.id } } else { _indice = itens.isEmpty ? nil : 0 }
        }

        required public init<S>(_ entries: S, startingAt startEntry: S.Element? = nil) where S: Sequence, S.Element == MusicPlayer.Queue.Entry {
            _entradas = Array(entries)
            if let s = startEntry { _indice = _entradas.firstIndex { $0.id == s.id } } else { _indice = _entradas.isEmpty ? nil : 0 }
        }

        /// As faixas do álbum (quando já carregadas com with([.tracks])) a partir da faixa pedida; sem elas, o álbum
        /// fica como entrada transitória até ser resolvido.
        required public init(album: Album, startingAt startTrack: Track) {
            if let faixas = album.tracks, !faixas.isEmpty {
                _entradas = faixas.map { MusicPlayer.Queue.Entry($0) }
                _indice = faixas.firstIndex { $0.id == startTrack.id } ?? 0
            } else {
                _entradas = [MusicPlayer.Queue.Entry(startTrack), MusicPlayer.Queue.Entry(album)]
                _indice = 0
            }
        }

        required public init(playlist: Playlist, startingAt startPlaylistEntry: Playlist.Entry) {
            if let e = playlist.entries, !e.isEmpty {
                _entradas = e.map { MusicPlayer.Queue.Entry($0) }
                _indice = e.firstIndex { $0.id == startPlaylistEntry.id && $0.position == startPlaylistEntry.position }
                    ?? e.firstIndex { $0.id == startPlaylistEntry.id } ?? 0
            } else {
                _entradas = [MusicPlayer.Queue.Entry(startPlaylistEntry), MusicPlayer.Queue.Entry(playlist)]
                _indice = 0
            }
        }

        internal func _avisar() { _mudanca.send() }

        public var currentEntry: MusicPlayer.Queue.Entry? {
            get {
                _registro.access(self, keyPath: \.currentEntry)
                guard let i = _indice, i >= 0, i < _entradas.count else { return nil }
                return _entradas[i]
            }
            set {
                _avisar()
                _registro.withMutation(of: self, keyPath: \.currentEntry) {
                    if let e = newValue {
                        if let i = _entradas.firstIndex(of: e) { _indice = i }
                        else { _entradas.append(e); _indice = _entradas.count - 1 }
                    } else {
                        _indice = nil
                    }
                }
            }
        }

        public var affectsListeningHistory: Bool {
            get {
                _registro.access(self, keyPath: \.affectsListeningHistory)
                return _historico
            }
            set {
                _avisar()
                _registro.withMutation(of: self, keyPath: \.affectsListeningHistory) { _historico = newValue }
            }
        }

        internal func _inserir(_ novas: [MusicPlayer.Queue.Entry], _ posicao: MusicPlayer.Queue.EntryInsertionPosition) {
            guard !novas.isEmpty else { return }
            _avisar()
            _registro.withMutation(of: self, keyPath: \.currentEntry) {
                switch posicao {
                case .afterCurrentEntry:
                    let i = _indice.map { min($0 + 1, _entradas.count) } ?? _entradas.count
                    _entradas.insert(contentsOf: novas, at: i)
                case .tail:
                    _entradas.append(contentsOf: novas)
                }
                if _indice == nil { _indice = 0 }
            }
        }

        internal func _avancar(repetir: Bool) {
            guard let i = _indice, !_entradas.isEmpty else { return }
            let n = i + 1 < _entradas.count ? i + 1 : (repetir ? 0 : i)
            guard n != i else { return }
            _avisar()
            _registro.withMutation(of: self, keyPath: \.currentEntry) { _indice = n }
        }

        internal func _recuar(repetir: Bool) {
            guard let i = _indice, !_entradas.isEmpty else { return }
            let n = i > 0 ? i - 1 : (repetir ? _entradas.count - 1 : i)
            guard n != i else { return }
            _avisar()
            _registro.withMutation(of: self, keyPath: \.currentEntry) { _indice = n }
        }

        public func insert<S, PlayableMusicItemType>(_ playableItems: S, position: MusicPlayer.Queue.EntryInsertionPosition) async throws
            where S: Sequence, PlayableMusicItemType: PlayableMusicItem, PlayableMusicItemType == S.Element {
            _inserir(playableItems.map { MusicPlayer.Queue.Entry($0) }, position)
        }

        public func insert<S>(_ entries: S, position: MusicPlayer.Queue.EntryInsertionPosition) async throws where S: Sequence, S.Element == MusicPlayer.Queue.Entry {
            _inserir(Array(entries), position)
        }

        public func insert<PlayableMusicItemType>(_ playableItem: PlayableMusicItemType, position: MusicPlayer.Queue.EntryInsertionPosition) async throws
            where PlayableMusicItemType: PlayableMusicItem {
            _inserir([MusicPlayer.Queue.Entry(playableItem)], position)
        }

        public func insert(_ entry: MusicPlayer.Queue.Entry, position: MusicPlayer.Queue.EntryInsertionPosition) async throws {
            _inserir([entry], position)
        }

        public var objectWillChange: Combine.AnyPublisher<Void, Never> { _mudanca.eraseToAnyPublisher() }

        // Designado (e não de conveniência) para emitir também o ponto de entrada de inicialização que o SDK exporta.
        required public init(arrayLiteral elements: any PlayableMusicItem...) {
            _entradas = elements.map { MusicPlayer.Queue.Entry($0) }
            _indice = _entradas.isEmpty ? nil : 0
        }

        public typealias ArrayLiteralElement = any PlayableMusicItem
        public typealias ObjectWillChangePublisher = Combine.AnyPublisher<Void, Never>
    }
}

extension MusicPlayer.Queue: Equatable {
    public static func == (left: MusicPlayer.Queue, right: MusicPlayer.Queue) -> Bool {
        left === right || (left._entradas == right._entradas && left._indice == right._indice)
    }
}

extension MusicPlayer.Queue: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_entradas)
        hasher.combine(_indice)
    }
}

extension MusicPlayer.Queue: Observation.Observable {}

extension MusicPlayer.Queue {
    public enum EntryInsertionPosition: Sendable {
        case afterCurrentEntry
        case tail
    }
}

extension MusicPlayer.Queue {
    public struct Entry: Equatable, Hashable, Identifiable, CustomStringConvertible {
        public init(_ playableMusicItem: any PlayableMusicItem, startTime: TimeInterval? = nil, endTime: TimeInterval? = nil) {
            id = UUID().uuidString
            _item = playableMusicItem
            _inicio = startTime
            _fim = endTime
        }

        public let id: String
        internal let _item: any PlayableMusicItem
        internal let _inicio: TimeInterval?
        internal let _fim: TimeInterval?

        internal var _r: _MKRecurso? { (_item as? any _MKItem)?._mkRecurso }

        public var title: String { _r?.nome ?? "" }
        public var subtitle: String? { _r?.texto("artistName") ?? _r?.texto("curatorName") ?? _r?.texto("stationProviderName") }
        public var artwork: Artwork? { _r?.artwork }
        public var item: MusicPlayer.Queue.Entry.Item? {
            if let x = _item as? MusicPlayer.Queue.Entry.Item { return x }
            if let s = _item as? Song { return .song(s) }
            if let v = _item as? MusicVideo { return .musicVideo(v) }
            if let t = _item as? Track {
                switch t {
                case .song(let s): return .song(s)
                case .musicVideo(let v): return .musicVideo(v)
                }
            }
            if let e = _item as? Playlist.Entry.Item {
                switch e {
                case .song(let s): return .song(s)
                case .musicVideo(let v): return .musicVideo(v)
                }
            }
            if let p = _item as? Playlist.Entry, let e = p.item {
                switch e {
                case .song(let s): return .song(s)
                case .musicVideo(let v): return .musicVideo(v)
                }
            }
            return nil
        }
        /// O item como o app o pôs na fila (álbum, playlist, estação) enquanto ele ainda não virou uma música ou
        /// um videoclipe.
        public var transientItem: (any PlayableMusicItem)? { item == nil ? _item : nil }
        public var isTransient: Bool { item == nil }
        public var startTime: TimeInterval? { _inicio }
        public var endTime: TimeInterval? { _fim }

        public static func == (a: MusicPlayer.Queue.Entry, b: MusicPlayer.Queue.Entry) -> Bool {
            a.id == b.id && a._inicio == b._inicio && a._fim == b._fim
        }
        public typealias ID = String
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }

        public var description: String {
            var s = "MusicPlayer.Queue.Entry(id: \"\(id)\", title: \"\(title)\""
            if let subtitle { s += ", subtitle: \"\(subtitle)\"" }
            if isTransient { s += ", isTransient: true" }
            return s + ")"
        }
    }
}

extension MusicPlayer.Queue.Entry {
    public enum Item: MusicItem, Equatable, Hashable, Identifiable, Sendable {
        case song(Song)
        case musicVideo(MusicVideo)

        internal init?(_mk r: _MKRecurso) {
            let x = _mkItemQualquer(r)
            if let s = x as? Song { self = .song(s) }
            else if let v = x as? MusicVideo { self = .musicVideo(v) }
            else { return nil }
        }
        internal var _r: _MKRecurso {
            switch self {
            case .song(let s): return s._r
            case .musicVideo(let v): return v._r
            }
        }

        public var id: MusicItemID { MusicItemID(_r.id) }
        public var playParameters: PlayParameters? { _r.parametros }

        public static func == (a: MusicPlayer.Queue.Entry.Item, b: MusicPlayer.Queue.Entry.Item) -> Bool {
            switch (a, b) {
            case (.song(let x), .song(let y)): return x == y
            case (.musicVideo(let x), .musicVideo(let y)): return x == y
            default: return false
            }
        }
        public typealias ID = MusicItemID
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
}

extension MusicPlayer.Queue.Entry.Item: MusicPropertyContainer {
    @usableFromInline
    internal subscript<Value>(property property: MusicAttributeProperty<MusicPlayer.Queue.Entry.Item, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<Value>(property property: MusicExtendedAttributeProperty<MusicPlayer.Queue.Entry.Item, Value>) -> Value? where Value: Decodable {
        get throws { try _r.valor(Value.self, property._nome) }
    }
    @usableFromInline
    internal subscript<RelatedMusicItemType>(property property: MusicRelationshipProperty<MusicPlayer.Queue.Entry.Item, RelatedMusicItemType>) -> MusicItemCollection<RelatedMusicItemType>?
        where RelatedMusicItemType: MusicItem, RelatedMusicItemType: Decodable {
        get throws { try _r.relacionados(RelatedMusicItemType.self, property._nome) }
    }
}

extension MusicPlayer.Queue.Entry.Item: PlayableMusicItem {}

extension MusicPlayer.Queue.Entry.Item: Codable {
    public init(from decoder: any Decoder) throws {
        let r = try _mkDecodificarRecurso(decoder)
        guard let v = MusicPlayer.Queue.Entry.Item(_mk: r) else {
            throw DecodingError.dataCorrupted(DecodingError.Context(codingPath: decoder.codingPath,
                                              debugDescription: "recurso não é música nem videoclipe: \(r.tipo)"))
        }
        self = v
    }
    public func encode(to encoder: any Encoder) throws { try _r.encode(to: encoder) }
}

extension MusicPlayer.Queue.Entry.Item: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .song(let s): return ".song(\(s))"
        case .musicVideo(let v): return ".musicVideo(\(v))"
        }
    }
    public var debugDescription: String {
        switch self {
        case .song(let s): return ".song(\(s.debugDescription))"
        case .musicVideo(let v): return ".musicVideo(\(v.debugDescription))"
        }
    }
}

extension MusicPlayer.Queue.Entry.Item: _MKItem {
    var _mkRecurso: _MKRecurso { _r }
    static var _mkTipo: String { "songs" }
}

// MARK: - Modos e estado

extension MusicPlayer {
    public enum PlaybackStatus: Equatable, Hashable, Sendable {
        case stopped
        case playing
        case paused
        case interrupted
        case seekingForward
        case seekingBackward
    }
}

extension MusicPlayer {
    public enum RepeatMode: Sendable {
        case none
        case one
        case all
    }
}

extension MusicPlayer {
    public enum ShuffleMode: Sendable {
        case off
        case songs
    }
}

extension MusicPlayer {
    public class State: Combine.ObservableObject {
        internal var _status: MusicPlayer.PlaybackStatus = .stopped
        internal var _taxa: Float = 0
        internal var _repeticao: MusicPlayer.RepeatMode? = MusicPlayer.RepeatMode.none
        internal var _aleatorio: MusicPlayer.ShuffleMode? = .off
        internal var _variante: AudioVariant?
        internal let _mudanca = PassthroughSubject<Void, Never>()
        internal let _registro = ObservationRegistrar()

        internal init() {}

        /// muda o estado da reprodução; a taxa acompanha (1 tocando, 0 parado)
        internal func _mudar(status: MusicPlayer.PlaybackStatus) {
            guard status != _status else { return }
            _mudanca.send()
            _registro.withMutation(of: self, keyPath: \.playbackStatus) { _status = status }
            let taxa: Float = status == .playing ? 1 : 0
            if taxa != _taxa {
                _registro.withMutation(of: self, keyPath: \.playbackRate) { _taxa = taxa }
            }
        }

        public var playbackStatus: MusicPlayer.PlaybackStatus {
            _registro.access(self, keyPath: \.playbackStatus)
            return _status
        }

        public var playbackRate: Float {
            get {
                _registro.access(self, keyPath: \.playbackRate)
                return _taxa
            }
            set {
                _mudanca.send()
                _registro.withMutation(of: self, keyPath: \.playbackRate) { _taxa = max(0, newValue) }
            }
        }

        public var repeatMode: MusicPlayer.RepeatMode? {
            get {
                _registro.access(self, keyPath: \.repeatMode)
                return _repeticao
            }
            set {
                _mudanca.send()
                _registro.withMutation(of: self, keyPath: \.repeatMode) { _repeticao = newValue }
            }
        }

        public var shuffleMode: MusicPlayer.ShuffleMode? {
            get {
                _registro.access(self, keyPath: \.shuffleMode)
                return _aleatorio
            }
            set {
                _mudanca.send()
                _registro.withMutation(of: self, keyPath: \.shuffleMode) { _aleatorio = newValue }
            }
        }

        /// a variante de áudio do que está tocando (nada toca sem o fluxo do serviço)
        public var audioVariant: AudioVariant? {
            _registro.access(self, keyPath: \.audioVariant)
            return _status == .stopped ? nil : _variante
        }

        public var objectWillChange: Combine.AnyPublisher<Void, Never> { _mudanca.eraseToAnyPublisher() }
        public typealias ObjectWillChangePublisher = Combine.AnyPublisher<Void, Never>
    }
}

extension MusicPlayer.State: Observation.Observable {}

// MARK: - Transição

extension MusicPlayer {
    public enum Transition: Equatable, Hashable, Sendable {
        case none
        case crossfade(options: MusicPlayer.Transition.CrossfadeOptions)

        public static let crossfade: MusicPlayer.Transition = MusicPlayer.Transition.crossfade(options: MusicPlayer.Transition.CrossfadeOptions())

        public static func crossfade(duration: TimeInterval?) -> MusicPlayer.Transition {
            MusicPlayer.Transition.crossfade(options: MusicPlayer.Transition.CrossfadeOptions(duration: duration))
        }

        public static func == (a: MusicPlayer.Transition, b: MusicPlayer.Transition) -> Bool {
            switch (a, b) {
            case (.none, .none): return true
            case (.crossfade(let x), .crossfade(let y)): return x == y
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            switch self {
            case .none: hasher.combine(0)
            case .crossfade(let o): hasher.combine(1); hasher.combine(o)
            }
        }
    }
}

extension MusicPlayer.Transition: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String {
        switch self {
        case .none: return "none"
        case .crossfade(let o): return "crossfade(options: \(o))"
        }
    }
    public var debugDescription: String { "MusicPlayer.Transition." + description }
}

extension MusicPlayer.Transition {
    public struct CrossfadeOptions: Equatable, Hashable, Sendable {
        /// nil: a duração padrão do sistema
        internal let _duracao: TimeInterval?

        public init(duration: TimeInterval? = nil) {
            _duracao = duration.map { max(0, $0) }
        }

        public static func == (a: MusicPlayer.Transition.CrossfadeOptions, b: MusicPlayer.Transition.CrossfadeOptions) -> Bool {
            a._duracao == b._duracao
        }
        public func hash(into hasher: inout Hasher) { hasher.combine(_duracao) }
    }
}

extension MusicPlayer.Transition.CrossfadeOptions: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { _duracao.map { "CrossfadeOptions(duration: \($0))" } ?? "CrossfadeOptions(duration: default)" }
    public var debugDescription: String { "MusicPlayer.Transition." + description }
}

// MARK: - ApplicationMusicPlayer

public class ApplicationMusicPlayer: MusicPlayer {
    public static let shared: ApplicationMusicPlayer = ApplicationMusicPlayer()

    internal var _queue: ApplicationMusicPlayer.Queue
    internal var _transicao: MusicPlayer.Transition = .none

    override internal init() {
        _queue = ApplicationMusicPlayer.Queue([MusicPlayer.Queue.Entry](), startingAt: nil)
        super.init()
    }

    override internal var _fila: MusicPlayer.Queue? { _queue }

    /// trocar a fila para a reprodução e volta ao começo
    public var queue: ApplicationMusicPlayer.Queue {
        get { _queue }
        set {
            stop()
            _queue = newValue
        }
    }

    public var transition: MusicPlayer.Transition {
        get { _transicao }
        set { _transicao = newValue }
    }
}

extension ApplicationMusicPlayer {
    public class Queue: MusicPlayer.Queue {
        required public init<S, PlayableMusicItemType>(for playableItems: S, startingAt startPlayableItem: S.Element? = nil)
            where S: Sequence, PlayableMusicItemType: PlayableMusicItem, PlayableMusicItemType == S.Element {
            super.init(for: playableItems, startingAt: startPlayableItem)
        }

        required public init<S>(_ entries: S, startingAt startEntry: S.Element? = nil) where S: Sequence, S.Element == MusicPlayer.Queue.Entry {
            super.init(entries, startingAt: startEntry)
        }

        required public init(arrayLiteral elements: any PlayableMusicItem...) {
            super.init(elements.map { MusicPlayer.Queue.Entry($0) }, startingAt: nil)
        }

        required public init(album: Album, startingAt startTrack: Track) {
            super.init(album: album, startingAt: startTrack)
        }

        required public init(playlist: Playlist, startingAt startPlaylistEntry: Playlist.Entry) {
            super.init(playlist: playlist, startingAt: startPlaylistEntry)
        }

        public var entries: ApplicationMusicPlayer.Queue.Entries {
            get {
                _registro.access(self, keyPath: \.currentEntry)
                return Entries(_e: _entradas)
            }
            set {
                _avisar()
                _registro.withMutation(of: self, keyPath: \.currentEntry) {
                    let atual = _indice.flatMap { $0 < _entradas.count ? _entradas[$0] : nil }
                    _entradas = newValue._e
                    _indice = atual.flatMap { a in _entradas.firstIndex { $0.id == a.id } } ?? (_entradas.isEmpty ? nil : 0)
                }
            }
        }

        public struct Entries: Equatable, Hashable, Sequence, Collection, BidirectionalCollection, RandomAccessCollection, MutableCollection, RangeReplaceableCollection, ExpressibleByArrayLiteral {
            internal var _e: [MusicPlayer.Queue.Entry]

            internal init(_e: [MusicPlayer.Queue.Entry]) { self._e = _e }
            public init() { _e = [] }

            public static func == (left: ApplicationMusicPlayer.Queue.Entries, right: ApplicationMusicPlayer.Queue.Entries) -> Bool { left._e == right._e }
            public func hash(into hasher: inout Hasher) { hasher.combine(_e) }

            public __consuming func makeIterator() -> ApplicationMusicPlayer.Queue.Entries.Iterator { _e.makeIterator() }
            public typealias Element = MusicPlayer.Queue.Entry
            public typealias Iterator = Array<MusicPlayer.Queue.Entry>.Iterator

            public var startIndex: ApplicationMusicPlayer.Queue.Entries.Index { _e.startIndex }
            public var endIndex: ApplicationMusicPlayer.Queue.Entries.Index { _e.endIndex }
            public var indices: ApplicationMusicPlayer.Queue.Entries.Indices { _e.indices }

            public func index(_ i: ApplicationMusicPlayer.Queue.Entries.Index, offsetBy distance: Int) -> ApplicationMusicPlayer.Queue.Entries.Index {
                _e.index(i, offsetBy: distance)
            }
            public func index(_ i: ApplicationMusicPlayer.Queue.Entries.Index, offsetBy distance: Int,
                              limitedBy limit: ApplicationMusicPlayer.Queue.Entries.Index) -> ApplicationMusicPlayer.Queue.Entries.Index? {
                _e.index(i, offsetBy: distance, limitedBy: limit)
            }
            public func index(after i: ApplicationMusicPlayer.Queue.Entries.Index) -> ApplicationMusicPlayer.Queue.Entries.Index { _e.index(after: i) }
            public func formIndex(after i: inout ApplicationMusicPlayer.Queue.Entries.Index) { _e.formIndex(after: &i) }
            public func distance(from start: ApplicationMusicPlayer.Queue.Entries.Index, to end: ApplicationMusicPlayer.Queue.Entries.Index) -> Int {
                _e.distance(from: start, to: end)
            }

            public subscript(bounds: Range<ApplicationMusicPlayer.Queue.Entries.Index>) -> ApplicationMusicPlayer.Queue.Entries.SubSequence {
                get { _e[bounds] }
                set { _e[bounds] = newValue }
            }
            public subscript(position: ApplicationMusicPlayer.Queue.Entries.Index) -> ApplicationMusicPlayer.Queue.Entries.Element {
                get { _e[position] }
                set { _e[position] = newValue }
            }

            public typealias Index = Array<MusicPlayer.Queue.Entry>.Index
            public typealias Indices = Array<MusicPlayer.Queue.Entry>.Indices
            public typealias SubSequence = Array<MusicPlayer.Queue.Entry>.SubSequence

            public func index(before i: ApplicationMusicPlayer.Queue.Entries.Index) -> ApplicationMusicPlayer.Queue.Entries.Index { _e.index(before: i) }
            public func formIndex(before i: inout ApplicationMusicPlayer.Queue.Entries.Index) { _e.formIndex(before: &i) }

            public mutating func replaceSubrange<C>(_ subrange: Range<ApplicationMusicPlayer.Queue.Entries.Index>, with newElements: C)
                where C: Collection, C.Element == MusicPlayer.Queue.Entry {
                _e.replaceSubrange(subrange, with: newElements)
            }

            public init(arrayLiteral elements: MusicPlayer.Queue.Entry...) { _e = elements }
            public typealias ArrayLiteralElement = MusicPlayer.Queue.Entry
        }
    }
}

// MARK: - SystemMusicPlayer

public class SystemMusicPlayer: MusicPlayer {
    public static let shared: SystemMusicPlayer = SystemMusicPlayer()

    internal var _queue: MusicPlayer.Queue

    override internal init() {
        _queue = MusicPlayer.Queue([MusicPlayer.Queue.Entry](), startingAt: nil)
        super.init()
    }

    override internal var _fila: MusicPlayer.Queue? { _queue }

    /// a fila do app Música do sistema; o mOS não tem esse app, então ela é deste processo
    public var queue: MusicPlayer.Queue {
        get { _queue }
        set {
            stop()
            _queue = newValue
        }
    }
}

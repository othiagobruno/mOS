// mOS — overlay Swift do MediaIntelligence, onda 14: o erro, os ativos de imagem e de vídeo e o FaceGroupAnalyzer.
//
// O FaceGroupAnalyzer guarda um índice de rostos por ativo numa pasta de trabalho (workingDirectory), como no macOS:
//  - insertOrUpdateAssets detecta os rostos de cada imagem com o DetectFaceRectanglesRequest do Vision do mOS e grava
//    o índice em <workingDirectory>/MediaIntelligence/rostos.json; o estado passa a .stale (falta agrupar);
//  - fetchFaces/fetchAssetIDs/allFaces/allAssetIDs leem o índice; deleteAssets/deleteAllAssets/purge apagam;
//  - identifyFaces detecta os rostos das imagens sem guardá-las, com o entityID da pessoa já agrupada.
// O agrupamento em pessoas (Entity) é o update(subprogress:) do SDK, que fica de fora: o Foundation do mOS não tem o
// Subprogress, e o mOS não tem o modelo de reconhecimento facial que o macOS usa. Sem agrupamento, allEntities é
// vazio e os rostos ficam com entityID nil, que é o estado do macOS antes do primeiro update.
import Foundation
import CoreGraphics
import Vision

// ---------------------------------------------------------------- erro

public enum MediaIntelligenceError : LocalizedError {
    case workingDirectory
    case mediaProcessing
    case faceGroupProcessing
    case resultFetching
    public var errorDescription: String? {
        switch self {
        case .workingDirectory: return "The working directory is not accessible."
        case .mediaProcessing: return "The media could not be processed."
        case .faceGroupProcessing: return "The face groups could not be processed."
        case .resultFetching: return "The results could not be fetched."
        }
    }
    public static func == (a: MediaIntelligenceError, b: MediaIntelligenceError) -> Bool { a._n == b._n }
    public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    private var _n: Int {
        switch self {
        case .workingDirectory: return 0
        case .mediaProcessing: return 1
        case .faceGroupProcessing: return 2
        case .resultFetching: return 3
        }
    }
}
extension MediaIntelligenceError : Equatable {}
extension MediaIntelligenceError : Hashable {}

// ---------------------------------------------------------------- ativos

public struct MediaIntelligenceImageAsset : Sendable {
    public struct ID : Hashable, RawRepresentable, Codable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public init(_ rawValue: String) { self.rawValue = rawValue }
        public typealias RawValue = String
    }
    public enum Kind : Sendable {
        case url(URL)
    }
    public let id: MediaIntelligenceImageAsset.ID
    public let kind: MediaIntelligenceImageAsset.Kind
    public init(id: MediaIntelligenceImageAsset.ID, kind: MediaIntelligenceImageAsset.Kind) {
        self.id = id; self.kind = kind
    }
}

public struct MediaIntelligenceVideoAsset : Sendable {
    public struct ID : Hashable, RawRepresentable, Codable, Sendable {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public init(_ rawValue: String) { self.rawValue = rawValue }
        public typealias RawValue = String
    }
    public enum Kind : Sendable {
        case url(URL)
    }
    public let id: MediaIntelligenceVideoAsset.ID
    public let kind: MediaIntelligenceVideoAsset.Kind
    public init(id: MediaIntelligenceVideoAsset.ID, kind: MediaIntelligenceVideoAsset.Kind) {
        self.id = id; self.kind = kind
    }
}

// ---------------------------------------------------------------- FaceGroupAnalyzer

final public class FaceGroupAnalyzer : Sendable {
    public struct Face : Codable, Sendable {
        public struct ID : Hashable, RawRepresentable, Codable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public init(_ rawValue: String) { self.rawValue = rawValue }
            public typealias RawValue = String
        }
        /// o identificador do rosto
        public let id: FaceGroupAnalyzer.Face.ID
        /// a caixa do rosto, normalizada na imagem (origem embaixo à esquerda, como no Vision)
        public let bounds: CGRect
        public let assetID: MediaIntelligenceImageAsset.ID
        public let entityID: FaceGroupAnalyzer.Entity.ID?

        internal init(id: Face.ID, bounds: CGRect, assetID: MediaIntelligenceImageAsset.ID, entityID: Entity.ID?) {
            self.id = id; self.bounds = bounds; self.assetID = assetID; self.entityID = entityID
        }
        private enum CodingKeys: String, CodingKey { case id, x, y, width, height, assetID, entityID }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(id, forKey: .id)
            try c.encode(Double(bounds.origin.x), forKey: .x)
            try c.encode(Double(bounds.origin.y), forKey: .y)
            try c.encode(Double(bounds.size.width), forKey: .width)
            try c.encode(Double(bounds.size.height), forKey: .height)
            try c.encode(assetID, forKey: .assetID)
            try c.encodeIfPresent(entityID, forKey: .entityID)
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            id = try c.decode(Face.ID.self, forKey: .id)
            bounds = CGRect(x: try c.decode(Double.self, forKey: .x), y: try c.decode(Double.self, forKey: .y),
                            width: try c.decode(Double.self, forKey: .width),
                            height: try c.decode(Double.self, forKey: .height))
            assetID = try c.decode(MediaIntelligenceImageAsset.ID.self, forKey: .assetID)
            entityID = try c.decodeIfPresent(Entity.ID.self, forKey: .entityID)
        }
    }
    public struct Entity : Sendable {
        public struct ID : Hashable, RawRepresentable, Codable, Sendable {
            public let rawValue: String
            public init(rawValue: String) { self.rawValue = rawValue }
            public init(_ rawValue: String) { self.rawValue = rawValue }
            public typealias RawValue = String
        }
        public let id: FaceGroupAnalyzer.Entity.ID
    }
    public enum State : Int, Codable, Sendable {
        case ready
        case stale
        case updating
    }

    final public let workingDirectory: URL
    private let _armazem: _MIArmazem

    public init(workingDirectory: URL) throws {
        self.workingDirectory = workingDirectory
        let pasta = workingDirectory.appendingPathComponent("MediaIntelligence", isDirectory: true)
        do { try FileManager.default.createDirectory(at: pasta, withIntermediateDirectories: true) }
        catch { throw MediaIntelligenceError.workingDirectory }
        _armazem = _MIArmazem(arquivo: pasta.appendingPathComponent("rostos.json"))
    }

    /// o estado do agrupamento: .ready sem nada pendente, .stale com ativos novos ainda não agrupados
    nonisolated(nonsending) final public var state: FaceGroupAnalyzer.State {
        get async { await _armazem.estado() }
    }

    /// apaga o índice de rostos guardado na pasta de trabalho
    nonisolated(nonsending) public static func purge(workingDirectory: URL) async throws {
        let pasta = workingDirectory.appendingPathComponent("MediaIntelligence", isDirectory: true)
        guard FileManager.default.fileExists(atPath: pasta.path) else { return }
        do { try FileManager.default.removeItem(at: pasta) } catch { throw MediaIntelligenceError.workingDirectory }
    }

    final nonisolated(nonsending) public func insertOrUpdateAssets(_ assets: [MediaIntelligenceImageAsset]) async throws
        -> some AsyncSequence<(assetID: MediaIntelligenceImageAsset.ID, faces: Array<FaceGroupAnalyzer.Face>), any Error>
    {
        var saida: [(assetID: MediaIntelligenceImageAsset.ID, faces: [Face])] = []
        for a in assets {
            let caixas = try await _miRostos(a)
            let rostos = caixas.enumerated().map { i, r in
                Face(id: Face.ID("\(a.id.rawValue)#\(i)"), bounds: r, assetID: a.id, entityID: nil)
            }
            saida.append((assetID: a.id, faces: rostos))
        }
        try await _armazem.guardar(saida.map { ($0.assetID, $0.faces) })
        return _miSequencia(saida)
    }

    final nonisolated(nonsending) public func deleteAssets(_ assetIDs: [MediaIntelligenceImageAsset.ID]) async throws {
        try await _armazem.apagar(Set(assetIDs))
    }

    final nonisolated(nonsending) public func deleteAllAssets() async throws {
        try await _armazem.apagarTudo()
    }

    final public var allEntities: some AsyncSequence<FaceGroupAnalyzer.Entity, any Error> {
        _miLer(_armazem) { $0.entidades.map { Entity(id: $0) } }
    }
    final public var allAssetIDs: some AsyncSequence<MediaIntelligenceImageAsset.ID, any Error> {
        _miLer(_armazem) { $0.ordem }
    }
    final public var allFaces: some AsyncSequence<FaceGroupAnalyzer.Face, any Error> {
        _miLer(_armazem) { d in d.ordem.flatMap { d.rostos[$0] ?? [] } }
    }
    final public var allAssetIDsByEntityID: some AsyncSequence<(entityID: FaceGroupAnalyzer.Entity.ID, assetIDs: Array<MediaIntelligenceImageAsset.ID>), any Error> {
        _miLer(_armazem) { d in d.entidades.map { e in (entityID: e, assetIDs: d.ativos(de: e)) } }
    }
    final public var allFacesByEntityID: some AsyncSequence<(entityID: FaceGroupAnalyzer.Entity.ID, faces: Array<FaceGroupAnalyzer.Face>), any Error> {
        _miLer(_armazem) { d in d.entidades.map { e in (entityID: e, faces: d.rostos(de: e)) } }
    }

    final public func fetchFaces(_ faceIDs: [FaceGroupAnalyzer.Face.ID]) throws -> some AsyncSequence<FaceGroupAnalyzer.Face, any Error> {
        try _conferirPasta()
        let pedidos = faceIDs
        return _miLer(_armazem) { d in
            let todos = Dictionary(d.ordem.flatMap { d.rostos[$0] ?? [] }.map { ($0.id, $0) }, uniquingKeysWith: { a, _ in a })
            return pedidos.compactMap { todos[$0] }
        }
    }
    final public func fetchFaces(for entityIDs: [FaceGroupAnalyzer.Entity.ID]) throws -> some AsyncSequence<(entityID: FaceGroupAnalyzer.Entity.ID, faces: Array<FaceGroupAnalyzer.Face>), any Error> {
        try _conferirPasta()
        let pedidos = entityIDs
        return _miLer(_armazem) { d in pedidos.map { e in (entityID: e, faces: d.rostos(de: e)) } }
    }
    final public func fetchFaces(in assetIDs: [MediaIntelligenceImageAsset.ID]) throws -> some AsyncSequence<(assetID: MediaIntelligenceImageAsset.ID, faces: Array<FaceGroupAnalyzer.Face>), any Error> {
        try _conferirPasta()
        let pedidos = assetIDs
        return _miLer(_armazem) { d in pedidos.compactMap { a in d.rostos[a].map { (assetID: a, faces: $0) } } }
    }
    final public func fetchAssetIDs(for entityIDs: [FaceGroupAnalyzer.Entity.ID]) throws -> some AsyncSequence<(entityID: FaceGroupAnalyzer.Entity.ID, assetIDs: Array<MediaIntelligenceImageAsset.ID>), any Error> {
        try _conferirPasta()
        let pedidos = entityIDs
        return _miLer(_armazem) { d in pedidos.map { e in (entityID: e, assetIDs: d.ativos(de: e)) } }
    }

    /// os rostos das imagens, sem guardá-las no índice
    final nonisolated(nonsending) public func identifyFaces(in assets: [MediaIntelligenceImageAsset]) async throws
        -> some AsyncSequence<(assetID: MediaIntelligenceImageAsset.ID, faces: Array<FaceGroupAnalyzer.Face>), any Error>
    {
        var saida: [(assetID: MediaIntelligenceImageAsset.ID, faces: [Face])] = []
        for a in assets {
            let caixas = try await _miRostos(a)
            saida.append((assetID: a.id, faces: caixas.enumerated().map { i, r in
                Face(id: Face.ID("\(a.id.rawValue)#\(i)"), bounds: r, assetID: a.id, entityID: nil)
            }))
        }
        return _miSequencia(saida)
    }

    /// a pasta de trabalho sumiu: o índice não pode ser lido
    private func _conferirPasta() throws {
        var dir = false
        guard FileManager.default.fileExists(atPath: workingDirectory.path, isDirectory: &dir), dir else {
            throw MediaIntelligenceError.resultFetching
        }
    }
}

// ---------------------------------------------------------------- detecção e índice

/// as caixas normalizadas dos rostos da imagem, pelo Vision do mOS
private func _miRostos(_ a: MediaIntelligenceImageAsset) async throws -> [CGRect] {
    guard case .url(let u) = a.kind else { throw MediaIntelligenceError.mediaProcessing }
    guard FileManager.default.fileExists(atPath: u.path) else { throw MediaIntelligenceError.mediaProcessing }
    do {
        return try await DetectFaceRectanglesRequest().perform(on: u).map { $0.boundingBox.cgRect }
    } catch {
        throw MediaIntelligenceError.mediaProcessing
    }
}

/// a sequência assíncrona de uma lista já pronta
private func _miSequencia<T: Sendable>(_ v: [T]) -> AsyncThrowingStream<T, any Error> {
    AsyncThrowingStream { c in
        for x in v { c.yield(x) }
        c.finish()
    }
}

/// a sequência de uma consulta ao índice, lida quando a sequência é percorrida
private func _miLer<T: Sendable>(_ a: _MIArmazem, _ f: @escaping @Sendable (_MIDados) -> [T]) -> AsyncThrowingStream<T, any Error> {
    AsyncThrowingStream { c in
        let t = Task {
            do {
                let d = try await a.dados()
                for x in f(d) { c.yield(x) }
                c.finish()
            } catch {
                c.finish(throwing: MediaIntelligenceError.resultFetching)
            }
        }
        c.onTermination = { _ in t.cancel() }
    }
}

/// o índice gravado: os rostos por ativo, na ordem de inserção, e as pessoas agrupadas
internal struct _MIDados: Codable, Sendable {
    var ordem: [MediaIntelligenceImageAsset.ID] = []
    var rostos: [MediaIntelligenceImageAsset.ID: [FaceGroupAnalyzer.Face]] = [:]
    var entidades: [FaceGroupAnalyzer.Entity.ID] = []
    var pendente = false
    func rostos(de e: FaceGroupAnalyzer.Entity.ID) -> [FaceGroupAnalyzer.Face] {
        ordem.flatMap { rostos[$0] ?? [] }.filter { $0.entityID == e }
    }
    func ativos(de e: FaceGroupAnalyzer.Entity.ID) -> [MediaIntelligenceImageAsset.ID] {
        ordem.filter { (rostos[$0] ?? []).contains { $0.entityID == e } }
    }
}

internal actor _MIArmazem {
    let arquivo: URL
    private var cache: _MIDados?
    init(arquivo: URL) { self.arquivo = arquivo }

    func dados() throws -> _MIDados {
        if let c = cache { return c }
        var d = _MIDados()
        if FileManager.default.fileExists(atPath: arquivo.path) {
            do { d = try JSONDecoder().decode(_MIDados.self, from: Data(contentsOf: arquivo)) }
            catch { throw MediaIntelligenceError.resultFetching }
        }
        cache = d
        return d
    }
    private func gravar(_ d: _MIDados) throws {
        do { try JSONEncoder().encode(d).write(to: arquivo, options: .atomic) }
        catch { throw MediaIntelligenceError.workingDirectory }
        cache = d
    }
    func estado() -> FaceGroupAnalyzer.State {
        ((try? dados())?.pendente ?? false) ? .stale : .ready
    }
    func guardar(_ novos: [(MediaIntelligenceImageAsset.ID, [FaceGroupAnalyzer.Face])]) throws {
        var d = try dados()
        for (a, f) in novos {
            if d.rostos[a] == nil { d.ordem.append(a) }
            d.rostos[a] = f
        }
        if !novos.isEmpty { d.pendente = true }
        try gravar(d)
    }
    func apagar(_ ids: Set<MediaIntelligenceImageAsset.ID>) throws {
        var d = try dados()
        d.ordem.removeAll { ids.contains($0) }
        for a in ids { d.rostos.removeValue(forKey: a) }
        let vivas = Set(d.ordem.flatMap { d.rostos[$0] ?? [] }.compactMap { $0.entityID })
        d.entidades.removeAll { !vivas.contains($0) }
        try gravar(d)
    }
    func apagarTudo() throws { try gravar(_MIDados()) }
}

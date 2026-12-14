// mOS — CoreTransferable (macOS 13+): Transferable, as representações de transferência e a ponte com o NSItemProvider.
//
// Desenho igual ao da Apple (nomes da .tbd do MacOSX.sdk): cada TransferRepresentation se decompõe, pelo requisito
// oculto _decomposedTransferRepresentation(_:inputs:), numa lista de ResolvedTransferRepresentation (tipo de
// conteúdo, moeda — Data ou arquivo — e os fechos de exportar/importar já sem o tipo concreto). Exportar e importar
// (Data, arquivo, NSItemProvider) percorrem essa lista na ordem em que o app declarou as representações.
//
// No mOS não há área de transferência entre processos com coordenação de arquivo: o arquivo exportado é gravado
// no diretório temporário (NSTemporaryDirectory) e o "abrir no lugar" entrega o arquivo original sem cópia.

import Foundation
import Combine
import UniformTypeIdentifiers

// MARK: - moeda de transferência

/// O que uma representação produz ou consome: Data ou um arquivo.
public protocol TransferableCurrency: Sendable {}

extension Data: TransferableCurrency {}

/// Arquivo que o app entrega ao exportar.
public struct SentTransferredFile: Sendable, TransferableCurrency {
    public let file: URL
    public let allowAccessingOriginalFile: Bool
    public let isTemporarySentFile: Bool
    public init(_ file: URL, allowAccessingOriginalFile: Bool = false) {
        self.file = file
        self.allowAccessingOriginalFile = allowAccessingOriginalFile
        self.isTemporarySentFile = false
    }
    public init(_ file: URL, isTemporary: Bool) {
        self.file = file
        self.allowAccessingOriginalFile = false
        self.isTemporarySentFile = isTemporary
    }
}

/// Arquivo que o app recebe ao importar.
public struct ReceivedTransferredFile: Sendable, TransferableCurrency {
    public let file: URL
    public let isOriginalFile: Bool
    init(file: URL, isOriginalFile: Bool) {
        self.file = file
        self.isOriginalFile = isOriginalFile
    }
}

// MARK: - erros

public enum TransferableError: Error, Hashable, CustomStringConvertible {
    case coordinatedFileReadingFailed(URL)
    case exportFailed
    case importFailed
    case noConformingContentTypes(_ contentType: UTType)
    case noConformingContentTypesForExport(_ contentType: UTType)

    public var description: String {
        switch self {
        case .coordinatedFileReadingFailed(let u): return "não deu para ler o arquivo \(u.path)"
        case .exportFailed: return "a exportação do item falhou"
        case .importFailed: return "a importação do item falhou"
        case .noConformingContentTypes(let t): return "nenhuma representação importa \(t.identifier)"
        case .noConformingContentTypesForExport(let t): return "nenhuma representação exporta \(t.identifier)"
        }
    }
}

// MARK: - visibilidade

public struct TransferRepresentationVisibility: Sendable, Equatable {
    let nivel: Int
    init(nivel: Int) { self.nivel = nivel }
    public static var all: TransferRepresentationVisibility { .init(nivel: 0) }
    public static var team: TransferRepresentationVisibility { .init(nivel: 1) }
    public static var group: TransferRepresentationVisibility { .init(nivel: 2) }
    public static var ownProcess: TransferRepresentationVisibility { .init(nivel: 3) }
    public static func == (a: TransferRepresentationVisibility, b: TransferRepresentationVisibility) -> Bool { a.nivel == b.nivel }
    /// uma representação visível para `v` aparece também para quem está dentro (processo ⊂ grupo ⊂ equipe ⊂ todos)
    func alcanca(_ pedido: TransferRepresentationVisibility) -> Bool { pedido.nivel >= nivel }
}

// MARK: - representação resolvida

public struct ResolvedTransferRepresentation: Sendable {
    public enum SuggestedFileNameStorage: Sendable {
        case `static`(String)
        case dynamic(@Sendable (any Transferable) -> String?)
    }
    public var contentType: UTType
    public var exporting: (@Sendable (any Transferable) async throws -> any TransferableCurrency)?
    public var importing: (@Sendable (any TransferableCurrency) async throws -> any Transferable)?
    public var exportingCondition: (@Sendable (any Transferable) throws -> Bool)?
    public var representationType: any TransferableCurrency.Type
    public var shouldAttemptToOpenInPlace: Bool?
    public var suggestedFileNameStorage: SuggestedFileNameStorage?
    public var visibility: TransferRepresentationVisibility

    public var suggestedFileName: String? {
        get { if case .static(let s)? = suggestedFileNameStorage { return s }; return nil }
        set { suggestedFileNameStorage = newValue.map { .static($0) } }
    }

    init(contentType: UTType, representationType: any TransferableCurrency.Type) {
        self.contentType = contentType
        self.representationType = representationType
        self.shouldAttemptToOpenInPlace = nil
        self.visibility = .all
    }

    var ehArquivo: Bool { representationType != Data.self }

    func nomeSugerido(para item: any Transferable) -> String? {
        switch suggestedFileNameStorage {
        case .static(let s)?: return s
        case .dynamic(let f)?: return f(item)
        case nil: return nil
        }
    }
    func exporta(_ item: any Transferable) -> Bool {
        guard exporting != nil else { return false }
        guard let c = exportingCondition else { return true }
        return (try? c(item)) ?? false
    }
}

public struct _TransferRepresentationInputs {
    public init() {}
}

public struct _TransferRepresentationOutputs {
    public let storage: [ResolvedTransferRepresentation]
    init(storage: [ResolvedTransferRepresentation]) { self.storage = storage }
}

public struct _TransferRepresentationValue<Value> {
    let value: Value
    public init(_ value: Value) { self.value = value }
}

// MARK: - protocolos

public protocol TransferRepresentation<Item>: Sendable {
    associatedtype Item: Transferable
    associatedtype Body: TransferRepresentation
    @TransferRepresentationBuilder<Self.Item> var body: Self.Body { get }
    static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                  inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs
}

extension TransferRepresentation {
    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        Body._decomposedTransferRepresentation(_TransferRepresentationValue<Body>(representation.value.body), inputs: inputs)
    }
}

extension TransferRepresentation where Body == Never {
    /// as representações folha não têm corpo: elas se decompõem direto em representações resolvidas
    public var body: Never { fatalError("\(Self.self) não tem corpo") }
}

/// decompõe uma representação qualquer (abre o existencial)
func _resolver<R: TransferRepresentation>(_ r: R) -> [ResolvedTransferRepresentation] {
    R._decomposedTransferRepresentation(_TransferRepresentationValue(r), inputs: _TransferRepresentationInputs()).storage
}

@preconcurrency public protocol Transferable: Sendable {
    associatedtype Representation: TransferRepresentation
    @TransferRepresentationBuilder<Self> static var transferRepresentation: Self.Representation { get }
}

@_functionBuilder public struct TransferRepresentationBuilder<Item> where Item: Transferable {
    public static func buildExpression<Encoder, Decoder>(_ content: CodableRepresentation<Item, Encoder, Decoder>)
        -> CodableRepresentation<Item, Encoder, Decoder>
        where Item: Decodable, Item: Encodable, Encoder: TopLevelEncoder, Decoder: TopLevelDecoder,
              Encoder.Output == Data, Decoder.Input == Data {
        content
    }
    @_alwaysEmitIntoClient public static func buildExpression<R>(_ content: R) -> R
        where Item == R.Item, R: TransferRepresentation { content }
    @_alwaysEmitIntoClient public static func buildBlock<Content>(_ content: Content) -> Content
        where Item == Content.Item, Content: TransferRepresentation { content }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2>(_ c1: C1, _ c2: C2) -> TupleTransferRepresentation<Item, (C1, C2)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C1.Item == C2.Item {
        TupleTransferRepresentation<Item, (C1, C2)>((c1, c2))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3>(_ c1: C1, _ c2: C2, _ c3: C3)
        -> TupleTransferRepresentation<Item, (C1, C2, C3)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C1.Item == C2.Item, C2.Item == C3.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3)>((c1, c2, c3))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4>(_ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4)>((c1, c2, c3, c4))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5>(_ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation,
              C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item, C4.Item == C5.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5)>((c1, c2, c3, c4, c5))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5, C6>(_ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4,
                                                                              _ c5: C5, _ c6: C6)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation, C6: TransferRepresentation,
              C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item, C4.Item == C5.Item, C5.Item == C6.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6)>((c1, c2, c3, c4, c5, c6))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5, C6, C7>(_ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4,
                                                                                  _ c5: C5, _ c6: C6, _ c7: C7)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation, C6: TransferRepresentation, C7: TransferRepresentation,
              C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item, C4.Item == C5.Item, C5.Item == C6.Item,
              C6.Item == C7.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7)>((c1, c2, c3, c4, c5, c6, c7))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5, C6, C7, C8>(_ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4,
                                                                                      _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation, C6: TransferRepresentation, C7: TransferRepresentation,
              C8: TransferRepresentation, C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item, C4.Item == C5.Item,
              C5.Item == C6.Item, C6.Item == C7.Item, C7.Item == C8.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8)>((c1, c2, c3, c4, c5, c6, c7, c8))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5, C6, C7, C8, C9>(_ c1: C1, _ c2: C2, _ c3: C3,
                                                                                          _ c4: C4, _ c5: C5, _ c6: C6,
                                                                                          _ c7: C7, _ c8: C8, _ c9: C9)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8, C9)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation, C6: TransferRepresentation, C7: TransferRepresentation,
              C8: TransferRepresentation, C9: TransferRepresentation, C1.Item == C2.Item, C2.Item == C3.Item,
              C3.Item == C4.Item, C4.Item == C5.Item, C5.Item == C6.Item, C6.Item == C7.Item, C7.Item == C8.Item,
              C8.Item == C9.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8, C9)>((c1, c2, c3, c4, c5, c6, c7, c8, c9))
    }
    @_alwaysEmitIntoClient public static func buildBlock<C1, C2, C3, C4, C5, C6, C7, C8, C9, C10>(
        _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5, _ c6: C6, _ c7: C7, _ c8: C8, _ c9: C9, _ c10: C10)
        -> TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8, C9, C10)>
        where Item == C1.Item, C1: TransferRepresentation, C2: TransferRepresentation, C3: TransferRepresentation,
              C4: TransferRepresentation, C5: TransferRepresentation, C6: TransferRepresentation, C7: TransferRepresentation,
              C8: TransferRepresentation, C9: TransferRepresentation, C10: TransferRepresentation,
              C1.Item == C2.Item, C2.Item == C3.Item, C3.Item == C4.Item, C4.Item == C5.Item, C5.Item == C6.Item,
              C6.Item == C7.Item, C7.Item == C8.Item, C8.Item == C9.Item, C9.Item == C10.Item {
        TupleTransferRepresentation<Item, (C1, C2, C3, C4, C5, C6, C7, C8, C9, C10)>((c1, c2, c3, c4, c5, c6, c7, c8, c9, c10))
    }
}

// MARK: - Never

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
@_originallyDefinedIn(module: "SwiftUI", macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0)
extension Never {
    public typealias Body = Never
    public var body: Never { fatalError("Never não tem corpo") }
}

extension Never: TransferRepresentation {
    public typealias Item = Never
    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Never>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        _TransferRepresentationOutputs(storage: [])
    }
}

extension Never: Transferable {
    public typealias Representation = Never
    public static var transferRepresentation: Never { fatalError("Never não tem representação de transferência") }
}

// MARK: - representações folha

public struct DataRepresentation<Item>: TransferRepresentation where Item: Transferable {
    public typealias Body = Never
    let contentType: UTType
    let exporting: (@Sendable (Item) async throws -> Data)?
    let importing: (@Sendable (Data) async throws -> Item)?

    public init(contentType: UTType, exporting: @escaping @Sendable (Item) async throws -> Data,
                importing: @escaping @Sendable (Data) async throws -> Item) {
        self.contentType = contentType; self.exporting = exporting; self.importing = importing
    }
    public init(exportedContentType: UTType, exporting: @escaping @Sendable (Item) async throws -> Data) {
        self.contentType = exportedContentType; self.exporting = exporting; self.importing = nil
    }
    public init(importedContentType: UTType, importing: @escaping @Sendable (Data) async throws -> Item) {
        self.contentType = importedContentType; self.exporting = nil; self.importing = importing
    }

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        var res = ResolvedTransferRepresentation(contentType: r.contentType, representationType: Data.self)
        if let ex = r.exporting {
            res.exporting = { item in
                guard let i = item as? Item else { throw TransferableError.exportFailed }
                return try await ex(i)
            }
        }
        if let im = r.importing {
            res.importing = { moeda in
                guard let d = moeda as? Data else { throw TransferableError.importFailed }
                return try await im(d)
            }
        }
        return _TransferRepresentationOutputs(storage: [res])
    }
}

public struct FileRepresentation<Item>: TransferRepresentation where Item: Transferable {
    public typealias Body = Never
    let contentType: UTType
    let noLugar: Bool
    let exporting: (@Sendable (Item) async throws -> SentTransferredFile)?
    let importing: (@Sendable (ReceivedTransferredFile) async throws -> Item)?

    public init(contentType: UTType, shouldAttemptToOpenInPlace: Bool = false,
                exporting: @escaping @Sendable (Item) async throws -> SentTransferredFile,
                importing: @escaping @Sendable (ReceivedTransferredFile) async throws -> Item) {
        self.contentType = contentType; self.noLugar = shouldAttemptToOpenInPlace
        self.exporting = exporting; self.importing = importing
    }
    public init(exportedContentType: UTType, shouldAllowToOpenInPlace: Bool = false,
                exporting: @escaping @Sendable (Item) async throws -> SentTransferredFile) {
        self.contentType = exportedContentType; self.noLugar = shouldAllowToOpenInPlace
        self.exporting = exporting; self.importing = nil
    }
    public init(importedContentType: UTType, shouldAttemptToOpenInPlace: Bool = false,
                importing: @escaping @Sendable (ReceivedTransferredFile) async throws -> Item) {
        self.contentType = importedContentType; self.noLugar = shouldAttemptToOpenInPlace
        self.exporting = nil; self.importing = importing
    }

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        var res = ResolvedTransferRepresentation(contentType: r.contentType,
                                                 representationType: r.exporting != nil ? SentTransferredFile.self
                                                                                        : ReceivedTransferredFile.self)
        res.shouldAttemptToOpenInPlace = r.noLugar
        if let ex = r.exporting {
            res.exporting = { item in
                guard let i = item as? Item else { throw TransferableError.exportFailed }
                return try await ex(i)
            }
        }
        if let im = r.importing {
            res.importing = { moeda in
                if let f = moeda as? ReceivedTransferredFile { return try await im(f) }
                if let s = moeda as? SentTransferredFile { return try await im(ReceivedTransferredFile(file: s.file, isOriginalFile: s.allowAccessingOriginalFile)) }
                throw TransferableError.importFailed
            }
        }
        return _TransferRepresentationOutputs(storage: [res])
    }
}

public struct ProxyRepresentation<Item, ProxyRepresentation>: TransferRepresentation
    where Item: Transferable, ProxyRepresentation: Transferable {
    public typealias Body = Never
    let exporting: (@Sendable (Item) async throws -> ProxyRepresentation)?
    let importing: (@Sendable (ProxyRepresentation) async throws -> Item)?

    public init(importing: @escaping @Sendable (ProxyRepresentation) throws -> Item) {
        self.exporting = nil; self.importing = { try importing($0) }
    }
    public init(importing: @escaping @Sendable (ProxyRepresentation) async throws -> Item) {
        self.exporting = nil; self.importing = importing
    }
    public init(exporting: @escaping @Sendable (Item) throws -> ProxyRepresentation) {
        self.exporting = { try exporting($0) }; self.importing = nil
    }
    public init(exporting: @escaping @Sendable (Item) async throws -> ProxyRepresentation) {
        self.exporting = exporting; self.importing = nil
    }
    public init(exporting: @escaping @Sendable (Item) throws -> ProxyRepresentation,
                importing: @escaping @Sendable (ProxyRepresentation) throws -> Item) {
        self.exporting = { try exporting($0) }; self.importing = { try importing($0) }
    }
    public init(exporting: @escaping @Sendable (Item) async throws -> ProxyRepresentation,
                importing: @escaping @Sendable (ProxyRepresentation) async throws -> Item) {
        self.exporting = exporting; self.importing = importing
    }
    public init(exporting: @escaping @Sendable (Item) throws -> ProxyRepresentation,
                importing: @escaping @Sendable (ProxyRepresentation) async throws -> Item) {
        self.exporting = { try exporting($0) }; self.importing = importing
    }

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        // as representações do tipo intermediário, com os fechos embrulhados para o tipo do item
        let internas = _resolver(ProxyRepresentation.transferRepresentation)
        var saida: [ResolvedTransferRepresentation] = []
        for var res in internas {
            let exInterno = res.exporting, imInterno = res.importing
            let nome = res.suggestedFileNameStorage
            res.exporting = nil; res.importing = nil; res.exportingCondition = nil
            if let ex = r.exporting, let exI = exInterno {
                res.exporting = { item in
                    guard let i = item as? Item else { throw TransferableError.exportFailed }
                    return try await exI(try await ex(i))
                }
            }
            if let im = r.importing, let imI = imInterno {
                res.importing = { moeda in
                    guard let p = try await imI(moeda) as? ProxyRepresentation else { throw TransferableError.importFailed }
                    return try await im(p)
                }
            }
            if case .dynamic(let f)? = nome, let ex = r.exporting {
                // o nome dinâmico do intermediário precisa do intermediário: sem ele, fica sem nome
                _ = f; _ = ex
                res.suggestedFileNameStorage = nil
            }
            if res.exporting != nil || res.importing != nil { saida.append(res) }
        }
        return _TransferRepresentationOutputs(storage: saida)
    }
}

@preconcurrency public struct CodableRepresentation<Item, Encoder, Decoder>: TransferRepresentation, Sendable
    where Item: Transferable, Item: Decodable, Item: Encodable, Encoder: TopLevelEncoder, Encoder: Sendable,
          Decoder: TopLevelDecoder, Decoder: Sendable, Encoder.Output == Data, Decoder.Input == Data {
    public typealias Body = Never
    let contentType: UTType
    let encoder: Encoder
    let decoder: Decoder

    public init(for itemType: Item.Type = Item.self, contentType: UTType)
        where Encoder == JSONEncoder, Decoder == JSONDecoder {
        self.contentType = contentType; self.encoder = JSONEncoder(); self.decoder = JSONDecoder()
    }
    public init(for itemType: Item.Type = Item.self, contentType: UTType, encoder: Encoder, decoder: Decoder) {
        self.contentType = contentType; self.encoder = encoder; self.decoder = decoder
    }

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        let enc = r.encoder, dec = r.decoder
        var res = ResolvedTransferRepresentation(contentType: r.contentType, representationType: Data.self)
        res.exporting = { item in
            guard let i = item as? Item else { throw TransferableError.exportFailed }
            return try enc.encode(i)
        }
        res.importing = { moeda in
            guard let d = moeda as? Data else { throw TransferableError.importFailed }
            return try dec.decode(Item.self, from: d)
        }
        return _TransferRepresentationOutputs(storage: [res])
    }
}

// MARK: - composição

public struct TupleTransferRepresentation<Item, Value>: TransferRepresentation where Item: Transferable, Value: Sendable {
    @usableFromInline internal var value: Value
    @usableFromInline internal init(_ value: Value) { self.value = value }
    public var body: some TransferRepresentation { _NuncaRepresentacao<Item>() }

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        var saida: [ResolvedTransferRepresentation] = []
        for filho in Mirror(reflecting: representation.value.value).children {
            if let r = filho.value as? any TransferRepresentation { saida += _resolver(r) }
        }
        return _TransferRepresentationOutputs(storage: saida)
    }
}

/// corpo vazio das composições (a tupla se decompõe pelos filhos, não pelo corpo)
struct _NuncaRepresentacao<Item: Transferable>: TransferRepresentation {
    typealias Body = Never
    static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                  inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        _TransferRepresentationOutputs(storage: [])
    }
}

public struct _ConditionalTransferRepresentation<Base>: TransferRepresentation where Base: TransferRepresentation {
    public typealias Item = Base.Item
    public typealias Body = Never
    let base: Base
    let condicao: @Sendable (Base.Item) -> Bool

    public static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                         inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        let cond = r.condicao
        let base = _resolver(r.base).map { res -> ResolvedTransferRepresentation in
            var res = res
            let anterior = res.exportingCondition
            res.exportingCondition = { item in
                guard let i = item as? Base.Item else { return false }
                return try (anterior?(item) ?? true) && cond(i)
            }
            return res
        }
        return _TransferRepresentationOutputs(storage: base)
    }
}

/// modificador genérico: aplica uma mudança a cada representação resolvida da base
struct _RepresentacaoAjustada<Base: TransferRepresentation>: TransferRepresentation {
    typealias Item = Base.Item
    typealias Body = Never
    let base: Base
    let ajuste: @Sendable (inout ResolvedTransferRepresentation) -> Void

    static func _decomposedTransferRepresentation(_ representation: _TransferRepresentationValue<Self>,
                                                  inputs: _TransferRepresentationInputs) -> _TransferRepresentationOutputs {
        let r = representation.value
        return _TransferRepresentationOutputs(storage: _resolver(r.base).map { var x = $0; r.ajuste(&x); return x })
    }
}

extension TransferRepresentation {
    public func exportingCondition(_ condition: @escaping @Sendable (Self.Item) -> Bool) -> _ConditionalTransferRepresentation<Self> {
        _ConditionalTransferRepresentation(base: self, condicao: condition)
    }
    public func visibility(_ visibility: TransferRepresentationVisibility) -> some TransferRepresentation<Self.Item> {
        _RepresentacaoAjustada(base: self) { $0.visibility = visibility }
    }
    public func suggestedFileName(_ fileName: String) -> some TransferRepresentation<Self.Item> {
        _RepresentacaoAjustada(base: self) { $0.suggestedFileNameStorage = .static(fileName) }
    }
    public func suggestedFileName(_ fileName: @escaping @Sendable (Self.Item) -> String?) -> some TransferRepresentation<Self.Item> {
        _RepresentacaoAjustada(base: self) {
            $0.suggestedFileNameStorage = .dynamic { item in (item as? Self.Item).flatMap(fileName) }
        }
    }
}

// MARK: - tipos do sistema

extension Data: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        DataRepresentation<Data>(contentType: .data, exporting: { $0 }, importing: { $0 })
    }
}

extension String: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        DataRepresentation<String>(contentType: .utf8PlainText, exporting: { Data($0.utf8) }, importing: { d in
            guard let s = String(data: d, encoding: .utf8) else { throw TransferableError.importFailed }
            return s
        })
        DataRepresentation<String>(importedContentType: .plainText, importing: { d in
            guard let s = String(data: d, encoding: .utf8) ?? String(data: d, encoding: .isoLatin1) else {
                throw TransferableError.importFailed
            }
            return s
        })
    }
}

extension URL: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        DataRepresentation<URL>(contentType: .url, exporting: { Data($0.absoluteString.utf8) }, importing: { d in
            guard let s = String(data: d, encoding: .utf8),
                  let u = URL(string: s.trimmingCharacters(in: .whitespacesAndNewlines)) else {
                throw TransferableError.importFailed
            }
            return u
        })
        FileRepresentation<URL>(importedContentType: .item, shouldAttemptToOpenInPlace: true, importing: { $0.file })
    }
}

extension AttributedString: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        ProxyRepresentation<AttributedString, String>(exporting: { String($0.characters) }, importing: { AttributedString($0) })
    }
}

// MARK: - exportar e importar

extension Transferable {
    static var _representacoes: [ResolvedTransferRepresentation] { _resolver(Self.transferRepresentation) }

    public static func exportedContentTypes(visibility: TransferRepresentationVisibility = .all) -> [UTType] {
        _unicos(_representacoes.filter { $0.exporting != nil && $0.visibility.alcanca(visibility) }.map(\.contentType))
    }
    public static func importedContentTypes() -> [UTType] {
        _unicos(_representacoes.filter { $0.importing != nil }.map(\.contentType))
    }
    public static func exportedDataContentTypes(visibility: TransferRepresentationVisibility = .all) -> [UTType] {
        _unicos(_representacoes.filter { $0.exporting != nil && !$0.ehArquivo && $0.visibility.alcanca(visibility) }.map(\.contentType))
    }
    public static func exportedFileContentTypes(visibility: TransferRepresentationVisibility = .all) -> [UTType] {
        _unicos(_representacoes.filter { $0.exporting != nil && $0.ehArquivo && $0.visibility.alcanca(visibility) }.map(\.contentType))
    }
    public static var readableContentTypes: [UTType] { importedContentTypes() }
    public static var writableContentTypes: [UTType] { exportedContentTypes() }

    public func exportedContentTypes(_ visibility: TransferRepresentationVisibility = .all) -> [UTType] {
        _unicos(Self._representacoes.filter { $0.exporta(self) && $0.visibility.alcanca(visibility) }.map(\.contentType))
    }
    public func importedContentTypes() -> [UTType] { Self.importedContentTypes() }

    public var suggestedFilename: String? {
        for r in Self._representacoes where r.exporta(self) {
            if let n = r.nomeSugerido(para: self) { return n }
        }
        return nil
    }

    /// a primeira representação exportável cujo tipo conforma ao pedido (nil = a primeira)
    func _exportadora(_ tipo: UTType?) throws -> ResolvedTransferRepresentation {
        let todas = Self._representacoes.filter { $0.exporta(self) }
        if let tipo {
            if let r = todas.first(where: { $0.contentType.conforms(to: tipo) }) { return r }
            throw TransferableError.noConformingContentTypesForExport(tipo)
        }
        if let r = todas.first { return r }
        throw TransferableError.exportFailed
    }

    public func exported(as contentType: UTType?) async throws -> Data {
        let r = try _exportadora(contentType)
        guard let ex = r.exporting else { throw TransferableError.exportFailed }
        let moeda = try await ex(self)
        if let d = moeda as? Data { return d }
        if let f = moeda as? SentTransferredFile {
            guard let d = try? Data(contentsOf: f.file) else { throw TransferableError.coordinatedFileReadingFailed(f.file) }
            return d
        }
        throw TransferableError.exportFailed
    }

    public func data(contentType: UTType) async throws -> Data { try await exported(as: contentType) }

    public func export(to destinationDirectory: URL, contentType: UTType?) async throws -> URL {
        let r = try _exportadora(contentType)
        guard let ex = r.exporting else { throw TransferableError.exportFailed }
        let moeda = try await ex(self)
        let base = r.nomeSugerido(para: self) ?? "Item"
        var destino = destinationDirectory.appendingPathComponent(base)
        if destino.pathExtension.isEmpty, let e = r.contentType.preferredFilenameExtension {
            destino = destino.appendingPathExtension(e)
        }
        let dados: Data
        if let d = moeda as? Data { dados = d }
        else if let f = moeda as? SentTransferredFile {
            guard let d = try? Data(contentsOf: f.file) else { throw TransferableError.coordinatedFileReadingFailed(f.file) }
            dados = d
        } else { throw TransferableError.exportFailed }
        try dados.write(to: destino, options: .atomic)
        return destino
    }

    public func withExportedFile<Result>(contentType: UTType?, fileHandler: (URL) async throws -> Result) async throws -> Result {
        let r = try _exportadora(contentType)
        guard let ex = r.exporting else { throw TransferableError.exportFailed }
        let moeda = try await ex(self)
        if let f = moeda as? SentTransferredFile { return try await fileHandler(f.file) }
        let dir = URL(fileURLWithPath: _tmpDir()).appendingPathComponent("CoreTransferable-\(UInt32.random(in: 0 ... .max))")
        try? FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        let url = try await export(to: dir, contentType: contentType)
        defer { try? FileManager.default.removeItem(at: url); try? FileManager.default.removeItem(at: dir) }
        return try await fileHandler(url)
    }

    public func file(contentType: UTType, fileHandler: (URL) -> ()) async throws {
        try await withExportedFile(contentType: contentType) { url in fileHandler(url) }
    }

    /// a primeira representação importável que aceita o tipo dado (nil = a primeira)
    static func _importadora(_ tipo: UTType?) throws -> ResolvedTransferRepresentation {
        let todas = _representacoes.filter { $0.importing != nil }
        if let tipo {
            if let r = todas.first(where: { tipo.conforms(to: $0.contentType) }) { return r }
            throw TransferableError.noConformingContentTypes(tipo)
        }
        if let r = todas.first { return r }
        throw TransferableError.importFailed
    }

    public init(importing data: Data, contentType: UTType?) async throws {
        let r = try Self._importadora(contentType)
        guard let im = r.importing else { throw TransferableError.importFailed }
        let moeda: any TransferableCurrency
        if r.ehArquivo {
            let ext = (contentType ?? r.contentType).preferredFilenameExtension.map { "." + $0 } ?? ""
            let url = URL(fileURLWithPath: _tmpDir()).appendingPathComponent("CoreTransferable-\(UInt32.random(in: 0 ... .max))\(ext)")
            try data.write(to: url, options: .atomic)
            moeda = ReceivedTransferredFile(file: url, isOriginalFile: false)
        } else {
            moeda = data
        }
        guard let v = try await im(moeda) as? Self else { throw TransferableError.importFailed }
        self = v
    }

    public init(data: Data, contentType: UTType) async throws {
        try await self.init(importing: data, contentType: contentType)
    }

    public init(importing file: URL, contentType: UTType?) async throws {
        let tipo = contentType ?? UTType(filenameExtension: file.pathExtension)
        let r = try Self._importadora(tipo)
        guard let im = r.importing else { throw TransferableError.importFailed }
        let moeda: any TransferableCurrency
        if r.ehArquivo {
            moeda = ReceivedTransferredFile(file: file, isOriginalFile: r.shouldAttemptToOpenInPlace ?? false)
        } else {
            guard let d = try? Data(contentsOf: file) else { throw TransferableError.coordinatedFileReadingFailed(file) }
            moeda = d
        }
        guard let v = try await im(moeda) as? Self else { throw TransferableError.importFailed }
        self = v
    }
}

// fora do módulo Foundation o importador do mOS não faz a ponte nos tipos ObjC importados (NSString, NSArray, NSData):
// ela é explícita
@inline(__always) func _ns(_ s: String) -> NSString { s._bridgeToObjectiveC() }
@inline(__always) func _sw(_ s: NSString) -> String { String._unconditionallyBridgeFromObjectiveC(s) }
func _tmpDir() -> String { _sw(NSTemporaryDirectory()) }

func _unicos(_ tipos: [UTType]) -> [UTType] {
    var vistos = Set<String>(), saida: [UTType] = []
    for t in tipos where vistos.insert(t.identifier).inserted { saida.append(t) }
    return saida
}

// MARK: - NSItemProvider

/// caixa para levar o fecho do app até o loadHandler do NSItemProvider
private final class _Fornecedor<T: Transferable>: @unchecked Sendable {
    let item: @Sendable () -> T
    init(_ item: @escaping @Sendable () -> T) { self.item = item }
}

extension NSItemProvider {
    public convenience init<T>(transferable: @escaping @autoclosure @Sendable () -> T) where T: Transferable {
        self.init()
        register(transferable())
    }

    public func register<T>(_ transferable: @escaping @autoclosure @Sendable () -> T) where T: Transferable {
        let fornecedor = _Fornecedor(transferable)
        for r in T._representacoes where r.exporting != nil {
            let tipo = r.contentType
            let vis: NSItemProviderRepresentationVisibility =
                r.visibility == .ownProcess ? .ownProcess : r.visibility == .group ? .group : r.visibility == .team ? .team : .all
            if r.ehArquivo {
                registerFileRepresentation(forTypeIdentifier: _ns(tipo.identifier), fileOptions: r.shouldAttemptToOpenInPlace == true ? [.openInPlace] : [],
                                           visibility: vis) { pronto in
                    Task {
                        do {
                            let dir = URL(fileURLWithPath: _tmpDir())
                            let url = try await fornecedor.item().export(to: dir, contentType: tipo)
                            pronto(url._bridgeToObjectiveC(), false, nil)
                        } catch { pronto(nil, false, error as NSError) }
                    }
                    return nil
                }
            } else {
                registerDataRepresentation(forTypeIdentifier: _ns(tipo.identifier), visibility: vis) { pronto in
                    Task {
                        do { pronto(try await fornecedor.item().exported(as: tipo)._bridgeToObjectiveC(), nil) } catch { pronto(nil, error as NSError) }
                    }
                    return nil
                }
            }
        }
    }

    public func registerTransferable<T>(_ transferable: @escaping @autoclosure @Sendable () -> T) async where T: Transferable {
        register(transferable())
        if suggestedName == nil, let n = transferable().suggestedFilename { suggestedName = _ns(n) }
    }

    public func loadTransferable<T>(type transferableType: T.Type,
                                    completionHandler: @escaping @Sendable (Result<T, any Error>) -> Void) -> Progress
        where T: Transferable {
        // o primeiro tipo registrado que alguma representação de T importa
        let importaveis = T.importedContentTypes()
        var achado: (String, UTType)?
        for obj in registeredTypeIdentifiers {
            guard let ns = obj as? NSString else { continue }
            let id = _sw(ns)
            guard let t = UTType(id) else { continue }
            if let alvo = importaveis.first(where: { t.conforms(to: $0) }) { achado = (id, alvo); break }
        }
        guard let (id, _) = achado else {
            completionHandler(.failure(TransferableError.noConformingContentTypes(importaveis.first ?? .data)))
            let p = Progress(totalUnitCount: 1)
            p.completedUnitCount = 1
            return p
        }
        return loadDataRepresentation(forTypeIdentifier: _ns(id)) { dadosNS, erro in
            guard let dadosNS else {
                completionHandler(.failure(erro ?? TransferableError.importFailed))
                return
            }
            Task {
                do { completionHandler(.success(try await T(importing: Data._unconditionallyBridgeFromObjectiveC(dadosNS), contentType: UTType(id)))) }
                catch { completionHandler(.failure(error)) }
            }
        }
    }
}

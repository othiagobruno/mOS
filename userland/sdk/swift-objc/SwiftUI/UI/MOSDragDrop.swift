// mOS — arrastar e soltar do SwiftUI.framework (macOS), com as assinaturas da Apple: DropOperation, DropProposal,
// DropInfo, DropDelegate, onDrop, onDrag, dropDestination, draggable, DropSession, DragSession, onDropSessionUpdated e
// onDragSessionUpdated.
//
// Como funciona: o arrasto é o do AppKit do libSystem (userland/libsystem/appkit_input.c), que o window server leva entre
// janelas e apps. Cada view com um modificador de soltar anota o próprio quadro (GeometryReader de fundo, em
// coordenadas `.global`, que no mOS são as do NSHostingView) num registro; o NSHostingView se registra para os tipos de
// arrasto e, em draggingEntered/Updated/Exited/performDragOperation:, escolhe o menor alvo sob o cursor que aceita algum
// tipo do pasteboard e chama os callbacks. Um `draggable` começa um NSDraggingSession a partir do NSHostingView da
// janela do evento atual, com o pasteboard preenchido pelas representações Transferable do item.
//
// O que fica de fora: a prévia do arrasto (`preview:`) não é desenhada (o window server mostra o arrasto sem imagem);
// a mola (spring loading) e os contêineres de arrasto (`dragContainer`) não existem, então `draggable(containerItemID:)`
// só anota o ID na sessão local.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import OpenSwiftUICore
public import CoreGraphics
public import Foundation
public import UniformTypeIdentifiers
public import CoreTransferable

// MARK: - DropOperation, DropProposal

/// O que um soltar vai fazer com os dados.
@available(macOS 10.15, *)
public enum DropOperation: Sendable {
    case cancel
    case forbidden
    case copy
    case move
    @available(macOS 26.0, *)
    case delete
    @available(macOS 26.0, *)
    case alias

    /// Um conjunto de operações.
    @available(macOS 26.0, *)
    public struct Set: OptionSet, Hashable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let cancel = Set(rawValue: 1 << 0)
        public static let copy = Set(rawValue: 1 << 1)
        public static let move = Set(rawValue: 1 << 2)
        public static let forbidden = Set(rawValue: 1 << 3)
        public static let delete = Set(rawValue: 1 << 4)
        public static let alias = Set(rawValue: 1 << 5)
    }
}

@available(macOS 10.15, *)
extension DropOperation: Equatable {}
@available(macOS 10.15, *)
extension DropOperation: Hashable {}

@available(macOS 26.0, *)
extension DropOperation.Set: CustomStringConvertible {
    public var description: String {
        var p: [String] = []
        if contains(.cancel) { p.append("cancel") }
        if contains(.copy) { p.append("copy") }
        if contains(.move) { p.append("move") }
        if contains(.forbidden) { p.append("forbidden") }
        if contains(.delete) { p.append("delete") }
        if contains(.alias) { p.append("alias") }
        return "[" + p.joined(separator: ", ") + "]"
    }
}

extension DropOperation {
    /// a operação do AppKit equivalente (NSDragOperation)
    var _mosAppKit: NSDragOperation {
        switch self {
        case .cancel, .forbidden: return []
        case .copy: return .copy
        case .move: return .move
        case .delete: return .delete
        case .alias: return .link
        }
    }

    init(_mosAppKit op: NSDragOperation) {
        if op.contains(.copy) { self = .copy }
        else if op.contains(.move) { self = .move }
        else if op.contains(.link) { self = .alias }
        else if op.contains(.delete) { self = .delete }
        else if op.contains(.generic) { self = .copy }
        else { self = .cancel }
    }
}

@available(macOS 26.0, *)
extension DropOperation.Set {
    init(_mosAppKit op: NSDragOperation) {
        var s: DropOperation.Set = []
        if op.contains(.copy) || op.contains(.generic) { s.insert(.copy) }
        if op.contains(.move) { s.insert(.move) }
        if op.contains(.link) { s.insert(.alias) }
        if op.contains(.delete) { s.insert(.delete) }
        if s.isEmpty { s.insert(.forbidden) }
        self = s
    }
}

/// A resposta de um DropDelegate durante o arrasto.
@available(macOS 10.15, *)
public struct DropProposal: Equatable, Sendable {
    public let operation: DropOperation
    /// A operação quando o arrasto vem de outro app (nil: a mesma de `operation`).
    @available(macOS 26.0, *)
    public var operationOutsideApplication: DropOperation? { _foraDoApp }
    let _foraDoApp: DropOperation?

    public init(operation: DropOperation) {
        self.operation = operation
        _foraDoApp = nil
    }
}

@available(macOS 26.0, *)
extension DropProposal {
    public init(withinApplication: DropOperation, outsideApplication: DropOperation) {
        operation = withinApplication
        _foraDoApp = outsideApplication
    }
}

@available(macOS 26.0, *)
extension DropProposal: CustomDebugStringConvertible {
    public var debugDescription: String {
        if let fora = _foraDoApp { return "DropProposal(withinApplication: \(operation), outsideApplication: \(fora))" }
        return "DropProposal(operation: \(operation))"
    }
}

// MARK: - o conteúdo do pasteboard de arrasto

/// Os tipos (UTI) e os dados de um item do pasteboard.
struct _MOSItemArrastado {
    var dados: [(tipo: String, dados: Foundation.Data)]

    func tipo(conformeA alvos: [UTType]) -> (UTType, Foundation.Data)? {
        for alvo in alvos {
            for (id, d) in dados {
                if let t = UTType(id), t.conforms(to: alvo) { return (t, d) }
            }
        }
        return nil
    }
}

enum _MOSPasteboardArrasto {
    static func itens(_ pb: NSPasteboard?) -> [_MOSItemArrastado] {
        guard let pb else { return [] }
        if let lista = pb.pasteboardItems, !lista.isEmpty {
            return lista.map { it in
                _MOSItemArrastado(dados: it.types.compactMap { t in it.data(forType: t).map { (t, $0) } })
            }
        }
        let tipos = pb.types ?? []
        let d = tipos.compactMap { t in pb.data(forType: t).map { (tipo: t, dados: $0) } }
        return d.isEmpty ? [] : [_MOSItemArrastado(dados: d)]
    }

    static func conforma(_ ids: [String], _ alvos: [UTType]) -> Bool {
        if alvos.isEmpty { return false }
        return ids.contains { id in
            guard let t = UTType(id) else { return false }
            return alvos.contains { t.conforms(to: $0) }
        }
    }

    /// um NSItemProvider por item do pasteboard, com uma representação de dados por tipo
    static func provedores(_ pb: NSPasteboard?, _ alvos: [UTType]) -> [NSItemProvider] {
        itens(pb).compactMap { item -> NSItemProvider? in
            let ids = item.dados.map { $0.tipo }
            guard conforma(ids, alvos) else { return nil }
            let p = NSItemProvider()
            for (t, d) in item.dados {
                p.registerDataRepresentation(forTypeIdentifier: t, visibility: .all) { pronto in
                    pronto(d, nil)
                    return nil
                }
            }
            return p
        }
    }

    /// importa os itens que têm um tipo que `T` lê
    static func importa<T: Transferable>(_ itens: [_MOSItemArrastado], como: T.Type) async -> [T] {
        let lidos = T.importedContentTypes()
        var r: [T] = []
        for item in itens {
            guard let (t, d) = item.tipo(conformeA: lidos) else { continue }
            if let v = try? await T(importing: d, contentType: t) { r.append(v) }
        }
        return r
    }

    /// os tipos de arrasto que o NSHostingView registra: os concretos comuns e os que os alvos pedem
    nonisolated(unsafe) static var tiposExtras: Swift.Set<String> = []
    static let tiposComuns: [String] = [
        "public.utf8-plain-text", "public.plain-text", "public.utf16-plain-text", "public.text", "public.rtf",
        "public.html", "public.json", "public.xml", "public.url", "public.file-url", "public.data", "public.item",
        "public.content", "public.image", "public.png", "public.jpeg", "public.tiff", "com.compuserve.gif",
        "com.adobe.pdf", "public.vcard", "NSStringPboardType", "NSFilenamesPboardType", "NSURLPboardType",
        _MOSArrastar.tipoIDs,
    ]
    static var tiposRegistrados: [String] { tiposComuns + tiposExtras.sorted() }
}

// MARK: - DropInfo, DropDelegate

/// O estado de um arrasto sobre uma view.
@available(macOS 10.15, *)
public struct DropInfo {
    let _pasteboard: NSPasteboard?
    let _tipos: [String]

    /// Onde está o arrasto, no espaço da view.
    public private(set) var location: CGPoint

    init(pasteboard: NSPasteboard?, location: CGPoint) {
        _pasteboard = pasteboard
        _tipos = pasteboard?.types ?? []
        self.location = location
    }

    public func hasItemsConforming(to contentTypes: [UTType]) -> Bool {
        _MOSPasteboardArrasto.conforma(_tipos, contentTypes)
    }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `types` instead.")
    public func hasItemsConforming(to types: [String]) -> Bool {
        hasItemsConforming(to: types.compactMap { UTType($0) })
    }

    public func itemProviders(for contentTypes: [UTType]) -> [NSItemProvider] {
        _MOSPasteboardArrasto.provedores(_pasteboard, contentTypes)
    }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `types` instead.")
    public func itemProviders(for types: [String]) -> [NSItemProvider] {
        itemProviders(for: types.compactMap { UTType($0) })
    }
}

/// Um tipo que trata um soltar sobre uma view.
@available(macOS 10.15, *)
public protocol DropDelegate {
    func validateDrop(info: DropInfo) -> Bool
    func performDrop(info: DropInfo) -> Bool
    func dropEntered(info: DropInfo)
    func dropUpdated(info: DropInfo) -> DropProposal?
    func dropExited(info: DropInfo)
}

@available(macOS 10.15, *)
extension DropDelegate {
    public func validateDrop(info: DropInfo) -> Bool { info.hasItemsConforming(to: [UTType.item]) }
    public func dropEntered(info: DropInfo) {}
    public func dropUpdated(info: DropInfo) -> DropProposal? { nil }
    public func dropExited(info: DropInfo) {}
}

// MARK: - DropSession, DragSession

/// Um soltar em andamento (macOS 26).
@available(macOS 26.0, *)
public struct DropSession: Identifiable {
    /// A sessão local, quando o arrasto começou neste app.
    public struct LocalSession {
        let ids: [AnyHashable]
        public func draggedItemIDs<ItemID>(for type: ItemID.Type) -> [ItemID] where ItemID: Hashable {
            ids.compactMap { $0.base as? ItemID }
        }
    }

    public struct ID: Sendable, Hashable, Equatable, CustomStringConvertible {
        let seq: Int
        public func matches(_ dragInfo: any NSDraggingInfo) -> Bool { dragInfo.draggingSequenceNumber == seq }
        public var description: String { "DropSession.ID(\(seq))" }
    }

    public enum Phase: Sendable, Hashable, Equatable, CustomStringConvertible {
        case entering
        case active
        case exiting
        case ended(DropOperation)
        case dataTransferCompleted

        public var description: String {
            switch self {
            case .entering: return "entering"
            case .active: return "active"
            case .exiting: return "exiting"
            case .ended(let op): return "ended(\(op))"
            case .dataTransferCompleted: return "dataTransferCompleted"
            }
        }
    }

    public var id: ID { _id }
    public var phase: Phase { _phase }
    public var localSession: LocalSession?
    public var itemsCount: Int
    public var suggestedOperations: DropOperation.Set
    public var size: CGSize
    public var location: CGPoint

    let _id: ID
    let _phase: Phase
}

@available(macOS 26.0, *)
extension DropSession: CustomDebugStringConvertible {
    public var debugDescription: String { "DropSession(\(id), \(phase), \(itemsCount) itens, \(location))" }
}

/// Um arrasto que começou numa view deste app (macOS 26).
@available(macOS 26.0, *)
public struct DragSession: Identifiable {
    public enum Phase: Sendable, Hashable, CustomStringConvertible {
        case initial
        case active
        @available(macOS, unavailable)
        case ending(DropOperation)
        case ended(DropOperation)
        case dataTransferCompleted

        public var description: String {
            switch self {
            case .initial: return "initial"
            case .active: return "active"
            case .ending(let op): return "ending(\(op))"
            case .ended(let op): return "ended(\(op))"
            case .dataTransferCompleted: return "dataTransferCompleted"
            }
        }
    }

    public struct ID: Sendable, Hashable, CustomDebugStringConvertible {
        let seq: Int
        public func matches(_ dragSession: NSDraggingSession) -> Bool { dragSession.draggingSequenceNumber == seq }
        public var debugDescription: String { "DragSession.ID(\(seq))" }
    }

    public var id: ID { _id }
    public var phase: Phase { _phase }
    public var draggedItemIndex: Int { _index }
    public func draggedItemIDs<ItemID>(for type: ItemID.Type) -> [ItemID] where ItemID: Hashable {
        _ids.compactMap { $0.base as? ItemID }
    }
    public var location: CGPoint

    let _id: ID
    let _phase: Phase
    let _index: Int
    let _ids: [AnyHashable]
}

// MARK: - registro dos alvos de soltar

/// Um alvo de soltar: o quadro da view (coordenadas do NSHostingView) e o que fazer em cada fase.
final class _MOSAlvoSoltar {
    var quadro: CGRect = .zero
    var tipos: [UTType] = []
    var ativo = true
    /// só observa (onDropSessionUpdated): recebe as fases, nunca aceita o soltar
    var soObserva = false
    var valida: (DropInfo) -> Bool = { _ in true }
    var entrou: (DropInfo) -> Void = { _ in }
    var mudou: (DropInfo) -> DropProposal? = { _ in nil }
    var saiu: (DropInfo) -> Void = { _ in }
    var solta: (DropInfo) -> Bool = { _ in false }
    /// fases para onDropSessionUpdated / dropDestination(for:isEnabled:action:) (macOS 26); `Any` guarda um
    /// `(DropSession) -> Void` sem pôr a disponibilidade de macOS 26 na classe
    var sessao: Any?
}

enum _MOSSoltar {
    nonisolated(unsafe) static var alvos: [ObjectIdentifier: _MOSAlvoSoltar] = [:]
    nonisolated(unsafe) static var atual: _MOSAlvoSoltar?
    nonisolated(unsafe) static var observados: [ObjectIdentifier] = []

    static func registra(_ a: _MOSAlvoSoltar) {
        alvos[ObjectIdentifier(a)] = a
        let novos = a.tipos.map { $0.identifier }.filter { !_MOSPasteboardArrasto.tiposExtras.contains($0) }
        if !novos.isEmpty {
            _MOSPasteboardArrasto.tiposExtras.formUnion(novos)
            for st in _MOSHostingState.live.values {
                st.view?.register(forDraggedTypes: _MOSPasteboardArrasto.tiposRegistrados)
            }
        }
    }

    static func remove(_ a: _MOSAlvoSoltar) {
        alvos[ObjectIdentifier(a)] = nil
        if atual === a { atual = nil }
    }

    /// o menor alvo sob o ponto que aceita algum dos tipos oferecidos
    static func alvo(em p: CGPoint, tipos: [String]) -> _MOSAlvoSoltar? {
        alvos.values
            .filter { !$0.soObserva && $0.ativo && $0.quadro.contains(p) && _MOSPasteboardArrasto.conforma(tipos, $0.tipos) }
            .min { $0.quadro.width * $0.quadro.height < $1.quadro.width * $1.quadro.height }
    }

    static func observadores(em p: CGPoint) -> [_MOSAlvoSoltar] {
        alvos.values.filter { $0.sessao != nil && $0.quadro.contains(p) }
    }

    static func info(_ a: _MOSAlvoSoltar, _ pb: NSPasteboard?, _ p: CGPoint) -> DropInfo {
        DropInfo(pasteboard: pb, location: CGPoint(x: p.x - a.quadro.minX, y: p.y - a.quadro.minY))
    }

    @available(macOS 26.0, *)
    static func sessao(_ a: _MOSAlvoSoltar, _ s: any NSDraggingInfo, _ p: CGPoint, _ fase: DropSession.Phase) -> DropSession {
        let n = _MOSPasteboardArrasto.itens(s.draggingPasteboard).count
        let local = s.draggingSequenceNumber == _MOSArrastar.seq ? DropSession.LocalSession(ids: _MOSArrastar.ids) : nil
        return DropSession(localSession: local, itemsCount: n,
                           suggestedOperations: DropOperation.Set(_mosAppKit: s.draggingSourceOperationMask),
                           size: a.quadro.size, location: CGPoint(x: p.x - a.quadro.minX, y: p.y - a.quadro.minY),
                           _id: DropSession.ID(seq: s.draggingSequenceNumber), _phase: fase)
    }

    static func avisaSessao(_ s: any NSDraggingInfo, _ p: CGPoint, fim: DropOperation?) {
        guard #available(macOS 26.0, *) else { return }
        let agora = observadores(em: p).map { ObjectIdentifier($0) }
        for id in Swift.Set(observados).subtracting(agora) {
            if let a = alvos[id], let f = a.sessao as? (DropSession) -> Void { f(sessao(a, s, p, .exiting)) }
        }
        for id in agora {
            guard let a = alvos[id], let f = a.sessao as? (DropSession) -> Void else { continue }
            if let fim {
                f(sessao(a, s, p, .ended(fim)))
            } else {
                f(sessao(a, s, p, observados.contains(id) ? .active : .entering))
            }
        }
        observados = fim == nil ? agora : []
    }

    // os quatro passos do NSDraggingDestination, chamados pelo NSHostingView

    static func moveu(_ s: any NSDraggingInfo, em p: CGPoint) -> NSDragOperation {
        let pb = s.draggingPasteboard
        let tipos = pb.types ?? []
        let novo = alvo(em: p, tipos: tipos)
        if novo !== atual {
            if let velho = atual { velho.saiu(info(velho, pb, p)) }
            atual = nil
            if let n = novo, n.valida(info(n, pb, p)) {
                atual = n
                n.entrou(info(n, pb, p))
            }
        }
        avisaSessao(s, p, fim: nil)
        defer { _MOSHostingState.renderAll() }
        guard let a = atual else { return [] }
        let op = a.mudou(info(a, pb, p))?.operation._mosAppKit ?? .copy
        let permitido = s.draggingSourceOperationMask
        if op.isEmpty || permitido.isEmpty || !permitido.intersection(op).isEmpty { return op }
        return permitido.contains(.copy) ? .copy : permitido.contains(.move) ? .move : op
    }

    static func saiu(_ s: (any NSDraggingInfo)?, em p: CGPoint) {
        if let a = atual { a.saiu(info(a, s?.draggingPasteboard, p)) }
        atual = nil
        if let s { avisaSessao(s, CGPoint(x: -1e9, y: -1e9), fim: nil) }
        _MOSHostingState.renderAll()
    }

    static func solta(_ s: any NSDraggingInfo, em p: CGPoint) -> Bool {
        defer { atual = nil; _MOSHostingState.renderAll() }
        guard let a = atual else { avisaSessao(s, p, fim: .cancel); return false }
        let pb = s.draggingPasteboard
        let ok = a.solta(info(a, pb, p))
        a.saiu(info(a, pb, p))
        avisaSessao(s, p, fim: ok ? .copy : .cancel)
        return ok
    }
}

/// O modificador que põe uma view no registro de alvos de soltar.
struct _MOSDropModifier: ViewModifier {
    @State private var alvo = _MOSAlvoSoltar()
    let configura: (_MOSAlvoSoltar) -> Void

    func body(content: Content) -> some View {
        configura(alvo)
        return content
            .background(GeometryReader { g in _MOSDropNota(alvo: alvo, quadro: g.frame(in: .global)) })
            .onAppear { _MOSSoltar.registra(alvo) }
            .onDisappear { _MOSSoltar.remove(alvo) }
    }
}

private struct _MOSDropNota: View {
    init(alvo: _MOSAlvoSoltar, quadro: CGRect) {
        alvo.quadro = quadro
        if _MOSSoltar.alvos[ObjectIdentifier(alvo)] == nil { _MOSSoltar.registra(alvo) }
    }
    var body: some View { Color.clear }
}

private func _mosAlvo(_ tipos: [UTType], isTargeted: Binding<Bool>?,
                      _ solta: @escaping (DropInfo) -> Bool) -> (_MOSAlvoSoltar) -> Void {
    { a in
        a.tipos = tipos
        a.soObserva = false
        a.valida = { $0.hasItemsConforming(to: tipos) }
        a.entrou = { _ in if isTargeted?.wrappedValue != true { isTargeted?.wrappedValue = true } }
        a.saiu = { _ in if isTargeted?.wrappedValue != false { isTargeted?.wrappedValue = false } }
        a.mudou = { _ in nil }
        a.solta = solta
    }
}

// MARK: - onDrop

@available(macOS 11.0, *)
extension View {
    public func onDrop(of supportedContentTypes: [UTType], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider]) -> Bool) -> some View {
        modifier(_MOSDropModifier(configura: _mosAlvo(supportedContentTypes, isTargeted: isTargeted) { info in
            let p = info.itemProviders(for: supportedContentTypes)
            return !p.isEmpty && action(p)
        }))
    }

    public func onDrop(of supportedContentTypes: [UTType], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider], CGPoint) -> Bool) -> some View {
        modifier(_MOSDropModifier(configura: _mosAlvo(supportedContentTypes, isTargeted: isTargeted) { info in
            let p = info.itemProviders(for: supportedContentTypes)
            return !p.isEmpty && action(p, info.location)
        }))
    }

    public func onDrop(of supportedContentTypes: [UTType], delegate: DropDelegate) -> some View {
        modifier(_MOSDropModifier(configura: { a in
            a.tipos = supportedContentTypes
            a.soObserva = false
            a.valida = { delegate.validateDrop(info: $0) }
            a.entrou = { delegate.dropEntered(info: $0) }
            a.mudou = { delegate.dropUpdated(info: $0) }
            a.saiu = { delegate.dropExited(info: $0) }
            a.solta = { delegate.performDrop(info: $0) }
        }))
    }
}

@available(macOS 10.15, *)
extension View {
    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider]) -> Bool) -> some View {
        let tipos = supportedTypes.compactMap { UTType($0) }
        return modifier(_MOSDropModifier(configura: _mosAlvo(tipos, isTargeted: isTargeted) { info in
            let p = info.itemProviders(for: tipos)
            return !p.isEmpty && action(p)
        }))
    }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider], CGPoint) -> Bool) -> some View {
        let tipos = supportedTypes.compactMap { UTType($0) }
        return modifier(_MOSDropModifier(configura: _mosAlvo(tipos, isTargeted: isTargeted) { info in
            let p = info.itemProviders(for: tipos)
            return !p.isEmpty && action(p, info.location)
        }))
    }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], delegate: DropDelegate) -> some View {
        onDrop(of: supportedTypes.compactMap { UTType($0) }, delegate: delegate)
    }
}

// MARK: - dropDestination

@available(macOS 13.0, *)
extension View {
    /// Aceita itens `T` soltos sobre a view. Os itens são importados pelas representações Transferable de `T`
    /// antes de `action`; o soltar é aceito quando algum item tem um tipo que `T` lê.
    @_disfavoredOverload
    nonisolated public func dropDestination<T>(for payloadType: T.Type = T.self,
                                               action: @escaping (_ items: [T], _ location: CGPoint) -> Bool,
                                               isTargeted: @escaping (Bool) -> Void = { _ in }) -> some View
        where T: Transferable {
        let tipos = T.importedContentTypes()
        return modifier(_MOSDropModifier(configura: { a in
            a.tipos = tipos
            a.soObserva = false
            a.valida = { $0.hasItemsConforming(to: tipos) }
            a.entrou = { _ in isTargeted(true) }
            a.saiu = { _ in isTargeted(false) }
            a.mudou = { _ in nil }
            a.solta = { info in
                let itens = _MOSPasteboardArrasto.itens(info._pasteboard)
                let lugar = info.location
                Task { @MainActor in
                    let v = await _MOSPasteboardArrasto.importa(itens, como: T.self)
                    if !v.isEmpty { _ = action(v, lugar) }
                    _MOSHostingState.renderAll()
                }
                return itens.contains { $0.tipo(conformeA: tipos) != nil }
            }
        }))
    }
}

@available(macOS 26.0, *)
extension View {
    /// Aceita itens `T` soltos sobre a view e informa a sessão de soltar.
    nonisolated public func dropDestination<T>(for type: T.Type = T.self, isEnabled: Bool = true,
                                               action: @escaping (_ items: [T], _ session: DropSession) -> Void) -> some View
        where T: Transferable {
        let tipos = T.importedContentTypes()
        return modifier(_MOSDropModifier(configura: { a in
            a.tipos = tipos
            a.ativo = isEnabled
            a.soObserva = false
            a.valida = { $0.hasItemsConforming(to: tipos) }
            a.entrou = { _ in }
            a.saiu = { _ in }
            a.mudou = { _ in nil }
            a.solta = { [unowned a] info in
                let itens = _MOSPasteboardArrasto.itens(info._pasteboard)
                let sessao = DropSession(localSession: _MOSArrastar.ativo ? DropSession.LocalSession(ids: _MOSArrastar.ids) : nil,
                                         itemsCount: itens.count, suggestedOperations: [.copy],
                                         size: a.quadro.size, location: info.location,
                                         _id: DropSession.ID(seq: _MOSArrastar.seq), _phase: .ended(.copy))
                Task { @MainActor in
                    let v = await _MOSPasteboardArrasto.importa(itens, como: T.self)
                    action(v, sessao)
                    _MOSHostingState.renderAll()
                }
                return itens.contains { $0.tipo(conformeA: tipos) != nil }
            }
        }))
    }

    /// Recebe as fases de um soltar sobre a view (entrando, ativo, saindo, fim).
    nonisolated public func onDropSessionUpdated(_ onUpdate: @escaping (DropSession) -> Void) -> some View {
        modifier(_MOSDropModifier(configura: { a in
            a.tipos = []
            a.soObserva = true
            a.sessao = onUpdate
        }))
    }
}

// MARK: - a fonte do arrasto

/// O arrasto que este app começou: a sessão do AppKit, o que foi arrastado e quem quer saber das fases.
enum _MOSArrastar {
    /// tipo privado com os IDs dos itens arrastados (só dentro do app)
    static let tipoIDs = "com.mos.swiftui.drag-item-ids"
    nonisolated(unsafe) static var seq = 0
    nonisolated(unsafe) static var ativo = false
    nonisolated(unsafe) static var ids: [AnyHashable] = []
    nonisolated(unsafe) static var fonte: _MOSFonteArrasto?

    /// o NSHostingView da janela do evento atual
    static func viewDoEvento() -> NSView? {
        let ev = NSApplication.shared.currentEvent
        let vivos = _MOSHostingState.live.values.compactMap { $0.view }
        if let w = ev?.window, let v = vivos.first(where: { $0.window === w }) { return v }
        return _MOSHostingState.renderingView ?? vivos.first
    }

    /// começa um arrasto com um item por entrada (tipo, dados) e o quadro da view no NSHostingView
    static func comeca(_ itens: [[(String, Foundation.Data)]], quadro: CGRect, ids: [AnyHashable],
                       fases: ((NSDraggingSession?, Int, CGPoint, NSDragOperation?) -> Void)?) {
        guard !itens.isEmpty || !ids.isEmpty, let view = viewDoEvento(), let ev = NSApplication.shared.currentEvent else { return }
        var arrastaveis: [NSDraggingItem] = []
        for item in (itens.isEmpty ? [[]] : itens) {
            let pi = NSPasteboardItem()
            for (t, d) in item { _ = pi.setData(d, forType: t) }
            if !ids.isEmpty {
                _ = pi.setString(ids.map { String(describing: $0.base) }.joined(separator: "\n"), forType: tipoIDs)
            }
            let di = NSDraggingItem(pasteboardWriter: pi)
            di.setDraggingFrame(quadro, contents: nil)
            arrastaveis.append(di)
        }
        let fonte = _MOSFonteArrasto(fases: fases)
        self.fonte = fonte
        self.ids = ids
        ativo = true
        let s = view.beginDraggingSession(with: arrastaveis, event: ev, source: fonte)
        seq = s.draggingSequenceNumber
        fases?(s, seq, quadro.origin, nil)
    }
}

/// A fonte de arrasto do AppKit: copiar e mover para fora do app, tudo dentro dele.
final class _MOSFonteArrasto: NSObject, NSDraggingSource {
    let fases: ((NSDraggingSession?, Int, CGPoint, NSDragOperation?) -> Void)?
    init(fases: ((NSDraggingSession?, Int, CGPoint, NSDragOperation?) -> Void)?) { self.fases = fases }

    func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation {
        context == .withinApplication ? .every : [.copy, .move]
    }

    func draggingSession(_ session: NSDraggingSession, movedTo screenPoint: NSPoint) {
        fases?(session, session.draggingSequenceNumber, screenPoint, nil)
    }

    func draggingSession(_ session: NSDraggingSession, endedAt screenPoint: NSPoint, operation: NSDragOperation) {
        fases?(session, session.draggingSequenceNumber, screenPoint, operation)
        _MOSArrastar.ativo = false
        _MOSArrastar.ids = []
        if _MOSArrastar.fonte === self { _MOSArrastar.fonte = nil }
        _MOSHostingState.renderAll()
    }
}

final class _MOSCaixaDados: @unchecked Sendable { var r: [(String, Foundation.Data)] = [] }

/// Os dados de um Transferable para o pasteboard: texto e URL direto; o resto por cada tipo exportável. Exportar é
/// async e o arrasto começa dentro do evento, então a exportação roda numa tarefa à parte e o evento espera por ela
/// (até 2 s); os exportadores do app não podem depender do ator principal.
func _mosDadosParaArrastar<T: Transferable>(_ item: T) -> [(String, Foundation.Data)] {
    if let s = item as? String { return [(UTType.utf8PlainText.identifier, Foundation.Data(s.utf8))] }
    if let u = item as? URL {
        let tipo = u.isFileURL ? UTType.fileURL.identifier : UTType.url.identifier
        return [(tipo, Foundation.Data(u.absoluteString.utf8)), (UTType.utf8PlainText.identifier, Foundation.Data(u.absoluteString.utf8))]
    }
    if let d = item as? Foundation.Data { return [(UTType.data.identifier, d)] }
    let caixa = _MOSCaixaDados()
    let sem = DispatchSemaphore(value: 0)
    nonisolated(unsafe) let v = item
    Task.detached {
        for t in v.exportedContentTypes() {
            if let d = try? await v.exported(as: t) { caixa.r.append((t.identifier, d)) }
        }
        sem.signal()
    }
    _ = sem.wait(timeout: .now() + 2)
    return caixa.r
}

/// Começa um arrasto quando a view é arrastada além de alguns pontos; anota o quadro da view para o arrasto.
struct _MOSDragModifier: ViewModifier {
    @State private var quadro = _MOSQuadro()
    @State private var comecou = false
    let itens: () -> [[(String, Foundation.Data)]]
    let ids: () -> [AnyHashable]

    func body(content: Content) -> some View {
        content
            .background(GeometryReader { g in _MOSQuadroNota(caixa: quadro, quadro: g.frame(in: .global)) })
            .simultaneousGesture(
                DragGesture(minimumDistance: 4)
                    .onChanged { _ in
                        guard !comecou else { return }
                        comecou = true
                        _MOSArrastar.comeca(itens(), quadro: quadro.valor, ids: ids(), fases: _MOSDragFases.atual)
                    }
                    .onEnded { _ in comecou = false }
            )
    }
}

final class _MOSQuadro { var valor: CGRect = .zero }

private struct _MOSQuadroNota: View {
    init(caixa: _MOSQuadro, quadro: CGRect) { caixa.valor = quadro }
    var body: some View { Color.clear }
}

/// quem acompanha as fases do arrasto que está começando (onDragSessionUpdated, no ambiente)
enum _MOSDragFases {
    nonisolated(unsafe) static var atual: ((NSDraggingSession?, Int, CGPoint, NSDragOperation?) -> Void)?
}

private struct _MOSDragFasesKey: EnvironmentKey {
    static var defaultValue: ((NSDraggingSession?, Int, CGPoint, NSDragOperation?) -> Void)? { nil }
}

// MARK: - onDrag, draggable

@available(macOS 10.15, *)
extension View {
    /// Começa um arrasto com os dados do provedor (lidos na hora, para o pasteboard de arrasto).
    public func onDrag(_ data: @escaping () -> NSItemProvider) -> some View {
        modifier(_MOSDragModifier(itens: { [_mosDadosDoProvedor(data())] }, ids: { [] }))
    }

    @available(macOS 12.0, *)
    public func onDrag<V>(_ data: @escaping () -> NSItemProvider, @ViewBuilder preview: () -> V) -> some View where V: View {
        onDrag(data)
    }
}

/// Lê de um NSItemProvider cada tipo registrado (o carregamento do libSystem responde na hora para dados e objetos).
func _mosDadosDoProvedor(_ p: NSItemProvider) -> [(String, Foundation.Data)] {
    var r: [(String, Foundation.Data)] = []
    for t in p.registeredTypeIdentifiers {
        _ = p.loadDataRepresentation(forTypeIdentifier: t) { d, _ in
            if let d { r.append((t, d)) }
        }
    }
    return r
}

@available(macOS 13.0, *)
extension View {
    /// Arrasta o item pelas representações Transferable dele.
    nonisolated public func draggable<T>(_ payload: @autoclosure @escaping () -> T) -> some View where T: Transferable {
        modifier(_MOSDragModifier(itens: { [_mosDadosParaArrastar(payload())] }, ids: { [] }))
    }

    /// Igual, com uma prévia do arrasto (o mOS não desenha a prévia).
    nonisolated public func draggable<V, T>(_ payload: @autoclosure @escaping () -> T,
                                            @ViewBuilder preview: () -> V) -> some View where V: View, T: Transferable {
        modifier(_MOSDragModifier(itens: { [_mosDadosParaArrastar(payload())] }, ids: { [] }))
    }
}

@available(macOS 26.0, *)
extension View {
    /// Arrasta o item de um contêiner de arrasto pelo ID (o ID vai na sessão local).
    nonisolated public func draggable<ItemID>(containerItemID: ItemID,
                                              containerNamespace: Namespace.ID? = nil) -> some View
        where ItemID: Hashable, ItemID: Sendable {
        modifier(_MOSDragModifier(itens: { [] }, ids: { [AnyHashable(containerItemID)] }))
    }

    nonisolated public func draggable<Item>(_ itemType: Item.Type = Item.self, item: @autoclosure @escaping () -> Item?,
                                            containerNamespace: Namespace.ID? = nil) -> some View
        where Item: Transferable, Item: Identifiable, Item.ID: Sendable {
        modifier(_MOSDragModifier(itens: { item().map { [_mosDadosParaArrastar($0)] } ?? [] },
                                  ids: { item().map { [AnyHashable($0.id)] } ?? [] }))
    }

    nonisolated public func draggable<Item>(_ itemType: Item.Type = Item.self, containerNamespace: Namespace.ID? = nil,
                                            _ item: @escaping () -> Item?) -> some View
        where Item: Transferable, Item: Identifiable, Item.ID: Sendable {
        modifier(_MOSDragModifier(itens: { item().map { [_mosDadosParaArrastar($0)] } ?? [] },
                                  ids: { item().map { [AnyHashable($0.id)] } ?? [] }))
    }

    nonisolated public func draggable<Item, ItemID>(_ itemType: Item.Type = Item.self, id: KeyPath<Item, ItemID>,
                                                    item: @autoclosure @escaping () -> Item?,
                                                    containerNamespace: Namespace.ID? = nil) -> some View
        where Item: Transferable, ItemID: Hashable, ItemID: Sendable {
        modifier(_MOSDragModifier(itens: { item().map { [_mosDadosParaArrastar($0)] } ?? [] },
                                  ids: { item().map { [AnyHashable($0[keyPath: id])] } ?? [] }))
    }

    nonisolated public func draggable<Item, ItemID>(_ itemType: Item.Type = Item.self, id: KeyPath<Item, ItemID>,
                                                    containerNamespace: Namespace.ID? = nil,
                                                    _ payload: @escaping () -> Item?) -> some View
        where Item: Transferable, ItemID: Hashable, ItemID: Sendable {
        modifier(_MOSDragModifier(itens: { payload().map { [_mosDadosParaArrastar($0)] } ?? [] },
                                  ids: { payload().map { [AnyHashable($0[keyPath: id])] } ?? [] }))
    }

    /// Recebe as fases dos arrastos que começam nesta view (inicial, ativo, fim com a operação).
    nonisolated public func onDragSessionUpdated(_ onUpdate: @escaping (DragSession) -> Void) -> some View {
        modifier(_MOSDragSessionModifier(onUpdate: onUpdate))
    }
}

@available(macOS 26.0, *)
private struct _MOSDragSessionModifier: ViewModifier {
    let onUpdate: (DragSession) -> Void
    func body(content: Content) -> some View {
        // o arrasto que começar dentro desta view (o gesto roda dentro do corpo dela) usa este acompanhamento
        _MOSDragFases.atual = { _, seq, ponto, fim in
            let fase: DragSession.Phase = fim.map { .ended(DropOperation(_mosAppKit: $0)) } ?? (ponto == .zero ? .initial : .active)
            onUpdate(DragSession(location: ponto, _id: DragSession.ID(seq: seq), _phase: fase, _index: 0,
                                 _ids: _MOSArrastar.ids))
        }
        return content
    }
}
// MARK: - linhas de tabela

@available(macOS 14.0, *)
extension TableRowContent {
    /// Arrasta a linha pelas representações Transferable do item.
    @MainActor @preconcurrency public func draggable<T>(_ payload: @autoclosure @escaping () -> T) -> some TableRowContent<Self.TableRowValue>
        where T: Transferable {
        ModifiedContent(content: self, modifier: _MOSRowDecorationModifier { r in
            r.decorations.append { AnyView($0.draggable(payload())) }
        })
    }
}

/// Insere nas linhas de uma tabela o que for solto sobre elas: acima da linha, ou abaixo dela quando o soltar cai na
/// metade de baixo.
@available(macOS 14.0, *)
@MainActor @preconcurrency public struct OnInsertTableRowModifier: _TableRowContentModifier {
    public typealias Body = Never
    let tipos: [UTType]
    let insere: (Int, [_MOSItemArrastado]) -> Void

    public func _mosModifyRows(_ rows: [_MOSTableRowSpec]) -> [_MOSTableRowSpec] {
        var indice = 0
        let tipos = self.tipos, insere = self.insere
        return rows.map { r in
            guard case .value = r.kind else { return r }
            var r = r
            let i = indice
            indice += 1
            r.decorations.append { v in
                AnyView(v.modifier(_MOSDropModifier(configura: { [tipos] a in
                    a.tipos = tipos
                    a.soObserva = false
                    a.valida = { $0.hasItemsConforming(to: tipos) }
                    a.entrou = { _ in }
                    a.saiu = { _ in }
                    a.mudou = { _ in DropProposal(operation: .copy) }
                    a.solta = { [unowned a] info in
                        let itens = _MOSPasteboardArrasto.itens(info._pasteboard)
                        guard itens.contains(where: { $0.tipo(conformeA: tipos) != nil }) else { return false }
                        insere(info.location.y > a.quadro.height / 2 ? i + 1 : i, itens)
                        return true
                    }
                })))
            }
            return r
        }
    }
}

@available(macOS 14.0, *)
extension DynamicTableRowContent {
    /// Insere itens `T` soltos sobre as linhas no índice do soltar.
    @MainActor @preconcurrency public func dropDestination<T>(for payloadType: T.Type = T.self,
                                                              action: @escaping (Int, [T]) -> Void)
        -> ModifiedContent<Self, OnInsertTableRowModifier> where T: Transferable {
        ModifiedContent(content: self, modifier: OnInsertTableRowModifier(tipos: T.importedContentTypes()) { i, itens in
            Task { @MainActor in
                let v = await _MOSPasteboardArrasto.importa(itens, como: T.self)
                if !v.isEmpty { action(i, v) }
                _MOSHostingState.renderAll()
            }
        })
    }
}
#endif

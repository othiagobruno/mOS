//
//  ScrollPosition.swift
//  OpenSwiftUICore
//
//  mOS: o upstream deixa o ScrollPosition como uma struct vazia. Aqui ele guarda o alvo (uma view pelo id, uma borda,
//  um ponto ou um eixo só) com as consultas e os scrollTo da API do macOS 15. O nome é o do SwiftUI (o módulo usa
//  -module-abi-name SwiftUI). O modificador scrollPosition(_:anchor:) ainda não move a ScrollView do mOS.

public import OpenCoreGraphicsShims

/// A posição de uma ScrollView: uma view pelo id, uma borda ou um ponto do conteúdo.
public struct ScrollPosition: Sendable {
    enum Alvo: Sendable {
        case nenhum
        case id(any Hashable & Sendable, UnitPoint?)
        case borda(Edge)
        case ponto(CGPoint)
        case x(CGFloat)
        case y(CGFloat)
    }

    var alvo: Alvo
    var _posicionadaPeloUsuario = false

    init(alvo: Alvo) { self.alvo = alvo }

    public init(id: some Hashable & Sendable, anchor: UnitPoint? = nil) { self.init(alvo: .id(id, anchor)) }
    public init(idType: (some Hashable & Sendable).Type = Never.self) { self.init(alvo: .nenhum) }
    public init(idType: (some Hashable & Sendable).Type = Never.self, edge: Edge) { self.init(alvo: .borda(edge)) }
    public init(idType: (some Hashable & Sendable).Type = Never.self, point: CGPoint) { self.init(alvo: .ponto(point)) }
    public init(idType: (some Hashable & Sendable).Type = Never.self, x: CGFloat, y: CGFloat) {
        self.init(alvo: .ponto(CGPoint(x: x, y: y)))
    }
    public init(idType: (some Hashable & Sendable).Type = Never.self, x: CGFloat) { self.init(alvo: .x(x)) }
    public init(idType: (some Hashable & Sendable).Type = Never.self, y: CGFloat) { self.init(alvo: .y(y)) }

    public mutating func scrollTo(id: some Hashable & Sendable, anchor: UnitPoint? = nil) { mover(.id(id, anchor)) }
    public mutating func scrollTo(edge: Edge) { mover(.borda(edge)) }
    public mutating func scrollTo(point: CGPoint) { mover(.ponto(point)) }
    public mutating func scrollTo(x: CGFloat, y: CGFloat) { mover(.ponto(CGPoint(x: x, y: y))) }
    public mutating func scrollTo(x: CGFloat) { mover(.x(x)) }
    public mutating func scrollTo(y: CGFloat) { mover(.y(y)) }

    private mutating func mover(_ novo: Alvo) {
        alvo = novo
        _posicionadaPeloUsuario = false
    }

    /// Se a última posição veio do usuário rolando (e não de um scrollTo).
    public var isPositionedByUser: Bool {
        get { _posicionadaPeloUsuario }
        set { _posicionadaPeloUsuario = newValue }
    }

    public var edge: Edge? {
        if case .borda(let e) = alvo { return e }
        return nil
    }

    public var point: CGPoint? {
        if case .ponto(let p) = alvo { return p }
        return nil
    }

    public var x: CGFloat? {
        switch alvo {
        case .x(let v): return v
        case .ponto(let p): return p.x
        default: return nil
        }
    }

    public var y: CGFloat? {
        switch alvo {
        case .y(let v): return v
        case .ponto(let p): return p.y
        default: return nil
        }
    }

    public var viewID: (any Hashable & Sendable)? {
        if case .id(let id, _) = alvo { return id }
        return nil
    }

    public func viewID<T>(type: T.Type) -> T? where T: Hashable, T: Sendable { viewID as? T }

    /// a âncora pedida no scrollTo(id:anchor:)
    var ancora: UnitPoint? {
        if case .id(_, let a) = alvo { return a }
        return nil
    }
}

extension ScrollPosition: Equatable {
    public static func == (lhs: ScrollPosition, rhs: ScrollPosition) -> Bool {
        guard lhs._posicionadaPeloUsuario == rhs._posicionadaPeloUsuario else { return false }
        switch (lhs.alvo, rhs.alvo) {
        case (.nenhum, .nenhum): return true
        case let (.id(a, ancA), .id(b, ancB)): return AnyHashable(a) == AnyHashable(b) && ancA == ancB
        case let (.borda(a), .borda(b)): return a == b
        case let (.ponto(a), .ponto(b)): return a == b
        case let (.x(a), .x(b)): return a == b
        case let (.y(a), .y(b)): return a == b
        default: return false
        }
    }
}

// mOS — RealityFoundation, onda 12: o que o RealityKit (ARView) e o _RealityKit_SwiftUI (RealityView, gestos de
// entidade) usam do RealityFoundation e que ainda faltava: o raio contra as formas de colisão da cena
// (Scene.raycast, CollisionCastHit), o AccessibilityComponent, o QueryPredicate, os espaços de coordenadas da
// realidade (cena, câmera, entidade), CameraControls, AntialiasingMode, o GestureComponent e o Entity.Observable.
// Assinaturas do .swiftinterface do SDK (macOS 27.2). Os construtores e campos que só o RealityKit e o
// _RealityKit_SwiftUI tocam ficam em @_spi(RealityKit), como os da onda 7 (RealityFoundationOnda7SPI.swift).
// Fica de fora: AccessibilityComponent.CustomContent, que usa o AXCustomContent.Importance do framework
// Accessibility (userland/frameworks), compilado depois deste módulo.
import Foundation
import Darwin
import simd
import CoreGraphics

// MARK: - Scene.raycast

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum CollisionCastQueryType: Hashable {
    case nearest
    case all
    case any
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct CollisionCastHit: Equatable {
    internal let _rkEntidade: Entity
    internal let _rkPosicao: SIMD3<Float>
    internal let _rkNormal: SIMD3<Float>
    internal let _rkDistancia: Float
    internal let _rkTriangulo: CollisionCastHit.TriangleHit?
    internal let _rkForma: Int

    public var entity: Entity { _rkEntidade }
    public var position: SIMD3<Float> { _rkPosicao }
    public var normal: SIMD3<Float> { _rkNormal }
    public var distance: Float { _rkDistancia }

    public static func == (a: CollisionCastHit, b: CollisionCastHit) -> Bool {
        a._rkEntidade === b._rkEntidade && a._rkPosicao == b._rkPosicao && a._rkNormal == b._rkNormal
            && a._rkDistancia == b._rkDistancia && a._rkTriangulo == b._rkTriangulo && a._rkForma == b._rkForma
    }
}

extension CollisionCastHit {
    public struct TriangleHit: Equatable {
        internal let _rkFace: Int
        internal let _rkUV: SIMD2<Float>
        public var faceIndex: Int { _rkFace }
        public var uv: SIMD2<Float> { _rkUV }
        public static func == (a: CollisionCastHit.TriangleHit, b: CollisionCastHit.TriangleHit) -> Bool {
            a._rkFace == b._rkFace && a._rkUV == b._rkUV
        }
    }

    /// o triângulo atingido, quando a forma é uma malha (convexa ou estática); nil nas primitivas
    public var triangleHit: CollisionCastHit.TriangleHit? { _rkTriangulo }
    /// a posição da forma atingida em CollisionComponent.shapes
    public var shapeIndex: Int { _rkForma }
}

/// um cruzamento de raio no espaço da forma: parâmetro t (na unidade do raio de entrada), normal local e triângulo
internal struct _RKCruzamento {
    var t: Float
    var normal: SIMD3<Float>
    var triangulo: CollisionCastHit.TriangleHit?
}

internal func _rkRaioCaixa(_ o: SIMD3<Float>, _ d: SIMD3<Float>, _ h: SIMD3<Float>) -> _RKCruzamento? {
    var tEntra = -Float.infinity
    var tSai = Float.infinity
    var eixoEntra = -1
    var sinalEntra: Float = 0
    for i in 0..<3 {
        if Swift.abs(d[i]) < 1e-12 {
            if o[i] < -h[i] || o[i] > h[i] { return nil }
            continue
        }
        var t1 = (-h[i] - o[i]) / d[i]
        var t2 = (h[i] - o[i]) / d[i]
        var s: Float = -1
        if t1 > t2 { swap(&t1, &t2); s = 1 }
        if t1 > tEntra { tEntra = t1; eixoEntra = i; sinalEntra = s }
        tSai = Swift.min(tSai, t2)
        if tEntra > tSai { return nil }
    }
    if tSai < 0 { return nil }
    if tEntra < 0 || eixoEntra < 0 {
        // a origem está dentro da caixa: o PhysX acusa o contato em t = 0, de frente para o raio
        let n = simd_length(d) > 0 ? -simd_normalize(d) : SIMD3<Float>(0, 1, 0)
        return _RKCruzamento(t: 0, normal: n, triangulo: nil)
    }
    var n = SIMD3<Float>(repeating: 0)
    n[eixoEntra] = sinalEntra
    return _RKCruzamento(t: tEntra, normal: n, triangulo: nil)
}

internal func _rkRaioEsfera(_ o: SIMD3<Float>, _ d: SIMD3<Float>, centro c: SIMD3<Float>, raio r: Float) -> _RKCruzamento? {
    let oc = o - c
    let a = simd_dot(d, d)
    if a == 0 { return nil }
    let b = simd_dot(oc, d)
    let cc = simd_dot(oc, oc) - r * r
    if cc <= 0 {
        let n = -simd_normalize(d)
        return _RKCruzamento(t: 0, normal: n, triangulo: nil)
    }
    let disc = b * b - a * cc
    if disc < 0 { return nil }
    let t = (-b - disc.squareRoot()) / a
    if t < 0 { return nil }
    let p = o + t * d
    return _RKCruzamento(t: t, normal: simd_normalize(p - c), triangulo: nil)
}

/// cápsula de eixo y: segmento [-m, m] com raio r (cilindro + duas semiesferas)
internal func _rkRaioCapsula(_ o: SIMD3<Float>, _ d: SIMD3<Float>, altura: Float, raio r: Float) -> _RKCruzamento? {
    let m = Swift.max(0, altura * 0.5 - r)
    var melhor: _RKCruzamento?
    func considerar(_ c: _RKCruzamento?) {
        guard let c else { return }
        if melhor == nil || c.t < melhor!.t { melhor = c }
    }
    // cilindro infinito em torno de y, recortado em |y| <= m
    let a = d.x * d.x + d.z * d.z
    if a > 1e-12 {
        let b = o.x * d.x + o.z * d.z
        let cc = o.x * o.x + o.z * o.z - r * r
        let disc = b * b - a * cc
        if disc >= 0 {
            let t = (-b - disc.squareRoot()) / a
            if t >= 0 {
                let p = o + t * d
                if Swift.abs(p.y) <= m { considerar(_RKCruzamento(t: t, normal: simd_normalize(SIMD3<Float>(p.x, 0, p.z)), triangulo: nil)) }
            }
        }
    }
    considerar(_rkRaioEsfera(o, d, centro: SIMD3<Float>(0, m, 0), raio: r))
    considerar(_rkRaioEsfera(o, d, centro: SIMD3<Float>(0, -m, 0), raio: r))
    return melhor
}

/// Möller–Trumbore em cada triângulo (as duas faces contam, como no PhysX com malha de colisão)
internal func _rkRaioTriangulos(_ o: SIMD3<Float>, _ d: SIMD3<Float>, _ pts: [SIMD3<Float>], _ tris: [UInt32]) -> _RKCruzamento? {
    var melhor: _RKCruzamento?
    var k = 0
    while k + 2 < tris.count {
        let i0 = Int(tris[k]), i1 = Int(tris[k + 1]), i2 = Int(tris[k + 2])
        let face = k / 3
        k += 3
        guard i0 < pts.count, i1 < pts.count, i2 < pts.count else { continue }
        let v0 = pts[i0], e1 = pts[i1] - v0, e2 = pts[i2] - v0
        let pv = simd_cross(d, e2)
        let det = simd_dot(e1, pv)
        if Swift.abs(det) < 1e-12 { continue }
        let inv = 1 / det
        let tv = o - v0
        let u = simd_dot(tv, pv) * inv
        if u < 0 || u > 1 { continue }
        let qv = simd_cross(tv, e1)
        let v = simd_dot(d, qv) * inv
        if v < 0 || u + v > 1 { continue }
        let t = simd_dot(e2, qv) * inv
        if t < 0 { continue }
        if melhor == nil || t < melhor!.t {
            var n = simd_normalize(simd_cross(e1, e2))
            if simd_dot(n, d) > 0 { n = -n }
            melhor = _RKCruzamento(t: t, normal: n, triangulo: CollisionCastHit.TriangleHit(_rkFace: face, _rkUV: SIMD2<Float>(u, v)))
        }
    }
    return melhor
}

internal func _rkRaioForma(_ f: _RKFormaPosta, _ oLocal: SIMD3<Float>, _ dLocal: SIMD3<Float>) -> _RKCruzamento? {
    let inv = f.rotacao.inverse
    let o = inv.act(oLocal - f.translacao)
    let d = inv.act(dLocal)
    var c: _RKCruzamento?
    switch f.forma {
    case .caixa(let h): c = _rkRaioCaixa(o, d, h)
    case .esfera(let r): c = _rkRaioEsfera(o, d, centro: .zero, raio: r)
    case .capsula(let a, let r): c = _rkRaioCapsula(o, d, altura: a, raio: r)
    case .convexo(let pts, let tris), .malhaEstatica(let pts, let tris):
        if tris.count >= 3 {
            c = _rkRaioTriangulos(o, d, pts, tris)
        } else {
            var caixa = BoundingBox()
            for p in pts { caixa.formUnion(p) }
            let centro = (caixa.min + caixa.max) * 0.5
            c = _rkRaioCaixa(o - centro, d, (caixa.max - caixa.min) * 0.5)
        }
    }
    guard var r = c else { return nil }
    r.normal = f.rotacao.act(r.normal)
    return r
}

internal func _rkTerceira(_ m: simd_float4x4) -> simd_float3x3 {
    simd_float3x3(SIMD3<Float>(m.columns.0.x, m.columns.0.y, m.columns.0.z),
                  SIMD3<Float>(m.columns.1.x, m.columns.1.y, m.columns.1.z),
                  SIMD3<Float>(m.columns.2.x, m.columns.2.y, m.columns.2.z))
}

@MainActor
internal func _rkEntidadesDaCena(_ cena: Scene) -> [Entity] {
    var saida: [Entity] = []
    func visitar(_ e: Entity) {
        saida.append(e)
        for f in e._rkFilhos { visitar(f) }
    }
    for a in cena._rkAncoras {
        if let e = a as? Entity { visitar(e) }
    }
    return saida
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    /// raio contra as formas de colisão das entidades ativas cujo grupo cruza a máscara; origem, direção, comprimento
    /// e o resultado no espaço de referenceEntity (nil: o da cena)
    public func raycast(origin: SIMD3<Float>, direction: SIMD3<Float>, length: Float = 100, query: CollisionCastQueryType = .all, mask: CollisionGroup = .all, relativeTo referenceEntity: Entity? = nil) -> [CollisionCastHit] {
        let ref = referenceEntity?._rkMatrizMundo() ?? _rkIdentidade4
        let refInv = ref.inverse
        guard simd_length(direction) > 0, length >= 0 else { return [] }
        let dirRef = simd_normalize(direction)
        let oMundo = _rkAplicarPonto(ref, origin)
        let dMundo = _rkAplicarVetor(ref, dirRef)
        let compMundo = length * simd_length(dMundo)
        guard simd_length(dMundo) > 0 else { return [] }
        let dUn = simd_normalize(dMundo)
        var hits: [CollisionCastHit] = []
        for e in _rkEntidadesDaCena(self) {
            guard e.isActive, let col = e.components[CollisionComponent.self] else { continue }
            if col.filter.group.intersection(mask).isEmpty { continue }
            let m = e._rkMatrizMundo()
            let inv = m.inverse
            let oL = _rkAplicarPonto(inv, oMundo)
            let dL = _rkAplicarVetor(inv, dUn)
            let normalM = _rkTerceira(inv).transpose
            var melhor: (_RKCruzamento, Int)?
            for (si, forma) in col.shapes.enumerated() {
                for f in forma._rkFormas {
                    if let c = _rkRaioForma(f, oL, dL), c.t <= compMundo {
                        if melhor == nil || c.t < melhor!.0.t { melhor = (c, si) }
                    }
                }
            }
            guard let (c, si) = melhor else { continue }
            let pMundo = oMundo + c.t * dUn
            var nMundo = normalM * c.normal
            if simd_length(nMundo) > 0 { nMundo = simd_normalize(nMundo) }
            let pRef = _rkAplicarPonto(refInv, pMundo)
            var nRef = _rkTerceira(ref).transpose * nMundo
            if simd_length(nRef) > 0 { nRef = simd_normalize(nRef) }
            hits.append(CollisionCastHit(_rkEntidade: e, _rkPosicao: pRef, _rkNormal: nRef,
                                         _rkDistancia: simd_length(pRef - origin), _rkTriangulo: c.triangulo, _rkForma: si))
            if query == .any { return hits }
        }
        hits.sort { $0._rkDistancia < $1._rkDistancia }
        if query == .nearest, let h = hits.first { return [h] }
        return hits
    }

    public func raycast(from startPosition: SIMD3<Float>, to endPosition: SIMD3<Float>, query: CollisionCastQueryType = .all, mask: CollisionGroup = .all, relativeTo referenceEntity: Entity? = nil) -> [CollisionCastHit] {
        let d = endPosition - startPosition
        let l = simd_length(d)
        guard l > 0 else { return [] }
        return raycast(origin: startPosition, direction: d, length: l, query: query, mask: mask, relativeTo: referenceEntity)
    }
}

// MARK: - AccessibilityComponent

public struct AccessibilityComponent: Component {
    public struct SupportedActions: OptionSet {
        public let rawValue: Int
        public static let activate: AccessibilityComponent.SupportedActions = SupportedActions(rawValue: 1 << 0)
        public static let increment: AccessibilityComponent.SupportedActions = SupportedActions(rawValue: 1 << 1)
        public static let decrement: AccessibilityComponent.SupportedActions = SupportedActions(rawValue: 1 << 2)
        public init(rawValue: Int) { self.rawValue = rawValue }
    }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> AccessibilityComponent { _rkLerComponente(coreComponent, AccessibilityComponent.self) }
    public func __toCore(_ component: __ComponentRef) { _rkGravarComponente(self, component) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AccessibilityComponent.self) }

    public var isAccessibilityElement: Bool
    public var label: LocalizedStringResource?
    public var value: LocalizedStringResource?
    public var systemActions: AccessibilityComponent.SupportedActions
    public var customActions: [LocalizedStringResource]

    public init() {
        isAccessibilityElement = false
        label = nil
        value = nil
        systemActions = []
        customActions = []
    }
}

// MARK: - QueryPredicate

public struct QueryPredicate<Value> {
    internal let _rkAvaliar: (Value) -> Bool

    internal init(_avaliar: @escaping (Value) -> Bool) { _rkAvaliar = _avaliar }

    /// se o valor satisfaz o predicado (o _RealityKit_SwiftUI filtra os alvos de gesto com isto)
    @_spi(RealityKit) public func __avaliar(_ valor: Value) -> Bool { _rkAvaliar(valor) }
}

extension QueryPredicate {
    public static func has<T>(_ t: T.Type) -> QueryPredicate<Entity> where T: Component {
        QueryPredicate<Entity>(_avaliar: { e in MainActor.assumeIsolated { e.components.has(T.self) } })
    }
}

public func && <Value>(left: QueryPredicate<Value>, right: QueryPredicate<Value>) -> QueryPredicate<Value> {
    QueryPredicate<Value>(_avaliar: { left._rkAvaliar($0) && right._rkAvaliar($0) })
}

public func || <Value>(left: QueryPredicate<Value>, right: QueryPredicate<Value>) -> QueryPredicate<Value> {
    QueryPredicate<Value>(_avaliar: { left._rkAvaliar($0) || right._rkAvaliar($0) })
}

prefix public func ! <Value>(operand: QueryPredicate<Value>) -> QueryPredicate<Value> {
    QueryPredicate<Value>(_avaliar: { !operand._rkAvaliar($0) })
}

// MARK: - CameraControls / AntialiasingMode

public struct CameraControls: Hashable, Sendable {
    internal enum _Tipo: Hashable, Sendable { case nenhum, inclinar, deslocar, orbitar, aproximar }
    internal let _rkTipo: _Tipo

    public static var none: CameraControls { CameraControls(_rkTipo: .nenhum) }
    /// gira a câmera no lugar (arrastar)
    public static var tilt: CameraControls { CameraControls(_rkTipo: .inclinar) }
    /// desloca a câmera no plano da tela
    public static var pan: CameraControls { CameraControls(_rkTipo: .deslocar) }
    /// gira em torno do alvo (arrastar) e aproxima com a rolagem
    public static var orbit: CameraControls { CameraControls(_rkTipo: .orbitar) }
    /// aproxima e afasta do alvo
    public static var dolly: CameraControls { CameraControls(_rkTipo: .aproximar) }

    public static func == (a: CameraControls, b: CameraControls) -> Bool { a._rkTipo == b._rkTipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_rkTipo) }

    @_spi(RealityKit) public var __gira: Bool { _rkTipo == .inclinar || _rkTipo == .orbitar }
    @_spi(RealityKit) public var __orbita: Bool { _rkTipo == .orbitar }
    @_spi(RealityKit) public var __desloca: Bool { _rkTipo == .deslocar }
    @_spi(RealityKit) public var __aproxima: Bool { _rkTipo == .orbitar || _rkTipo == .aproximar }
}

public enum AntialiasingMode: Hashable, Sendable {
    case none
    case multisample4X
}

// MARK: - espaços de coordenadas da realidade

/// um espaço resolvido: a matriz que leva do espaço à cena
public struct __ResolvedRealityCoordinateSpace {
    @_spi(RealityKit) public var __cenaDoEspaco: simd_float4x4
    @_spi(RealityKit) public init(__cenaDoEspaco m: simd_float4x4) { __cenaDoEspaco = m }
}

/// o que um espaço precisa para se resolver: a pose da câmera na cena
public struct __RealityCoordinateSpaceContext {
    @_spi(RealityKit) public var __camera: simd_float4x4
    @_spi(RealityKit) public init(__camera m: simd_float4x4) { __camera = m }
}

public protocol RealityCoordinateSpace {
    func _resolve(in context: __RealityCoordinateSpaceContext) -> __ResolvedRealityCoordinateSpace
}

extension Entity: RealityCoordinateSpace {
    nonisolated public func _resolve(in context: __RealityCoordinateSpaceContext) -> __ResolvedRealityCoordinateSpace {
        __ResolvedRealityCoordinateSpace(__cenaDoEspaco: MainActor.assumeIsolated { _rkMatrizMundo() })
    }
}

public struct SceneRealityCoordinateSpace: RealityCoordinateSpace {
    public init() {}
    public func _resolve(in context: __RealityCoordinateSpaceContext) -> __ResolvedRealityCoordinateSpace {
        __ResolvedRealityCoordinateSpace(__cenaDoEspaco: _rkIdentidade4)
    }
}

extension RealityCoordinateSpace where Self == SceneRealityCoordinateSpace {
    public static var scene: SceneRealityCoordinateSpace { SceneRealityCoordinateSpace() }
}

public struct CameraRealityCoordinateSpace: RealityCoordinateSpace {
    public init() {}
    public func _resolve(in context: __RealityCoordinateSpaceContext) -> __ResolvedRealityCoordinateSpace {
        __ResolvedRealityCoordinateSpace(__cenaDoEspaco: context.__camera)
    }
}

extension RealityCoordinateSpace where Self == CameraRealityCoordinateSpace {
    public static var camera: CameraRealityCoordinateSpace { CameraRealityCoordinateSpace() }
}

// MARK: - GestureComponent

/// o gesto do SwiftUI que a entidade recebe (GestureComponent.init(_:) do _RealityKit_SwiftUI); a RealityView
/// entrega à entidade atingida os gestos guardados aqui
public struct GestureComponent: Component {
    @_spi(RealityKit) public var __gesto: Any
    @_spi(RealityKit) public init(__gesto g: Any) { __gesto = g }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> GestureComponent { _rkLerComponente(coreComponent, GestureComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: GestureComponent.self) }
}

// MARK: - Entity.Observable

extension Entity {
    /// vista da entidade para leitura e escrita a partir do SwiftUI (Binding(entity.observable...)); o estado mora na
    /// própria entidade
    public var observable: Entity.Observable {
        get { Entity.Observable(_rkEntidade: self) }
        set { _ = newValue }
    }

    public struct Observable {
        internal let _rkEntidade: Entity

        public var name: String {
            get { MainActor.assumeIsolated { _rkEntidade.name } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.name = newValue } }
        }
        public var isEnabled: Bool {
            get { MainActor.assumeIsolated { _rkEntidade.isEnabled } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.isEnabled = newValue } }
        }
        public var children: Entity.ChildCollection {
            get { MainActor.assumeIsolated { _rkEntidade.children } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.children.replaceAll(Array(newValue)) } }
        }
        public var transform: Transform {
            get { MainActor.assumeIsolated { _rkEntidade.transform } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.transform = newValue } }
        }
        public var position: SIMD3<Float> {
            get { MainActor.assumeIsolated { _rkEntidade.position } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.position = newValue } }
        }
        public var scale: SIMD3<Float> {
            get { MainActor.assumeIsolated { _rkEntidade.scale } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.scale = newValue } }
        }
        public var orientation: simd_quatf {
            get { MainActor.assumeIsolated { _rkEntidade.orientation } }
            nonmutating set { MainActor.assumeIsolated { _rkEntidade.orientation = newValue } }
        }
        public var components: Entity.Observable.Components {
            get { Entity.Observable.Components(_rkEntidade: _rkEntidade) }
            nonmutating set { _ = newValue }
        }

        public struct Components {
            internal let _rkEntidade: Entity

            public subscript<T>(type: T.Type) -> T? where T: Component {
                get { MainActor.assumeIsolated { _rkEntidade.components[T.self] } }
                nonmutating set {
                    MainActor.assumeIsolated {
                        if let v = newValue { _rkEntidade.components.set(v) } else { _rkEntidade.components.remove(T.self) }
                    }
                }
            }
        }
    }
}

extension Entity.Observable.Components {
    public subscript<T>(componentType: T.Type) -> T? where T: _ImplicitlyAnimatableBuiltinComponent {
        get { MainActor.assumeIsolated { _rkEntidade.components[T.self] } }
        nonmutating set {
            MainActor.assumeIsolated {
                if let v = newValue { _rkEntidade.components.set(v) } else { _rkEntidade.components.remove(T.self) }
            }
        }
    }
}

extension Entity.Observable.Components: @unchecked Sendable {}

// MARK: - EventSubscription para o _RealityKit_SwiftUI

extension EventSubscription {
    /// a assinatura que o RealityViewContent.subscribe devolve: fica pendente até subscribe(to:) numa cena
    @_spi(RealityKit) public init<E: Event>(__tipo tipo: E.Type, on fonte: (any EventSource)?, componentType: (any Component.Type)?,
                                            _ handler: @escaping (E) -> Void) {
        self.init(tipo, on: fonte, componentType: componentType, handler)
    }
}

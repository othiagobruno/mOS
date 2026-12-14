// mOS — _RealityKit_SwiftUI, onda 12: gestos sobre entidades (EntityTargetValue e os modificadores targetedTo...),
// GestureComponent(_:), a Binding dos componentes de Entity.Observable e Entity.animate.
// O gesto alvejado lê a posição do valor do gesto (o campo location dos gestos espaciais, como DragGesture e
// SpatialTapGesture), lança o raio da câmera da RealityView que está sob o ponto e escolhe a entidade mais próxima com
// CollisionComponent que tenha InputTargetComponent nela ou num ancestral, como o RealityKit exige. Um valor sem posição,
// ou um ponto sem entidade alvejável, cai na âncora raiz do conteúdo da RealityView.
// Entity.animate e RealityViewCameraContent.animate animam as transformações que mudaram no bloco, com a duração da
// Animation (0,35 s quando ela não traz uma).
// Assinaturas do .swiftinterface do SDK (macOS 27.2).
public import OpenSwiftUI
public import Foundation
public import CoreGraphics
@_spi(RealityKit) public import RealityFoundation
public import RealityKit
public import simd

// MARK: - EntityTargetValue

@dynamicMemberLookup public struct EntityTargetValue<Value> {
    public var gestureValue: Value
    public var entity: Entity
    internal weak var _rkEstado: _RKSUIEstado?

    internal init(gestureValue: Value, entity: Entity, estado: _RKSUIEstado?) {
        self.gestureValue = gestureValue
        self.entity = entity
        _rkEstado = estado
    }

    public subscript<T>(dynamicMember keyPath: KeyPath<Value, T>) -> T {
        gestureValue[keyPath: keyPath]
    }

    /// a RealityView do valor ou, se ela já não existe, a que tem a entidade na cena
    internal var _rkVista: _RKSUIEstado? {
        if let e = _rkEstado { return e }
        let cena = MainActor.assumeIsolated { entity.scene }
        return _RKSUIRegistro.vivos.first { $0.cena === cena }
    }
}

extension EntityTargetValue: Equatable where Value: Equatable {
    public static func == (lhs: EntityTargetValue<Value>, rhs: EntityTargetValue<Value>) -> Bool {
        lhs.gestureValue == rhs.gestureValue && lhs.entity === rhs.entity
    }
}

extension EntityTargetValue: RealityCoordinateSpaceProjecting {
    public func project(point: SIMD3<Float>, to space: some CoordinateSpaceProtocol) -> CGPoint? {
        _rkVista?.pProject(point, space)
    }

    public func unproject(_ point: CGPoint, from space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace, ontoPlane: simd_float4x4) -> SIMD3<Float>? {
        _rkVista?.pUnproject(point, space, realitySpace, ontoPlane)
    }

    public func ray(through: CGPoint, in space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace) -> (origin: SIMD3<Float>, direction: SIMD3<Float>)? {
        _rkVista?.pRay(through, space, realitySpace)
    }

    public func entity(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> Entity? {
        _rkVista?.pHitTest(point, space, .nearest, .all).first?.entity
    }

    public func entities(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> [Entity] {
        _rkVista?.pEntities(point, space) ?? []
    }

    public func hitTest(point: CGPoint, in space: some CoordinateSpaceProtocol, query: CollisionCastQueryType = .all, mask: CollisionGroup = .all) -> [CollisionCastHit] {
        _rkVista?.pHitTest(point, space, query, mask) ?? []
    }
}

extension EntityTargetValue {
    /// o ponto do gesto (um CGPoint do valor, no espaço local da vista) levado à superfície da entidade alvo
    public func unproject(_ keyPath: KeyPath<Value, CGPoint>, to realitySpace: some RealityCoordinateSpace) -> SIMD3<Float>? {
        unproject(gestureValue[keyPath: keyPath], from: .local, to: realitySpace)
    }

    /// o ponto em 3D sob o ponto da vista: onde o raio bate na entidade alvo ou, sem batida, na profundidade da origem dela
    public func unproject(_ point: CGPoint, from space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace) -> SIMD3<Float>? {
        guard let v = _rkVista else { return nil }
        return MainActor.assumeIsolated { () -> SIMD3<Float>? in
            let local = v.paraLocal(point, space)
            guard let (o, d) = v.raio(local) else { return nil }
            let alvo = entity
            var x: SIMD3<Float>
            if let h = v.batidas(local, .all, .all).first(where: { $0.entity === alvo || _rksuiDescende($0.entity, de: alvo) }) {
                x = h.position
            } else {
                let p = alvo.position(relativeTo: nil)
                let t = simd_dot(p - o, d)
                if t <= 0 { return nil }
                x = o + t * d
            }
            let r = realitySpace._resolve(in: v.contexto()).__cenaDoEspaco.inverse * SIMD4<Float>(x, 1)
            x = SIMD3<Float>(r.x, r.y, r.z)
            return x
        }
    }
}

@MainActor internal func _rksuiDescende(_ e: Entity, de pai: Entity) -> Bool {
    var p = e.parent
    while let q = p {
        if q === pai { return true }
        p = q.parent
    }
    return false
}

// MARK: - escolha do alvo

/// a posição de um valor de gesto espacial (location, ou startLocation), lida pelo Mirror
internal func _rksuiPosicao(_ valor: Any) -> CGPoint? {
    let m = Mirror(reflecting: valor)
    for rotulo in ["location", "startLocation"] {
        if let p = m.children.first(where: { $0.label == rotulo })?.value as? CGPoint { return p }
    }
    for c in m.children {
        if let p = _rksuiPosicaoRasa(c.value) { return p }
    }
    return nil
}

private func _rksuiPosicaoRasa(_ valor: Any) -> CGPoint? {
    let m = Mirror(reflecting: valor)
    return m.children.first(where: { $0.label == "location" })?.value as? CGPoint
}

@MainActor internal func _rksuiAlvejavel(_ e: Entity) -> Bool {
    var p: Entity? = e
    while let q = p {
        if let c = q.components[InputTargetComponent.self] { return c.isEnabled }
        p = q.parent
    }
    return false
}

/// a entidade sob o gesto, com o filtro opcional (procurado na entidade batida e nos ancestrais dela)
@MainActor internal func _rksuiAlvo<V>(_ valor: V, _ filtro: ((Entity) -> Bool)?) -> EntityTargetValue<V> {
    let vistas = _RKSUIRegistro.vivos
    if let p = _rksuiPosicao(valor) {
        for v in vistas where p.x >= 0 && p.y >= 0 && p.x <= v.tamanho.width && p.y <= v.tamanho.height {
            for h in v.batidas(p, .all, .all) where _rksuiAlvejavel(h.entity) {
                var e: Entity? = h.entity
                if let filtro {
                    while let q = e, !filtro(q) { e = q.parent }
                }
                if let alvo = e { return EntityTargetValue(gestureValue: valor, entity: alvo, estado: v) }
            }
        }
    }
    if let v = vistas.last { return EntityTargetValue(gestureValue: valor, entity: v.raiz, estado: v) }
    return EntityTargetValue(gestureValue: valor, entity: Entity(), estado: nil)
}

extension Gesture {
    @MainActor @preconcurrency public func targetedToAnyEntity() -> some Gesture<EntityTargetValue<Self.Value>> {
        map { v in MainActor.assumeIsolated { _rksuiAlvo(v, nil) } }
    }

    @MainActor @preconcurrency public func targetedToEntity(_ entity: Entity) -> some Gesture<EntityTargetValue<Self.Value>> {
        map { v in
            MainActor.assumeIsolated {
                let cena = entity.scene
                return EntityTargetValue(gestureValue: v, entity: entity, estado: _RKSUIRegistro.vivos.first { $0.cena === cena })
            }
        }
    }

    @MainActor @preconcurrency public func targetedToEntity(where query: QueryPredicate<Entity>) -> some Gesture<EntityTargetValue<Self.Value>> {
        map { v in MainActor.assumeIsolated { _rksuiAlvo(v, { query.__avaliar($0) }) } }
    }
}

extension GestureComponent {
    /// guarda o gesto na entidade
    public init(_ gesture: some Gesture) {
        self.init(__gesto: gesture)
    }
}

// MARK: - Binding dos componentes observáveis

extension Binding where Value == Entity.Observable.Components {
    public subscript<C>(componentType: C.Type) -> Binding<C?> where C: Component {
        Binding<C?>(get: { self.wrappedValue[C.self] },
                    set: { novo in
                        let c = self.wrappedValue
                        c[C.self] = novo
                    })
    }
}

extension Binding where Value == Entity.Observable.Components {
    public subscript<C>(componentType: C.Type) -> Binding<C?> where C: _ImplicitlyAnimatableBuiltinComponent {
        Binding<C?>(get: { self.wrappedValue[C.self] },
                    set: { novo in
                        let c = self.wrappedValue
                        c[C.self] = novo
                    })
    }
}

// MARK: - Entity.animate

/// a duração de uma Animation do SwiftUI, procurada pelo Mirror no valor dela
internal func _rksuiDuracao(_ a: Any, profundidade: Int = 0) -> TimeInterval? {
    if profundidade > 6 { return nil }
    for c in Mirror(reflecting: a).children {
        if c.label == "duration", let d = c.value as? TimeInterval { return d }
        if let d = _rksuiDuracao(c.value, profundidade: profundidade + 1) { return d }
    }
    return nil
}

extension Entity {
    /// aplica as mudanças de body e anima as transformações que mudaram nas RealityViews vivas
    @MainActor @preconcurrency public static func animate(_ animation: Animation, body: () -> Void, completion: (() -> Void)? = nil) {
        let entidades = _RKSUIRegistro.vivos.flatMap { $0.todasEntidades() }
        _rksuiAnimar(entidades: entidades, duracao: _rksuiDuracao(animation) ?? 0.35, body: body, completion: completion)
    }
}

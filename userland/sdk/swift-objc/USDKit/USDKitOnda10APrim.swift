// mOS — overlay Swift do USDKit, núcleo (g01): USDPrim, USDStage.Object e as coleções de metadados, USDPrim.Attribute
// (com ValueType), USDPrim.Property, USDPrim.Relationship, Predicate e as coleções de arcos (inherits, references,
// payloads, specializes). Tudo lê a composição de USDKitOnda10APalco.swift e escreve no alvo de edição do palco.
import Foundation

// ---------------------------------------------------------------- utilidades

extension _USDPalcoDados {
    /// lista composta de um campo sobre todas as opiniões de uma prim (da mais fraca para a mais forte)
    func listaComposta<E: USDLayer._ListOperationElement & Equatable>(_ P: USDLayer.Path, _ campo: USDToken, _ t: E.Type) -> [E] {
        var r: [E] = []
        for op in opinioes(P).reversed() {
            guard let l = _usdListaOp(op.s?.campos[campo], E.self) else { continue }
            r = l.aplicar(r)
        }
        return r
    }

    func temCampo(_ P: USDLayer.Path, _ campo: USDToken) -> Bool {
        opinioes(P).contains { $0.s?.campos[campo] != nil }
    }

    /// edita a lista do campo na spec do alvo de edição
    func editarLista<E: USDLayer._ListOperationElement & Equatable>(_ P: USDLayer.Path, _ campo: USDToken, _ t: E.Type,
                                                                     _ f: (inout _USDListaOp<E>) throws -> Void) throws {
        guard existe(P), let (c, q) = specPrimAlvo(P, criar: true) else {
            throw _USDErro("não há spec de prim no alvo de edição para \(P)")
        }
        var l = _usdListaOp(c.specs[q]!.campos[campo], E.self) ?? _USDListaOp()
        try f(&l)
        c.specs[q]!.definir(campo, l.temChaves ? _usdValorListaOp(l) : nil)
        c.mudou(q)
    }
}

extension _USDListaOp {
    /// SdfListEditor::Add com posição
    mutating func adicionar(_ x: E, _ pos: USDPrim.ListPosition) {
        if explicito {
            explicitos.removeAll { $0 == x }
            switch pos {
            case .frontOfPrependList, .frontOfAppendList: explicitos.insert(x, at: 0)
            case .backOfPrependList, .backOfAppendList: explicitos.append(x)
            }
            return
        }
        deleted.removeAll { $0 == x }
        prepended.removeAll { $0 == x }
        appended.removeAll { $0 == x }
        switch pos {
        case .frontOfPrependList: prepended.insert(x, at: 0)
        case .backOfPrependList: prepended.append(x)
        case .frontOfAppendList: appended.insert(x, at: 0)
        case .backOfAppendList: appended.append(x)
        }
    }

    /// SdfListEditor::Remove: sai das listas e, numa lista não explícita, vai para a de apagados
    mutating func remover(_ x: E) {
        if explicito { explicitos.removeAll { $0 == x }; return }
        prepended.removeAll { $0 == x }
        appended.removeAll { $0 == x }
        if !deleted.contains(x) { deleted.append(x) }
    }
}

/// hierarquia dos esquemas tipados conhecidos (UsdGeom, UsdLux, UsdShade, UsdSkel, UsdPhysics, UsdVol, UsdMedia),
/// para o isSchema: nome → pai
internal let _usdPaisDeEsquema: [String: String] = [
    "Imageable": "Typed", "Scope": "Imageable", "Xformable": "Imageable", "Xform": "Xformable", "Boundable": "Xformable",
    "Gprim": "Boundable", "PointBased": "Gprim", "Mesh": "PointBased", "TetMesh": "PointBased", "Points": "PointBased",
    "Curves": "PointBased", "BasisCurves": "Curves", "NurbsCurves": "Curves", "HermiteCurves": "Curves",
    "NurbsPatch": "PointBased", "Capsule": "Gprim", "Capsule_1": "Gprim", "Cone": "Gprim", "Cube": "Gprim",
    "Cylinder": "Gprim", "Cylinder_1": "Gprim", "Sphere": "Gprim", "Plane": "Gprim", "Camera": "Xformable",
    "PointInstancer": "Boundable", "GeomSubset": "Typed",
    "BoundableLightBase": "Boundable", "NonboundableLightBase": "Xformable", "DistantLight": "NonboundableLightBase",
    "DomeLight": "NonboundableLightBase", "DomeLight_1": "NonboundableLightBase", "GeometryLight": "NonboundableLightBase",
    "RectLight": "BoundableLightBase", "SphereLight": "BoundableLightBase", "DiskLight": "BoundableLightBase",
    "CylinderLight": "BoundableLightBase", "PortalLight": "BoundableLightBase", "PluginLight": "Xformable",
    "LightFilter": "Xformable", "PluginLightFilter": "LightFilter",
    "NodeGraph": "Typed", "Material": "NodeGraph", "Shader": "Typed",
    "SkelRoot": "Boundable", "Skeleton": "Boundable", "SkelAnimation": "Typed", "BlendShape": "Typed",
    "PhysicsScene": "Typed", "PhysicsJoint": "Imageable", "PhysicsRevoluteJoint": "PhysicsJoint",
    "PhysicsPrismaticJoint": "PhysicsJoint", "PhysicsSphericalJoint": "PhysicsJoint", "PhysicsDistanceJoint": "PhysicsJoint",
    "PhysicsFixedJoint": "PhysicsJoint", "PhysicsCollisionGroup": "Typed",
    "Volume": "Gprim", "FieldBase": "Xformable", "FieldAsset": "FieldBase", "OpenVDBAsset": "FieldAsset",
    "Field3DAsset": "FieldAsset", "SpatialAudio": "Xformable", "RenderSettingsBase": "Typed",
    "RenderSettings": "RenderSettingsBase", "RenderProduct": "RenderSettingsBase", "RenderVar": "Typed",
    "RenderPass": "Typed", "GenerativeProcedural": "Boundable",
]

// ---------------------------------------------------------------- USDPrim

extension USDPrim {
    public init?(_ object: USDStage.Object) {
        guard let d = object._d, object._p._ehPrim, _usd({ d.existe(object._p) }) else { return nil }
        self.init(_palco: d, object._p)
    }

    public var isValid: Bool {
        guard let d = _d else { return false }
        return _usd { d.existe(_p) }
    }

    public var stage: USDStage { _d.map { USDStage(_dados: $0) } ?? USDStage() }
    public var path: USDLayer.Path { _p }
    public var primPath: USDLayer.Path { _p }

    /// especificador composto: o mais forte que não é over; sem nenhum, over
    public var specifier: USDPrim.Specifier {
        guard let d = _d else { return .over }
        return _usd {
            if _p == .absoluteRoot { return .def }
            var r: USDPrim.Specifier = .over
            for op in d.opinioes(_p) {
                guard let e = op.s?.campos[_USDCampo.specifier]?.value(as: USDPrim.Specifier.self) else { continue }
                if e != .over { r = e; break }
            }
            return r
        }
    }

    internal var _tipo: USDToken {
        guard let d = _d else { return USDToken() }
        return _usd {
            for op in d.opinioes(_p) {
                if let t = op.s?.campos[_USDCampo.typeName]?.value(as: USDToken.self), !t.isEmpty { return t }
            }
            return USDToken()
        }
    }

    internal var _filhosTodos: [USDPrim] {
        guard let d = _d else { return [] }
        return _usd { d.nomesFilhos(_p).map { USDPrim(_palco: d, _p.appending(child: $0)) } }
    }

    public var children: [USDPrim] { children(where: .default) }
    public var allChildren: [USDPrim] { _filhosTodos }
    public func children(where predicate: USDPrim.Predicate) -> [USDPrim] { _filhosTodos.filter { predicate._f($0) } }

    public var descendants: [USDPrim] { descendants(where: .default) }
    public var allDescendants: [USDPrim] { descendants(where: .all) }

    /// pré-ordem; a subárvore de uma prim que não passa no predicado fica de fora (como o UsdPrimRange)
    public func descendants(where predicate: USDPrim.Predicate) -> [USDPrim] {
        var r: [USDPrim] = []
        func visitar(_ p: USDPrim) {
            for f in p._filhosTodos where predicate._f(f) {
                r.append(f)
                visitar(f)
            }
        }
        visitar(self)
        return r
    }

    public var parent: USDPrim? {
        guard let d = _d, let pai = _p.parent, isValid else { return nil }
        return USDPrim(_palco: d, pai)
    }

    public var nextSibling: USDPrim? {
        let s = nextSibling(where: .default)
        return s.isValid ? s : nil
    }

    public func nextSibling(where predicate: USDPrim.Predicate) -> USDPrim {
        guard let pai = parent else { return USDPrim() }
        let irmaos = pai._filhosTodos
        guard let i = irmaos.firstIndex(of: self) else { return USDPrim() }
        return irmaos[(i + 1)...].first { predicate._f($0) } ?? USDPrim()
    }

    internal func _absoluto(_ path: USDLayer.Path) -> USDLayer.Path { path.isAbsolute ? path : path.absolute(at: _p) }

    public func prim(at path: USDLayer.Path) -> USDPrim { stage.prim(at: _absoluto(path)) }
    public func object(at path: USDLayer.Path) -> USDStage.Object { stage.object(at: _absoluto(path)) }

    public subscript<T>(attributeName: USDToken, as type: T.Type) -> T? where T : USDPrim.Attribute.Value {
        get { attribute(named: attributeName).value(at: .default) }
        nonmutating set {
            guard let v = newValue else { attribute(named: attributeName).clear(); return }
            let a = hasAttribute(named: attributeName) ? attribute(named: attributeName)
                : makeAttribute(named: attributeName, as: T.valueType)
            a.setValue(v, at: .default)
        }
    }

    public func attribute(at path: USDLayer.Path) -> USDPrim.Attribute { stage.attribute(at: _absoluto(path)) }

    /// o atributo pelo nome (o objeto vale mesmo se o atributo ainda não existe, como o UsdPrim::GetAttribute)
    public func attribute(named name: USDToken) -> USDPrim.Attribute {
        guard let d = _d, isValid else { return USDPrim.Attribute() }
        let p = _p.appending(property: name)
        if _usd({ d.tipoPropriedade(p) == .relationship }) { return USDPrim.Attribute(_palco: nil, p) }
        return USDPrim.Attribute(_palco: d, p)
    }

    public func hasAttribute(named name: USDToken) -> Bool {
        guard let d = _d else { return false }
        let p = _p.appending(property: name)
        return _usd { d.tipoPropriedade(p) == .attribute && d.existePropriedade(p) }
    }

    internal func _propriedades(_ tipo: USDLayer.SpecType?) -> [USDToken] {
        guard let d = _d, isValid else { return [] }
        return _usd {
            d.nomesPropriedades(_p).filter { n in tipo == nil || d.tipoPropriedade(_p.appending(property: n)) == tipo }
        }
    }

    public var attributes: [USDPrim.Attribute] {
        _propriedades(.attribute).map { USDPrim.Attribute(_palco: _d, _p.appending(property: $0)) }
    }
    public var authoredAttributes: [USDPrim.Attribute] { attributes }

    /// cria (ou devolve) o atributo no alvo de edição com o tipo, custom e a variabilidade pedidos
    @discardableResult
    public func makeAttribute(named name: USDToken, as type: USDPrim.Attribute.ValueType, custom: Bool = true, variability: USDPrim.Property.Variability = .varying) -> USDPrim.Attribute {
        _criarPropriedade(name, .attribute, type._n, custom, variability)
            ? USDPrim.Attribute(_palco: _d, _p.appending(property: name)) : USDPrim.Attribute(_palco: nil, _p.appending(property: name))
    }

    internal func _criarPropriedade(_ name: USDToken, _ tipo: USDLayer.SpecType, _ nomeTipo: String?, _ custom: Bool,
                                    _ variabilidade: USDPrim.Property.Variability) -> Bool {
        guard let d = _d, isValid, _p != .absoluteRoot, USDToken.isValidIdentifier(name.string, namespaced: true) else { return false }
        if tipo == .attribute, (nomeTipo ?? "").isEmpty { return false }
        let p = _p.appending(property: name)
        return _usd {
            if let t = d.tipoPropriedade(p), t != tipo { return false }
            guard let (c, q) = d.specPrimAlvo(_p, criar: true) else { return false }
            let pq = q.appending(property: name)
            if c.specs[pq] == nil {
                guard c.criar(pq, tipo) else { return false }
            }
            if let n = nomeTipo, tipo == .attribute { c.specs[pq]!.definir(_USDCampo.typeName, USDValue(USDToken(n))) }
            c.specs[pq]!.definir(_USDCampo.custom, custom ? USDValue(true) : nil)
            c.specs[pq]!.definir(_USDCampo.variability, variabilidade == .uniform ? variabilidade._set() : nil)
            c.mudou(pq)
            return true
        }
    }

    internal static func _nomeEsquema(_ id: USDToken, _ instancia: USDToken?) throws -> USDToken {
        let n = id.string
        guard n.hasSuffix("API"), USDToken.isValidIdentifier(n) else {
            throw _USDErro("\(n) não é um esquema de API (o nome de um esquema de API termina em API)")
        }
        guard let i = instancia else { return id }
        guard !i.isEmpty, USDToken.isValidIdentifier(i.string, namespaced: true) else {
            throw _USDErro("nome de instância inválido para \(n): \(i.string)")
        }
        return USDToken(n + ":" + i.string)
    }

    /// acrescenta o esquema de API ao apiSchemas do alvo (no fim da lista prepend, como o UsdPrim::AddAppliedSchema)
    public func applyAPISchema(_ schemaIdentifier: USDToken) throws {
        let n = try USDPrim._nomeEsquema(schemaIdentifier, nil)
        try _editarEsquemas { l in if !l.tem(n) || l.deleted.contains(n) { l.adicionar(n, .backOfPrependList) } }
    }
    public func applyAPISchema(_ schemaIdentifier: USDToken, instanceName: USDToken) throws {
        let n = try USDPrim._nomeEsquema(schemaIdentifier, instanceName)
        try _editarEsquemas { l in if !l.tem(n) || l.deleted.contains(n) { l.adicionar(n, .backOfPrependList) } }
    }
    public func removeAPISchema(_ schemaIdentifier: USDToken) throws {
        let n = try USDPrim._nomeEsquema(schemaIdentifier, nil)
        try _editarEsquemas { $0.remover(n) }
    }
    public func removeAPISchema(_ schemaIdentifier: USDToken, instanceName: USDToken) throws {
        let n = try USDPrim._nomeEsquema(schemaIdentifier, instanceName)
        try _editarEsquemas { $0.remover(n) }
    }

    internal func _editarEsquemas(_ f: (inout _USDListaOp<USDToken>) -> Void) throws {
        guard let d = _d, isValid, _p != .absoluteRoot else { throw _USDErro("prim inválida") }
        try _usd { try d.editarLista(_p, _USDCampo.apiSchemas, USDToken.self) { f(&$0) } }
    }

    /// o tipo da prim é o esquema pedido ou deriva dele (pela hierarquia dos esquemas tipados conhecidos)
    public func isSchema(_ schemaIdentifier: USDToken) -> Bool {
        var t: String? = _tipo.string
        let alvo = schemaIdentifier.string
        guard !(t ?? "").isEmpty else { return false }
        var passos = 0
        while let x = t, passos < 32 {
            if x == alvo { return true }
            t = _usdPaisDeEsquema[x]
            passos += 1
        }
        return false
    }

    public func hasAPISchema(_ schemaIdentifier: USDToken) -> Bool {
        guard let d = _d, isValid else { return false }
        let n = schemaIdentifier.string
        return _usd {
            d.listaComposta(_p, _USDCampo.apiSchemas, USDToken.self).contains { $0.string == n || $0.string.hasPrefix(n + ":") }
        }
    }
}

extension USDPrim : @unchecked Sendable {
}

extension USDPrim : Equatable, Hashable {
    public static func == (lhs: USDPrim, rhs: USDPrim) -> Bool { lhs._d === rhs._d && lhs._p == rhs._p }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_d.map { ObjectIdentifier($0) })
        hasher.combine(_p)
    }
}

extension USDPrim : CustomStringConvertible {
    public var description: String { isValid ? "USDPrim(<\(_p)>)" : "USDPrim(inválida <\(_p)>)" }
}

extension USDPrim : USDStage.Object.MetadataCollection {
    public var _object: USDStage.Object { USDStage.Object(_palco: _d, _p) }
}

extension USDStage.Object {
    public init(_ prim: USDPrim) { self.init(_palco: prim._d, prim._p) }
}

extension USDPrim {
    internal var _mosSpecs: [USDLayer.Spec] {
        guard let d = _d else { return [] }
        return _usd { d.opinioes(_p).map { USDLayer.Spec(_camada: $0.c, $0.p) } }
    }
}

// ---------------------------------------------------------------- Int e UInt (qualquer largura no atributo)

extension USDPrim {
    internal func _inteiro(_ n: USDToken) -> Int64? {
        guard let v = attribute(named: n)._mosValor(at: .default) else { return nil }
        switch v._mosCaixa {
        case let x as Int64: return x
        case let x as Int32: return Int64(x)
        case let x as UInt32: return Int64(x)
        case let x as UInt8: return Int64(x)
        case let x as UInt64: return Int64(truncatingIfNeeded: x)
        default: return nil
        }
    }

    internal func _inteiros(_ n: USDToken) -> [Int64]? {
        guard let v = attribute(named: n)._mosValor(at: .default) else { return nil }
        switch v._mosCaixa {
        case let x as USDArray<Int64>: return x._mosElementos
        case let x as USDArray<Int32>: return x._mosElementos.map { Int64($0) }
        case let x as USDArray<UInt32>: return x._mosElementos.map { Int64($0) }
        case let x as USDArray<UInt8>: return x._mosElementos.map { Int64($0) }
        case let x as USDArray<UInt64>: return x._mosElementos.map { Int64(truncatingIfNeeded: $0) }
        default: return nil
        }
    }

    /// grava no tipo que o atributo já tem (int, uint, int64, uint64, uchar); um atributo novo é int64/uint64
    internal func _gravarInteiros(_ n: USDToken, _ x: [Int64], array: Bool, semSinal: Bool) {
        let a: USDPrim.Attribute
        if hasAttribute(named: n) { a = attribute(named: n) }
        else {
            let base: USDPrim.Attribute.ValueType = semSinal ? .uint64 : .int64
            a = makeAttribute(named: n, as: array ? base.array : base)
        }
        let t = a.typeName.scalar._n
        func um(_ v: Int64) -> Any {
            switch t {
            case "int": return Int32(truncatingIfNeeded: v)
            case "uint": return UInt32(truncatingIfNeeded: v)
            case "uchar": return UInt8(truncatingIfNeeded: v)
            case "uint64": return UInt64(truncatingIfNeeded: v)
            default: return v
            }
        }
        let valor: USDValue
        if array {
            switch t {
            case "int": valor = USDValue(_mosCaixa: USDArray(_mosElementos: x.map { Int32(truncatingIfNeeded: $0) }))
            case "uint": valor = USDValue(_mosCaixa: USDArray(_mosElementos: x.map { UInt32(truncatingIfNeeded: $0) }))
            case "uchar": valor = USDValue(_mosCaixa: USDArray(_mosElementos: x.map { UInt8(truncatingIfNeeded: $0) }))
            case "uint64": valor = USDValue(_mosCaixa: USDArray(_mosElementos: x.map { UInt64(truncatingIfNeeded: $0) }))
            default: valor = USDValue(_mosCaixa: USDArray(_mosElementos: x))
            }
        } else {
            valor = USDValue(_mosCaixa: um(x.first ?? 0))
        }
        _ = a._mosDefinir(valor, at: .default)
    }

    public subscript(attributeName: USDToken, as type: Int.Type) -> Int? {
        get { _inteiro(attributeName).map { Int(truncatingIfNeeded: $0) } }
        nonmutating set {
            guard let v = newValue else { attribute(named: attributeName).clear(); return }
            _gravarInteiros(attributeName, [Int64(v)], array: false, semSinal: false)
        }
    }
    public subscript(attributeName: USDToken, as type: UInt.Type) -> UInt? {
        get { _inteiro(attributeName).map { UInt(truncatingIfNeeded: $0) } }
        nonmutating set {
            guard let v = newValue else { attribute(named: attributeName).clear(); return }
            _gravarInteiros(attributeName, [Int64(truncatingIfNeeded: v)], array: false, semSinal: true)
        }
    }
    public subscript(attributeName: USDToken, as type: USDArray<Int>.Type) -> USDArray<Int>? {
        get { _inteiros(attributeName).map { USDArray(_mosElementos: $0.map { Int(truncatingIfNeeded: $0) }) } }
        nonmutating set {
            guard let v = newValue else { attribute(named: attributeName).clear(); return }
            _gravarInteiros(attributeName, v._mosElementos.map { Int64($0) }, array: true, semSinal: false)
        }
    }
    public subscript(attributeName: USDToken, as type: USDArray<UInt>.Type) -> USDArray<UInt>? {
        get { _inteiros(attributeName).map { USDArray(_mosElementos: $0.map { UInt(truncatingIfNeeded: $0) }) } }
        nonmutating set {
            guard let v = newValue else { attribute(named: attributeName).clear(); return }
            _gravarInteiros(attributeName, v._mosElementos.map { Int64(truncatingIfNeeded: $0) }, array: true, semSinal: true)
        }
    }
}

extension USDStage.Object.MetadataCollection {
    internal func _inteiroMeta(_ key: USDToken, _ kp: USDToken?) -> Int64? {
        switch _object._mosMetadado(key, keyPath: kp)?._mosCaixa {
        case let x as Int64: return x
        case let x as Int32: return Int64(x)
        case let x as UInt32: return Int64(x)
        case let x as UInt8: return Int64(x)
        case let x as UInt64: return Int64(truncatingIfNeeded: x)
        default: return nil
        }
    }
    internal func _gravarMeta(_ key: USDToken, _ kp: USDToken?, _ v: USDValue) throws {
        guard _object._mosDefinirMetadado(key, keyPath: kp, v) else {
            throw _USDErro("não deu para escrever o metadado \(key.string) em \(_object._p)")
        }
    }
}

extension USDStage.Object.MetadataCollection {
    public func metadata(_ key: USDToken) -> Int? { _inteiroMeta(key, nil).map { Int(truncatingIfNeeded: $0) } }
    public func setMetadata(_ key: USDToken, value: Int) throws { try _gravarMeta(key, nil, USDValue(_mosCaixa: Int64(value))) }
    public func metadata(_ key: USDToken, keyPath: USDToken) -> Int? { _inteiroMeta(key, keyPath).map { Int(truncatingIfNeeded: $0) } }
    public func setMetadata(_ key: USDToken, keyPath: USDToken, value: Int) throws { try _gravarMeta(key, keyPath, USDValue(_mosCaixa: Int64(value))) }
}

extension USDStage.Object.MetadataCollection {
    public func metadata(_ key: USDToken) -> UInt? { _inteiroMeta(key, nil).map { UInt(truncatingIfNeeded: $0) } }
    public func setMetadata(_ key: USDToken, value: UInt) throws { try _gravarMeta(key, nil, USDValue(_mosCaixa: UInt64(value))) }
    public func metadata(_ key: USDToken, keyPath: USDToken) -> UInt? { _inteiroMeta(key, keyPath).map { UInt(truncatingIfNeeded: $0) } }
    public func setMetadata(_ key: USDToken, keyPath: USDToken, value: UInt) throws { try _gravarMeta(key, keyPath, USDValue(_mosCaixa: UInt64(value))) }
}

// ---------------------------------------------------------------- USDStage.Object

extension USDStage.Object {
    public var name: USDToken { _p.name }
    public var isValid: Bool { _existe }
    public var stage: USDStage { _d.map { USDStage(_dados: $0) } ?? USDStage() }
    public var path: USDLayer.Path { _p }
    public var primPath: USDLayer.Path { _p.primPath }
    public var prim: USDPrim {
        guard let d = _d else { return USDPrim() }
        let pp = _p.primPath
        return _usd { d.existe(pp) } ? USDPrim(_palco: d, pp) : USDPrim(_palco: nil, pp)
    }
}

extension USDStage.Object : @unchecked Sendable {
}

extension USDStage.Object : Equatable, Hashable {
    public static func == (lhs: USDStage.Object, rhs: USDStage.Object) -> Bool { lhs._d === rhs._d && lhs._p == rhs._p }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_d.map { ObjectIdentifier($0) })
        hasher.combine(_p)
    }
}

extension USDStage.Object : CustomStringConvertible {
    public var description: String { "USDStage.Object(<\(_p)>)" }
}

extension USDStage.Object.MetadataCollection {
    public func metadata<T>(_ key: USDToken) -> T? where T : USDStage.Object.MetadataValue {
        T._get(object: _object, key: key)
    }
    public func setMetadata<T>(_ key: USDToken, value: T) throws where T : USDStage.Object.MetadataValue {
        guard T._set(object: _object, key: key, value: value) else {
            throw _USDErro("não deu para escrever o metadado \(key.string) em \(_object._p)")
        }
    }
    public func clearMetadata(_ key: USDToken) throws {
        guard _usd({ _object._limparMetadado(key, nil) }) else { throw _USDErro("objeto inválido: \(_object._p)") }
    }
    public func hasMetadata(_ key: USDToken) -> Bool { _object._mosMetadado(key, keyPath: nil) != nil }
    public func hasAuthoredMetadata(_ key: USDToken) -> Bool {
        if key == _USDCampo.specifier {
            guard let d = _object._d else { return false }
            return _usd { d.temCampo(_object._p, key) }
        }
        return hasMetadata(key)
    }
    public func metadata<T>(_ key: USDToken, keyPath: USDToken) -> T? where T : USDStage.Object.MetadataValue {
        T._get(object: _object, key: key, keyPath: keyPath)
    }
    public func setMetadata<T>(_ key: USDToken, keyPath: USDToken, value: T) throws where T : USDStage.Object.MetadataValue {
        guard T._set(object: _object, key: key, keyPath: keyPath, value: value) else {
            throw _USDErro("não deu para escrever o metadado \(key.string):\(keyPath.string) em \(_object._p)")
        }
    }
    public func clearMetadata(_ key: USDToken, keyPath: USDToken) throws {
        guard _usd({ _object._limparMetadado(key, keyPath) }) else { throw _USDErro("objeto inválido: \(_object._p)") }
    }
    public func hasMetadata(_ key: USDToken, keyPath: USDToken) -> Bool { _object._mosMetadado(key, keyPath: keyPath) != nil }
    public func hasAuthoredMetadata(_ key: USDToken, keyPath: USDToken) -> Bool { hasMetadata(key, keyPath: keyPath) }

    public var allMetadata: Dictionary<USDToken, USDValue> {
        var r: [USDToken: USDValue] = [:]
        _usd {
            for k in _object._chavesMetadados { if let v = _object._metadadoResolvido(k, nil) { r[k] = v } }
        }
        return r
    }
    public var allAuthoredMetadata: Dictionary<USDToken, USDValue> {
        var r = allMetadata
        if let d = _object._d, !_usd({ d.temCampo(_object._p, _USDCampo.specifier) }) { r.removeValue(forKey: _USDCampo.specifier) }
        return r
    }

    public var isHidden: Bool {
        get { _object._mosMetadado(_USDCampo.hidden, keyPath: nil)?.value(as: Bool.self) ?? false }
        nonmutating set { _ = _object._mosDefinirMetadado(_USDCampo.hidden, keyPath: nil, USDValue(newValue)) }
    }
    public func clearHidden() { _ = _usd { _object._limparMetadado(_USDCampo.hidden, nil) } }
    public var hasAuthoredHidden: Bool { _object._mosMetadado(_USDCampo.hidden, keyPath: nil) != nil }

    internal func _dic(_ k: USDToken) -> [String: USDValue] { _USDDicionario.de(_object._mosMetadado(k, keyPath: nil))?.itens ?? [:] }
    internal func _definirDic(_ k: USDToken, _ v: [String: USDValue]) {
        if v.isEmpty { _ = _usd { _object._limparMetadado(k, nil) } }
        else { _ = _object._mosDefinirMetadado(k, keyPath: nil, _USDDicionario(v).valor) }
    }

    public var customData: Dictionary<String, USDValue> {
        get { _dic(_USDCampo.customData) }
        nonmutating set { _definirDic(_USDCampo.customData, newValue) }
    }
    public func customDataByKey(_ keyPath: USDToken) -> USDValue? { _object._mosMetadado(_USDCampo.customData, keyPath: keyPath) }
    public func setCustomDataByKey(_ keyPath: USDToken, value: USDValue) {
        _ = _object._mosDefinirMetadado(_USDCampo.customData, keyPath: keyPath, value)
    }
    public func clearCustomData() { _ = _usd { _object._limparMetadado(_USDCampo.customData, nil) } }
    public func clearCustomDataByKey(_ keyPath: USDToken) { _ = _usd { _object._limparMetadado(_USDCampo.customData, keyPath) } }
    public var hasCustomData: Bool { !customData.isEmpty }
    public func hasCustomDataByKey(_ keyPath: USDToken) -> Bool { customDataByKey(keyPath) != nil }
    public var hasAuthoredCustomData: Bool { hasCustomData }
    public func hasAuthoredCustomDataByKey(_ keyPath: USDToken) -> Bool { hasCustomDataByKey(keyPath) }

    public var assetInfo: Dictionary<String, USDValue> {
        get { _dic(_USDCampo.assetInfo) }
        nonmutating set { _definirDic(_USDCampo.assetInfo, newValue) }
    }
    public func assetInfoByKey(_ keyPath: USDToken) -> USDValue? { _object._mosMetadado(_USDCampo.assetInfo, keyPath: keyPath) }
    public func setAssetInfoByKey(_ keyPath: USDToken, value: USDValue) {
        _ = _object._mosDefinirMetadado(_USDCampo.assetInfo, keyPath: keyPath, value)
    }
    public func clearAssetInfo() { _ = _usd { _object._limparMetadado(_USDCampo.assetInfo, nil) } }
    public func clearAssetInfoByKey(_ keyPath: USDToken) { _ = _usd { _object._limparMetadado(_USDCampo.assetInfo, keyPath) } }
    public var hasAssetInfo: Bool { !assetInfo.isEmpty }
    public func hasAssetInfoByKey(_ keyPath: USDToken) -> Bool { assetInfoByKey(keyPath) != nil }
    public var hasAuthoredAssetInfo: Bool { hasAssetInfo }
    public func hasAuthoredAssetInfoByKey(_ keyPath: USDToken) -> Bool { hasAssetInfoByKey(keyPath) }

    public var documentation: String {
        get { _object._mosMetadado(_USDCampo.documentation, keyPath: nil)?.value(as: String.self) ?? "" }
        nonmutating set { _ = _object._mosDefinirMetadado(_USDCampo.documentation, keyPath: nil, USDValue(newValue)) }
    }
    public func clearDocumentation() { _ = _usd { _object._limparMetadado(_USDCampo.documentation, nil) } }
    public var hasAuthoredDocumentation: Bool { _object._mosMetadado(_USDCampo.documentation, keyPath: nil) != nil }

    public var displayName: String {
        get { _object._mosMetadado(_USDCampo.displayName, keyPath: nil)?.value(as: String.self) ?? "" }
        nonmutating set { _ = _object._mosDefinirMetadado(_USDCampo.displayName, keyPath: nil, USDValue(newValue)) }
    }
    public func clearDisplayName() { _ = _usd { _object._limparMetadado(_USDCampo.displayName, nil) } }
    public var hasAuthoredDisplayName: Bool { _object._mosMetadado(_USDCampo.displayName, keyPath: nil) != nil }
}

extension USDStage.Object : USDStage.Object.MetadataCollection {
    public var _object: USDStage.Object { self }
}

// ---------------------------------------------------------------- Predicate

extension USDPrim {
    internal var _ativa: Bool {
        guard let d = _d else { return false }
        return _usd { d.ativa(_p, d.indice(_p)) }
    }
    internal var _carregada: Bool {
        guard let d = _d else { return false }
        return _usd {
            var p: USDLayer.Path? = _p
            while let x = p, x != .absoluteRoot {
                if d.temCampo(x, _USDCampo.payload) && (d.carga == .none || d.descarregados.contains(x)) { return false }
                p = x.parent
            }
            return true
        }
    }
    internal var _definida: Bool {
        var p: USDPrim? = self
        while let x = p, x._p != .absoluteRoot {
            if x.specifier == .over { return false }
            p = x.parent
        }
        return true
    }
    internal var _abstrata: Bool {
        var p: USDPrim? = self
        while let x = p, x._p != .absoluteRoot {
            if x.specifier == .class { return true }
            p = x.parent
        }
        return false
    }
    internal var _kind: String { _object._mosMetadado(_USDCampo.kind, keyPath: nil)?.value(as: USDToken.self)?.string ?? "" }
    internal var _ehGrupo: Bool {
        guard _p != .absoluteRoot else { return true }
        let k = _kind
        guard k == "group" || k == "assembly" else { return false }
        return parent?._ehGrupo ?? true
    }
    internal var _ehModelo: Bool {
        guard _p != .absoluteRoot else { return false }
        let k = _kind
        guard k == "model" || k == "group" || k == "assembly" || k == "component" else { return false }
        return parent?._ehGrupo ?? true
    }
    internal var _ehInstancia: Bool {
        guard let d = _d, _object._mosMetadado(_USDCampo.instanceable, keyPath: nil)?.value(as: Bool.self) == true else { return false }
        return _usd {
            d.temCampo(_p, _USDCampo.references) || d.temCampo(_p, _USDCampo.payload)
                || d.temCampo(_p, _USDCampo.inheritPaths) || d.temCampo(_p, _USDCampo.specializes)
        }
    }

    public struct Predicate : ExpressibleByArrayLiteral, Sendable {
        internal let _f: @Sendable (USDPrim) -> Bool
        internal let _d: String
        internal init(_ d: String, _ f: @escaping @Sendable (USDPrim) -> Bool) { _d = d; _f = f }

        /// a conjunção dos predicados (a lista vazia aceita tudo)
        public init(arrayLiteral elements: USDPrim.Predicate...) {
            let e = elements
            _d = e.isEmpty ? "all" : e.map(\._d).joined(separator: " && ")
            _f = { p in e.allSatisfy { $0._f(p) } }
        }
        public static var all: USDPrim.Predicate { .init("all") { _ in true } }
        public static var none: USDPrim.Predicate { .init("none") { _ in false } }
        prefix public static func ! (other: USDPrim.Predicate) -> USDPrim.Predicate { .init("!" + other._d) { !other._f($0) } }
        public static var isActive: USDPrim.Predicate { .init("isActive") { $0._ativa } }
        public static var isLoaded: USDPrim.Predicate { .init("isLoaded") { $0._carregada } }
        public static var isModel: USDPrim.Predicate { .init("isModel") { $0._ehModelo } }
        public static var isGroup: USDPrim.Predicate { .init("isGroup") { $0._ehGrupo && $0._p != .absoluteRoot } }
        public static var isComponent: USDPrim.Predicate { .init("isComponent") { $0._kind == "component" && $0._ehModelo } }
        public static var isAbstract: USDPrim.Predicate { .init("isAbstract") { $0._abstrata } }
        public static var isDefined: USDPrim.Predicate { .init("isDefined") { $0._definida } }
        public static var hasDefSpecifier: USDPrim.Predicate { .init("hasDefSpecifier") { $0.specifier == .def } }
        public static var isInstance: USDPrim.Predicate { .init("isInstance") { $0._ehInstancia } }
        public typealias ArrayLiteralElement = USDPrim.Predicate

        /// UsdPrimDefaultPredicate: ativa, definida, carregada e não abstrata
        internal static var `default`: USDPrim.Predicate { [.isActive, .isDefined, .isLoaded, !.isAbstract] }
    }
}

extension USDPrim.Predicate : CustomStringConvertible {
    public var description: String { _d }
}

// ---------------------------------------------------------------- Attribute

extension USDPrim.Attribute {
    public init?(_ object: USDStage.Object) {
        guard let d = object._d, object._p.kind == .property,
              _usd({ d.tipoPropriedade(object._p) == .attribute && d.existePropriedade(object._p) }) else { return nil }
        self.init(_palco: d, object._p)
    }
    public init?(_ object: USDPrim.Property) { self.init(USDStage.Object(_palco: object._d, object._p)) }

    public var name: USDToken { _p.name }
    public var isValid: Bool {
        guard let d = _d else { return false }
        return _usd { d.tipoPropriedade(_p) == .attribute && d.existePropriedade(_p) }
    }
    public var stage: USDStage { _d.map { USDStage(_dados: $0) } ?? USDStage() }
    public var path: USDLayer.Path { _p }
    public var primPath: USDLayer.Path { _p.primPath }
    public var prim: USDPrim {
        guard let d = _d, let pai = _p.parent else { return USDPrim() }
        return USDPrim(_palco: d, pai)
    }
    public var variability: USDPrim.Property.Variability {
        guard let d = _d else { return .varying }
        return _usd { d.campo(_p, _USDCampo.variability)?.value(as: USDPrim.Property.Variability.self) } ?? .varying
    }
    public var typeName: USDPrim.Attribute.ValueType {
        guard let d = _d else { return .invalid }
        let n = _usd { d.campo(_p, _USDCampo.typeName)?.value(as: USDToken.self) } ?? USDToken()
        return USDPrim.Attribute.ValueType.type(named: n)
    }
    public var roleName: USDToken { typeName.role }

    public func value<T>(at time: USDStage.TimeCode = .default) -> T? where T : USDPrim.Attribute.Value {
        T._get(attribute: self, time: time)
    }
    @discardableResult
    public func setValue<T>(_ value: T, at time: USDStage.TimeCode = .default) -> Bool where T : USDPrim.Attribute.Value {
        value._set(attribute: self, time: time)
    }
    /// apaga o default e as amostras do atributo no alvo de edição
    @discardableResult
    public func clear() -> Bool {
        guard let d = _d, isValid else { return false }
        return _usd {
            guard let (c, q) = d.specPropriedadeAlvo(_p, criar: false) else { return true }
            c.specs[q]!.definir(_USDCampo.defaultValue, nil)
            c.specs[q]!.amostras.removeAll()
            c.mudou(q)
            return true
        }
    }
    public var connections: [USDLayer.Path] {
        get {
            guard let d = _d, isValid else { return [] }
            return _usd { d.listaComposta(_p, _USDCampo.connectionPaths, USDLayer.Path.self) }
        }
        nonmutating set {
            guard let d = _d, isValid else { return }
            let base = _p.primPath
            let alvos = newValue.map { $0.isAbsolute ? $0 : $0.absolute(at: base) }
            _usd {
                guard let (c, q) = d.specPropriedadeAlvo(_p, criar: true) else { return }
                c.specs[q]!.definir(_USDCampo.connectionPaths, _usdValorListaOp(_USDListaOp.explicita(alvos)))
                c.mudou(q)
            }
        }
    }
}

extension USDPrim.Attribute {
    /// tempos das amostras da opinião mais forte que tem amostras, no tempo do palco
    public var timeSamples: [USDStage.TimeCode] {
        guard let d = _d, isValid else { return [] }
        return _usd {
            for op in d.opinioes(_p) {
                guard let s = op.s, s.tipo == .attribute else { continue }
                if !s.amostras.isEmpty { return s.amostras.keys.map { op.o.aplicar($0) }.sorted().map { USDStage.TimeCode($0) } }
                if s.campos[_USDCampo.defaultValue] != nil { return [] }
            }
            return []
        }
    }
}

extension USDPrim.Attribute.ValueType {
    /// nome Sdf → (papel, dimensões)
    internal static let _tabela: [String: (String, USDPrim.Attribute.ValueType.TupleDimensions)] = {
        var t: [String: (String, USDPrim.Attribute.ValueType.TupleDimensions)] = [:]
        for n in ["bool", "int", "uint", "int64", "uint64", "uchar", "half", "float", "double", "timecode", "string",
                  "token", "asset", "pathExpression", "opaque"] { t[n] = ("", .scalar) }
        t["group"] = ("Group", .scalar)
        for (n, d) in [("matrix2d", 2), ("matrix3d", 3), ("matrix4d", 4)] { t[n] = ("Matrix", .matrix(rows: d, columns: d)) }
        t["frame4d"] = ("Frame", .matrix(rows: 4, columns: 4))
        for q in ["quath", "quatf", "quatd"] { t[q] = ("", .vector(4)) }
        for b in ["int", "half", "float", "double"] { for k in 2...4 { t["\(b)\(k)"] = ("", .vector(k)) } }
        for p in ["h", "f", "d"] {
            t["point3" + p] = ("Point", .vector(3)); t["vector3" + p] = ("Vector", .vector(3)); t["normal3" + p] = ("Normal", .vector(3))
            t["color3" + p] = ("Color", .vector(3)); t["color4" + p] = ("Color", .vector(4))
            t["texCoord2" + p] = ("TextureCoordinate", .vector(2)); t["texCoord3" + p] = ("TextureCoordinate", .vector(3))
        }
        return t
    }()

    public var array: USDPrim.Attribute.ValueType {
        if _n.isEmpty { return .invalid }
        return _n.hasSuffix("[]") ? self : USDPrim.Attribute.ValueType(_nome: _n + "[]")
    }
    public var scalar: USDPrim.Attribute.ValueType {
        _n.hasSuffix("[]") ? USDPrim.Attribute.ValueType(_nome: String(_n.dropLast(2))) : self
    }
    public var role: USDToken { USDToken(USDPrim.Attribute.ValueType._tabela[scalar._n]?.0 ?? "") }

    public static func type(named name: USDToken) -> USDPrim.Attribute.ValueType {
        let n = name.string
        let base = n.hasSuffix("[]") ? String(n.dropLast(2)) : n
        guard _tabela[base] != nil else { return .invalid }
        return USDPrim.Attribute.ValueType(_nome: n)
    }

    public static var invalid: USDPrim.Attribute.ValueType { .init(_nome: "") }
    public static var bool: USDPrim.Attribute.ValueType { .init(_nome: "bool") }
    public static var int32: USDPrim.Attribute.ValueType { .init(_nome: "int") }
    public static var uint32: USDPrim.Attribute.ValueType { .init(_nome: "uint") }
    public static var int64: USDPrim.Attribute.ValueType { .init(_nome: "int64") }
    public static var uint64: USDPrim.Attribute.ValueType { .init(_nome: "uint64") }
    public static var uchar: USDPrim.Attribute.ValueType { .init(_nome: "uchar") }
    public static var half: USDPrim.Attribute.ValueType { .init(_nome: "half") }
    public static var float: USDPrim.Attribute.ValueType { .init(_nome: "float") }
    public static var double: USDPrim.Attribute.ValueType { .init(_nome: "double") }
    public static var timeCode: USDPrim.Attribute.ValueType { .init(_nome: "timecode") }
    public static var string: USDPrim.Attribute.ValueType { .init(_nome: "string") }
    public static var token: USDPrim.Attribute.ValueType { .init(_nome: "token") }
    public static var asset: USDPrim.Attribute.ValueType { .init(_nome: "asset") }
    public static var pathExpression: USDPrim.Attribute.ValueType { .init(_nome: "pathExpression") }
    public static var group: USDPrim.Attribute.ValueType { .init(_nome: "group") }
    public static var opaque: USDPrim.Attribute.ValueType { .init(_nome: "opaque") }
    public static var matrix2d: USDPrim.Attribute.ValueType { .init(_nome: "matrix2d") }
    public static var matrix3d: USDPrim.Attribute.ValueType { .init(_nome: "matrix3d") }
    public static var matrix4d: USDPrim.Attribute.ValueType { .init(_nome: "matrix4d") }
    public static var quath: USDPrim.Attribute.ValueType { .init(_nome: "quath") }
    public static var quatf: USDPrim.Attribute.ValueType { .init(_nome: "quatf") }
    public static var quatd: USDPrim.Attribute.ValueType { .init(_nome: "quatd") }
    public static var int2: USDPrim.Attribute.ValueType { .init(_nome: "int2") }
    public static var int3: USDPrim.Attribute.ValueType { .init(_nome: "int3") }
    public static var int4: USDPrim.Attribute.ValueType { .init(_nome: "int4") }
    public static var half2: USDPrim.Attribute.ValueType { .init(_nome: "half2") }
    public static var half3: USDPrim.Attribute.ValueType { .init(_nome: "half3") }
    public static var half4: USDPrim.Attribute.ValueType { .init(_nome: "half4") }
    public static var float2: USDPrim.Attribute.ValueType { .init(_nome: "float2") }
    public static var float3: USDPrim.Attribute.ValueType { .init(_nome: "float3") }
    public static var float4: USDPrim.Attribute.ValueType { .init(_nome: "float4") }
    public static var double2: USDPrim.Attribute.ValueType { .init(_nome: "double2") }
    public static var double3: USDPrim.Attribute.ValueType { .init(_nome: "double3") }
    public static var double4: USDPrim.Attribute.ValueType { .init(_nome: "double4") }
    public static var point3h: USDPrim.Attribute.ValueType { .init(_nome: "point3h") }
    public static var point3f: USDPrim.Attribute.ValueType { .init(_nome: "point3f") }
    public static var point3d: USDPrim.Attribute.ValueType { .init(_nome: "point3d") }
    public static var vector3h: USDPrim.Attribute.ValueType { .init(_nome: "vector3h") }
    public static var vector3f: USDPrim.Attribute.ValueType { .init(_nome: "vector3f") }
    public static var vector3d: USDPrim.Attribute.ValueType { .init(_nome: "vector3d") }
    public static var normal3h: USDPrim.Attribute.ValueType { .init(_nome: "normal3h") }
    public static var normal3f: USDPrim.Attribute.ValueType { .init(_nome: "normal3f") }
    public static var normal3d: USDPrim.Attribute.ValueType { .init(_nome: "normal3d") }
    public static var color3h: USDPrim.Attribute.ValueType { .init(_nome: "color3h") }
    public static var color3f: USDPrim.Attribute.ValueType { .init(_nome: "color3f") }
    public static var color3d: USDPrim.Attribute.ValueType { .init(_nome: "color3d") }
    public static var color4h: USDPrim.Attribute.ValueType { .init(_nome: "color4h") }
    public static var color4f: USDPrim.Attribute.ValueType { .init(_nome: "color4f") }
    public static var color4d: USDPrim.Attribute.ValueType { .init(_nome: "color4d") }
    public static var frame4d: USDPrim.Attribute.ValueType { .init(_nome: "frame4d") }
    public static var textureCoordinate2h: USDPrim.Attribute.ValueType { .init(_nome: "texCoord2h") }
    public static var textureCoordinate2f: USDPrim.Attribute.ValueType { .init(_nome: "texCoord2f") }
    public static var textureCoordinate2d: USDPrim.Attribute.ValueType { .init(_nome: "texCoord2d") }
    public static var textureCoordinate3h: USDPrim.Attribute.ValueType { .init(_nome: "texCoord3h") }
    public static var textureCoordinate3f: USDPrim.Attribute.ValueType { .init(_nome: "texCoord3f") }
    public static var textureCoordinate3d: USDPrim.Attribute.ValueType { .init(_nome: "texCoord3d") }
}

extension USDPrim.Attribute.ValueType : @unchecked Sendable {
}

extension USDPrim.Attribute.ValueType : Equatable {
    public static func == (lhs: USDPrim.Attribute.ValueType, rhs: USDPrim.Attribute.ValueType) -> Bool { lhs._n == rhs._n }
}

extension USDPrim.Attribute.ValueType : Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
}

extension USDPrim.Attribute.ValueType : CustomStringConvertible {
    public var description: String { _n }
}

extension USDPrim.Attribute : @unchecked Sendable {
}

extension USDPrim.Attribute : Equatable, Hashable {
    public static func == (lhs: USDPrim.Attribute, rhs: USDPrim.Attribute) -> Bool { lhs._d === rhs._d && lhs._p == rhs._p }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_d.map { ObjectIdentifier($0) })
        hasher.combine(_p)
    }
}

extension USDPrim.Attribute : CustomStringConvertible {
    public var description: String { "USDPrim.Attribute(<\(_p)>)" }
}

extension USDPrim.Attribute : USDStage.Object.MetadataCollection {
    public var _object: USDStage.Object { USDStage.Object(_palco: _d, _p) }
}

extension USDStage.Object {
    public init(_ attribute: USDPrim.Attribute) { self.init(_palco: attribute._d, attribute._p) }
}

extension USDPrim.Attribute.ValueType {
    public enum TupleDimensions : Equatable, Sendable, Hashable {
        case scalar
        case vector(Int)
        case matrix(rows: Int, columns: Int)
        public var componentCount: Int {
            switch self {
            case .scalar: return 1
            case .vector(let n): return n
            case .matrix(let r, let c): return r * c
            }
        }
    }
}

// ---------------------------------------------------------------- coleções de arcos

extension USDPrim {
    public var inherits: USDPrim.InheritCollection { USDPrim.InheritCollection(_prim: self) }
    public var hasAuthoredInherits: Bool { _d.map { d in _usd { d.temCampo(_p, _USDCampo.inheritPaths) } } ?? false }

    public struct InheritCollection {
        internal let _prim: USDPrim
        internal func _editar(_ f: (inout _USDListaOp<USDLayer.Path>) throws -> Void) throws {
            guard let d = _prim._d else { throw _USDErro("prim inválida") }
            try _usd { try d.editarLista(_prim._p, _USDCampo.inheritPaths, USDLayer.Path.self, f) }
        }
        internal func _abs(_ p: USDLayer.Path) -> USDLayer.Path { p.isAbsolute ? p : p.absolute(at: _prim._p) }
        public func add(_ primPath: USDLayer.Path, position: USDPrim.ListPosition = .backOfPrependList) throws {
            let p = _abs(primPath)
            try _editar { $0.adicionar(p, position) }
        }
        public func remove(_ primPath: USDLayer.Path) throws { let p = _abs(primPath); try _editar { $0.remover(p) } }
        public func clear() throws { try _editar { $0.limpar() } }
        public func set(_ primPaths: [USDLayer.Path]) throws {
            let ps = primPaths.map(_abs)
            try _editar { try $0.definir(ps, .explicit) }
        }
        public var inheritedPaths: [USDLayer.Path] {
            guard let d = _prim._d, _prim.isValid else { return [] }
            return _usd { d.listaComposta(_prim._p, _USDCampo.inheritPaths, USDLayer.Path.self) }
        }
        public var prim: USDPrim { _prim }
    }
}

extension USDPrim.InheritCollection : Sendable {
}

extension USDPrim {
    /// não há protótipos: as prims instanceable ficam expandidas no lugar
    public var isPrototype: Bool { false }
    public var prototype: USDPrim { USDPrim() }
}

extension USDPrim {
    public var payloads: USDPrim.PayloadCollection { USDPrim.PayloadCollection(_prim: self) }
    public var hasAuthoredPayloads: Bool { _d.map { d in _usd { d.temCampo(_p, _USDCampo.payload) } } ?? false }

    public struct PayloadCollection {
        internal let _prim: USDPrim
        internal func _editar(_ f: (inout _USDListaOp<USDPrim.Payload>) throws -> Void) throws {
            guard let d = _prim._d else { throw _USDErro("prim inválida") }
            try _usd { try d.editarLista(_prim._p, _USDCampo.payload, USDPrim.Payload.self, f) }
        }
        public func add(_ payload: USDPrim.Payload, position: USDPrim.ListPosition = .backOfPrependList) throws {
            try _editar { $0.adicionar(payload, position) }
        }
        public func add(to primPath: USDLayer.Path?, from assetPath: String, layerOffset: USDLayer.TimeOffset = .init(), position: USDPrim.ListPosition = .backOfPrependList) throws {
            try add(USDPrim.Payload(assetPath: assetPath, primPath: primPath, layerOffset: layerOffset), position: position)
        }
        public func add(to primPath: USDLayer.Path, layerOffset: USDLayer.TimeOffset = .init(), position: USDPrim.ListPosition = .backOfPrependList) throws {
            try add(USDPrim.Payload(primPath: primPath, layerOffset: layerOffset), position: position)
        }
        public func remove(_ payload: USDPrim.Payload) throws { try _editar { $0.remover(payload) } }
        public func clear() throws { try _editar { $0.limpar() } }
        public func set(_ payloads: [USDPrim.Payload]) throws { try _editar { try $0.definir(payloads, .explicit) } }
        public var prim: USDPrim { _prim }
    }
}

extension USDPrim.PayloadCollection : Sendable {
}

extension USDPrim {
    public var references: USDPrim.ReferenceCollection { USDPrim.ReferenceCollection(_prim: self) }
    public var hasAuthoredReferences: Bool { _d.map { d in _usd { d.temCampo(_p, _USDCampo.references) } } ?? false }

    public struct ReferenceCollection {
        internal let _prim: USDPrim
        internal func _editar(_ f: (inout _USDListaOp<USDPrim.Reference>) throws -> Void) throws {
            guard let d = _prim._d else { throw _USDErro("prim inválida") }
            try _usd { try d.editarLista(_prim._p, _USDCampo.references, USDPrim.Reference.self, f) }
        }
        public func add(_ reference: USDPrim.Reference, position: USDPrim.ListPosition = .backOfPrependList) throws {
            try _editar { $0.adicionar(reference, position) }
        }
        public func add(to primPath: USDLayer.Path?, from assetPath: String, layerOffset: USDLayer.TimeOffset = .init(), position: USDPrim.ListPosition = .backOfPrependList) throws {
            try add(USDPrim.Reference(assetPath: assetPath, primPath: primPath, layerOffset: layerOffset), position: position)
        }
        public func add(to primPath: USDLayer.Path, layerOffset: USDLayer.TimeOffset = .init(), position: USDPrim.ListPosition = .backOfPrependList) throws {
            try add(USDPrim.Reference(primPath: primPath, layerOffset: layerOffset), position: position)
        }
        public func remove(_ reference: USDPrim.Reference) throws { try _editar { $0.remover(reference) } }
        public func clear() throws { try _editar { $0.limpar() } }
        public func set(_ references: [USDPrim.Reference]) throws { try _editar { try $0.definir(references, .explicit) } }
        public var prim: USDPrim { _prim }
    }
}

extension USDPrim.ReferenceCollection : Sendable {
}

extension USDPrim {
    public var specializes: USDPrim.SpecializeCollection { USDPrim.SpecializeCollection(_prim: self) }
    public var hasAuthoredSpecializes: Bool { _d.map { d in _usd { d.temCampo(_p, _USDCampo.specializes) } } ?? false }

    public struct SpecializeCollection {
        internal let _prim: USDPrim
        internal func _editar(_ f: (inout _USDListaOp<USDLayer.Path>) throws -> Void) throws {
            guard let d = _prim._d else { throw _USDErro("prim inválida") }
            try _usd { try d.editarLista(_prim._p, _USDCampo.specializes, USDLayer.Path.self, f) }
        }
        internal func _abs(_ p: USDLayer.Path) -> USDLayer.Path { p.isAbsolute ? p : p.absolute(at: _prim._p) }
        public func add(_ primPath: USDLayer.Path, position: USDPrim.ListPosition = .backOfPrependList) throws {
            let p = _abs(primPath)
            try _editar { $0.adicionar(p, position) }
        }
        public func remove(_ primPath: USDLayer.Path) throws { let p = _abs(primPath); try _editar { $0.remover(p) } }
        public func clear() throws { try _editar { $0.limpar() } }
        public func set(_ primPaths: [USDLayer.Path]) throws {
            let ps = primPaths.map(_abs)
            try _editar { try $0.definir(ps, .explicit) }
        }
        public var prim: USDPrim { _prim }
    }
}

extension USDPrim.SpecializeCollection : Sendable {
}

// ---------------------------------------------------------------- Property

extension USDPrim.Property {
    public init?(_ object: USDStage.Object) {
        guard let d = object._d, object._p.kind == .property, _usd({ d.existePropriedade(object._p) }) else { return nil }
        self.init(_palco: d, object._p)
    }
    public init(_ object: USDPrim.Attribute) { self.init(_palco: object._d, object._p) }

    public var name: USDToken { _p.name }
    public var isValid: Bool {
        guard let d = _d else { return false }
        return _usd { d.existePropriedade(_p) }
    }
    public var stage: USDStage { _d.map { USDStage(_dados: $0) } ?? USDStage() }
    public var path: USDLayer.Path { _p }
    public var primPath: USDLayer.Path { _p.primPath }
    public var prim: USDPrim {
        guard let d = _d, let pai = _p.parent else { return USDPrim() }
        return USDPrim(_palco: d, pai)
    }
    public var baseName: USDToken { USDToken(String(name.string.split(separator: ":").last ?? "")) }
    public var namespace: USDToken { USDToken(name.string.split(separator: ":").dropLast().joined(separator: ":")) }
    public var isCustom: Bool {
        get {
            guard let d = _d else { return false }
            return _usd { d.campo(_p, _USDCampo.custom)?.value(as: Bool.self) } ?? false
        }
        nonmutating set {
            guard let d = _d, isValid else { return }
            _usd {
                guard let (c, q) = d.specPropriedadeAlvo(_p, criar: true) else { return }
                c.specs[q]!.definir(_USDCampo.custom, newValue ? USDValue(true) : nil)
                c.mudou(q)
            }
        }
    }
    public var isDefined: Bool { isValid }
    public var isAuthored: Bool { isValid }
}

extension USDPrim.Property : @unchecked Sendable {
}

extension USDPrim.Property : Equatable, Hashable {
    public static func == (lhs: USDPrim.Property, rhs: USDPrim.Property) -> Bool { lhs._d === rhs._d && lhs._p == rhs._p }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_d.map { ObjectIdentifier($0) })
        hasher.combine(_p)
    }
}

extension USDPrim.Property : CustomStringConvertible {
    public var description: String { "USDPrim.Property(<\(_p)>)" }
}

extension USDPrim.Property : USDStage.Object.MetadataCollection {
    public var _object: USDStage.Object { USDStage.Object(_palco: _d, _p) }
}

extension USDStage.Object {
    public init(_ property: USDPrim.Property) { self.init(_palco: property._d, property._p) }
}

extension USDPrim {
    public func property(at path: USDLayer.Path) -> USDPrim.Property { stage.property(at: _absoluto(path)) }
    public func property(named name: USDToken) -> USDPrim.Property {
        guard let d = _d, isValid else { return USDPrim.Property() }
        return USDPrim.Property(_palco: d, _p.appending(property: name))
    }
    public func hasProperty(named name: USDToken) -> Bool {
        guard let d = _d else { return false }
        let p = _p.appending(property: name)
        return _usd { d.existePropriedade(p) }
    }
    public var propertyNames: [USDToken] { _propriedades(nil) }
    public var authoredPropertyNames: [USDToken] { _propriedades(nil) }
    public var properties: [USDPrim.Property] { propertyNames.map { USDPrim.Property(_palco: _d, _p.appending(property: $0)) } }
    public var authoredProperties: [USDPrim.Property] { properties }
}

// ---------------------------------------------------------------- Relationship

extension USDPrim.Relationship {
    public init?(_ object: USDStage.Object) {
        guard let d = object._d, object._p.kind == .property,
              _usd({ d.tipoPropriedade(object._p) == .relationship && d.existePropriedade(object._p) }) else { return nil }
        self.init(_palco: d, object._p)
    }
    public init?(_ object: USDPrim.Property) { self.init(USDStage.Object(_palco: object._d, object._p)) }

    public var name: USDToken { _p.name }
    public var isValid: Bool {
        guard let d = _d else { return false }
        return _usd { d.tipoPropriedade(_p) == .relationship && d.existePropriedade(_p) }
    }
    public var stage: USDStage { _d.map { USDStage(_dados: $0) } ?? USDStage() }
    public var path: USDLayer.Path { _p }
    public var primPath: USDLayer.Path { _p.primPath }
    public var prim: USDPrim {
        guard let d = _d, let pai = _p.parent else { return USDPrim() }
        return USDPrim(_palco: d, pai)
    }
    /// alvos compostos; a escrita põe uma lista explícita no alvo de edição (caminhos relativos ancorados na prim)
    public var targets: [USDLayer.Path] {
        get {
            guard let d = _d, isValid else { return [] }
            return _usd { d.listaComposta(_p, _USDCampo.targetPaths, USDLayer.Path.self) }
        }
        nonmutating set {
            guard let d = _d, isValid else { return }
            let base = _p.primPath
            let alvos = newValue.map { $0.isAbsolute ? $0 : $0.absolute(at: base) }
            _usd {
                guard let (c, q) = d.specPropriedadeAlvo(_p, criar: true, tipo: .relationship) else { return }
                c.specs[q]!.definir(_USDCampo.targetPaths, _usdValorListaOp(_USDListaOp.explicita(alvos)))
                c.mudou(q)
            }
        }
    }
}

extension USDPrim.Relationship : @unchecked Sendable {
}

extension USDPrim.Relationship : Equatable, Hashable {
    public static func == (lhs: USDPrim.Relationship, rhs: USDPrim.Relationship) -> Bool { lhs._d === rhs._d && lhs._p == rhs._p }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_d.map { ObjectIdentifier($0) })
        hasher.combine(_p)
    }
}

extension USDPrim.Relationship : CustomStringConvertible {
    public var description: String { "USDPrim.Relationship(<\(_p)>)" }
}

extension USDPrim.Relationship : USDStage.Object.MetadataCollection {
    public var _object: USDStage.Object { USDStage.Object(_palco: _d, _p) }
}

extension USDStage.Object {
    public init(_ relationship: USDPrim.Relationship) { self.init(_palco: relationship._d, relationship._p) }
}

extension USDPrim.Property {
    public init(_ relationship: USDPrim.Relationship) { self.init(_palco: relationship._d, relationship._p) }
}

extension USDPrim {
    @discardableResult
    public func makeRelationship(named name: USDToken, custom: Bool = true) -> USDPrim.Relationship {
        let p = _p.appending(property: name)
        return _criarPropriedade(name, .relationship, nil, custom, .varying)
            ? USDPrim.Relationship(_palco: _d, p) : USDPrim.Relationship(_palco: nil, p)
    }
    public func relationship(at path: USDLayer.Path) -> USDPrim.Relationship { stage.relationship(at: _absoluto(path)) }
    public func relationship(named name: USDToken) -> USDPrim.Relationship {
        guard let d = _d, isValid else { return USDPrim.Relationship() }
        let p = _p.appending(property: name)
        if _usd({ d.tipoPropriedade(p) == .attribute }) { return USDPrim.Relationship(_palco: nil, p) }
        return USDPrim.Relationship(_palco: d, p)
    }
    #if compiler(>=5.3) && $ABIAttributeSE0479
    @abi(func relationship(named name: USDToken) -> USDPrim.Relationship?)
    @usableFromInline
    internal func relationshipOptional(named name: USDToken) -> USDPrim.Relationship? {
        let r = relationship(named: name)
        return r.isValid ? r : nil
    }
    #else
    @_silgen_name("$s6USDKit7USDPrimV12relationship5namedAC12RelationshipVSgAA8USDTokenV_tF")
    @usableFromInline
    internal func relationshipOptional(named name: USDToken) -> USDPrim.Relationship? {
        let r = relationship(named: name)
        return r.isValid ? r : nil
    }
    #endif
    public func hasRelationship(named name: USDToken) -> Bool {
        guard let d = _d else { return false }
        let p = _p.appending(property: name)
        return _usd { d.tipoPropriedade(p) == .relationship && d.existePropriedade(p) }
    }
}

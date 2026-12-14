// USDKit (onda 10, parte B): USDTransformOperation e as operações de transformação do prim (o esquema Xformable).
//
// Segue o UsdGeomXformOp do USD: o atributo "xformOp:<tipo>[:<sufixo>]" guarda o valor da operação; a ordem fica no
// atributo uniforme "xformOpOrder" (token[]), da operação mais externa para a mais interna, com "!invert!" na frente
// das operações invertidas e "!resetXformStack!" para não herdar a transformação do pai. As matrizes seguem a
// convenção do Gf (vetor linha: p' = p * M, translação na última linha; ângulos em graus).
// Tudo aqui usa a API pública de USDPrim/USDPrim.Attribute da parte A.

import Foundation

public struct USDTransformOperation: Equatable, Hashable {
    public enum Kind: Equatable, Sendable, Hashable {
        case translate
        case translateX
        case translateY
        case translateZ
        case scale
        case scaleX
        case scaleY
        case scaleZ
        case rotateX
        case rotateY
        case rotateZ
        case rotateXYZ
        case rotateXZY
        case rotateYXZ
        case rotateYZX
        case rotateZXY
        case rotateZYX
        case orient
        case transform
    }

    public enum Precision: Equatable, Sendable, Hashable {
        case double
        case float
        case half
    }

    internal let _atributo: USDPrim.Attribute
    internal let _inverso: Bool

    public init(attribute: USDPrim.Attribute, inverted: Bool = false) {
        _atributo = attribute
        _inverso = inverted
    }

    /// O tipo vem do segundo componente do nome do atributo ("xformOp:rotateXYZ:pivo" -> rotateXYZ).
    public var kind: USDTransformOperation.Kind? {
        let partes = _atributo.name.string.split(separator: ":", omittingEmptySubsequences: false)
        guard partes.count >= 2, partes[0] == "xformOp" else { return nil }
        return Kind._mosDoToken(String(partes[1]))
    }

    /// A precisão vem do tipo do atributo (double3/float3/half3, quatd/quatf/quath...); matrix4d é sempre double.
    public var precision: USDTransformOperation.Precision {
        let n = _atributo.typeName.description
        if n.hasPrefix("half") || n.hasPrefix("quath") { return .half }
        if n.hasPrefix("float") || n.hasPrefix("quatf") { return .float }
        return .double
    }

    public var isInverse: Bool { _inverso }

    /// A matriz local da operação no tempo dado; identidade se o atributo não tem valor ou o tipo é desconhecido.
    public func transform(at time: USDStage.TimeCode) -> USDValue.Matrix4d {
        guard let k = kind, let m = _mosMatriz(k, time) else { return USDValue.Matrix4d(diagonal: 1) }
        if _inverso { return _MOSXform.inversa(m) ?? USDValue.Matrix4d(diagonal: 1) }
        return m
    }

    public var hasTimeSamples: Bool { !_atributo.timeSamples.isEmpty }

    public var attribute: USDPrim.Attribute { _atributo }

    public var isDefined: Bool { _atributo.isValid }

    /// O nome da operação como aparece no xformOpOrder ("!invert!" na frente quando invertida).
    public var name: USDToken {
        _inverso ? USDToken(_MOSXform.prefixoInverso + _atributo.name.string) : _atributo.name
    }

    /// O nome do atributo sem o namespace "xformOp:" ("xformOp:translate:pivo" -> "translate:pivo").
    public var baseName: USDToken {
        _atributo.name.strippingNamespacePrefix("xformOp") ?? _atributo.name
    }

    public var timeSamples: [USDStage.TimeCode] { _atributo.timeSamples }

    public func timeSamples(in interval: ClosedRange<USDStage.TimeCode>) -> [USDStage.TimeCode] {
        _atributo.timeSamples.filter { interval.contains($0) }
    }

    public static func == (lhs: USDTransformOperation, rhs: USDTransformOperation) -> Bool {
        lhs._atributo == rhs._atributo && lhs._inverso == rhs._inverso
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_atributo)
        hasher.combine(_inverso)
    }

    // MARK: valor da operação

    private func _vetor(_ t: USDStage.TimeCode) -> (Double, Double, Double)? {
        if let v: USDValue.Vec3d = _atributo.value(at: t) { return (v.x, v.y, v.z) }
        if let v: USDValue.Vec3f = _atributo.value(at: t) { return (Double(v.x), Double(v.y), Double(v.z)) }
        #if arch(arm64)
        if let v: USDValue.Vec3h = _atributo.value(at: t) { return (Double(v.x), Double(v.y), Double(v.z)) }
        #endif
        return nil
    }

    private func _escalar(_ t: USDStage.TimeCode) -> Double? {
        if let v: Double = _atributo.value(at: t) { return v }
        if let v: Float = _atributo.value(at: t) { return Double(v) }
        #if arch(arm64)
        if let v: Float16 = _atributo.value(at: t) { return Double(v) }
        #endif
        return nil
    }

    private func _quat(_ t: USDStage.TimeCode) -> (w: Double, x: Double, y: Double, z: Double)? {
        if let q: USDValue.Quatd = _atributo.value(at: t) { return (q.real, q.imaginary.x, q.imaginary.y, q.imaginary.z) }
        if let q: USDValue.Quatf = _atributo.value(at: t) {
            return (Double(q.real), Double(q.imaginary.x), Double(q.imaginary.y), Double(q.imaginary.z))
        }
        #if arch(arm64)
        if let q: USDValue.Quath = _atributo.value(at: t) {
            return (Double(q.real), Double(q.imaginary.x), Double(q.imaginary.y), Double(q.imaginary.z))
        }
        #endif
        return nil
    }

    private func _mosMatriz(_ k: Kind, _ t: USDStage.TimeCode) -> USDValue.Matrix4d? {
        typealias X = _MOSXform
        switch k {
        case .translate:
            guard let v = _vetor(t) else { return nil }
            return X.translacao(v.0, v.1, v.2)
        case .translateX: return _escalar(t).map { X.translacao($0, 0, 0) }
        case .translateY: return _escalar(t).map { X.translacao(0, $0, 0) }
        case .translateZ: return _escalar(t).map { X.translacao(0, 0, $0) }
        case .scale:
            guard let v = _vetor(t) else { return nil }
            return X.escala(v.0, v.1, v.2)
        case .scaleX: return _escalar(t).map { X.escala($0, 1, 1) }
        case .scaleY: return _escalar(t).map { X.escala(1, $0, 1) }
        case .scaleZ: return _escalar(t).map { X.escala(1, 1, $0) }
        case .rotateX: return _escalar(t).map { X.rotacao(eixo: 0, graus: $0) }
        case .rotateY: return _escalar(t).map { X.rotacao(eixo: 1, graus: $0) }
        case .rotateZ: return _escalar(t).map { X.rotacao(eixo: 2, graus: $0) }
        case .rotateXYZ, .rotateXZY, .rotateYXZ, .rotateYZX, .rotateZXY, .rotateZYX:
            guard let v = _vetor(t) else { return nil }
            let a = [v.0, v.1, v.2]
            // A ordem do nome é a ordem de aplicação: rotateXYZ gira em X, depois Y, depois Z (Rx * Ry * Rz).
            let ordem: [Int]
            switch k {
            case .rotateXYZ: ordem = [0, 1, 2]
            case .rotateXZY: ordem = [0, 2, 1]
            case .rotateYXZ: ordem = [1, 0, 2]
            case .rotateYZX: ordem = [1, 2, 0]
            case .rotateZXY: ordem = [2, 0, 1]
            default: ordem = [2, 1, 0]
            }
            var m = USDValue.Matrix4d(diagonal: 1)
            for e in ordem { m = X.produto(m, X.rotacao(eixo: e, graus: a[e])) }
            return m
        case .orient:
            guard let q = _quat(t) else { return nil }
            return X.rotacao(quat: q)
        case .transform:
            let m: USDValue.Matrix4d? = _atributo.value(at: t)
            return m
        }
    }
}

extension USDTransformOperation: Sendable {}

extension USDTransformOperation.Kind {
    internal var _mosToken: String {
        switch self {
        case .translate: return "translate"
        case .translateX: return "translateX"
        case .translateY: return "translateY"
        case .translateZ: return "translateZ"
        case .scale: return "scale"
        case .scaleX: return "scaleX"
        case .scaleY: return "scaleY"
        case .scaleZ: return "scaleZ"
        case .rotateX: return "rotateX"
        case .rotateY: return "rotateY"
        case .rotateZ: return "rotateZ"
        case .rotateXYZ: return "rotateXYZ"
        case .rotateXZY: return "rotateXZY"
        case .rotateYXZ: return "rotateYXZ"
        case .rotateYZX: return "rotateYZX"
        case .rotateZXY: return "rotateZXY"
        case .rotateZYX: return "rotateZYX"
        case .orient: return "orient"
        case .transform: return "transform"
        }
    }

    internal static let _mosTodos: [USDTransformOperation.Kind] = [
        .translate, .translateX, .translateY, .translateZ, .scale, .scaleX, .scaleY, .scaleZ, .rotateX, .rotateY,
        .rotateZ, .rotateXYZ, .rotateXZY, .rotateYXZ, .rotateYZX, .rotateZXY, .rotateZYX, .orient, .transform,
    ]

    internal static func _mosDoToken(_ s: String) -> USDTransformOperation.Kind? {
        _mosTodos.first { $0._mosToken == s }
    }

    /// O tipo do atributo que o UsdGeomXformable cria por padrão: translação e matriz em double, escala, rotação e
    /// orientação em float.
    internal var _mosTipoPadrao: USDPrim.Attribute.ValueType {
        switch self {
        case .translate: return .double3
        case .translateX, .translateY, .translateZ: return .double
        case .scale: return .float3
        case .scaleX, .scaleY, .scaleZ, .rotateX, .rotateY, .rotateZ: return .float
        case .rotateXYZ, .rotateXZY, .rotateYXZ, .rotateYZX, .rotateZXY, .rotateZYX: return .float3
        case .orient: return .quatf
        case .transform: return .matrix4d
        }
    }
}

/// Matemática das matrizes 4x4 na convenção do Gf.
internal enum _MOSXform {
    static let prefixoInverso = "!invert!"
    static let resetarPilha = "!resetXformStack!"
    static let ordem = USDToken("xformOpOrder")

    static func translacao(_ x: Double, _ y: Double, _ z: Double) -> USDValue.Matrix4d {
        USDValue.Matrix4d(1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, y, z, 1)
    }

    static func escala(_ x: Double, _ y: Double, _ z: Double) -> USDValue.Matrix4d {
        USDValue.Matrix4d(x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1)
    }

    /// Rotação em torno de X (0), Y (1) ou Z (2), em graus, para vetor linha.
    static func rotacao(eixo: Int, graus: Double) -> USDValue.Matrix4d {
        let r = graus * .pi / 180
        let c = cos(r), s = sin(r)
        switch eixo {
        case 0: return USDValue.Matrix4d(1, 0, 0, 0, 0, c, s, 0, 0, -s, c, 0, 0, 0, 0, 1)
        case 1: return USDValue.Matrix4d(c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1)
        default: return USDValue.Matrix4d(c, s, 0, 0, -s, c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
        }
    }

    /// Rotação de um quatérnio (normalizado antes, como o GfRotation), para vetor linha.
    static func rotacao(quat q: (w: Double, x: Double, y: Double, z: Double)) -> USDValue.Matrix4d {
        let n = (q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z).squareRoot()
        guard n > 0 else { return USDValue.Matrix4d(diagonal: 1) }
        let w = q.w / n, x = q.x / n, y = q.y / n, z = q.z / n
        return USDValue.Matrix4d(
            1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y), 0,
            2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x), 0,
            2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y), 0,
            0, 0, 0, 1)
    }

    static func produto(_ a: USDValue.Matrix4d, _ b: USDValue.Matrix4d) -> USDValue.Matrix4d {
        var r = USDValue.Matrix4d(diagonal: 0)
        for i in 0..<4 {
            for j in 0..<4 {
                var s = 0.0
                for k in 0..<4 { s += a._storage[i * 4 + k] * b._storage[k * 4 + j] }
                r._storage[i * 4 + j] = s
            }
        }
        return r
    }

    /// Inversa por eliminação de Gauss-Jordan com pivô parcial; nil se a matriz é singular.
    static func inversa(_ m: USDValue.Matrix4d) -> USDValue.Matrix4d? {
        var a = [Double](repeating: 0, count: 16)
        var inv = [Double](repeating: 0, count: 16)
        for i in 0..<16 { a[i] = m._storage[i] }
        for i in 0..<4 { inv[i * 4 + i] = 1 }
        for col in 0..<4 {
            var piv = col
            for r in (col + 1)..<4 where abs(a[r * 4 + col]) > abs(a[piv * 4 + col]) { piv = r }
            if abs(a[piv * 4 + col]) < 1e-300 { return nil }
            if piv != col {
                for c in 0..<4 {
                    a.swapAt(piv * 4 + c, col * 4 + c)
                    inv.swapAt(piv * 4 + c, col * 4 + c)
                }
            }
            let d = a[col * 4 + col]
            for c in 0..<4 { a[col * 4 + c] /= d; inv[col * 4 + c] /= d }
            for r in 0..<4 where r != col {
                let f = a[r * 4 + col]
                if f == 0 { continue }
                for c in 0..<4 {
                    a[r * 4 + c] -= f * a[col * 4 + c]
                    inv[r * 4 + c] -= f * inv[col * 4 + c]
                }
            }
        }
        var r = USDValue.Matrix4d(diagonal: 0)
        for i in 0..<16 { r._storage[i] = inv[i] }
        return r
    }
}

extension USDPrim {
    private var _mosOrdemXform: [USDToken] {
        guard hasAttribute(named: _MOSXform.ordem) else { return [] }
        let a = attribute(named: _MOSXform.ordem)
        let v: USDArray<USDToken>? = a.value(at: .default)
        return v.map { Array($0) } ?? []
    }

    /// As operações na ordem do xformOpOrder (a mais externa primeiro); "!resetXformStack!" não é operação.
    public var transformOperations: [USDTransformOperation] {
        var r: [USDTransformOperation] = []
        for t in _mosOrdemXform {
            var nome = t.string
            if nome == _MOSXform.resetarPilha { continue }
            var inverso = false
            if nome.hasPrefix(_MOSXform.prefixoInverso) {
                inverso = true
                nome.removeFirst(_MOSXform.prefixoInverso.count)
            }
            r.append(USDTransformOperation(attribute: attribute(named: USDToken(nome)), inverted: inverso))
        }
        return r
    }

    /// Cria o atributo "xformOp:<tipo>" (com o tipo padrão do UsdGeomXformable) e o põe no fim do xformOpOrder.
    /// Uma operação que já está na ordem não é acrescentada de novo (o USD recusa a duplicata).
    public func addTransformOperation(type: USDTransformOperation.Kind) {
        guard isValid else { return }
        let nome = USDToken("xformOp:" + type._mosToken)
        var ordem = _mosOrdemXform
        if ordem.contains(nome) { return }
        if !hasAttribute(named: nome) {
            makeAttribute(named: nome, as: type._mosTipoPadrao, custom: false)
        }
        ordem.append(nome)
        let a = hasAttribute(named: _MOSXform.ordem)
            ? attribute(named: _MOSXform.ordem)
            : makeAttribute(named: _MOSXform.ordem, as: USDPrim.Attribute.ValueType.token.array, custom: false,
                            variability: .uniform)
        a.setValue(USDArray(ordem), at: .default)
    }

    /// Esvazia o xformOpOrder (os atributos das operações ficam, como no ClearXformOpOrder do USD).
    public func clearTransformOperations() {
        guard isValid, hasAttribute(named: _MOSXform.ordem) else { return }
        attribute(named: _MOSXform.ordem).setValue(USDArray<USDToken>(), at: .default)
    }

    /// A transformação local: o produto das operações, a mais interna aplicada primeiro (p * M_n * ... * M_1);
    /// nil para um prim inválido.
    public func transform(at time: USDStage.TimeCode = .default) -> USDValue.Matrix4d? {
        guard isValid else { return nil }
        var m = USDValue.Matrix4d(diagonal: 1)
        for op in transformOperations.reversed() {
            m = _MOSXform.produto(m, op.transform(at: time))
        }
        return m
    }
}

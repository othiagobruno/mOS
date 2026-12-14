// mOS — overlay Swift do Cinematic (onda 13 da cobertura do SDK): detecções, decisões de foco, previsão de contorno
// e as trilhas de detecção (a do script, a de foco fixo e a criada pelo app, com a suavização da disparidade).
// O SDK declara estes tipos no overlay Swift (as classes ObjC são NS_REFINED_FOR_SWIFT); aqui eles guardam os
// dados direto em Swift. Medido contra o Cinematic do macOS 27.2 no host: a trilha fixa devolve uma detecção no
// instante pedido, `detection(nearest:)` desempata para a mais tardia, `detections(in:)` inclui o fim do intervalo,
// a suavização da trilha do app é gaussiana sobre a ordem das detecções (não sobre o tempo) e ignora disparidades
// que não são finitas. Diferença assumida: o Cinematic do macOS 27.2 devolve `.unknown` em `detectionType` de toda
// detecção criada pelo app (perde o tipo passado ao init); aqui o tipo passado é mantido, como o header documenta.
import CoreMedia
import CoreVideo
import Foundation

// identificador inválido (o que o macOS mostra numa trilha que ainda não entrou num script)
internal let _cnIDInvalido: Int64 = -1

internal func _cnComparar(_ a: CMTime, _ b: CMTime) -> Int32 {
    return CMTimeCompare(a, b)
}

internal func _cnSegundos(_ t: CMTime) -> Double {
    return CMTimeGetSeconds(t)
}

// distância exata entre dois instantes (aritmética racional do CMTime, sem arredondar em segundos)
internal func _cnDistancia(_ a: CMTime, _ b: CMTime) -> CMTime {
    return CMTimeAbsoluteValue(CMTimeSubtract(a, b))
}

// MARK: - detecção

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public struct CNDetection: Sendable {
    internal var _tempo: CMTime
    internal var _tipo: CNDetectionType
    internal var _retangulo: CGRect
    internal var _disparidade: Float
    internal var _id: Int64
    internal var _grupo: Int64

    public init(time: CMTime, detectionType: CNDetectionType, normalizedRect: CGRect, focusDisparity: Float) {
        _tempo = time
        _tipo = detectionType
        _retangulo = normalizedRect
        _disparidade = focusDisparity
        _id = _cnIDInvalido
        _grupo = _cnIDInvalido
    }

    internal init(time: CMTime, detectionType: CNDetectionType, normalizedRect: CGRect, focusDisparity: Float,
                  id: Int64, grupo: Int64) {
        self.init(time: time, detectionType: detectionType, normalizedRect: normalizedRect, focusDisparity: focusDisparity)
        _id = id
        _grupo = grupo
    }

    public var time: CMTime {
        return _tempo
    }

    public var detectionType: CNDetectionType {
        return _tipo
    }

    public var normalizedRect: CGRect {
        return _retangulo
    }

    public var focusDisparity: Float {
        return _disparidade
    }

    // só as detecções que vêm de um script (ou de uma trilha já posta num script) têm identificador
    public var detectionID: CNDetectionID? {
        return _id >= 0 ? CNDetectionID(rawValue: _id) : nil
    }

    public var detectionGroupID: CNDetectionGroupID? {
        return _grupo >= 0 ? CNDetectionGroupID(rawValue: _grupo) : nil
    }

    // a categoria ampla do tipo, com os textos que o macOS devolve
    public static func accessibilityLabel(for detectionType: CNDetectionType) -> String {
        switch detectionType {
        case .humanFace, .humanHead, .humanTorso:
            return "person"
        case .catBody, .dogBody, .catHead, .dogHead:
            return "pet"
        case .sportsBall:
            return "sports ball"
        default:
            return "object"
        }
    }

    // A disparidade de foco do objeto no retângulo, lida do mapa de disparidade do quadro. Os valores válidos do
    // retângulo (preso a [0, 1] e com pelo menos um pixel) dão a estimativa: mediana para rosto e cabeça, que ocupam
    // o retângulo quase todo, e o percentil 75 para os outros tipos, que puxa para o objeto mais à frente quando o
    // fundo aparece dentro do retângulo. Com a disparidade do quadro anterior, os valores perto dela (até 15% da
    // faixa do retângulo) mandam, o que evita trocar de objeto quando outro entra no mesmo retângulo.
    // Aceita disparidade e profundidade em Float16 e Float32 (profundidade vira disparidade = 1 / profundidade).
    public static func disparity(in normalizedRect: CGRect, sourceDisparity: CVPixelBuffer,
                                 detectionType: CNDetectionType, priorDisparity: Float? = nil) -> Float {
        guard var valores = _cnValoresDisparidade(sourceDisparity, normalizedRect), !valores.isEmpty else {
            return .nan
        }
        valores.sort()
        if let p = priorDisparity, p.isFinite, let menor = valores.first, let maior = valores.last {
            let janela = max((maior - menor) * 0.15, 1e-6)
            let perto = valores.filter { abs($0 - p) <= janela }
            if perto.count * 8 >= valores.count {
                return _cnPercentil(perto, 0.5)
            }
        }
        switch detectionType {
        case .humanFace, .humanHead, .catHead, .dogHead:
            return _cnPercentil(valores, 0.5)
        default:
            return _cnPercentil(valores, 0.75)
        }
    }
}

internal func _cnPercentil(_ ordenados: [Float], _ q: Float) -> Float {
    if ordenados.count == 1 {
        return ordenados[0]
    }
    let pos = q * Float(ordenados.count - 1)
    let i = Int(pos.rounded(.down))
    let j = min(i + 1, ordenados.count - 1)
    let f = pos - Float(i)
    return ordenados[i] * (1 - f) + ordenados[j] * f
}

// meio-float IEEE 754 (o Float16 do Swift não existe no macOS x86_64)
internal func _cnMeioParaFloat(_ h: UInt16) -> Float {
    let sinal = UInt32(h & 0x8000) << 16
    var exp = Int32((h >> 10) & 0x1f)
    var mant = UInt32(h & 0x3ff)
    if exp == 0x1f {
        return Float(bitPattern: sinal | 0x7f80_0000 | (mant << 13))
    }
    if exp == 0 {
        if mant == 0 {
            return Float(bitPattern: sinal)
        }
        while mant & 0x400 == 0 {
            mant <<= 1
            exp -= 1
        }
        exp += 1
        mant &= 0x3ff
    }
    return Float(bitPattern: sinal | UInt32(exp + 112) << 23 | (mant << 13))
}

internal func _cnFloatParaMeio(_ f: Float) -> UInt16 {
    let b = f.bitPattern
    let sinal = UInt16((b >> 16) & 0x8000)
    let exp = Int32((b >> 23) & 0xff) - 127 + 15
    let mant = b & 0x7f_ffff
    if (b >> 23) & 0xff == 0xff {
        return sinal | 0x7c00 | (mant != 0 ? 0x200 : 0)
    }
    if exp >= 0x1f {
        return sinal | 0x7c00
    }
    if exp <= 0 {
        if exp < -10 {
            return sinal
        }
        let m = (mant | 0x80_0000) >> UInt32(1 - exp)
        return sinal | UInt16((m + 0x1000) >> 13)
    }
    var r = UInt32(sinal) | UInt32(exp) << 10 | (mant >> 13)
    if mant & 0x1000 != 0 {
        r += 1
    }
    return UInt16(truncatingIfNeeded: r)
}

// as bandeiras do CoreVideo do mOS vão como CVOptionFlags (CoreVideo_mos.h)
internal func _cnTravar(_ b: CVPixelBuffer, _ leitura: Bool) -> Bool {
    return CVPixelBufferLockBaseAddress(b, leitura ? CVPixelBufferLockFlags.readOnly.rawValue : 0) == kCVReturnSuccess
}

internal func _cnDestravar(_ b: CVPixelBuffer, _ leitura: Bool) {
    CVPixelBufferUnlockBaseAddress(b, leitura ? CVPixelBufferLockFlags.readOnly.rawValue : 0)
}

internal let _cnFormatoDisparidade16: OSType = 0x6864_6973  // 'hdis'
internal let _cnFormatoDisparidade32: OSType = 0x6664_6973  // 'fdis'
internal let _cnFormatoProfundidade16: OSType = 0x6864_6570 // 'hdep'
internal let _cnFormatoProfundidade32: OSType = 0x6664_6570 // 'fdep'

// os valores finitos e positivos do retângulo normalizado (origem no canto de cima à esquerda)
internal func _cnValoresDisparidade(_ buf: CVPixelBuffer, _ r: CGRect) -> [Float]? {
    let formato = CVPixelBufferGetPixelFormatType(buf)
    let meio = formato == _cnFormatoDisparidade16 || formato == _cnFormatoProfundidade16
    let profundidade = formato == _cnFormatoProfundidade16 || formato == _cnFormatoProfundidade32
    guard meio || formato == _cnFormatoDisparidade32 || formato == _cnFormatoProfundidade32 else {
        return nil
    }
    let w = CVPixelBufferGetWidth(buf), h = CVPixelBufferGetHeight(buf)
    guard w > 0, h > 0 else {
        return nil
    }
    let rr = r.standardized
    func coluna(_ v: CGFloat) -> Int {
        return min(max(Int((v * CGFloat(w)).rounded(.down)), 0), w - 1)
    }
    func linha(_ v: CGFloat) -> Int {
        return min(max(Int((v * CGFloat(h)).rounded(.down)), 0), h - 1)
    }
    let x0 = coluna(rr.minX), y0 = linha(rr.minY)
    let x1 = max(coluna(rr.maxX - 1e-9), x0), y1 = max(linha(rr.maxY - 1e-9), y0)
    guard _cnTravar(buf, true) else {
        return nil
    }
    defer { _cnDestravar(buf, true) }
    guard let base = CVPixelBufferGetBaseAddress(buf) else {
        return nil
    }
    let bpr = CVPixelBufferGetBytesPerRow(buf)
    var saida: [Float] = []
    saida.reserveCapacity((x1 - x0 + 1) * (y1 - y0 + 1))
    for y in y0...y1 {
        let lin = base.advanced(by: y * bpr)
        for x in x0...x1 {
            var v: Float
            if meio {
                v = _cnMeioParaFloat(lin.load(fromByteOffset: x * 2, as: UInt16.self))
            } else {
                v = lin.load(fromByteOffset: x * 4, as: Float.self)
            }
            if profundidade {
                v = v > 0 ? 1 / v : .nan
            }
            if v.isFinite && v > 0 {
                saida.append(v)
            }
        }
    }
    return saida
}

// MARK: - decisão

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public struct CNDecision: Sendable, Equatable {
    public enum FocusDetectionID: Equatable {
        case single(CNDetectionID)
        case group(CNDetectionGroupID)

        public static func == (a: CNDecision.FocusDetectionID, b: CNDecision.FocusDetectionID) -> Bool {
            switch (a, b) {
            case let (.single(x), .single(y)):
                return x.rawValue == y.rawValue
            case let (.group(x), .group(y)):
                return x.rawValue == y.rawValue
            default:
                return false
            }
        }
    }

    internal var _tempo: CMTime
    nonisolated(unsafe) internal var _foco: FocusDetectionID
    internal var _usuario: Bool
    internal var _forte: Bool

    // as decisões criadas pelo app são sempre do usuário; as de base vêm do script
    public init(time: CMTime, detectionID: CNDetectionID, strong isStrong: Bool) {
        _tempo = time
        _foco = .single(detectionID)
        _usuario = true
        _forte = isStrong
    }

    public init(time: CMTime, detectionGroupID: CNDetectionGroupID, strong isStrong: Bool) {
        _tempo = time
        _foco = .group(detectionGroupID)
        _usuario = true
        _forte = isStrong
    }

    internal init(tempo: CMTime, foco: FocusDetectionID, usuario: Bool, forte: Bool) {
        _tempo = tempo
        _foco = foco
        _usuario = usuario
        _forte = forte
    }

    public var time: CMTime {
        return _tempo
    }

    public var focusDetectionID: CNDecision.FocusDetectionID {
        return _foco
    }

    public var isUserDecision: Bool {
        return _usuario
    }

    public var isStrongDecision: Bool {
        return _forte
    }

    // o mesmo instante (em qualquer escala de tempo), o mesmo alvo e a mesma força
    public static func == (a: CNDecision, b: CNDecision) -> Bool {
        return _cnComparar(a._tempo, b._tempo) == 0 && a._foco == b._foco && a._forte == b._forte
            && a._usuario == b._usuario
    }
}

// MARK: - previsão de contorno

@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public struct CNBoundsPrediction: Sendable {
    public var normalizedBounds: CGRect
    public var confidence: Float

    internal init(normalizedBounds: CGRect, confidence: Float) {
        self.normalizedBounds = normalizedBounds
        self.confidence = confidence
    }
}

// MARK: - trilhas de detecção

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNDetectionTrack {
    internal var _tipo: CNDetectionType
    internal var _id: Int64
    internal var _grupo: Int64
    internal let _usuario: Bool
    internal let _discreta: Bool
    // trilha discreta: uma detecção por quadro; trilha contínua: o molde que vale em qualquer instante
    internal var _deteccoes: [CNDetection]
    internal let _molde: CNDetection?

    internal init(tipo: CNDetectionType, id: Int64, grupo: Int64, usuario: Bool, discreta: Bool,
                  deteccoes: [CNDetection], molde: CNDetection?) {
        _tipo = tipo
        _id = id
        _grupo = grupo
        _usuario = usuario
        _discreta = discreta
        _deteccoes = deteccoes
        _molde = molde
    }

    public var detectionType: CNDetectionType {
        return _tipo
    }

    public var detectionID: CNDetectionID {
        return CNDetectionID(rawValue: _id)
    }

    public var detectionGroupID: CNDetectionGroupID {
        return CNDetectionGroupID(rawValue: _grupo)
    }

    public var isUserCreated: Bool {
        return _usuario
    }

    public var isDiscrete: Bool {
        return _discreta
    }

    // a detecção com o identificador da trilha (depois que ela entra num script)
    internal func _marcar(_ d: CNDetection) -> CNDetection {
        var r = d
        if _id >= 0 {
            r._id = _id
            if _grupo >= 0 {
                r._grupo = _grupo
            }
        }
        return r
    }

    internal func _continua(_ t: CMTime) -> CNDetection? {
        guard var m = _molde else {
            return nil
        }
        m._tempo = t
        return _marcar(m)
    }

    public func detection(atOrBefore time: CMTime) -> CNDetection? {
        if !_discreta {
            return _continua(time)
        }
        var melhor: CNDetection?
        for d in _deteccoes where _cnComparar(d._tempo, time) <= 0 {
            if let m = melhor, _cnComparar(d._tempo, m._tempo) <= 0 {
                continue
            }
            melhor = d
        }
        return melhor.map(_marcar)
    }

    public func detection(nearest time: CMTime) -> CNDetection? {
        if !_discreta {
            return _continua(time)
        }
        // no empate, a mais tardia (medido no macOS 27.2)
        var melhor: CNDetection?
        var dist = CMTime()
        for d in _deteccoes {
            let e = _cnDistancia(d._tempo, time)
            let c = melhor == nil ? -1 : _cnComparar(e, dist)
            if c < 0 || (c == 0 && melhor.map { _cnComparar(d._tempo, $0._tempo) > 0 } == true) {
                melhor = d
                dist = e
            }
        }
        return melhor.map(_marcar)
    }

    public func detections(in timeRange: CMTimeRange) -> [CNDetection] {
        if !_discreta {
            // a trilha contínua não tem instantes próprios: uma detecção sem tempo representa o intervalo todo
            return _continua(CMTime()).map { [$0] } ?? []
        }
        let fim = CMTimeAdd(timeRange.start, timeRange.duration)
        return _deteccoes.filter {
            _cnComparar($0._tempo, timeRange.start) >= 0 && _cnComparar($0._tempo, fim) <= 0
        }.map(_marcar)
    }

}

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNFixedDetectionTrack: CNDetectionTrack {
    internal let _disparidadeFixa: Float
    internal let _original: CNDetection?

    // foco fixo numa disparidade, sem retângulo
    public init(focusDisparity: Float) {
        _disparidadeFixa = focusDisparity
        _original = nil
        let m = CNDetection(time: CMTime(), detectionType: .fixedFocus, normalizedRect: .zero, focusDisparity: focusDisparity)
        super.init(tipo: .fixedFocus, id: _cnIDInvalido, grupo: _cnIDInvalido, usuario: true, discreta: false,
                   deteccoes: [], molde: m)
    }

    // foco fixo na disparidade e no retângulo de uma detecção
    public init(originalDetection: CNDetection) {
        _disparidadeFixa = originalDetection.focusDisparity
        _original = originalDetection
        let m = CNDetection(time: CMTime(), detectionType: .fixedFocus, normalizedRect: originalDetection.normalizedRect,
                            focusDisparity: originalDetection.focusDisparity)
        super.init(tipo: .fixedFocus, id: _cnIDInvalido, grupo: _cnIDInvalido, usuario: true, discreta: false,
                   deteccoes: [], molde: m)
    }

    public var focusDisparity: Float {
        return _disparidadeFixa
    }

    public var originalDetection: CNDetection? {
        return _original
    }

}

@_hasMissingDesignatedInitializers
@available(macOS 14.0, iOS 17.0, tvOS 17.0, *)
public class CNCustomDetectionTrack: CNDetectionTrack {
    public init(detections: [CNDetection], smooth applySmoothing: Bool) {
        let lista = applySmoothing ? _cnSuavizar(detections) : detections
        super.init(tipo: detections.first?.detectionType ?? .unknown, id: _cnIDInvalido, grupo: _cnIDInvalido,
                   usuario: true, discreta: true, deteccoes: lista, molde: nil)
    }

    public var allDetections: [CNDetection] {
        return _deteccoes.map(_marcar)
    }

}

// desvio da gaussiana, em detecções, que reproduz a suavização do macOS 27.2 (erro < 2e-4 numa rampa de teste)
internal let _cnSigmaSuavizacao = 7.42

// média ponderada gaussiana da disparidade ao longo da ordem das detecções; retângulo e tempo ficam como estão
internal func _cnSuavizar(_ ds: [CNDetection]) -> [CNDetection] {
    guard ds.count > 1 else {
        return ds
    }
    let s2 = 2 * _cnSigmaSuavizacao * _cnSigmaSuavizacao
    var saida = ds
    for i in ds.indices {
        var soma = 0.0, peso = 0.0
        for j in ds.indices where ds[j].focusDisparity.isFinite {
            let d = Double(i - j)
            let w = exp(-d * d / s2)
            soma += w * Double(ds[j].focusDisparity)
            peso += w
        }
        if peso > 0 {
            saida[i]._disparidade = Float(soma / peso)
        }
    }
    return saida
}

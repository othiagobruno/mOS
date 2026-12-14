// mOS — Charts.framework, onda 13: o Chart3D (macOS 26+), a pose da câmera (Chart3DPose), a projeção, o estilo de
// desenho e os modificadores de View deles. Assinaturas do Charts.swiftinterface do MacOSX.sdk; código do mOS. O
// conteúdo (marcas, superfícies e modificadores 3D) está em ChartsOnda13Conteudo3D.swift.
//
// O desenho: os três eixos viram o cubo [-1, 1]³ (categorias em faixas iguais, números e datas lineares, com o
// domínio arredondado a passos "redondos" ou o do chartXScale/chartYScale/chartZScale). A pose gira o cubo (azimute
// em volta do eixo y, inclinação em volta do x) e a câmera projeta na tela, ortográfica ou em perspectiva. As paredes
// do fundo, as grades, os símbolos (esfera, cubo, cilindro, cone), as regras, os paralelepípedos dos RectangleMark e
// os quadriláteros das superfícies viram polígonos ordenados pela profundidade (algoritmo do pintor) e pintados com
// uma luz direcional (difusa + brilho, pelo metalness e pelo roughness). No estilo .flat a luz não entra.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - pose, projeção e estilo

/// A orientação da câmera de um Chart3D: azimute (volta em torno do eixo y) e inclinação (de -90° a 90°).
@available(macOS 26.0, iOS 26.0, *)
public struct Chart3DPose: Hashable {
    internal var _az: Double
    internal var _inc: Double

    internal init(_az: Double, _inc: Double) {
        self._az = _az
        self._inc = min(max(_inc, -.pi / 2), .pi / 2)
    }

    public init(azimuth: Angle2D, inclination: Angle2D) {
        self.init(_az: azimuth.radians, _inc: inclination.radians)
    }

    /// um pouco pela direita e de cima
    public static var `default`: Chart3DPose { Chart3DPose(_az: -.pi / 6, _inc: .pi / 9) }
    public static var front: Chart3DPose { Chart3DPose(_az: 0, _inc: 0) }
    public static var back: Chart3DPose { Chart3DPose(_az: .pi, _inc: 0) }
    public static var top: Chart3DPose { Chart3DPose(_az: 0, _inc: .pi / 2) }
    public static var bottom: Chart3DPose { Chart3DPose(_az: 0, _inc: -.pi / 2) }
    public static var left: Chart3DPose { Chart3DPose(_az: .pi / 2, _inc: 0) }
    public static var right: Chart3DPose { Chart3DPose(_az: -.pi / 2, _inc: 0) }

    public static func == (a: Chart3DPose, b: Chart3DPose) -> Bool {
        a._az == b._az && a._inc == b._inc
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_az)
        hasher.combine(_inc)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DPose {
    public var azimuth: Angle2D { Angle2D(radians: _az) }
    public var inclination: Angle2D { Angle2D(radians: _inc) }
}

/// A projeção da câmera: ortográfica (o tamanho não muda com a distância) ou em perspectiva.
@available(macOS 26.0, iOS 26.0, *)
public struct Chart3DCameraProjection: Hashable {
    internal var _perspectiva: Bool?

    internal init(_perspectiva: Bool?) { self._perspectiva = _perspectiva }

    public static var orthographic: Chart3DCameraProjection { Chart3DCameraProjection(_perspectiva: false) }
    public static var perspective: Chart3DCameraProjection { Chart3DCameraProjection(_perspectiva: true) }
    /// numa janela do Mac, a ortográfica
    public static var automatic: Chart3DCameraProjection { Chart3DCameraProjection(_perspectiva: nil) }

    public static func == (a: Chart3DCameraProjection, b: Chart3DCameraProjection) -> Bool {
        a._perspectiva == b._perspectiva
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_perspectiva)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

/// O estilo de desenho: plano (cores chapadas) ou volumétrico (com luz e sombreado).
@available(macOS 26.0, iOS 26.0, *)
public struct Chart3DRenderingStyle: Hashable {
    internal var _volumetrico: Bool?

    internal init(_volumetrico: Bool?) { self._volumetrico = _volumetrico }

    /// volumétrico
    public static var automatic: Chart3DRenderingStyle { Chart3DRenderingStyle(_volumetrico: nil) }
    public static var flat: Chart3DRenderingStyle { Chart3DRenderingStyle(_volumetrico: false) }
    public static var volumetric: Chart3DRenderingStyle { Chart3DRenderingStyle(_volumetrico: true) }

    public static func == (a: Chart3DRenderingStyle, b: Chart3DRenderingStyle) -> Bool {
        a._volumetrico == b._volumetrico
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_volumetrico)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

// MARK: - ambiente

internal struct _C3DAmbiente {
    var pose: Chart3DPose? = nil
    var poseLigada: Binding<Chart3DPose>? = nil
    var projecao = Chart3DCameraProjection.automatic
    var estilo = Chart3DRenderingStyle.automatic
}

internal struct _C3DAmbienteChave: EnvironmentKey {
    static var defaultValue: _C3DAmbiente { _C3DAmbiente() }
}

extension EnvironmentValues {
    internal var _c3dAmbiente: _C3DAmbiente {
        get { self[_C3DAmbienteChave.self] }
        set { self[_C3DAmbienteChave.self] = newValue }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension View {
    /// a pose fica ligada: o arrasto sobre o gráfico gira a câmera e escreve a pose nova
    @MainActor @preconcurrency public func chart3DPose(_ pose: Binding<Chart3DPose>) -> some View {
        transformEnvironment(\._c3dAmbiente) { $0.poseLigada = pose; $0.pose = nil }
    }

    /// a pose fixa: o gráfico não gira com o arrasto
    nonisolated public func chart3DPose(_ pose: Chart3DPose) -> some View {
        transformEnvironment(\._c3dAmbiente) { $0.pose = pose; $0.poseLigada = nil }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension View {
    nonisolated public func chart3DCameraProjection(_ projection: Chart3DCameraProjection = .automatic) -> some View {
        transformEnvironment(\._c3dAmbiente) { $0.projecao = projection }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension View {
    @MainActor @preconcurrency public func chart3DRenderingStyle(_ style: Chart3DRenderingStyle) -> some View {
        transformEnvironment(\._c3dAmbiente) { $0.estilo = style }
    }
}

// MARK: - Chart3D

/// Um gráfico em três dimensões.
@available(macOS 26.0, iOS 26.0, *)
@MainActor @preconcurrency public struct Chart3D<Content>: View where Content: Chart3DContent {
    internal var _conteudo: Content

    @MainActor @preconcurrency public init(@Chart3DContentBuilder content: () -> Content) {
        _conteudo = content()
    }

    internal init(_conteudo: Content) { self._conteudo = _conteudo }

    @MainActor @preconcurrency public var body: some View {
        let k = _C3DColetor()
        Content._collectChart3DContent(content: _conteudo, inputs: _Chart3DContentCollectInputs(_coletor: k))
        return _C3DVista(marcas: k.marcas)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3D {
    nonisolated public init<Data, C>(_ data: Data, @Chart3DContentBuilder content: @escaping (Data.Element) -> C) where Content == ForEach<Data, Data.Element.ID, C>, Data: RandomAccessCollection, C: Chart3DContent, Data.Element: Identifiable {
        _conteudo = ForEach<Data, Data.Element.ID, C>._c3d(data, content: content)
    }

    nonisolated public init<Data, ID, C>(_ data: Data, id: KeyPath<Data.Element, ID>, @Chart3DContentBuilder content: @escaping (Data.Element) -> C) where Content == ForEach<Data, ID, C>, Data: RandomAccessCollection, ID: Hashable, C: Chart3DContent {
        _conteudo = ForEach<Data, ID, C>._c3d(data, id: id, content: content)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3D: @unchecked Sendable {}

// MARK: - geometria

internal struct _C3DV {
    var x: Double, y: Double, z: Double

    init(_ x: Double, _ y: Double, _ z: Double) { self.x = x; self.y = y; self.z = z }

    static func + (a: _C3DV, b: _C3DV) -> _C3DV { _C3DV(a.x + b.x, a.y + b.y, a.z + b.z) }
    static func - (a: _C3DV, b: _C3DV) -> _C3DV { _C3DV(a.x - b.x, a.y - b.y, a.z - b.z) }
    static func * (a: _C3DV, k: Double) -> _C3DV { _C3DV(a.x * k, a.y * k, a.z * k) }
    func ponto(_ b: _C3DV) -> Double { x * b.x + y * b.y + z * b.z }
    func vetorial(_ b: _C3DV) -> _C3DV { _C3DV(y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x) }
    var normalizado: _C3DV {
        let n = (x * x + y * y + z * z).squareRoot()
        return n > 0 ? self * (1 / n) : self
    }

    /// gira pelo quatérnio unitário (x, y, z, w)
    func girado(_ q: (Double, Double, Double, Double)?) -> _C3DV {
        guard let q else { return self }
        let u = _C3DV(q.0, q.1, q.2), w = q.3
        let t = u.vetorial(self) * 2
        return self + t * w + u.vetorial(t)
    }
}

/// A câmera: gira o cubo pela pose e projeta na tela.
internal struct _C3DCamera {
    let ca: Double, sa: Double, ci: Double, si: Double
    let perspectiva: Bool
    let escala: Double
    let centro: CGPoint
    static let distancia = 5.0

    init(pose: Chart3DPose, perspectiva: Bool, tamanho: CGSize) {
        ca = cos(pose._az); sa = sin(pose._az)
        ci = cos(pose._inc); si = sin(pose._inc)
        self.perspectiva = perspectiva
        // a diagonal do cubo (2√3) cabe no lado menor, com margem para os rótulos
        escala = Double(min(tamanho.width, tamanho.height)) / 2 / 1.95
        centro = CGPoint(x: tamanho.width / 2, y: tamanho.height / 2)
    }

    /// do espaço do gráfico para o da câmera (x para a direita, y para cima, z para quem olha)
    func girar(_ p: _C3DV) -> _C3DV {
        let x1 = p.x * ca + p.z * sa
        let z1 = -p.x * sa + p.z * ca
        return _C3DV(x1, p.y * ci - z1 * si, p.y * si + z1 * ci)
    }

    func fator(_ zc: Double) -> Double {
        perspectiva ? _C3DCamera.distancia / max(_C3DCamera.distancia - zc, 0.5) : 1
    }

    func tela(_ c: _C3DV) -> CGPoint {
        let f = fator(c.z)
        return CGPoint(x: centro.x + CGFloat(c.x * escala * f), y: centro.y - CGFloat(c.y * escala * f))
    }

    func projetar(_ p: _C3DV) -> CGPoint { tela(girar(p)) }
}

// MARK: - eixos

/// Um eixo do cubo: o domínio e as posições normalizadas em [-1, 1].
internal struct _C3DEixo {
    var especie: _CEscala.Especie = .numero
    var categorias: [_CV] = []
    var lo = -1.0
    var hi = 1.0
    var passo = 0.5

    /// a posição normalizada de um valor
    func n(_ v: _CV) -> Double? {
        if especie == .categoria {
            guard let i = categorias.firstIndex(of: v) else { return nil }
            return -1 + 2 * (Double(i) + 0.5) / Double(max(categorias.count, 1))
        }
        guard let c = v.continuo else { return nil }
        return n(c)
    }

    func n(_ c: Double) -> Double {
        hi != lo ? (c - lo) / (hi - lo) * 2 - 1 : 0
    }

    /// o valor contínuo de uma posição normalizada
    func valor(_ t: Double) -> Double { lo + (t + 1) / 2 * (hi - lo) }

    /// meia largura de uma faixa de categoria, em unidades normalizadas
    var meiaFaixa: Double { especie == .categoria ? 1 / Double(max(categorias.count, 1)) : 0.04 }

    /// as marcas de graduação: posição normalizada e texto
    var graduacoes: [(Double, String)] {
        if especie == .categoria {
            return categorias.compactMap { c in n(c).map { ($0, _c3dTexto(c)) } }
        }
        guard passo > 0, hi > lo else { return [] }
        var r: [(Double, String)] = []
        var v = (lo / passo).rounded(.up) * passo
        while v <= hi + passo * 1e-6 && r.count < 12 {
            let texto: String
            if especie == .data {
                texto = _cRotuloData(Date(timeIntervalSinceReferenceDate: v), _c3dComponenteData(passo))
            } else {
                texto = _c3dNumero(v, passo: passo)
            }
            r.append((n(v), texto))
            v += passo
        }
        return r
    }

    static func montar(_ vistos: [_CV], dominio: _CDominio?) -> _C3DEixo {
        var e = _C3DEixo()
        var valores = vistos
        if case let .lista(l)? = dominio { valores = l }
        if valores.contains(where: { $0.ehTexto }) {
            e.especie = .categoria
            for v in valores where !e.categorias.contains(v) { e.categorias.append(v) }
            return e
        }
        e.especie = valores.contains(where: { $0.ehData }) ? .data : .numero
        if case let .intervalo(a, b)? = dominio, let x = a.continuo, let y = b.continuo, x != y {
            e.lo = min(x, y); e.hi = max(x, y)
            e.passo = _c3dPasso(e.hi - e.lo)
            return e
        }
        let nums = valores.compactMap { $0.continuo }.filter { $0.isFinite }
        guard var lo = nums.min(), var hi = nums.max() else { return e }
        var incluiZero = e.especie == .numero
        if case let .automatico(z, _, _)? = dominio, let z { incluiZero = z }
        if incluiZero && e.especie == .numero { lo = min(lo, 0); hi = max(hi, 0) }
        if lo == hi { lo -= 1; hi += 1 }
        let p = _c3dPasso(hi - lo)
        if e.especie == .numero {
            lo = (lo / p).rounded(.down) * p
            hi = (hi / p).rounded(.up) * p
        }
        e.lo = lo; e.hi = hi; e.passo = p
        return e
    }
}

/// Um passo "redondo" (1, 2 ou 5 × 10ⁿ) para umas 5 graduações.
internal func _c3dPasso(_ faixa: Double) -> Double {
    guard faixa > 0, faixa.isFinite else { return 1 }
    let bruto = faixa / 5
    let mag = pow(10, (log10(bruto)).rounded(.down))
    let r = bruto / mag
    let f: Double = r < 1.5 ? 1 : r < 3 ? 2 : r < 7 ? 5 : 10
    return f * mag
}

/// a unidade de calendário que o rótulo de uma graduação de data mostra, pelo passo em segundos
internal func _c3dComponenteData(_ passo: Double) -> Calendar.Component {
    if passo >= 86_400 * 300 { return .year }
    if passo >= 86_400 * 25 { return .month }
    if passo >= 86_400 { return .day }
    if passo >= 3_600 { return .hour }
    return .minute
}

internal func _c3dNumero(_ v: Double, passo: Double) -> String {
    if passo >= 1, abs(v) < 1e15 { return String(Int(v.rounded())) }
    let casas = max(0, Int(-(log10(passo)).rounded(.down)))
    return String(format: "%.\(casas)f", v)
}

internal func _c3dTexto(_ v: _CV) -> String {
    switch v {
    case let .texto(s): return s
    case let .numero(d): return _c3dNumero(d, passo: d == d.rounded() ? 1 : 0.01)
    case let .data(d):
        return _cRotuloData(d, .day)
    }
}

// MARK: - cor e luz

internal let _c3dGradientePadrao = Gradient(colors: [.blue, .cyan, .green, .yellow, .orange, .red])

/// a direção da luz, no espaço da câmera (de cima, da esquerda e da frente)
private let _c3dLuzDir = _C3DV(-0.35, 0.6, 0.72).normalizado

/// A cor com a luz: difusa (Lambert) e um brilho especular que o metalness fortalece e o roughness espalha.
internal func _c3dIluminar(_ base: Color, normal nv: _C3DV, metalico: Double, aspereza: Double, volumetrico: Bool) -> Color {
    guard volumetrico else { return base }
    let n = nv.z < 0 ? nv * -1 : nv
    let difusa = max(0, n.ponto(_c3dLuzDir))
    let meio = (_c3dLuzDir + _C3DV(0, 0, 1)).normalizado
    let expoente = 4 + (1 - aspereza) * 60
    let brilho = pow(max(0, n.ponto(meio)), expoente) * (0.08 + 0.7 * metalico) * (1 - 0.75 * aspereza)
    let k = Float((0.4 + 0.6 * difusa) * (1 - 0.35 * metalico))
    let b = Float(brilho)
    var c = base.resolve(in: EnvironmentValues())
    c.linearRed = min(c.linearRed * k + b, 1)
    c.linearGreen = min(c.linearGreen * k + b, 1)
    c.linearBlue = min(c.linearBlue * k + b, 1)
    return Color(c)
}

/// Mistura duas cores (t de 0 a 1), no espaço linear.
internal func _c3dMisturar(_ a: Color, _ b: Color, _ t: Double) -> Color {
    let ca = a.resolve(in: EnvironmentValues()), cb = b.resolve(in: EnvironmentValues())
    let f = Float(min(max(t, 0), 1))
    var c = ca
    c.linearRed = ca.linearRed + (cb.linearRed - ca.linearRed) * f
    c.linearGreen = ca.linearGreen + (cb.linearGreen - ca.linearGreen) * f
    c.linearBlue = ca.linearBlue + (cb.linearBlue - ca.linearBlue) * f
    c.opacity = ca.opacity + (cb.opacity - ca.opacity) * f
    return Color(c)
}

// MARK: - primitivas de desenho

/// Um polígono, uma linha ou um texto na tela, com a profundidade para a ordem do pintor.
internal struct _C3DPrim {
    enum Tipo {
        case poligono(Path, AnyShapeStyle)
        case linha(Path, AnyShapeStyle, CGFloat)
        case esfera(CGPoint, CGFloat, Color, Color, Color, Bool)
        case texto(Text, CGPoint)
    }
    var tipo: Tipo
    var prof: Double

    var vista: AnyView {
        switch tipo {
        case let .poligono(p, e):
            return AnyView(p.fill(e).overlay(p.stroke(e, lineWidth: 0.5)))
        case let .linha(p, e, l):
            return AnyView(p.stroke(e, style: StrokeStyle(lineWidth: l, lineCap: .round)))
        case let .esfera(c, r, claro, base, escuro, volumetrico):
            // o círculo no próprio quadro, para o centro do gradiente ser relativo a ele
            if !volumetrico { return AnyView(Circle().fill(base).frame(width: 2 * r, height: 2 * r).position(c)) }
            let g = RadialGradient(gradient: Gradient(stops: [.init(color: claro, location: 0), .init(color: base, location: 0.45), .init(color: escuro, location: 1)]),
                                   center: UnitPoint(x: 0.35, y: 0.3), startRadius: 0, endRadius: r * 1.6)
            return AnyView(Circle().fill(g).frame(width: 2 * r, height: 2 * r).position(c))
        case let .texto(t, p):
            return AnyView(t.font(.system(size: 10)).foregroundStyle(Color.secondary).fixedSize().position(p))
        }
    }
}

// MARK: - a vista

internal struct _C3DVista: View {
    let marcas: [_C3DMarca]
    @Environment(\._c3dAmbiente) private var _amb
    @Environment(\._cConfig) private var _cfg
    @State private var _poseInterna: Chart3DPose? = nil
    @State private var _poseInicio: Chart3DPose? = nil

    var body: some View {
        GeometryReader { geo in
            self._quadro(geo.size)
        }
    }

    private var _pose: Chart3DPose {
        if let p = _amb.poseLigada { return p.wrappedValue }
        return _amb.pose ?? _poseInterna ?? .default
    }

    private func _quadro(_ tamanho: CGSize) -> AnyView {
        let legenda = _legenda()
        let alturaLegenda: CGFloat = legenda.isEmpty ? 0 : 22
        let area = CGSize(width: tamanho.width, height: max(tamanho.height - alturaLegenda, 1))
        let prims = _primitivas(area)
        let desenho = ZStack(alignment: .topLeading) {
            ForEach(0..<prims.count, id: \.self) { i in prims[i].vista }
        }
        .frame(width: area.width, height: area.height, alignment: .topLeading)
        .contentShape(Rectangle())
        let comGesto: AnyView
        if _amb.pose != nil && _amb.poseLigada == nil {
            comGesto = AnyView(desenho)
        } else {
            let ligada = _amb.poseLigada
            let interna = $_poseInterna, inicio = $_poseInicio
            let atual = _pose
            let arrasto = DragGesture(minimumDistance: 1)
                .onChanged { v in
                    let ini = inicio.wrappedValue ?? atual
                    if inicio.wrappedValue == nil { inicio.wrappedValue = ini }
                    let nova = Chart3DPose(_az: ini._az + Double(v.translation.width) * 0.01,
                                           _inc: ini._inc + Double(v.translation.height) * 0.01)
                    if let ligada { ligada.wrappedValue = nova } else { interna.wrappedValue = nova }
                }
                .onEnded { _ in inicio.wrappedValue = nil }
            comGesto = AnyView(desenho.gesture(arrasto))
        }
        if legenda.isEmpty { return comGesto }
        return AnyView(VStack(spacing: 4) {
            comGesto
            HStack(spacing: 10) {
                ForEach(0..<legenda.count, id: \.self) { i in
                    HStack(spacing: 4) {
                        Circle().fill(legenda[i].1).frame(width: 8, height: 8)
                        Text(verbatim: legenda[i].0).font(.system(size: 10)).foregroundStyle(Color.secondary)
                    }
                }
            }
            .frame(height: alturaLegenda - 4)
        })
    }

    /// as categorias do foregroundStyle(by:), na ordem em que aparecem
    private var _categoriasEstilo: [_CV] {
        var r: [_CV] = []
        for m in marcas { if let v = m.estado.estiloPor, !r.contains(v) { r.append(v) } }
        return r
    }

    private func _legenda() -> [(String, Color)] {
        _categoriasEstilo.enumerated().map { (i, v) in (_c3dTexto(v), _cPaleta[i % _cPaleta.count]) }
    }

    private func _corBase(_ m: _C3DMarca, _ categorias: [_CV]) -> Color {
        if let c = m.estado.cor { return c }
        if let v = m.estado.estiloPor, let i = categorias.firstIndex(of: v) { return _cPaleta[i % _cPaleta.count] }
        return _cPaleta[0]
    }

    // MARK: montagem das primitivas

    private func _primitivas(_ tamanho: CGSize) -> [_C3DPrim] {
        let amb = _amb
        let volumetrico = amb.estilo._volumetrico ?? true
        let cam = _C3DCamera(pose: _pose, perspectiva: amb.projecao._perspectiva ?? false, tamanho: tamanho)
        let categorias = _categoriasEstilo

        // os domínios: os valores das marcas; a superfície amostra sobre x e z e acrescenta os y que der
        var vx: [_CV] = [], vy: [_CV] = [], vz: [_CV] = []
        func juntar(_ c: _CCanal?, _ l: inout [_CV]) {
            if case let .valor(v, f, _)? = c { l.append(v); if let f { l.append(f) } }
        }
        for m in marcas where m.tipo != .superficie {
            juntar(m.x, &vx); juntar(m.y, &vy); juntar(m.z, &vz)
        }
        let ex = _C3DEixo.montar(vx, dominio: _cfg.escalaX.dominio)
        let ez = _C3DEixo.montar(vz, dominio: _cfg.escalaZ.dominio)
        let grade = 28
        var superficies: [(marca: _C3DMarca, ys: [[Double]])] = []
        for m in marcas where m.tipo == .superficie {
            guard let f = m.funcao else { continue }
            var ys: [[Double]] = []
            for i in 0...grade {
                var linha: [Double] = []
                let xv = ex.especie == .categoria ? -1 + 2 * Double(i) / Double(grade) : ex.valor(-1 + 2 * Double(i) / Double(grade))
                for j in 0...grade {
                    let zv = ez.especie == .categoria ? -1 + 2 * Double(j) / Double(grade) : ez.valor(-1 + 2 * Double(j) / Double(grade))
                    let y = f(xv, zv)
                    linha.append(y)
                    if y.isFinite { vy.append(.numero(y)) }
                }
                ys.append(linha)
            }
            superficies.append((m, ys))
        }
        let ey = _C3DEixo.montar(vy, dominio: _cfg.escalaY.dominio)

        var prims: [_C3DPrim] = []
        _paredes(cam, ex, ey, ez, &prims)

        for m in marcas {
            switch m.tipo {
            case .ponto: _ponto(m, cam, ex, ey, ez, categorias, volumetrico, &prims)
            case .regra: _regra(m, cam, ex, ey, ez, categorias, &prims)
            case .retangulo: _caixa(m, cam, ex, ey, ez, categorias, volumetrico, &prims)
            case .superficie: break
            }
        }
        for (m, ys) in superficies {
            _superficie(m, ys, grade, cam, ey, volumetrico, &prims)
        }
        prims.sort { $0.prof < $1.prof }
        _rotulos(cam, ex, ey, ez, superficies.first?.marca.rotulos, &prims)
        return prims
    }

    /// as três paredes do fundo (as que olham para longe da câmera), com as grades
    private func _paredes(_ cam: _C3DCamera, _ ex: _C3DEixo, _ ey: _C3DEixo, _ ez: _C3DEixo, _ prims: inout [_C3DPrim]) {
        let fundo = AnyShapeStyle(Color.gray.opacity(0.07))
        let linha = AnyShapeStyle(Color.gray.opacity(0.35))
        let gx = ex.graduacoes.map { $0.0 }, gy = ey.graduacoes.map { $0.0 }, gz = ez.graduacoes.map { $0.0 }
        // (normal, função que leva (u, v) do plano para o cubo, graduações de u e de v)
        let faces: [(_C3DV, (Double, Double) -> _C3DV, [Double], [Double])] = [
            (_C3DV(1, 0, 0), { u, v in _C3DV(1, u, v) }, gy, gz),
            (_C3DV(-1, 0, 0), { u, v in _C3DV(-1, u, v) }, gy, gz),
            (_C3DV(0, 1, 0), { u, v in _C3DV(u, 1, v) }, gx, gz),
            (_C3DV(0, -1, 0), { u, v in _C3DV(u, -1, v) }, gx, gz),
            (_C3DV(0, 0, 1), { u, v in _C3DV(u, v, 1) }, gx, gy),
            (_C3DV(0, 0, -1), { u, v in _C3DV(u, v, -1) }, gx, gy),
        ]
        for (normal, plano, gu, gv) in faces where cam.girar(normal).z < -1e-6 {
            var p = Path()
            let cantos = [plano(-1, -1), plano(1, -1), plano(1, 1), plano(-1, 1)].map { cam.projetar($0) }
            p.addLines(cantos)
            p.closeSubpath()
            prims.append(_C3DPrim(tipo: .poligono(p, fundo), prof: -100))
            var g = Path()
            for u in gu { g.move(to: cam.projetar(plano(u, -1))); g.addLine(to: cam.projetar(plano(u, 1))) }
            for v in gv { g.move(to: cam.projetar(plano(-1, v))); g.addLine(to: cam.projetar(plano(1, v))) }
            var borda = Path()
            borda.addLines(cantos)
            borda.closeSubpath()
            prims.append(_C3DPrim(tipo: .linha(g, linha, 0.5), prof: -99))
            prims.append(_C3DPrim(tipo: .linha(borda, AnyShapeStyle(Color.gray.opacity(0.5)), 0.75), prof: -99))
        }
    }

    /// a posição normalizada de um canal (o meio de uma faixa de unidade de data)
    private func _pos(_ c: _CCanal?, _ e: _C3DEixo) -> Double? {
        guard case let .valor(v, f, unidade)? = c else { return nil }
        if unidade, let f, let a = e.n(v), let b = e.n(f) { return (a + b) / 2 }
        return e.n(v)
    }

    private func _ponto(_ m: _C3DMarca, _ cam: _C3DCamera, _ ex: _C3DEixo, _ ey: _C3DEixo, _ ez: _C3DEixo, _ categorias: [_CV], _ volumetrico: Bool, _ prims: inout [_C3DPrim]) {
        guard let x = _pos(m.x, ex), let y = _pos(m.y, ey), let z = _pos(m.z, ez) else { return }
        let centro = _C3DV(x, y, z)
        let c = cam.girar(centro)
        let base = _corBase(m, categorias)
        let diametro = Double(m.estado.tamanho ?? 10)
        let forma = m.estado.forma ?? .esfera
        if forma == .esfera {
            let r = CGFloat(diametro / 2 * cam.fator(c.z))
            if let estilo = m.estado.estilo, m.estado.cor == nil {
                let circulo = Path(ellipseIn: CGRect(x: cam.tela(c).x - r, y: cam.tela(c).y - r, width: 2 * r, height: 2 * r))
                prims.append(_C3DPrim(tipo: .poligono(circulo, estilo), prof: c.z))
                return
            }
            let met = m.estado.metalico, asp = m.estado.aspereza
            let claro = _c3dMisturar(base, .white, 0.15 + 0.5 * (1 - asp) + 0.2 * met)
            let escuro = _c3dMisturar(base, .black, 0.35 + 0.25 * met)
            prims.append(_C3DPrim(tipo: .esfera(cam.tela(c), r, claro, base, escuro, volumetrico), prof: c.z))
            return
        }
        // os sólidos: o raio no espaço do cubo, para que o diâmetro na tela dê o pedido
        let h = diametro / 2 / cam.escala
        for face in _c3dMalha(forma) {
            let pts = face.map { centro + ($0 * h).girado(m.estado.rotacao) }
            _face(pts, cam: cam, base: base, estilo: m.estado.cor == nil ? m.estado.estilo : nil, estado: m.estado, volumetrico: volumetrico, prims: &prims)
        }
    }

    /// um polígono do mundo: corta o verso, sombreia pela normal e entra na fila do pintor
    private func _face(_ pts: [_C3DV], cam: _C3DCamera, base: Color, estilo: AnyShapeStyle?, estado: _C3DEstado, volumetrico: Bool, duasFaces: Bool = false, prims: inout [_C3DPrim]) {
        guard pts.count >= 3 else { return }
        let v = pts.map { cam.girar($0) }
        let normal = (v[1] - v[0]).vetorial(v[2] - v[0]).normalizado
        if !duasFaces && normal.z <= 0 { return }
        var p = Path()
        p.addLines(v.map { cam.tela($0) })
        p.closeSubpath()
        let prof = v.reduce(0) { $0 + $1.z } / Double(v.count)
        let cor: AnyShapeStyle = estilo ?? AnyShapeStyle(_c3dIluminar(base, normal: normal, metalico: estado.metalico, aspereza: estado.aspereza, volumetrico: volumetrico))
        prims.append(_C3DPrim(tipo: .poligono(p, cor), prof: prof))
    }

    private func _regra(_ m: _C3DMarca, _ cam: _C3DCamera, _ ex: _C3DEixo, _ ey: _C3DEixo, _ ez: _C3DEixo, _ categorias: [_CV], _ prims: inout [_C3DPrim]) {
        // cada eixo: a faixa dada (valor e fim), o eixo inteiro (sem valor) ou o ponto
        func faixa(_ c: _CCanal?, _ e: _C3DEixo) -> (Double, Double)? {
            switch c {
            case let .valor(v, f, _)?:
                guard let a = e.n(v) else { return nil }
                if let f, let b = e.n(f) { return (a, b) }
                return (a, a)
            default: return (-1, 1)
            }
        }
        guard let fx = faixa(m.x, ex), var fy = faixa(m.y, ey), let fz = faixa(m.z, ez) else { return }
        // os três pontuais: a regra desce do chão até o ponto (como um alfinete)
        if fx.0 == fx.1 && fy.0 == fy.1 && fz.0 == fz.1 { fy = (-1, fy.1) }
        let a = _C3DV(fx.0, fy.0, fz.0), b = _C3DV(fx.1, fy.1, fz.1)
        let ca = cam.girar(a), cb = cam.girar(b)
        var p = Path()
        p.move(to: cam.tela(ca))
        p.addLine(to: cam.tela(cb))
        let estilo = m.estado.cor.map { AnyShapeStyle($0) } ?? m.estado.estilo ?? AnyShapeStyle(_corBase(m, categorias))
        let largura = CGFloat(m.estado.tamanho ?? 2)
        prims.append(_C3DPrim(tipo: .linha(p, estilo, largura), prof: (ca.z + cb.z) / 2))
    }

    private func _caixa(_ m: _C3DMarca, _ cam: _C3DCamera, _ ex: _C3DEixo, _ ey: _C3DEixo, _ ez: _C3DEixo, _ categorias: [_CV], _ volumetrico: Bool, _ prims: inout [_C3DPrim]) {
        func faixa(_ c: _CCanal?, _ e: _C3DEixo) -> (Double, Double)? {
            switch c {
            case let .valor(v, f, _)?:
                guard let a = e.n(v) else { return nil }
                if let f, let b = e.n(f) { return (min(a, b), max(a, b)) }
                let h = e.meiaFaixa * (e.especie == .categoria ? 0.8 : 1)
                return (a - h, a + h)
            default: return (-1, 1)
            }
        }
        guard let fx = faixa(m.x, ex), let fy = faixa(m.y, ey), let fz = faixa(m.z, ez) else { return }
        let base = _corBase(m, categorias)
        let estilo = m.estado.cor == nil ? m.estado.estilo : nil
        for face in _c3dMalha(.cubo) {
            let pts = face.map { p in
                _C3DV(p.x < 0 ? fx.0 : fx.1, p.y < 0 ? fy.0 : fy.1, p.z < 0 ? fz.0 : fz.1)
            }
            _face(pts, cam: cam, base: base, estilo: estilo, estado: m.estado, volumetrico: volumetrico, prims: &prims)
        }
    }

    private func _superficie(_ m: _C3DMarca, _ ys: [[Double]], _ grade: Int, _ cam: _C3DCamera, _ ey: _C3DEixo, _ volumetrico: Bool, _ prims: inout [_C3DPrim]) {
        func p(_ i: Int, _ j: Int) -> _C3DV? {
            let y = ys[i][j]
            guard y.isFinite else { return nil }
            return _C3DV(-1 + 2 * Double(i) / Double(grade), ey.n(y), -1 + 2 * Double(j) / Double(grade))
        }
        let modo: _C3DSuperficie? = m.estado.superficie ?? (m.estado.cor == nil && m.estado.estilo == nil ? .altura(nil, nil) : nil)
        for i in 0..<grade {
            for j in 0..<grade {
                guard let a = p(i, j), let b = p(i + 1, j), let c = p(i + 1, j + 1), let d = p(i, j + 1) else { continue }
                // a normal no mundo, apontando para cima (a superfície se vê dos dois lados)
                var nm = (d - a).vetorial(b - a).normalizado
                if nm.y < 0 { nm = nm * -1 }
                let yMedio = (ys[i][j] + ys[i + 1][j] + ys[i + 1][j + 1] + ys[i][j + 1]) / 4
                var base: Color
                switch modo {
                case let .altura(g, faixa)?:
                    let lo = faixa.map { Double($0.lowerBound) } ?? ey.lo
                    let hi = faixa.map { Double($0.upperBound) } ?? ey.hi
                    base = _cCorDoGradiente(g ?? _c3dGradientePadrao, hi != lo ? (yMedio - lo) / (hi - lo) : 0.5)
                case .normal?:
                    base = Color(red: (nm.x + 1) / 2, green: (nm.y + 1) / 2, blue: (nm.z + 1) / 2)
                case nil:
                    base = m.estado.cor ?? _cPaleta[0]
                }
                let estilo = (modo == nil && m.estado.cor == nil) ? m.estado.estilo : nil
                _face([a, b, c, d], cam: cam, base: base, estilo: estilo, estado: m.estado, volumetrico: volumetrico, duasFaces: true, prims: &prims)
            }
        }
    }

    /// as graduações nas arestas do chão e numa aresta vertical, e os nomes dos eixos de uma superfície
    private func _rotulos(_ cam: _C3DCamera, _ ex: _C3DEixo, _ ey: _C3DEixo, _ ez: _C3DEixo, _ nomes: (x: Text, y: Text, z: Text)?, _ prims: inout [_C3DPrim]) {
        // a aresta da frente: o lado (±1) mais perto da câmera
        let zFrente: Double = cam.girar(_C3DV(0, -1, 1)).z >= cam.girar(_C3DV(0, -1, -1)).z ? 1 : -1
        let xFrente: Double = cam.girar(_C3DV(1, -1, 0)).z >= cam.girar(_C3DV(-1, -1, 0)).z ? 1 : -1
        let afasta = 0.18
        for (t, s) in ex.graduacoes {
            prims.append(_C3DPrim(tipo: .texto(Text(verbatim: s), cam.projetar(_C3DV(t, -1 - afasta * 0.6, zFrente * (1 + afasta)))), prof: 1000))
        }
        for (t, s) in ez.graduacoes {
            prims.append(_C3DPrim(tipo: .texto(Text(verbatim: s), cam.projetar(_C3DV(xFrente * (1 + afasta), -1 - afasta * 0.6, t))), prof: 1000))
        }
        // o y na aresta vertical mais à esquerda na tela
        var canto = _C3DV(-1, 0, -1)
        var menor = CGFloat.infinity
        for cx in [-1.0, 1.0] { for cz in [-1.0, 1.0] {
            let p = cam.projetar(_C3DV(cx, 0, cz))
            if p.x < menor { menor = p.x; canto = _C3DV(cx, 0, cz) }
        } }
        for (t, s) in ey.graduacoes {
            let p = cam.projetar(_C3DV(canto.x, t, canto.z))
            prims.append(_C3DPrim(tipo: .texto(Text(verbatim: s), CGPoint(x: p.x - 16, y: p.y)), prof: 1000))
        }
        if let nomes {
            prims.append(_C3DPrim(tipo: .texto(nomes.x.bold(), cam.projetar(_C3DV(0, -1 - afasta * 1.6, zFrente * (1 + afasta * 2.2)))), prof: 1001))
            prims.append(_C3DPrim(tipo: .texto(nomes.z.bold(), cam.projetar(_C3DV(xFrente * (1 + afasta * 2.2), -1 - afasta * 1.6, 0))), prof: 1001))
            let p = cam.projetar(_C3DV(canto.x, 1.15, canto.z))
            prims.append(_C3DPrim(tipo: .texto(nomes.y.bold(), p), prof: 1001))
        }
    }
}

// MARK: - malhas dos sólidos

/// As faces de um sólido de raio 1 em volta da origem, com os vértices em sentido anti-horário vistos de fora.
internal func _c3dMalha(_ forma: _C3DForma) -> [[_C3DV]] {
    switch forma {
    case .cubo, .esfera:
        let v = { (x: Double, y: Double, z: Double) in _C3DV(x, y, z) }
        return [
            [v(1, -1, -1), v(1, 1, -1), v(1, 1, 1), v(1, -1, 1)],
            [v(-1, -1, 1), v(-1, 1, 1), v(-1, 1, -1), v(-1, -1, -1)],
            [v(-1, 1, -1), v(-1, 1, 1), v(1, 1, 1), v(1, 1, -1)],
            [v(-1, -1, 1), v(-1, -1, -1), v(1, -1, -1), v(1, -1, 1)],
            [v(-1, -1, 1), v(1, -1, 1), v(1, 1, 1), v(-1, 1, 1)],
            [v(1, -1, -1), v(-1, -1, -1), v(-1, 1, -1), v(1, 1, -1)],
        ]
    case .cilindro, .cone:
        let n = 16
        let anel = (0..<n).map { k -> (Double, Double) in
            let a = 2 * Double.pi * Double(k) / Double(n)
            return (cos(a), sin(a))
        }
        var faces: [[_C3DV]] = []
        for k in 0..<n {
            let (c0, s0) = anel[k], (c1, s1) = anel[(k + 1) % n]
            if forma == .cilindro {
                faces.append([_C3DV(c0, -1, s0), _C3DV(c0, 1, s0), _C3DV(c1, 1, s1), _C3DV(c1, -1, s1)])
            } else {
                faces.append([_C3DV(c0, -1, s0), _C3DV(0, 1, 0), _C3DV(c1, -1, s1)])
            }
        }
        faces.append(anel.map { _C3DV($0.0, -1, $0.1) })
        if forma == .cilindro { faces.append(anel.reversed().map { _C3DV($0.0, 1, $0.1) }) }
        return faces
    }
}

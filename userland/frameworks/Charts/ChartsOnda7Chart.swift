// mOS — Charts.framework: a view Chart, o ChartProxy, ChartPlotContent e o desenho.
//
// O desenho é feito com views do SwiftUI do mOS: o Chart coleta as marcas (ChartsOnda7Conteudo.swift), lê a
// configuração dos modificadores pelo ambiente (ChartsOnda7Escalas.swift), calcula as escalas sobre o tamanho que o
// GeometryReader dá e monta uma ZStack com as linhas de grade, as marcas (Path preenchidos ou traçados com o estilo
// de cada uma), os símbolos, as anotações, os eixos e a legenda. As posições do ChartProxy são relativas à área do
// plot, como no macOS; a âncora plotAreaFrame vem de uma preferência escrita pela view invisível da área do plot.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - Chart

@available(macOS 13.0, iOS 16.0, *)
public struct Chart<Content>: View where Content: ChartContent {
    internal var _conteudo: Content
    @Environment(\._cConfig) internal var _config: _CConfig

    nonisolated public init(@ChartContentBuilder content: () -> Content) {
        self._conteudo = content()
    }

    nonisolated public init<Data, C>(_ data: Data, @ChartContentBuilder content: @escaping (Data.Element) -> C) where Content == ForEach<Data, Data.Element.ID, C>, Data: RandomAccessCollection, C: ChartContent, Data.Element: Identifiable {
        self._conteudo = ForEach(data, content: content)
    }

    nonisolated public init<Data, ID, C>(_ data: Data, id: KeyPath<Data.Element, ID>, @ChartContentBuilder content: @escaping (Data.Element) -> C) where Content == ForEach<Data, ID, C>, Data: RandomAccessCollection, ID: Hashable, C: ChartContent {
        self._conteudo = ForEach(data, id: id, content: content)
    }

    @usableFromInline
    internal var actualBody: some View {
        _CGrafico(marcas: _CColetor.coletar(_conteudo), config: _config)
    }

    public var body: some View {
        actualBody
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Chart: @unchecked Sendable {}

/// O conteúdo da área do plot, entregue ao bloco de chartPlotStyle.
@available(macOS 13.0, iOS 16.0, *)
public struct ChartPlotContent: View {
    internal var _vista: AnyView

    internal init(_vista: AnyView) { self._vista = _vista }

    public var body: some View { _vista }
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartPlotContent: @unchecked Sendable {}

// MARK: - âncoras

internal struct _CAncoras {
    var plot: Anchor<CGRect>? = nil
    var grafico: Anchor<CGRect>? = nil
}

internal struct _CAncorasChave: PreferenceKey {
    static var defaultValue: _CAncoras { _CAncoras() }

    static func reduce(value: inout _CAncoras, nextValue: () -> _CAncoras) {
        let n = nextValue()
        if value.plot == nil { value.plot = n.plot }
        if value.grafico == nil { value.grafico = n.grafico }
    }
}

// MARK: - escala resolvida

/// Uma escala de posição já sobre os pixels da área do plot.
internal struct _CEscala {
    enum Especie { case categoria, numero, data }
    var especie: Especie = .numero
    var categorias: [_CV] = []
    var minimo: Double = 0
    var maximo: Double = 1
    var tipo = ScaleType.linear
    /// pixels do início e do fim do domínio (no y, o início fica embaixo)
    var a: CGFloat = 0
    var b: CGFloat = 1

    var continua: Bool { especie != .categoria }

    func fracao(_ v: Double) -> Double {
        let lo = tipo._direto(minimo), hi = tipo._direto(maximo)
        guard hi != lo, lo.isFinite, hi.isFinite else { return 0.5 }
        return (tipo._direto(v) - lo) / (hi - lo)
    }

    func px(_ cv: _CV) -> CGFloat? {
        if especie == .categoria {
            guard let i = categorias.firstIndex(of: cv) else { return nil }
            return a + (CGFloat(i) + 0.5) / CGFloat(max(categorias.count, 1)) * (b - a)
        }
        guard let v = cv.continuo else { return nil }
        let t = fracao(v)
        guard t.isFinite else { return nil }
        return a + CGFloat(t) * (b - a)
    }

    var banda: CGFloat {
        abs(b - a) / CGFloat(max(categorias.count, 1))
    }

    func valor(em p: CGFloat) -> _CV? {
        guard b != a else { return nil }
        let t = Double((p - a) / (b - a))
        if especie == .categoria {
            guard !categorias.isEmpty else { return nil }
            let i = min(max(Int((t * Double(categorias.count)).rounded(.down)), 0), categorias.count - 1)
            return categorias[i]
        }
        let lo = tipo._direto(minimo), hi = tipo._direto(maximo)
        let v = tipo._inverso(lo + t * (hi - lo))
        return especie == .data ? .data(Date(timeIntervalSinceReferenceDate: v)) : .numero(v)
    }

    /// o domínio como lista de valores (categorias ou os extremos)
    var dominio: [_CV] {
        switch especie {
        case .categoria: return categorias
        case .data: return [.data(Date(timeIntervalSinceReferenceDate: minimo)), .data(Date(timeIntervalSinceReferenceDate: maximo))]
        case .numero: return [.numero(minimo), .numero(maximo)]
        }
    }
}

// MARK: - formatação dos rótulos

internal func _cFormatarNumero(_ v: Double, casas: Int) -> String {
    guard v.isFinite else { return "\(v)" }
    if casas <= 0 { return String(Int64(v.rounded())) }
    var m: Double = 1
    for _ in 0..<casas { m *= 10 }
    let r = (abs(v) * m).rounded()
    let inteiro = Int64(r / m)
    let frac = Int64(r - Double(inteiro) * m)
    var f = String(frac)
    while f.count < casas { f = "0" + f }
    return (v < 0 && r != 0 ? "-" : "") + String(inteiro) + "." + f
}

internal func _cCasas(_ passo: Double) -> Int {
    guard passo > 0, passo.isFinite, passo < 1 else { return 0 }
    var c = 0
    var p = passo
    while p < 0.999_999, c < 8 { p *= 10; c += 1 }
    return c
}

internal func _cRotuloData(_ d: Date, _ componente: Calendar.Component) -> String {
    // o Foundation do mOS (FoundationEssentials) não tem DateFormatter nem os nomes dos meses: os rótulos de data
    // são numéricos
    let c = Calendar.current.dateComponents([.year, .month, .day, .hour, .minute, .second], from: d)
    func dois(_ n: Int?) -> String { let v = n ?? 0; return v < 10 ? "0\(v)" : "\(v)" }
    switch componente {
    case .year, .era: return "\(c.year ?? 0)"
    case .month, .quarter: return "\(dois(c.month))/\(c.year ?? 0)"
    case .day, .weekOfYear, .weekOfMonth, .weekday: return "\(dois(c.day))/\(dois(c.month))"
    case .hour, .minute: return "\(dois(c.hour)):\(dois(c.minute))"
    default: return "\(dois(c.hour)):\(dois(c.minute)):\(dois(c.second))"
    }
}

/// O texto padrão de um valor do eixo.
internal func _cRotulo(_ cv: _CV, passo: Double, componente: Calendar.Component) -> String {
    switch cv {
    case let .texto(s): return s
    case let .numero(n): return _cFormatarNumero(n, casas: _cCasas(passo))
    case let .data(d): return _cRotuloData(d, componente)
    }
}

/// Os passos de data candidatos para os eixos automáticos.
private let _cPassosData: [(Calendar.Component, Int, Double)] = [
    (.second, 1, 1), (.second, 5, 5), (.second, 15, 15), (.second, 30, 30),
    (.minute, 1, 60), (.minute, 5, 300), (.minute, 15, 900), (.minute, 30, 1800),
    (.hour, 1, 3600), (.hour, 3, 10800), (.hour, 6, 21600), (.hour, 12, 43200),
    (.day, 1, 86400), (.day, 2, 172800), (.weekOfYear, 1, 604800),
    (.month, 1, 2_629_800), (.month, 3, 7_889_400), (.month, 6, 15_778_800),
    (.year, 1, 31_557_600), (.year, 2, 63_115_200), (.year, 5, 157_788_000), (.year, 10, 315_576_000),
    (.year, 25, 788_940_000), (.year, 100, 3_155_760_000),
]

/// Os valores de um eixo, com o passo (para formatar números) e o componente de data.
internal struct _CMarcasEixo {
    var valores: [_CV] = []
    var passo: Double = 1
    var componente: Calendar.Component = .day
}

internal func _cDatasPasso(_ lo: Double, _ hi: Double, _ comp: Calendar.Component, _ n: Int, _ cal: Calendar) -> [_CV] {
    let ini = Date(timeIntervalSinceReferenceDate: lo)
    let fim = Date(timeIntervalSinceReferenceDate: hi)
    var d = cal.dateInterval(of: comp, for: ini)?.start ?? ini
    var out: [_CV] = []
    var guarda = 0
    while d <= fim, guarda < 500 {
        if d >= ini { out.append(.data(d)) }
        guard let p = cal.date(byAdding: comp, value: n, to: d), p > d else { break }
        d = p
        guarda += 1
    }
    return out
}

internal func _cMarcasEixo(_ e: _CEscala, _ v: AxisMarkValues, explicitos: [_CV]?, comprimento: CGFloat) -> _CMarcasEixo {
    var r = _CMarcasEixo()
    if let explicitos {
        r.valores = explicitos
        let nums = explicitos.compactMap { $0.continuo }
        if nums.count > 1 { r.passo = abs(nums[1] - nums[0]) }
        if e.especie == .data, let a = nums.first, let b = nums.last {
            let span = abs(b - a) / Double(max(nums.count - 1, 1))
            r.componente = _cPassosData.first(where: { $0.2 >= span * 0.9 })?.0 ?? .year
        }
        return r
    }
    if e.especie == .categoria {
        r.valores = e.categorias
        return r
    }
    var alvo = max(2, Int(comprimento / 70))
    var passoMinimo: Double? = nil
    switch v._tipo {
    case let .automatico(c, p):
        if let c { alvo = max(c, 1) }
        passoMinimo = p
    case let .passo(p):
        if e.especie == .data {
            r.valores = stride(from: e.minimo, through: e.maximo + p * 1e-9, by: p > 0 ? p : 1).prefix(500).map { .data(Date(timeIntervalSinceReferenceDate: $0)) }
            r.componente = _cPassosData.first(where: { $0.2 >= p * 0.9 })?.0 ?? .year
        } else {
            let ini = (e.minimo / p).rounded(.up) * p
            r.valores = stride(from: ini, through: e.maximo + p * 1e-9, by: p > 0 ? p : 1).prefix(500).map { .numero($0) }
        }
        r.passo = p
        return r
    case let .passoCalendario(comp, n, cal):
        r.valores = _cDatasPasso(e.minimo, e.maximo, comp, n, cal ?? Calendar.current)
        r.componente = comp
        return r
    }
    let span = e.maximo - e.minimo
    if e.especie == .data {
        let alvoSeg = span / Double(alvo)
        let escolha = _cPassosData.first(where: { $0.2 >= alvoSeg && $0.2 >= (passoMinimo ?? 0) }) ?? _cPassosData[_cPassosData.count - 1]
        r.valores = _cDatasPasso(e.minimo, e.maximo, escolha.0, escolha.1, Calendar.current)
        r.componente = escolha.0
        return r
    }
    if e.tipo._ehLog, e.minimo > 0 {
        var p = Foundation.pow(10, Foundation.floor(Foundation.log10(e.minimo)))
        var out: [_CV] = []
        while p <= e.maximo * 1.000_001, out.count < 40 {
            if p >= e.minimo * 0.999_999 { out.append(.numero(p)) }
            p *= 10
        }
        r.valores = out
        r.passo = 1
        return r
    }
    var passo = _chartsPassoBonito(span, alvo)
    if let pm = passoMinimo, passo < pm { passo = pm }
    r.passo = passo
    let ini = (e.minimo / passo).rounded(.up) * passo
    var out: [_CV] = []
    var x = ini
    while x <= e.maximo + passo * 1e-9, out.count < 500 {
        out.append(.numero(abs(x) < passo * 1e-9 ? 0 : x))
        x += passo
    }
    r.valores = out
    return r
}

// MARK: - estilos

internal let _cPaleta: [Color] = [.blue, .green, .orange, .purple, .red, .cyan, .yellow]
internal let _cTracosPadrao: [StrokeStyle] = [
    StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round),
    StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round, dash: [5, 3]),
    StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round, dash: [2, 2]),
    StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round, dash: [8, 3, 2, 3]),
]

/// Interpola um gradiente na fração t.
internal func _cCorDoGradiente(_ g: Gradient, _ t: Double) -> Color {
    let paradas = g.stops.sorted { $0.location < $1.location }
    guard let primeira = paradas.first, let ultima = paradas.last else { return .blue }
    let tc = CGFloat(min(max(t, 0), 1))
    if tc <= primeira.location { return primeira.color }
    if tc >= ultima.location { return ultima.color }
    for i in 1..<paradas.count where tc <= paradas[i].location {
        let p0 = paradas[i - 1], p1 = paradas[i]
        let f = Float((tc - p0.location) / max(p1.location - p0.location, 1e-9))
        let c0 = p0.color.resolve(in: EnvironmentValues()), c1 = p1.color.resolve(in: EnvironmentValues())
        var c = c0
        c.linearRed = c0.linearRed + (c1.linearRed - c0.linearRed) * f
        c.linearGreen = c0.linearGreen + (c1.linearGreen - c0.linearGreen) * f
        c.linearBlue = c0.linearBlue + (c1.linearBlue - c0.linearBlue) * f
        c.opacity = c0.opacity + (c1.opacity - c0.opacity) * f
        return Color(c)
    }
    return ultima.color
}

/// Uma escala visual resolvida: o domínio que ela viu e como pega o valor.
internal struct _CEscalaVisualRes<V> {
    var dominio: [_CV] = []
    var minimo: Double = 0
    var maximo: Double = 1
    var continua = false
    var pegar: (_CV) -> V?

    func fracao(_ v: _CV) -> Double {
        guard let x = v.continuo, maximo != minimo else { return 0 }
        return (x - minimo) / (maximo - minimo)
    }
}

/// Junta os valores que um canal visual recebeu e monta a escala.
internal func _cResolverVisual<V>(_ cfg: _CEscalaVisual<V>, _ vistos: [_CV], padrao: [V], continuo: ((Double, _ScaleRangeOutputs<V>?) -> V?)?) -> _CEscalaVisualRes<V> {
    var dominio: [_CV] = []
    switch cfg.dominio {
    case let .lista(l)?: dominio = l
    case let .intervalo(a, b)?: dominio = [a, b]
    default:
        var vistosUnicos: [_CV] = []
        for v in vistos where !vistosUnicos.contains(v) { vistosUnicos.append(v) }
        dominio = vistosUnicos
        if case let .automatico(_, invertido, ajuste)? = cfg.dominio {
            if let ajuste { dominio = ajuste(dominio) }
            if invertido == true { dominio.reverse() }
        }
    }
    let numericos = dominio.allSatisfy { !$0.ehTexto } && !dominio.isEmpty
    let usaContinuo = numericos && continuo != nil && (cfg.faixa?._gradiente != nil || cfg.faixa?._intervalo != nil || cfg.faixa?._gradienteOpaco != nil || (cfg.tipo.map { !$0._ehCategoria } ?? false))
    var r = _CEscalaVisualRes<V>(dominio: dominio, pegar: { _ in nil })
    if usaContinuo, let continuo {
        let nums = dominio.compactMap { $0.continuo }
        r.minimo = nums.min() ?? 0
        r.maximo = nums.max() ?? 1
        r.continua = true
        let faixa = cfg.faixa
        let lo = r.minimo, hi = r.maximo
        r.pegar = { cv in
            guard let x = cv.continuo else { return nil }
            return continuo(hi != lo ? (x - lo) / (hi - lo) : 0, faixa)
        }
    } else {
        let valores = (cfg.faixa?._valores.isEmpty == false) ? cfg.faixa!._valores : padrao
        let dom = dominio
        r.pegar = { cv in
            guard !valores.isEmpty, let i = dom.firstIndex(of: cv) else { return nil }
            return valores[i % valores.count]
        }
    }
    if let mapa = cfg.mapa {
        let base = r.pegar
        r.pegar = { cv in mapa(cv) ?? base(cv) }
    }
    return r
}

// MARK: - desenho resolvido

/// Uma peça desenhada na área do plot.
internal struct _CItem {
    var vista: AnyView
    var z: Double
    var ordem: Int
}

/// Um Path em coordenadas da área do plot.
internal struct _CCaminho: Shape {
    var caminho: Path

    func path(in rect: CGRect) -> Path { caminho }
}

/// Tudo o que o ChartProxy precisa saber do gráfico desenhado.
internal final class _CGraficoRes {
    var x = _CEscala()
    var y = _CEscala()
    var tamanhoPlot: CGSize = .zero
    var origemPlot: CGPoint = .zero
    var estilo = _CEscalaVisualRes<AnyShapeStyle>(pegar: { _ in nil })
    var simbolo = _CEscalaVisualRes<AnyChartSymbolShape>(pegar: { _ in nil })
    var traco = _CEscalaVisualRes<StrokeStyle>(pegar: { _ in nil })
    var tamanho = _CEscalaVisualRes<CGFloat>(pegar: { _ in nil })
    var totalSetores: Double = 0
    var temSetores = false
    var config = _CConfig()
}

// MARK: - ChartProxy

@available(macOS 13.0, iOS 16.0, *)
public struct ChartProxy {
    internal let _g: _CGraficoRes
    internal let _ancoras: _CAncoras

    internal init(_g: _CGraficoRes, _ancoras: _CAncoras) {
        self._g = _g
        self._ancoras = _ancoras
    }

    /// a área do plot; o gráfico só entrega o proxy depois que a área foi desenhada e a âncora existe
    public var plotAreaFrame: Anchor<CGRect> {
        _ancoras.plot!
    }

    public var plotAreaSize: CGSize { _g.tamanhoPlot }

    public func position<P>(forX value: P) -> CGFloat? where P: Plottable {
        _g.x.px(_cvalor(value))
    }

    public func position<P>(forY value: P) -> CGFloat? where P: Plottable {
        _g.y.px(_cvalor(value))
    }

    public func position<X, Y>(for point: (x: X, y: Y)) -> CGPoint? where X: Plottable, Y: Plottable {
        guard let px = position(forX: point.x), let py = position(forY: point.y) else { return nil }
        return CGPoint(x: px, y: py)
    }

    private func _faixa(_ e: _CEscala, _ cv: _CV) -> ClosedRange<CGFloat>? {
        guard let c = e.px(cv) else { return nil }
        if e.especie == .categoria {
            let h = e.banda / 2
            return (c - h)...(c + h)
        }
        return c...c
    }

    public func positionRange<P>(forX value: P) -> ClosedRange<CGFloat>? where P: Plottable {
        _faixa(_g.x, _cvalor(value))
    }

    public func positionRange<P>(forY value: P) -> ClosedRange<CGFloat>? where P: Plottable {
        _faixa(_g.y, _cvalor(value))
    }

    public func positionRange<X, Y>(for point: (x: X, y: Y)) -> CGRect? where X: Plottable, Y: Plottable {
        guard let rx = positionRange(forX: point.x), let ry = positionRange(forY: point.y) else { return nil }
        return CGRect(x: rx.lowerBound, y: ry.lowerBound, width: rx.upperBound - rx.lowerBound, height: ry.upperBound - ry.lowerBound)
    }

    public func value<P>(atX position: CGFloat, as: P.Type = P.self) -> P? where P: Plottable {
        _g.x.valor(em: position).flatMap { _cdeValor($0, como: P.self) }
    }

    public func value<P>(atY position: CGFloat, as: P.Type = P.self) -> P? where P: Plottable {
        _g.y.valor(em: position).flatMap { _cdeValor($0, como: P.self) }
    }

    public func value<X, Y>(at position: CGPoint, as: (X, Y).Type = (X, Y).self) -> (X, Y)? where X: Plottable, Y: Plottable {
        guard let vx: X = value(atX: position.x), let vy: Y = value(atY: position.y) else { return nil }
        return (vx, vy)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension ChartProxy {
    public var plotFrame: Anchor<CGRect>? { _ancoras.plot }

    public var plotContainerFrame: Anchor<CGRect>? { _ancoras.grafico }

    public var plotSize: CGSize { _g.tamanhoPlot }
}

@available(macOS 14.0, iOS 17.0, *)
extension ChartProxy {
    public func foregroundStyle<P>(for value: P) -> AnyShapeStyle? where P: Plottable {
        _g.estilo.pegar(_cvalor(value))
    }

    public func lineStyle<P>(for value: P) -> StrokeStyle? where P: Plottable {
        _g.traco.pegar(_cvalor(value))
    }

    public func symbol<P>(for value: P) -> AnyChartSymbolShape? where P: Plottable {
        _g.simbolo.pegar(_cvalor(value))
    }

    public func symbolSize<P>(for value: P) -> CGFloat? where P: Plottable {
        _g.tamanho.pegar(_cvalor(value))
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension ChartProxy {
    public func xDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.x.dominio.compactMap { _cdeValor($0, como: P.self) }
    }

    public func yDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.y.dominio.compactMap { _cdeValor($0, como: P.self) }
    }

    public func foregroundStyleDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.estilo.dominio.compactMap { _cdeValor($0, como: P.self) }
    }

    public func symbolDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.simbolo.dominio.compactMap { _cdeValor($0, como: P.self) }
    }

    public func symbolSizeDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.tamanho.dominio.compactMap { _cdeValor($0, como: P.self) }
    }

    public func lineStyleDomain<P>(dataType: P.Type) -> [P] where P: Plottable {
        _g.traco.dominio.compactMap { _cdeValor($0, como: P.self) }
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension ChartProxy {
    public func selectXValue(at xPosition: CGFloat) {
        _g.config.selecaoX?(_g.x.valor(em: xPosition))
    }

    public func selectYValue(at yPosition: CGFloat) {
        _g.config.selecaoY?(_g.y.valor(em: yPosition))
    }

    public func selectXRange(from: CGFloat, to: CGFloat) {
        guard let a = _g.x.valor(em: from), let b = _g.x.valor(em: to) else {
            _g.config.selecaoXFaixa?(nil)
            return
        }
        _g.config.selecaoXFaixa?((a, b))
    }

    public func selectYRange(from: CGFloat, to: CGFloat) {
        guard let a = _g.y.valor(em: from), let b = _g.y.valor(em: to) else {
            _g.config.selecaoYFaixa?(nil)
            return
        }
        _g.config.selecaoYFaixa?((a, b))
    }

    public func selectAngleValue(at angle: Angle) {
        _g.config.selecaoAngulo?(_valorNoAngulo(angle))
    }

    /// o ângulo a partir do meio-dia, no sentido horário, em volta do centro da área do plot
    public func angle(at position: CGPoint) -> Angle {
        let dx = Double(position.x - _g.tamanhoPlot.width / 2)
        let dy = Double(position.y - _g.tamanhoPlot.height / 2)
        var a = Foundation.atan2(dx, -dy)
        if a < 0 { a += 2 * Double.pi }
        return .radians(a)
    }

    internal func _valorNoAngulo(_ angle: Angle) -> _CV? {
        guard _g.temSetores, _g.totalSetores > 0 else { return nil }
        var r = angle.radians.truncatingRemainder(dividingBy: 2 * Double.pi)
        if r < 0 { r += 2 * Double.pi }
        return .numero(r / (2 * Double.pi) * _g.totalSetores)
    }

    public func value<P>(atAngle angle: Angle, as: P.Type = P.self) -> P? where P: Plottable {
        _valorNoAngulo(angle).flatMap { _cdeValor($0, como: P.self) }
    }
}

extension ChartProxy: @unchecked Sendable {}

// MARK: - a montagem

/// Uma marca com as posições já calculadas na área do plot.
internal struct _CMarcaPos {
    var marca: _CMarca
    var estilo: AnyShapeStyle
    var caixa: CGRect
}

/// O gráfico: coleta, escalas, desenho e interação.
internal struct _CGrafico: View {
    var marcas: [_CMarca]
    var config: _CConfig
    @State private var _rolagem: CGSize = .zero
    @State private var _rolagemInicio: CGSize? = nil

    var body: some View {
        GeometryReader { geo in
            _CMontagem(marcas: marcas, config: config, tamanho: geo.size, rolagem: _rolagem).vista(rolagem: $_rolagem, inicio: $_rolagemInicio)
        }
    }
}

/// O cálculo de um quadro do gráfico.
internal struct _CMontagem {
    var marcas: [_CMarca]
    var config: _CConfig
    var tamanho: CGSize
    var rolagem: CGSize

    // MARK: canais

    /// as marcas com plots de função já amostrados
    private func _expandirFuncoes(_ ms: [_CMarca], dominioX: ClosedRange<Double>) -> [_CMarca] {
        var out: [_CMarca] = []
        for m in ms {
            if m.funcaoY == nil && m.funcaoXY == nil && m.funcaoFaixa == nil {
                out.append(m)
                continue
            }
            let dom = m.dominioFuncao ?? dominioX
            let n = 120
            let serie = _CV.texto("\u{1}funcao\(m.ordem)")
            for i in 0...n {
                let t = dom.lowerBound + (dom.upperBound - dom.lowerBound) * Double(i) / Double(n)
                var k = m
                k.funcaoY = nil; k.funcaoXY = nil; k.funcaoFaixa = nil
                k.serie = serie
                if let f = m.funcaoXY {
                    let p = f(t)
                    guard p.x.isFinite, p.y.isFinite else { continue }
                    k.x = .valor(.numero(p.x), nil, unidade: false); k.y = .valor(.numero(p.y), nil, unidade: false)
                } else if let f = m.funcaoFaixa {
                    let p = f(t)
                    guard p.yStart.isFinite, p.yEnd.isFinite else { continue }
                    k.x = .valor(.numero(t), nil, unidade: false)
                    k.y = .valor(.numero(p.yStart), nil, unidade: false); k.y2 = .valor(.numero(p.yEnd), nil, unidade: false)
                } else if let f = m.funcaoY {
                    let v = f(t)
                    guard v.isFinite else { continue }
                    k.x = .valor(.numero(t), nil, unidade: false); k.y = .valor(.numero(v), nil, unidade: false)
                }
                out.append(k)
            }
        }
        return out
    }

    private func _valores(_ c: _CCanal?) -> [_CV] {
        guard case let .valor(v, f, _)? = c else { return [] }
        return f.map { [v, $0] } ?? [v]
    }

    /// o eixo de valor das barras e áreas (true: y); false: x
    private func _valorEmY(_ m: _CMarca, xCat: Bool, yCat: Bool) -> Bool {
        let xv = m.x?.valor != nil, yv = m.y?.valor != nil
        if m.tipo == .area { return m.x2 == nil }
        if !yv { return true }
        if !xv { return false }
        if m.x2 != nil { return false }
        if m.y2 != nil { return true }
        if case .valor(_, _?, _)? = m.x, !xCat { return false }
        return !(yCat && !xCat)
    }

    private func _empilha(_ m: _CMarca) -> Bool {
        (m.tipo == .barra || m.tipo == .area) && m.empilhamento != .unstacked
    }

    // MARK: escala de posição

    private func _especie(_ cfg: _CEscalaPos, _ vals: [_CV]) -> _CEscala.Especie {
        if cfg.tipo?._ehCategoria == true { return .categoria }
        switch cfg.dominio {
        case let .lista(l)?: if l.contains(where: { $0.ehTexto }) { return .categoria }; if l.contains(where: { $0.ehData }) { return .data }
        case let .intervalo(a, _)?: if a.ehData { return .data }
        default: break
        }
        if vals.contains(where: { $0.ehTexto }) { return .categoria }
        if vals.contains(where: { $0.ehData }) { return .data }
        if case .data? = cfg.tipo?._tipo { return .data }
        return .numero
    }

    private func _escala(_ cfg: _CEscalaPos, _ vals: [_CV], precisaZero: Bool, comprimento: CGFloat, vertical: Bool) -> _CEscala {
        var e = _CEscala()
        e.especie = _especie(cfg, vals)
        if let t = cfg.tipo, !t._ehCategoria { e.tipo = t }
        var invertido = false
        switch e.especie {
        case .categoria:
            var cats: [_CV] = []
            if case let .lista(l)? = cfg.dominio {
                cats = l
            } else {
                for v in vals where v.ehTexto && !cats.contains(v) { cats.append(v) }
                if case let .automatico(_, inv, ajuste)? = cfg.dominio {
                    if let ajuste { cats = ajuste(cats) }
                    invertido = inv == true
                }
            }
            e.categorias = cats
        case .numero, .data:
            let nums = vals.compactMap { $0.continuo }
            var lo = nums.min() ?? 0, hi = nums.max() ?? 1
            var bonito = true
            switch cfg.dominio {
            case let .intervalo(a, b)?:
                lo = a.continuo ?? lo; hi = b.continuo ?? hi; bonito = false
            case let .lista(l)?:
                let ln = l.compactMap { $0.continuo }
                lo = ln.min() ?? lo; hi = ln.max() ?? hi; bonito = false
            case let .automatico(zero, inv, ajuste)?:
                if (zero ?? precisaZero) && e.especie == .numero { lo = min(lo, 0); hi = max(hi, 0) }
                if let ajuste {
                    let ajustado = ajuste(e.especie == .data ? [.data(Date(timeIntervalSinceReferenceDate: lo)), .data(Date(timeIntervalSinceReferenceDate: hi))] : [.numero(lo), .numero(hi)]).compactMap { $0.continuo }
                    lo = ajustado.min() ?? lo; hi = ajustado.max() ?? hi
                }
                invertido = inv == true
            case nil:
                if precisaZero && e.especie == .numero { lo = min(lo, 0); hi = max(hi, 0) }
            }
            if e.tipo._ehLog {
                let positivos = nums.filter { $0 > 0 }
                if lo <= 0 { lo = positivos.min() ?? 1 }
                if hi <= lo { hi = lo * 10 }
                if bonito {
                    lo = Foundation.pow(10, Foundation.floor(Foundation.log10(lo)))
                    hi = Foundation.pow(10, Foundation.ceil(Foundation.log10(hi)))
                }
            } else if hi == lo {
                let d = e.especie == .data ? 43200 : max(abs(lo) * 0.5, 1)
                lo -= d; hi += d
            } else if bonito && e.especie == .numero {
                let passo = _chartsPassoBonito(hi - lo, max(2, Int(comprimento / (vertical ? 50 : 70))))
                lo = (lo / passo).rounded(.down) * passo
                hi = (hi / passo).rounded(.up) * passo
            }
            e.minimo = lo; e.maximo = hi
        }
        // os pixels
        var ini: CGFloat = 0, fim: CGFloat = comprimento
        if let f = cfg.faixa {
            if let p = f._plot { ini = p.0; fim = comprimento - p.1 }
            else if let i = f._intervalo { ini = CGFloat(i.0); fim = CGFloat(i.1) }
            else if f._valores.count >= 2 { ini = f._valores[0]; fim = f._valores[f._valores.count - 1] }
        }
        if vertical { e.a = comprimento - ini; e.b = comprimento - fim } else { e.a = ini; e.b = fim }
        if invertido { swap(&e.a, &e.b) }
        return e
    }

    /// a janela visível dos eixos com rolagem: a escala estica e anda com o deslocamento
    private func _aplicarRolagem(_ e: inout _CEscala, visivel: Double?, inicial: _CV?, ligado: Bool, deslocamento: CGFloat) {
        guard ligado, let visivel, visivel > 0 else { return }
        var vis: Double
        if e.especie == .categoria {
            vis = min(visivel / Double(max(e.categorias.count, 1)), 1)
        } else {
            vis = min(visivel / max(e.maximo - e.minimo, 1e-12), 1)
        }
        guard vis < 1 else { return }
        var off: Double = 0
        if let inicial, let p = e.px(inicial), e.b != e.a { off = Double((p - e.a) / (e.b - e.a)) - (e.especie == .categoria ? 0.5 / Double(max(e.categorias.count, 1)) : 0) }
        off -= Double(deslocamento / (e.b - e.a)) * vis
        off = min(max(off, 0), 1 - vis)
        let a = e.a, b = e.b
        e.a = a - CGFloat(off / vis) * (b - a)
        e.b = a + CGFloat((1 - off) / vis) * (b - a)
    }

    // MARK: o quadro

    func vista(rolagem estado: Binding<CGSize>, inicio: Binding<CGSize?>) -> AnyView {
        let g = _CGraficoRes()
        g.config = config

        // domínio de x para as funções: o que o usuário deu ou o dos dados
        var xsDados: [_CV] = []
        for m in marcas where m.funcaoY == nil && m.funcaoXY == nil && m.funcaoFaixa == nil {
            xsDados += _valores(m.x) + _valores(m.x2)
        }
        var domF: ClosedRange<Double> = 0...1
        if case let .intervalo(a, b)? = config.escalaX.dominio, let la = a.continuo, let lb = b.continuo, la <= lb { domF = la...lb }
        else if let lo = xsDados.compactMap({ $0.continuo }).min(), let hi = xsDados.compactMap({ $0.continuo }).max(), lo < hi { domF = lo...hi }
        let ms = _expandirFuncoes(marcas, dominioX: domF)

        let setores = ms.filter { $0.tipo == .setor }
        let soSetores = !setores.isEmpty && setores.count == ms.count

        // espécies provisórias para decidir a orientação de barras e áreas
        var xsTodos: [_CV] = [], ysTodos: [_CV] = []
        for m in ms where m.tipo != .setor {
            xsTodos += _valores(m.x) + _valores(m.x2)
            ysTodos += _valores(m.y) + _valores(m.y2)
        }
        let xCat = _especie(config.escalaX, xsTodos) == .categoria
        let yCat = _especie(config.escalaY, ysTodos) == .categoria

        // empilhamento: o valor acumulado de cada barra/área no eixo de valor
        var pilha: [Int: (Double, Double)] = [:]
        var grupos: [String: [Int]] = [:]
        var ordemGrupos: [String] = []
        for (i, m) in ms.enumerated() where _empilha(m) {
            let emY = _valorEmY(m, xCat: xCat, yCat: yCat)
            let canalValor = emY ? m.y : m.x
            let canalPos = emY ? m.x : m.y
            guard (emY ? m.y2 : m.x2) == nil, case let .valor(v, nil, _)? = canalValor, v.continuo != nil else { continue }
            let posChave = canalPos?.valor.map { "\($0)" } ?? "-"
            let dodge = m.estado.posicaoPor.map { "\($0)" } ?? ""
            let chave = "\(emY ? "y" : "x")|\(posChave)|\(dodge)"
            if grupos[chave] == nil { ordemGrupos.append(chave) }
            grupos[chave, default: []].append(i)
        }
        for chave in ordemGrupos {
            let idx = grupos[chave] ?? []
            let metodo = ms[idx[0]].empilhamento
            var vals: [Double] = []
            for i in idx {
                let emY = _valorEmY(ms[i], xCat: xCat, yCat: yCat)
                vals.append((emY ? ms[i].y : ms[i].x)?.valor?.continuo ?? 0)
            }
            let total = vals.reduce(0) { $0 + abs($1) }
            var acPos: Double = 0, acNeg: Double = 0
            var cum: Double = metodo == .center ? -total / 2 : 0
            for (k, i) in idx.enumerated() {
                var v = vals[k]
                if metodo == .normalized { v = total > 0 ? v / total : 0 }
                if metodo == .center || metodo == .normalized {
                    let a = cum; cum += abs(v)
                    pilha[i] = (a, cum)
                } else if v >= 0 {
                    pilha[i] = (acPos, acPos + v); acPos += v
                } else {
                    pilha[i] = (acNeg + v, acNeg); acNeg += v
                }
            }
        }

        // valores que entram em cada escala
        var xs: [_CV] = [], ys: [_CV] = []
        var zeroX = false, zeroY = false
        for (i, m) in ms.enumerated() where m.tipo != .setor {
            let emY = _valorEmY(m, xCat: xCat, yCat: yCat)
            if let p = pilha[i] {
                if emY {
                    xs += _valores(m.x) + _valores(m.x2)
                    ys += [.numero(p.0), .numero(p.1)]; zeroY = true
                } else {
                    ys += _valores(m.y) + _valores(m.y2)
                    xs += [.numero(p.0), .numero(p.1)]; zeroX = true
                }
                continue
            }
            xs += _valores(m.x) + _valores(m.x2)
            ys += _valores(m.y) + _valores(m.y2)
            if m.tipo == .barra || m.tipo == .area {
                if emY && m.y2 == nil, case .valor(_, nil, _)? = m.y { zeroY = true }
                if !emY && m.x2 == nil, case .valor(_, nil, _)? = m.x { zeroX = true }
            }
        }

        // escalas visuais
        var vEstilo: [_CV] = [], vSimbolo: [_CV] = [], vTraco: [_CV] = [], vTamanho: [_CV] = []
        for m in ms {
            if let v = m.estado.estiloPor { vEstilo.append(v) }
            if let v = m.estado.simboloPor { vSimbolo.append(v) }
            if let v = m.estado.tracoPor { vTraco.append(v) }
            if let v = m.estado.tamanhoPor { vTamanho.append(v) }
        }
        g.estilo = _cResolverVisual(config.escalaEstilo, vEstilo, padrao: _cPaleta.map { AnyShapeStyle($0) }, continuo: { t, faixa in
            if let gr = faixa?._gradiente { return AnyShapeStyle(_cCorDoGradiente(gr, t)) }
            if let go = faixa?._gradienteOpaco { return AnyShapeStyle(go) }
            if let vs = faixa?._valores, !vs.isEmpty { return vs[min(Int(t * Double(vs.count)), vs.count - 1)] }
            return AnyShapeStyle(_cCorDoGradiente(Gradient(colors: [.blue, .green]), t))
        })
        g.simbolo = _cResolverVisual(config.escalaSimbolo, vSimbolo, padrao: _cSimbolosPadrao.map { AnyChartSymbolShape($0) }, continuo: nil)
        g.traco = _cResolverVisual(config.escalaTraco, vTraco, padrao: _cTracosPadrao, continuo: nil)
        g.tamanho = _cResolverVisual(config.escalaTamanho, vTamanho, padrao: [36, 64, 100, 144, 196, 256], continuo: { t, faixa in
            let lo = CGFloat(faixa?._intervalo?.0 ?? 16), hi = CGFloat(faixa?._intervalo?.1 ?? 256)
            return lo + CGFloat(t) * (hi - lo)
        })

        // eixos visíveis
        let eixoXVisivel = config.eixoX.visivel != .hidden && !(soSetores && config.eixoX.visivel == .automatic)
        let eixoYVisivel = config.eixoY.visivel != .hidden && !(soSetores && config.eixoY.visivel == .automatic)
        let marcasEixoX = config.eixoX.marcas ?? [_CMontagem._marcasPadrao(categoria: xCat, posicao: .bottom)]
        let marcasEixoY = config.eixoY.marcas ?? [_CMontagem._marcasPadrao(categoria: yCat, posicao: .trailing)]

        // legenda
        let temLegendaAuto = !vEstilo.isEmpty || !vSimbolo.isEmpty || !vTraco.isEmpty
        let legendaVisivel = config.legenda.visivel == .visible || (config.legenda.visivel == .automatic && (temLegendaAuto || config.legenda.vista != nil))
        let posLegenda = config.legenda.posicao
        let legendaLateral = posLegenda == .leading || posLegenda == .trailing
        let entradas = legendaVisivel ? _entradasLegenda(g, ms) : []
        let larguraLegenda: CGFloat = legendaLateral ? (entradas.map { CGFloat($0.rotulo.count) * 6 + 16 }.max() ?? 60) + 8 : 0
        let alturaLegenda: CGFloat = legendaVisivel && !legendaLateral ? 22 : 0

        // margens: primeiro uma estimativa das escalas sobre o tamanho inteiro
        let est = (x: _escala(config.escalaX, xs, precisaZero: zeroX, comprimento: tamanho.width, vertical: false),
                   y: _escala(config.escalaY, ys, precisaZero: zeroY, comprimento: tamanho.height, vertical: true))
        var margem = (topo: CGFloat(4), base: CGFloat(4), esq: CGFloat(4), dir: CGFloat(4))
        if eixoXVisivel {
            let emCima = marcasEixoX.contains { $0.posicao._k == 3 }
            let h: CGFloat = marcasEixoX.contains(where: { _temRotulo($0) }) ? 18 : 6
            if emCima { margem.topo += h } else { margem.base += h }
            if config.eixoX.rotulo != nil { if emCima { margem.topo += 16 } else { margem.base += 16 } }
        }
        if eixoYVisivel {
            let naEsquerda = marcasEixoY.contains { $0.posicao._k == 1 }
            var largura: CGFloat = 6
            if marcasEixoY.contains(where: { _temRotulo($0) }) {
                let mk = _cMarcasEixo(est.y, marcasEixoY.first?.valores ?? .automatic, explicitos: marcasEixoY.first?.explicitos, comprimento: tamanho.height)
                let maior = mk.valores.map { _cRotulo($0, passo: mk.passo, componente: mk.componente).count }.max() ?? 2
                largura = CGFloat(maior) * 6.2 + 10
            }
            if naEsquerda { margem.esq += largura } else { margem.dir += largura }
            if config.eixoY.rotulo != nil { if naEsquerda { margem.esq += 16 } else { margem.dir += 16 } }
        }
        if posLegenda == .top { margem.topo += alturaLegenda } else if !legendaLateral { margem.base += alturaLegenda }
        if posLegenda == .leading { margem.esq += larguraLegenda } else if posLegenda == .trailing { margem.dir += larguraLegenda }

        let W = max(tamanho.width - margem.esq - margem.dir, 1)
        let H = max(tamanho.height - margem.topo - margem.base, 1)
        g.tamanhoPlot = CGSize(width: W, height: H)
        g.origemPlot = CGPoint(x: margem.esq, y: margem.topo)

        var ex = _escala(config.escalaX, xs, precisaZero: zeroX, comprimento: W, vertical: false)
        var ey = _escala(config.escalaY, ys, precisaZero: zeroY, comprimento: H, vertical: true)
        _aplicarRolagem(&ex, visivel: config.dominioVisivelX, inicial: config.rolagemX?.get() ?? config.rolagemInicialX, ligado: config.eixosRolaveis.contains(.horizontal), deslocamento: rolagem.width)
        _aplicarRolagem(&ey, visivel: config.dominioVisivelY, inicial: config.rolagemY?.get() ?? config.rolagemInicialY, ligado: config.eixosRolaveis.contains(.vertical), deslocamento: -rolagem.height)
        g.x = ex
        g.y = ey

        // marcas
        var itens: [_CItem] = []
        var dodges: [_CV] = []
        for m in ms where m.tipo == .barra || m.tipo == .retangulo {
            if let p = m.estado.posicaoPor, !dodges.contains(p) { dodges.append(p) }
        }
        var series: [String: [Int]] = [:]
        var ordemSeries: [String] = []
        for (i, m) in ms.enumerated() {
            switch m.tipo {
            case .barra, .retangulo:
                if let pos = _retangulo(m, i, ex, ey, W, H, pilha: pilha, xCat: xCat, yCat: yCat, dodges: dodges) {
                    itens += _desenharRetangulo(m, pos, g, W, H)
                }
            case .ponto:
                itens += _desenharPonto(m, ex, ey, W, H, g)
            case .regra:
                itens += _desenharRegra(m, ex, ey, W, H, g)
            case .linha, .area:
                let s = m.serie ?? m.estado.estiloPor ?? m.estado.tracoPor ?? m.estado.simboloPor
                let chave = "\(m.tipo)|\(s.map { "\($0)" } ?? "")"
                if series[chave] == nil { ordemSeries.append(chave) }
                series[chave, default: []].append(i)
            case .setor:
                break
            }
        }
        for chave in ordemSeries {
            let idx = series[chave] ?? []
            guard let primeira = idx.first else { continue }
            if ms[primeira].tipo == .linha {
                itens += _desenharLinha(idx.map { ms[$0] }, ex, ey, W, H, g)
            } else {
                itens += _desenharArea(idx.map { (ms[$0], pilha[$0]) }, ex, ey, W, H, g, xCat: xCat, yCat: yCat)
            }
        }
        if !setores.isEmpty {
            itens += _desenharSetores(setores, W, H, g)
        }
        itens.sort { $0.z != $1.z ? $0.z < $1.z : $0.ordem < $1.ordem }

        // grade (atrás das marcas) e eixos
        var grade: [AnyView] = []
        var eixos: [AnyView] = []
        if eixoXVisivel {
            let r = _desenharEixo(marcasEixoX, ex, horizontal: true, W: W, H: H)
            grade += r.grade; eixos += r.eixo
        }
        if eixoYVisivel {
            let r = _desenharEixo(marcasEixoY, ey, horizontal: false, W: W, H: H)
            grade += r.grade; eixos += r.eixo
        }

        let gradeV = ZStack(alignment: .topLeading) {
            ForEach(0..<grade.count, id: \.self) { i in grade[i] }
        }
        let marcasV = ZStack(alignment: .topLeading) {
            ForEach(0..<itens.count, id: \.self) { i in itens[i].vista.zIndex(itens[i].z) }
        }
        let recortar = !config.eixosRolaveis.isEmpty
        var plotV = AnyView(ZStack(alignment: .topLeading) {
            gradeV.frame(width: W, height: H, alignment: .topLeading)
            if recortar {
                marcasV.frame(width: W, height: H, alignment: .topLeading).clipped()
            } else {
                marcasV.frame(width: W, height: H, alignment: .topLeading)
            }
        }.frame(width: W, height: H, alignment: .topLeading))
        if let estiloPlot = config.estiloPlot {
            plotV = estiloPlot(ChartPlotContent(_vista: plotV))
        }

        var eixoXV = AnyView(ZStack(alignment: .topLeading) { ForEach(0..<eixos.count, id: \.self) { i in eixos[i] } }.frame(width: W, height: H, alignment: .topLeading))
        if let est = config.eixoX.estilo { eixoXV = est(ChartAxisContent(_vista: eixoXV)) }
        if let est = config.eixoY.estilo { eixoXV = est(ChartAxisContent(_vista: eixoXV)) }

        var extras: [AnyView] = []
        if let r = config.eixoX.rotulo, eixoXVisivel {
            let emCima = marcasEixoX.contains { $0.posicao._k == 3 }
            let yPos = emCima ? margem.topo - 26 : margem.topo + H + 26
            extras.append(AnyView(r.vista.font(.system(size: 11)).foregroundStyle(Color.secondary).fixedSize()
                .frame(width: 0, height: 0, alignment: _alinhamentoTitulo(r.alinhamento, horizontal: true))
                .position(x: _xTitulo(r.alinhamento, margem.esq, W), y: yPos)))
        }
        if let r = config.eixoY.rotulo, eixoYVisivel {
            let naEsquerda = marcasEixoY.contains { $0.posicao._k == 1 }
            let xPos = naEsquerda ? 8 : tamanho.width - (posLegenda == .trailing ? larguraLegenda : 0) - 8
            extras.append(AnyView(r.vista.font(.system(size: 11)).foregroundStyle(Color.secondary).fixedSize()
                .rotationEffect(.degrees(naEsquerda ? -90 : 90))
                .frame(width: 0, height: 0)
                .position(x: xPos, y: margem.topo + H / 2)))
        }
        if legendaVisivel {
            extras.append(_vistaLegenda(entradas, posicao: posLegenda, larguraLegenda: larguraLegenda, margem: margem, W: W, H: H))
        }

        let origem = CGPoint(x: margem.esq + W / 2, y: margem.topo + H / 2)
        let sobre = config.sobreposicoes
        let fundos = config.fundos
        let cfg = config
        let interativo = cfg.temSelecao || cfg.gesto != nil || (!cfg.eixosRolaveis.isEmpty && (cfg.dominioVisivelX != nil || cfg.dominioVisivelY != nil))
        let rotuloAcess = ms.compactMap { $0.estado.acessRotulo }.first

        let grafico = ZStack(alignment: .topLeading) {
            Color.clear.frame(width: tamanho.width, height: tamanho.height)
                .anchorPreference(key: _CAncorasChave.self, value: .bounds) { _CAncoras(plot: nil, grafico: $0) }
            plotV.position(x: origem.x, y: origem.y)
            eixoXV.position(x: origem.x, y: origem.y)
            ForEach(0..<extras.count, id: \.self) { i in extras[i] }
            Color.clear.frame(width: W, height: H)
                .anchorPreference(key: _CAncorasChave.self, value: .bounds) { _CAncoras(plot: $0, grafico: nil) }
                .position(x: origem.x, y: origem.y)
                .allowsHitTesting(false)
        }
        .frame(width: tamanho.width, height: tamanho.height, alignment: .topLeading)
        .backgroundPreferenceValue(_CAncorasChave.self) { anc in
            if anc.plot != nil {
                ZStack {
                    ForEach(0..<fundos.count, id: \.self) { i in
                        fundos[i].conteudo(ChartProxy(_g: g, _ancoras: anc))
                            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: fundos[i].alinhamento)
                    }
                }
            }
        }
        .overlayPreferenceValue(_CAncorasChave.self) { anc in
            if anc.plot != nil {
                ZStack(alignment: .topLeading) {
                    if interativo {
                        _CMontagem._areaInterativa(ChartProxy(_g: g, _ancoras: anc), cfg, W: W, H: H, rolagem: estado, inicio: inicio)
                            .position(x: origem.x, y: origem.y)
                    }
                    ForEach(0..<sobre.count, id: \.self) { i in
                        sobre[i].conteudo(ChartProxy(_g: g, _ancoras: anc))
                            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: sobre[i].alinhamento)
                    }
                }
            }
        }
        if let rotuloAcess {
            return AnyView(grafico.accessibilityLabel(rotuloAcess))
        }
        return AnyView(grafico)
    }

    // MARK: interação

    /// a camada que recebe o gesto do gráfico (chartGesture, a seleção padrão ou a rolagem)
    static func _areaInterativa(_ proxy: ChartProxy, _ cfg: _CConfig, W: CGFloat, H: CGFloat, rolagem: Binding<CGSize>, inicio: Binding<CGSize?>) -> AnyView {
        let base = Color.clear.frame(width: W, height: H).contentShape(Rectangle())
        if let gesto = cfg.gesto {
            return AnyView(base.gesture(gesto(proxy)))
        }
        if cfg.temSelecao {
            let arrasto = DragGesture(minimumDistance: 0, coordinateSpace: .local)
                .onChanged { v in
                    if cfg.selecaoX != nil { proxy.selectXValue(at: v.location.x) }
                    if cfg.selecaoY != nil { proxy.selectYValue(at: v.location.y) }
                    if cfg.selecaoXFaixa != nil { proxy.selectXRange(from: v.startLocation.x, to: v.location.x) }
                    if cfg.selecaoYFaixa != nil { proxy.selectYRange(from: v.startLocation.y, to: v.location.y) }
                    if cfg.selecaoAngulo != nil { proxy.selectAngleValue(at: proxy.angle(at: v.location)) }
                }
                .onEnded { v in
                    // a seleção de um valor dura o arrasto; a de faixa fica, e um toque sem movimento a limpa
                    cfg.selecaoX?(nil)
                    cfg.selecaoY?(nil)
                    cfg.selecaoAngulo?(nil)
                    let parado = abs(v.translation.width) < 2 && abs(v.translation.height) < 2
                    if parado { cfg.selecaoXFaixa?(nil); cfg.selecaoYFaixa?(nil) }
                }
            return AnyView(base.gesture(arrasto))
        }
        let pan = DragGesture(minimumDistance: 2, coordinateSpace: .local)
            .onChanged { v in
                let ini = inicio.wrappedValue ?? rolagem.wrappedValue
                if inicio.wrappedValue == nil { inicio.wrappedValue = ini }
                rolagem.wrappedValue = CGSize(width: ini.width + v.translation.width, height: ini.height + v.translation.height)
                if let r = cfg.rolagemX, let val = proxy._g.x.valor(em: 0) { r.set(val) }
                if let r = cfg.rolagemY, let val = proxy._g.y.valor(em: H) { r.set(val) }
            }
            .onEnded { v in
                inicio.wrappedValue = nil
                _cAlinharRolagem(cfg, proxy, rolagem, W: W, H: H, fim: v)
            }
        return AnyView(base.gesture(pan))
    }

    // MARK: retângulos (barras e RectangleMark)

    private func _ponto(_ c: _CCanal?, _ e: _CEscala) -> CGFloat? {
        switch c {
        case let .pixel(p)?: return p
        case let .valor(v, f, unidade)?:
            if unidade, let f, let a = e.px(v), let b = e.px(f) { return (a + b) / 2 }
            return e.px(v)
        case nil: return nil
        }
    }

    /// a faixa de uma marca num eixo de posição: um intervalo dado, uma faixa de categoria ou uma largura em volta
    private func _faixa(_ c: _CCanal?, _ c2: _CCanal?, _ e: _CEscala, dim: MarkDimension, fracao: CGFloat, continuoPadrao: CGFloat, dodge: (Int, Int)?) -> (CGFloat, CGFloat)? {
        if let c2 {
            guard let a = _ponto(c, e), let b = _ponto(c2, e) else { return nil }
            return (a, b)
        }
        guard let c else { return nil }
        if case let .pixel(p) = c { return (p - continuoPadrao / 2, p + continuoPadrao / 2) }
        if case let .valor(v, f?, _) = c, e.continua, let a = e.px(v), let b = e.px(f) {
            if dim.ehAutomatico { return (a, b) }
            let w = dim.resolver(abs(b - a), padrao: 1)
            return ((a + b) / 2 - w / 2, (a + b) / 2 + w / 2)
        }
        guard let centro = e.px(c.valor ?? .numero(0)) else { return nil }
        let vao = e.especie == .categoria ? e.banda : continuoPadrao / max(fracao, 0.01)
        let w = dim.resolver(vao, padrao: fracao)
        if let (i, n) = dodge, n > 1 {
            let sub = w / CGFloat(n)
            let ini = centro - w / 2 + CGFloat(i) * sub
            return (ini, ini + sub)
        }
        return (centro - w / 2, centro + w / 2)
    }

    private func _retangulo(_ m: _CMarca, _ i: Int, _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, pilha: [Int: (Double, Double)], xCat: Bool, yCat: Bool, dodges: [_CV]) -> CGRect? {
        let barra = m.tipo == .barra
        let fracao: CGFloat = barra ? 0.7 : 1
        let padraoContinuo: CGFloat = barra ? 12 : 20
        let dodge: (Int, Int)? = m.estado.posicaoPor.flatMap { p in dodges.firstIndex(of: p).map { ($0, dodges.count) } }
        let emY = barra ? _valorEmY(m, xCat: xCat, yCat: yCat) : true
        var x0: CGFloat, x1: CGFloat, y0: CGFloat, y1: CGFloat
        let base0 = ey.px(.numero(0)).map { min(max($0, min(ey.a, ey.b)), max(ey.a, ey.b)) } ?? H
        let baseX0 = ex.px(.numero(0)).map { min(max($0, min(ex.a, ex.b)), max(ex.a, ex.b)) } ?? 0
        if barra && emY && m.y?.valor != nil && m.y2 == nil, case .valor(_, nil, _)? = m.y {
            guard let fx = _faixa(m.x, m.x2, ex, dim: m.largura, fracao: fracao, continuoPadrao: padraoContinuo, dodge: dodge) else { return nil }
            (x0, x1) = fx
            if let p = pilha[i] {
                guard let a = ey.px(.numero(p.0)), let b = ey.px(.numero(p.1)) else { return nil }
                (y0, y1) = (a, b)
            } else {
                guard let b = _ponto(m.y, ey) else { return nil }
                (y0, y1) = (base0, b)
            }
        } else if barra && !emY && m.x?.valor != nil && m.x2 == nil, case .valor(_, nil, _)? = m.x {
            guard let fy = _faixa(m.y, m.y2, ey, dim: m.altura, fracao: fracao, continuoPadrao: padraoContinuo, dodge: dodge) else { return nil }
            (y0, y1) = fy
            if let p = pilha[i] {
                guard let a = ex.px(.numero(p.0)), let b = ex.px(.numero(p.1)) else { return nil }
                (x0, x1) = (a, b)
            } else {
                guard let b = _ponto(m.x, ex) else { return nil }
                (x0, x1) = (baseX0, b)
            }
        } else {
            // os dois eixos como faixa (ou a área inteira quando o canal falta)
            if m.x == nil && m.x2 == nil { (x0, x1) = (0, W) }
            else if case .pixel? = m.x, m.x2 == nil { (x0, x1) = (_ponto(m.x, ex) ?? 0, W) }
            else if m.x == nil, let b = _ponto(m.x2, ex) { (x0, x1) = (0, b) }
            else {
                guard let fx = _faixa(m.x, m.x2, ex, dim: m.largura, fracao: fracao, continuoPadrao: padraoContinuo, dodge: dodge) else { return nil }
                (x0, x1) = fx
            }
            if m.y == nil && m.y2 == nil { (y0, y1) = (H, 0) }
            else if case .pixel? = m.y, m.y2 == nil { (y0, y1) = (_ponto(m.y, ey) ?? H, 0) }
            else if m.y == nil, let b = _ponto(m.y2, ey) { (y0, y1) = (H, b) }
            else {
                guard let fy = _faixa(m.y, m.y2, ey, dim: m.altura, fracao: fracao, continuoPadrao: padraoContinuo, dodge: dodge) else { return nil }
                (y0, y1) = fy
            }
        }
        x0 += m.estado.dx0; x1 += m.estado.dx1
        y0 += m.estado.dy0; y1 += m.estado.dy1
        return CGRect(x: min(x0, x1), y: min(y0, y1), width: abs(x1 - x0), height: abs(y1 - y0))
    }

    // MARK: estilos de uma marca

    private func _estilo(_ m: _CMarca, _ g: _CGraficoRes) -> AnyShapeStyle {
        if let e = m.estado.estilo { return e }
        if let v = m.estado.estiloPor, let e = g.estilo.pegar(v) { return e }
        return AnyShapeStyle(Color.blue)
    }

    private func _traco(_ m: _CMarca, _ g: _CGraficoRes, padrao: StrokeStyle) -> StrokeStyle {
        if let t = m.estado.traco { return t }
        if let v = m.estado.tracoPor, let t = g.traco.pegar(v) { return t }
        return padrao
    }

    private func _simbolo(_ m: _CMarca, _ g: _CGraficoRes) -> AnyChartSymbolShape? {
        if let s = m.estado.simbolo { return s }
        if let v = m.estado.simboloPor { return g.simbolo.pegar(v) }
        return nil
    }

    private func _tamanhoSimbolo(_ m: _CMarca, _ g: _CGraficoRes) -> CGSize {
        if let t = m.estado.tamanhoSimbolo { return t }
        if let v = m.estado.tamanhoPor, let area = g.tamanho.pegar(v) {
            let l = area > 0 ? area.squareRoot() : 0
            return CGSize(width: l, height: l)
        }
        return CGSize(width: 8, height: 8)
    }

    /// os efeitos comuns de uma marca (opacidade, desfoque, sombra, recorte, máscara, camada)
    private func _efeitos(_ v: AnyView, _ m: _CMarca, _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> AnyView {
        var r = v
        let st = m.estado
        if let recorte = st.recorte {
            r = AnyView(r.clipShape(recorte, style: st.recorteEstilo))
        }
        if let mascara = st.mascara {
            var caminho = Path()
            for k in mascara {
                caminho.addPath(_caminhoDaMarca(k, ex, ey, W, H, g))
            }
            let c = caminho
            r = AnyView(r.mask(alignment: .topLeading) { _CCaminho(caminho: c).fill(Color.black).frame(width: W, height: H) })
        }
        if st.camada { r = AnyView(r.compositingGroup()) }
        if st.opacidade < 1 { r = AnyView(r.opacity(st.opacidade)) }
        if st.desfoque > 0 { r = AnyView(r.blur(radius: st.desfoque)) }
        if let s = st.sombra { r = AnyView(r.shadow(color: s.cor, radius: s.raio, x: s.x, y: s.y)) }
        if st.acessOculto { r = AnyView(r.accessibilityHidden(true)) }
        return r
    }

    /// o contorno aproximado de uma marca de máscara
    private func _caminhoDaMarca(_ m: _CMarca, _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> Path {
        switch m.tipo {
        case .barra, .retangulo:
            let r = _retangulo(m, -1, ex, ey, W, H, pilha: [:], xCat: ex.especie == .categoria, yCat: ey.especie == .categoria, dodges: [])
            return r.map { Path($0) } ?? Path()
        case .ponto:
            let p = CGPoint(x: _ponto(m.x, ex) ?? W / 2, y: _ponto(m.y, ey) ?? H / 2)
            let t = _tamanhoSimbolo(m, g)
            return Path(ellipseIn: CGRect(x: p.x - t.width / 2, y: p.y - t.height / 2, width: t.width, height: t.height))
        default:
            return Path(CGRect(x: 0, y: 0, width: W, height: H))
        }
    }

    /// preenche um Path: com o estilo alinhado à área do plot ou à caixa da própria marca
    private func _preencher(_ p: Path, _ caixa: CGRect, _ estilo: AnyShapeStyle, alinhado: Bool, _ W: CGFloat, _ H: CGFloat) -> AnyView {
        if alinhado || caixa.width <= 0 || caixa.height <= 0 {
            return AnyView(_CCaminho(caminho: p).fill(estilo).frame(width: W, height: H))
        }
        let local = p.applying(CGAffineTransform(translationX: -caixa.minX, y: -caixa.minY))
        return AnyView(_CCaminho(caminho: local).fill(estilo).frame(width: caixa.width, height: caixa.height).position(x: caixa.midX, y: caixa.midY))
    }

    private func _tracar(_ p: Path, _ estilo: AnyShapeStyle, _ traco: StrokeStyle, _ W: CGFloat, _ H: CGFloat) -> AnyView {
        AnyView(_CCaminho(caminho: p).stroke(estilo, style: traco).frame(width: W, height: H))
    }

    // MARK: anotações

    private func _alinhamentoAnotacao(_ a: AnnotationPosition, _ al: Alignment) -> Alignment {
        switch a._k {
        case 2: return .bottom
        case 3: return .top
        case 4: return .trailing
        case 5: return .leading
        case 6: return .bottomTrailing
        case 7: return .bottomLeading
        case 8: return .topTrailing
        case 9: return .topLeading
        case 1: return al
        default: return .bottom
        }
    }

    private func _anotacoes(_ m: _CMarca, _ caixa: CGRect, _ W: CGFloat, _ H: CGFloat) -> [_CItem] {
        var out: [_CItem] = []
        for a in m.estado.anotacoes {
            let ctx = AnnotationContext(targetSize: caixa.size)
            let v = a.conteudo(ctx)
            let esp = a.espaco ?? 4
            if a.posicao._k == 1 {
                out.append(_CItem(vista: AnyView(v.frame(width: max(caixa.width, 1), height: max(caixa.height, 1), alignment: a.alinhamento).position(x: caixa.midX, y: caixa.midY)), z: m.estado.zIndice + 0.5, ordem: m.ordem))
                continue
            }
            let d = a.posicao._direcao
            var x = caixa.midX + d.0 * (caixa.width / 2 + esp)
            var y = caixa.midY + d.1 * (caixa.height / 2 + esp)
            // dentro da área do plot, a menos que o transbordo esteja desligado
            if a.transbordo._x._k != 3 { x = min(max(x, 0), W) }
            if a.transbordo._y._k != 3 { y = min(max(y, 0), H) }
            let al = _alinhamentoAnotacao(a.posicao, a.alinhamento)
            out.append(_CItem(vista: AnyView(v.fixedSize().frame(width: 0, height: 0, alignment: al).position(x: x, y: y)), z: m.estado.zIndice + 0.5, ordem: m.ordem))
        }
        return out
    }

    // MARK: desenho de cada tipo

    private func _desenharRetangulo(_ m: _CMarca, _ r: CGRect, _ g: _CGraficoRes, _ W: CGFloat, _ H: CGFloat) -> [_CItem] {
        let estilo = _estilo(m, g)
        let p = m.estado.raioCanto > 0
            ? Path(roundedRect: r, cornerRadius: min(m.estado.raioCanto, min(r.width, r.height) / 2), style: m.estado.estiloCanto)
            : Path(r)
        let v = _efeitos(_preencher(p, r, estilo, alinhado: m.estado.alinhaEstilo, W, H), m, g.x, g.y, W, H, g)
        return [_CItem(vista: v, z: m.estado.zIndice, ordem: m.ordem)] + _anotacoes(m, r, W, H)
    }

    private func _vistaSimbolo(_ m: _CMarca, _ c: CGPoint, _ g: _CGraficoRes, padrao: AnyChartSymbolShape) -> (AnyView, CGRect) {
        let t = _tamanhoSimbolo(m, g)
        let caixa = CGRect(x: c.x - t.width / 2, y: c.y - t.height / 2, width: t.width, height: t.height)
        if let sv = m.estado.simboloView {
            return (AnyView(sv.fixedSize().position(x: c.x, y: c.y)), caixa)
        }
        let forma = _simbolo(m, g) ?? padrao
        let estilo = _estilo(m, g)
        return (AnyView(forma.fill(estilo).frame(width: t.width, height: t.height).position(x: c.x, y: c.y)), caixa)
    }

    private func _desenharPonto(_ m: _CMarca, _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> [_CItem] {
        guard let x = m.x == nil ? W / 2 : _ponto(m.x, ex), let y = m.y == nil ? H / 2 : _ponto(m.y, ey) else { return [] }
        let c = CGPoint(x: x + m.estado.dx0, y: y + m.estado.dy0)
        let (v, caixa) = _vistaSimbolo(m, c, g, padrao: AnyChartSymbolShape(BasicChartSymbolShape.circle))
        return [_CItem(vista: _efeitos(v, m, ex, ey, W, H, g), z: m.estado.zIndice, ordem: m.ordem)] + _anotacoes(m, caixa, W, H)
    }

    private func _desenharRegra(_ m: _CMarca, _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> [_CItem] {
        var a = CGPoint.zero, b = CGPoint.zero
        let temX = m.x?.valor != nil || m.x2?.valor != nil
        let temY = m.y?.valor != nil || m.y2?.valor != nil
        if temY && (m.y2 == nil) && !(m.x?.valor != nil && m.x2 == nil) {
            // horizontal: y fixo, de xStart a xEnd (ou a largura toda)
            guard let y = _ponto(m.y, ey) else { return [] }
            a = CGPoint(x: _ponto(m.x, ex) ?? 0, y: y)
            b = CGPoint(x: m.x2.flatMap { _ponto($0, ex) } ?? W, y: y)
        } else if temX {
            guard let x = _ponto(m.x, ex) else { return [] }
            a = CGPoint(x: x, y: _ponto(m.y, ey) ?? H)
            b = CGPoint(x: x, y: m.y2.flatMap { _ponto($0, ey) } ?? 0)
        } else {
            return []
        }
        a.x += m.estado.dx0; b.x += m.estado.dx1
        a.y += m.estado.dy0; b.y += m.estado.dy1
        var p = Path()
        p.move(to: a)
        p.addLine(to: b)
        let traco = _traco(m, g, padrao: StrokeStyle(lineWidth: 1))
        let v = _efeitos(_tracar(p, _estilo(m, g), traco, W, H), m, ex, ey, W, H, g)
        let caixa = CGRect(x: min(a.x, b.x), y: min(a.y, b.y), width: abs(b.x - a.x), height: abs(b.y - a.y))
        return [_CItem(vista: v, z: m.estado.zIndice, ordem: m.ordem)] + _anotacoes(m, caixa, W, H)
    }

    /// o caminho de uma série de pontos com o método de interpolação
    private func _curva(_ pts: [CGPoint], _ metodo: InterpolationMethod, _ p: inout Path, continuar: Bool) {
        guard let primeiro = pts.first else { return }
        if continuar { p.addLine(to: primeiro) } else { p.move(to: primeiro) }
        guard pts.count > 1 else { return }
        switch metodo.storage {
        case .linear:
            for q in pts.dropFirst() { p.addLine(to: q) }
        case let .step(t):
            for i in 1..<pts.count {
                let a = pts[i - 1], b = pts[i]
                let xm = a.x + (b.x - a.x) * t
                p.addLine(to: CGPoint(x: xm, y: a.y))
                p.addLine(to: CGPoint(x: xm, y: b.y))
                p.addLine(to: b)
            }
        case .monotone:
            // Fritsch–Carlson
            let n = pts.count
            var d = [CGFloat](repeating: 0, count: n - 1)
            for i in 0..<(n - 1) {
                let dx = pts[i + 1].x - pts[i].x
                d[i] = dx != 0 ? (pts[i + 1].y - pts[i].y) / dx : 0
            }
            var mm = [CGFloat](repeating: 0, count: n)
            mm[0] = d[0]; mm[n - 1] = d[n - 2]
            if n > 2 {
                for i in 1..<(n - 1) { mm[i] = d[i - 1] * d[i] <= 0 ? 0 : (d[i - 1] + d[i]) / 2 }
            }
            for i in 0..<(n - 1) where d[i] != 0 {
                let a = mm[i] / d[i], b = mm[i + 1] / d[i]
                let s = a * a + b * b
                if s > 9 {
                    let tau = 3 / s.squareRoot()
                    mm[i] = tau * a * d[i]; mm[i + 1] = tau * b * d[i]
                }
            }
            for i in 0..<(n - 1) {
                let a = pts[i], b = pts[i + 1]
                let h = (b.x - a.x) / 3
                p.addCurve(to: b, control1: CGPoint(x: a.x + h, y: a.y + mm[i] * h), control2: CGPoint(x: b.x - h, y: b.y - mm[i + 1] * h))
            }
        case let .cardinal(tensao):
            _spline(pts, fator: (1 - tensao) / 6, &p)
        case let .catmullRom(alfa):
            _ = alfa
            _spline(pts, fator: 1.0 / 6, &p)
        }
    }

    private func _spline(_ pts: [CGPoint], fator: CGFloat, _ p: inout Path) {
        for i in 0..<(pts.count - 1) {
            let p0 = pts[max(i - 1, 0)], p1 = pts[i], p2 = pts[i + 1], p3 = pts[min(i + 2, pts.count - 1)]
            let c1 = CGPoint(x: p1.x + (p2.x - p0.x) * fator, y: p1.y + (p2.y - p0.y) * fator)
            let c2 = CGPoint(x: p2.x - (p3.x - p1.x) * fator, y: p2.y - (p3.y - p1.y) * fator)
            p.addCurve(to: p2, control1: c1, control2: c2)
        }
    }

    private func _desenharLinha(_ ms: [_CMarca], _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> [_CItem] {
        guard let m0 = ms.first else { return [] }
        var pts: [CGPoint] = []
        var itens: [_CItem] = []
        for m in ms {
            guard let x = _ponto(m.x, ex), let y = _ponto(m.y, ey) else { continue }
            let c = CGPoint(x: x + m.estado.dx0, y: y + m.estado.dy0)
            pts.append(c)
            if m.estado.simbolo != nil || m.estado.simboloPor != nil || m.estado.simboloView != nil {
                let (v, caixa) = _vistaSimbolo(m, c, g, padrao: AnyChartSymbolShape(BasicChartSymbolShape.circle))
                itens.append(_CItem(vista: v, z: m.estado.zIndice + 0.1, ordem: m.ordem))
                itens += _anotacoes(m, caixa, W, H)
            } else if !m.estado.anotacoes.isEmpty {
                itens += _anotacoes(m, CGRect(x: c.x, y: c.y, width: 0, height: 0), W, H)
            }
        }
        var p = Path()
        _curva(pts, m0.estado.interpolacao, &p, continuar: false)
        let traco = _traco(m0, g, padrao: StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
        let linha = _efeitos(_tracar(p, _estilo(m0, g), traco, W, H), m0, ex, ey, W, H, g)
        return [_CItem(vista: linha, z: m0.estado.zIndice, ordem: m0.ordem)] + itens
    }

    private func _desenharArea(_ ms: [(_CMarca, (Double, Double)?)], _ ex: _CEscala, _ ey: _CEscala, _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes, xCat: Bool, yCat: Bool) -> [_CItem] {
        guard let m0 = ms.first?.0 else { return [] }
        let emY = _valorEmY(m0, xCat: xCat, yCat: yCat)
        var cima: [CGPoint] = [], baixo: [CGPoint] = []
        let base0 = emY ? (ey.px(.numero(0)) ?? H) : (ex.px(.numero(0)) ?? 0)
        for (m, pilha) in ms {
            if emY {
                guard let x = _ponto(m.x, ex) else { continue }
                var y0: CGFloat, y1: CGFloat
                if let pilha, let a = ey.px(.numero(pilha.0)), let b = ey.px(.numero(pilha.1)) { (y0, y1) = (a, b) }
                else if m.y2 != nil, let a = _ponto(m.y, ey), let b = _ponto(m.y2, ey) { (y0, y1) = (a, b) }
                else if case let .valor(v, f?, _)? = m.y, let a = ey.px(v), let b = ey.px(f) { (y0, y1) = (a, b) }
                else if let b = _ponto(m.y, ey) { (y0, y1) = (base0, b) }
                else { continue }
                baixo.append(CGPoint(x: x + m.estado.dx0, y: y0 + m.estado.dy0))
                cima.append(CGPoint(x: x + m.estado.dx0, y: y1 + m.estado.dy1))
            } else {
                guard let y = _ponto(m.y, ey) else { continue }
                var x0: CGFloat, x1: CGFloat
                if let pilha, let a = ex.px(.numero(pilha.0)), let b = ex.px(.numero(pilha.1)) { (x0, x1) = (a, b) }
                else if m.x2 != nil, let a = _ponto(m.x, ex), let b = _ponto(m.x2, ex) { (x0, x1) = (a, b) }
                else if let b = _ponto(m.x, ex) { (x0, x1) = (base0, b) }
                else { continue }
                baixo.append(CGPoint(x: x0 + m.estado.dx0, y: y + m.estado.dy0))
                cima.append(CGPoint(x: x1 + m.estado.dx1, y: y + m.estado.dy0))
            }
        }
        guard !cima.isEmpty else { return [] }
        var p = Path()
        _curva(cima, m0.estado.interpolacao, &p, continuar: false)
        _curva(baixo.reversed(), m0.estado.interpolacao, &p, continuar: true)
        p.closeSubpath()
        let caixa = p.boundingRect
        let v = _efeitos(_preencher(p, caixa, _estilo(m0, g), alinhado: m0.estado.alinhaEstilo, W, H), m0, ex, ey, W, H, g)
        var itens = [_CItem(vista: v, z: m0.estado.zIndice, ordem: m0.ordem)]
        for (m, _) in ms where !m.estado.anotacoes.isEmpty {
            if let x = _ponto(m.x, ex), let y = _ponto(m.y, ey) { itens += _anotacoes(m, CGRect(x: x, y: y, width: 0, height: 0), W, H) }
        }
        return itens
    }

    private func _desenharSetores(_ ms: [_CMarca], _ W: CGFloat, _ H: CGFloat, _ g: _CGraficoRes) -> [_CItem] {
        let valores = ms.map { max($0.angulo?.continuo ?? 0, 0) }
        let total = valores.reduce(0, +)
        g.totalSetores = total
        g.temSetores = true
        guard total > 0 else { return [] }
        let centro = CGPoint(x: W / 2, y: H / 2)
        let R = min(W, H) / 2
        var acumulado: Double = 0
        var out: [_CItem] = []
        for (i, m) in ms.enumerated() {
            let ini = acumulado / total * 2 * Double.pi
            acumulado += valores[i]
            let fim = acumulado / total * 2 * Double.pi
            let externo: CGFloat
            switch m.raioExterno.storage {
            case .automatic: externo = R
            case let .fixed(v): externo = v
            case let .ratio(r): externo = R * r
            case let .inset(d): externo = max(R - d, 0)
            }
            let interno: CGFloat
            switch m.raioInterno.storage {
            case .automatic: interno = 0
            case let .fixed(v): interno = v
            case let .ratio(r): interno = externo * r
            case let .inset(d): interno = max(externo - d, 0)
            }
            let folga = Double((m.insetAngular ?? 0) / 2 / max(externo, 1))
            let a0 = ini + folga, a1 = max(fim - folga, a0)
            // ângulos do SwiftUI: zero no leste, sentido horário na tela; o gráfico começa no meio-dia
            let s0 = Angle.radians(a0 - Double.pi / 2), s1 = Angle.radians(a1 - Double.pi / 2)
            var p = Path()
            p.addArc(center: centro, radius: externo, startAngle: s0, endAngle: s1, clockwise: false)
            if interno > 0 {
                p.addArc(center: centro, radius: interno, startAngle: s1, endAngle: s0, clockwise: true)
            } else {
                p.addLine(to: centro)
            }
            p.closeSubpath()
            let caixa = p.boundingRect
            let v = _efeitos(_preencher(p, caixa, _estilo(m, g), alinhado: m.estado.alinhaEstilo, W, H), m, g.x, g.y, W, H, g)
            out.append(_CItem(vista: v, z: m.estado.zIndice, ordem: m.ordem))
            if !m.estado.anotacoes.isEmpty {
                let meio = (a0 + a1) / 2 - Double.pi / 2
                let raio = (externo + interno) / 2
                let pc = CGPoint(x: centro.x + raio * CGFloat(Foundation.cos(meio)), y: centro.y + raio * CGFloat(Foundation.sin(meio)))
                var mm = m
                mm.estado.anotacoes = mm.estado.anotacoes.map { a in var b = a; if b.posicao._k == 0 { b.posicao = .overlay }; return b }
                out += _anotacoes(mm, CGRect(x: pc.x - 20, y: pc.y - 10, width: 40, height: 20), W, H)
            }
        }
        return out
    }

    // MARK: eixos

    static func _marcasPadrao(categoria: Bool, posicao: AxisMarkPosition) -> _CEixoMarcas {
        let rot = _CEixoRotulo(centrado: nil, ancora: nil, orientacao: .automatic, colisao: .automatic, espacoH: nil, espacoV: nil, vista: nil, formato: nil)
        var pecas: [_CEixoPeca] = [.tique(centrada: nil, comprimento: .automatic, traco: nil), .rotulo(rot)]
        if !categoria { pecas.insert(.grade(centrada: nil, traco: nil), at: 0) }
        let estilizadas = pecas.map { _CEixoPecaEstilizada(peca: $0, estilo: nil, fonte: nil, deslocamento: .zero) }
        return _CEixoMarcas(preset: .automatic, posicao: posicao, valores: .automatic, explicitos: nil, pecas: { _ in estilizadas }, camada: false)
    }

    private func _temRotulo(_ m: _CEixoMarcas) -> Bool {
        let amostra = m.pecas(AxisValue(_valor: .numero(0), _indice: 0, _total: 1))
        return amostra.contains { if case .rotulo = $0.peca { return true } else { return false } }
    }

    private func _alinhamentoTitulo(_ a: Alignment?, horizontal: Bool) -> Alignment {
        guard let a else { return .center }
        if a == .leading || a == .topLeading || a == .bottomLeading { return .leading }
        if a == .trailing || a == .topTrailing || a == .bottomTrailing { return .trailing }
        return .center
    }

    private func _xTitulo(_ a: Alignment?, _ L: CGFloat, _ W: CGFloat) -> CGFloat {
        switch _alinhamentoTitulo(a, horizontal: true) {
        case .leading: return L
        case .trailing: return L + W
        default: return L + W / 2
        }
    }

    /// a grade e o eixo (tiques e rótulos), em coordenadas da área do plot
    private func _desenharEixo(_ grupos: [_CEixoMarcas], _ e: _CEscala, horizontal: Bool, W: CGFloat, H: CGFloat) -> (grade: [AnyView], eixo: [AnyView]) {
        var grade: [AnyView] = [], eixo: [AnyView] = []
        let comprimento = horizontal ? W : H
        let limite = (min(e.a, e.b) - 0.5)...(max(e.a, e.b) + 0.5)
        let visivel = 0...comprimento
        for grupo in grupos {
            let mk = _cMarcasEixo(e, grupo.valores, explicitos: grupo.explicitos, comprimento: comprimento)
            // posição do eixo: x embaixo (ou em cima), y à direita (ou à esquerda)
            let lado: Int
            switch grupo.posicao._k {
            case 1: lado = horizontal ? 4 : 1
            case 2: lado = horizontal ? 4 : 2
            case 3: lado = horizontal ? 3 : 2
            case 4: lado = horizontal ? 4 : 2
            default: lado = horizontal ? 4 : 2
            }
            let dentro = grupo.preset._k == 3
            for (i, cv) in mk.valores.enumerated() {
                guard let centro = e.px(cv), limite.contains(centro), visivel.contains(centro) || e.especie == .categoria else { continue }
                let valor = AxisValue(_valor: cv, _indice: i, _total: mk.valores.count)
                for pe in grupo.pecas(valor) {
                    var pos = centro
                    let corPadrao = AnyShapeStyle(Color.gray.opacity(0.5))
                    switch pe.peca {
                    case let .grade(centrada, traco):
                        if centrada == true || (centrada == nil && e.especie != .categoria) { pos = centro } else { pos = centro - e.banda / 2 }
                        var p = Path()
                        if horizontal { p.move(to: CGPoint(x: pos, y: 0)); p.addLine(to: CGPoint(x: pos, y: H)) }
                        else { p.move(to: CGPoint(x: 0, y: pos)); p.addLine(to: CGPoint(x: W, y: pos)) }
                        let v = _CCaminho(caminho: p).stroke(pe.estilo ?? corPadrao, style: traco ?? StrokeStyle(lineWidth: 0.5))
                            .frame(width: W, height: H).offset(x: pe.deslocamento.width, y: pe.deslocamento.height)
                        grade.append(AnyView(v))
                    case let .tique(centrada, comprimentoTique, traco):
                        if centrada == false && e.especie == .categoria { pos = centro - e.banda / 2 }
                        let l: CGFloat = comprimentoTique._k == 3 ? comprimentoTique._v : (comprimentoTique._k == 0 ? 4 : 4 + comprimentoTique._v)
                        var p = Path()
                        if horizontal {
                            let y0: CGFloat = lado == 3 ? 0 : H
                            let sentido: CGFloat = (lado == 3) != dentro ? -1 : 1
                            p.move(to: CGPoint(x: pos, y: y0)); p.addLine(to: CGPoint(x: pos, y: y0 + sentido * l))
                        } else {
                            let x0: CGFloat = lado == 1 ? 0 : W
                            let sentido: CGFloat = (lado == 1) != dentro ? -1 : 1
                            p.move(to: CGPoint(x: x0, y: pos)); p.addLine(to: CGPoint(x: x0 + sentido * l, y: pos))
                        }
                        let v = _CCaminho(caminho: p).stroke(pe.estilo ?? corPadrao, style: traco ?? StrokeStyle(lineWidth: 0.5))
                            .frame(width: W, height: H).offset(x: pe.deslocamento.width, y: pe.deslocamento.height)
                        eixo.append(AnyView(v))
                    case let .rotulo(r):
                        if r.centrado == false && e.especie == .categoria { pos = centro - e.banda / 2 }
                        let conteudo: AnyView
                        if let vista = r.vista {
                            conteudo = vista
                        } else {
                            let texto = r.formato?(cv) ?? _cRotulo(cv, passo: mk.passo, componente: mk.componente)
                            conteudo = AnyView(Text(verbatim: texto))
                        }
                        var rot = AnyView(conteudo.font(pe.fonte ?? .system(size: 10)).foregroundStyle(pe.estilo ?? AnyShapeStyle(Color.secondary)).lineLimit(1).fixedSize())
                        if r.orientacao._k == 2 { rot = AnyView(rot.rotationEffect(.degrees(-90))) }
                        if r.orientacao._k == 3 { rot = AnyView(rot.rotationEffect(.degrees(90))) }
                        let x: CGFloat, y: CGFloat, al: Alignment
                        if horizontal {
                            x = pos
                            if lado == 3 { y = dentro ? 4 + (r.espacoV ?? 0) : -4 - (r.espacoV ?? 0); al = dentro ? .top : .bottom }
                            else { y = dentro ? H - 4 - (r.espacoV ?? 0) : H + 4 + (r.espacoV ?? 0); al = dentro ? .bottom : .top }
                        } else {
                            y = pos
                            if lado == 1 { x = dentro ? 4 + (r.espacoH ?? 0) : -4 - (r.espacoH ?? 0); al = dentro ? .leading : .trailing }
                            else { x = dentro ? W - 4 - (r.espacoH ?? 0) : W + 4 + (r.espacoH ?? 0); al = dentro ? .trailing : .leading }
                        }
                        let alFinal: Alignment = r.ancora.map { a in
                            Alignment(horizontal: a.x < 0.34 ? .leading : (a.x > 0.66 ? .trailing : .center), vertical: a.y < 0.34 ? .top : (a.y > 0.66 ? .bottom : .center))
                        } ?? al
                        let v = rot.frame(width: 0, height: 0, alignment: alFinal)
                            .position(x: x + pe.deslocamento.width, y: y + pe.deslocamento.height)
                        eixo.append(AnyView(v))
                    }
                }
            }
        }
        return (grade, eixo)
    }

    // MARK: legenda

    struct _CEntrada {
        var rotulo: String
        var estilo: AnyShapeStyle
        var simbolo: AnyChartSymbolShape?
        var traco: StrokeStyle?
    }

    private func _entradasLegenda(_ g: _CGraficoRes, _ ms: [_CMarca]) -> [_CEntrada] {
        if g.estilo.continua { return [] }
        var out: [_CEntrada] = []
        let dominio = !g.estilo.dominio.isEmpty ? g.estilo.dominio : (!g.simbolo.dominio.isEmpty ? g.simbolo.dominio : g.traco.dominio)
        let soLinhas = ms.allSatisfy { $0.tipo == .linha }
        for cv in dominio {
            let texto: String
            switch cv {
            case let .texto(s): texto = s
            case let .numero(n): texto = _cFormatarNumero(n, casas: n == n.rounded() ? 0 : 2)
            case let .data(d): texto = _cRotuloData(d, .day)
            }
            out.append(_CEntrada(rotulo: texto, estilo: g.estilo.pegar(cv) ?? AnyShapeStyle(Color.blue), simbolo: g.simbolo.pegar(cv), traco: soLinhas ? g.traco.pegar(cv) : nil))
        }
        return out
    }

    private func _vistaLegenda(_ entradas: [_CEntrada], posicao: AnnotationPosition, larguraLegenda: CGFloat, margem: (topo: CGFloat, base: CGFloat, esq: CGFloat, dir: CGFloat), W: CGFloat, H: CGFloat) -> AnyView {
        let conteudo: AnyView
        if let v = config.legenda.vista {
            conteudo = v
        } else {
            let itens = entradas.map { e -> AnyView in
                let marca: AnyView
                if let s = e.simbolo {
                    marca = AnyView(s.fill(e.estilo).frame(width: 8, height: 8))
                } else if let t = e.traco, !t.dash.isEmpty {
                    marca = AnyView(_CCaminho(caminho: { var p = Path(); p.move(to: CGPoint(x: 0, y: 4)); p.addLine(to: CGPoint(x: 14, y: 4)); return p }()).stroke(e.estilo, style: t).frame(width: 14, height: 8))
                } else {
                    marca = AnyView(Circle().fill(e.estilo).frame(width: 8, height: 8))
                }
                return AnyView(HStack(spacing: 4) {
                    marca
                    Text(verbatim: e.rotulo).font(.system(size: 10)).foregroundStyle(Color.secondary).lineLimit(1)
                })
            }
            if posicao == .leading || posicao == .trailing {
                conteudo = AnyView(VStack(alignment: .leading, spacing: 4) { ForEach(0..<itens.count, id: \.self) { i in itens[i] } })
            } else {
                conteudo = AnyView(HStack(spacing: 12) { ForEach(0..<itens.count, id: \.self) { i in itens[i] } })
            }
        }
        let esp = config.legenda.espaco ?? 0
        let al = config.legenda.alinhamento ?? .leading
        switch posicao {
        case .top:
            return AnyView(conteudo.fixedSize().frame(width: W, height: 18, alignment: al).position(x: margem.esq + W / 2, y: 11 - esp))
        case .leading:
            return AnyView(conteudo.fixedSize().frame(width: larguraLegenda, height: H, alignment: .topLeading).position(x: larguraLegenda / 2, y: margem.topo + H / 2))
        case .trailing:
            return AnyView(conteudo.fixedSize().frame(width: larguraLegenda, height: H, alignment: .topLeading).position(x: tamanho.width - larguraLegenda / 2, y: margem.topo + H / 2))
        default:
            return AnyView(conteudo.fixedSize().frame(width: W, height: 18, alignment: al).position(x: margem.esq + W / 2, y: tamanho.height - 11 + esp))
        }
    }
}

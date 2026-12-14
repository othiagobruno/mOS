// mOS — Charts.framework, onda 13: o alvo da rolagem de um gráfico (macOS 15+). ChartScrollTargetBehavior e o
// contexto dele, o alinhamento a valores (ValueAlignedChartScrollTargetBehavior, MajorValueAlignment,
// ValueAlignedLimitBehavior), a paginação (PagingScrollTargetBehavior) e o modificador chartScrollTargetBehavior.
// Assinaturas do Charts.swiftinterface do MacOSX.sdk; código do mOS.
//
// Como funciona no mOS: o gráfico rola pelo arrasto do próprio Chart (chartScrollableAxes, ChartsOnda7Chart.swift).
// Quando o arrasto acaba, _cAlinharRolagem monta o alvo proposto (a área visível onde a rolagem pararia, em pontos
// do conteúdo inteiro do plot) e entrega ao comportamento; o gráfico anda até o alvo que o comportamento devolver.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

/// O ajuste do alvo guardado no _CConfig (o comportamento do chartScrollTargetBehavior).
internal typealias _CAlvoRolagem = (inout ScrollTarget, ChartScrollTargetBehaviorContext) -> Void

// MARK: - contexto

/// O que um comportamento de rolagem de gráfico sabe: o contexto da rolagem (alvo original, velocidade, tamanhos,
/// eixos e ambiente, pelos membros dinâmicos) e o proxy do gráfico, que converte valores em posições.
@available(macOS 15.0, iOS 18.0, *)
@dynamicMemberLookup
public struct ChartScrollTargetBehaviorContext {
    internal var _base: ScrollTargetBehaviorContext
    internal var _proxy: ChartProxy

    internal init(_base: ScrollTargetBehaviorContext, _proxy: ChartProxy) {
        self._base = _base
        self._proxy = _proxy
    }

    public var chartProxy: ChartProxy { _proxy }

    public subscript<T>(dynamicMember keyPath: KeyPath<ScrollTargetBehaviorContext, T>) -> T {
        _base[keyPath: keyPath]
    }
}

// MARK: - protocolo

/// Um comportamento de alvo de rolagem que conhece o gráfico.
@available(macOS 15.0, iOS 18.0, *)
public protocol ChartScrollTargetBehavior: ScrollTargetBehavior {
    func updateTarget(_ target: inout ScrollTarget, context: ChartScrollTargetBehaviorContext)
}

@available(macOS 15.0, iOS 18.0, *)
extension ChartScrollTargetBehavior {
    /// Fora de um Chart (num ScrollView comum) não há proxy de gráfico para converter valores: como no macOS, o
    /// alvo fica o que a rolagem propôs. Dentro do Chart quem chama é o gráfico, com o contexto de gráfico.
    public func updateTarget(_ target: inout ScrollTarget, context: ScrollTargetBehaviorContext) {
        _ = context.originalTarget
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension ChartScrollTargetBehavior {
    public static func valueAligned<P>(unit: P, majorAlignment: MajorValueAlignment<P>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior, P: Plottable, P: Numeric {
        ValueAlignedChartScrollTargetBehavior(unit: unit, majorAlignment: majorAlignment, limitBehavior: limitBehavior)
    }

    public static func valueAligned(matching components: DateComponents, majorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior {
        ValueAlignedChartScrollTargetBehavior(matching: components, majorAlignment: majorAlignment, limitBehavior: limitBehavior)
    }

    public static func valueAligned<X, Y>(xUnit: X, yUnit: Y, xMajorAlignment: MajorValueAlignment<X>? = nil, yMajorAlignment: MajorValueAlignment<Y>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior, X: Plottable, X: Numeric, Y: Plottable, Y: Numeric {
        ValueAlignedChartScrollTargetBehavior(xUnit: xUnit, yUnit: yUnit, xMajorAlignment: xMajorAlignment, yMajorAlignment: yMajorAlignment, limitBehavior: limitBehavior)
    }

    public static func valueAligned(xMatching xComponents: DateComponents, yMatching yComponents: DateComponents, xMajorAlignment: MajorValueAlignment<Date>? = nil, yMajorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior {
        ValueAlignedChartScrollTargetBehavior(xMatching: xComponents, yMatching: yComponents, xMajorAlignment: xMajorAlignment, yMajorAlignment: yMajorAlignment, limitBehavior: limitBehavior)
    }

    public static func valueAligned<Y>(xMatching xComponents: DateComponents, yUnit: Y, xMajorAlignment: MajorValueAlignment<Date>? = nil, yMajorAlignment: MajorValueAlignment<Y>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior, Y: Plottable, Y: Numeric {
        ValueAlignedChartScrollTargetBehavior(xMatching: xComponents, yUnit: yUnit, xMajorAlignment: xMajorAlignment, yMajorAlignment: yMajorAlignment, limitBehavior: limitBehavior)
    }

    public static func valueAligned<X>(xUnit: X, yMatching yComponents: DateComponents, xMajorAlignment: MajorValueAlignment<X>? = nil, yMajorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) -> ValueAlignedChartScrollTargetBehavior where Self == ValueAlignedChartScrollTargetBehavior, X: Plottable, X: Numeric {
        ValueAlignedChartScrollTargetBehavior(xUnit: xUnit, yMatching: yComponents, xMajorAlignment: xMajorAlignment, yMajorAlignment: yMajorAlignment, limitBehavior: limitBehavior)
    }
}

// MARK: - limite e alinhamento maior

/// Se a rolagem pode passar de um alinhamento maior num só gesto.
@available(macOS 15.0, iOS 18.0, *)
public struct ValueAlignedLimitBehavior {
    internal enum _Tipo { case automatico, sempre, nunca }
    internal var _tipo: _Tipo

    internal init(_tipo: _Tipo) { self._tipo = _tipo }

    /// limita quando há um alinhamento maior
    public static var automatic: ValueAlignedLimitBehavior { ValueAlignedLimitBehavior(_tipo: .automatico) }
    /// um gesto anda no máximo até o próximo alinhamento maior (a página, se não houver outro)
    public static var always: ValueAlignedLimitBehavior { ValueAlignedLimitBehavior(_tipo: .sempre) }
    /// sem limite: a velocidade leva a rolagem até onde ela parar
    public static var never: ValueAlignedLimitBehavior { ValueAlignedLimitBehavior(_tipo: .nunca) }
}

/// Os valores maiores em que um gesto de rolagem para (por exemplo, o começo de cada mês).
@available(macOS 15.0, iOS 18.0, *)
public struct MajorValueAlignment<Value> where Value: Plottable {
    internal var _passo: _CPassoRolagem

    internal init(_passo: _CPassoRolagem) { self._passo = _passo }

    public static func unit(_ unit: Value) -> MajorValueAlignment<Value> where Value: Numeric {
        MajorValueAlignment(_passo: .unidade(_cvalor(unit).continuo ?? 1))
    }

    public static func matching(_ components: DateComponents) -> MajorValueAlignment<Value> where Value == Date {
        MajorValueAlignment(_passo: .componentes(components))
    }

    /// a largura (ou altura) visível do gráfico
    public static var page: MajorValueAlignment<Value> { MajorValueAlignment(_passo: .pagina) }
}

/// O passo de um alinhamento: múltiplos de um valor, datas que casam com componentes, ou a página visível.
internal enum _CPassoRolagem {
    case unidade(Double)
    case componentes(DateComponents)
    case pagina
}

// MARK: - alinhamento a valores

/// Para a rolagem em valores do gráfico: múltiplos de uma unidade ou datas que casam com componentes.
@available(macOS 15.0, iOS 18.0, *)
public struct ValueAlignedChartScrollTargetBehavior: ChartScrollTargetBehavior {
    internal var _x: _CPassoRolagem?
    internal var _y: _CPassoRolagem?
    internal var _xMaior: _CPassoRolagem?
    internal var _yMaior: _CPassoRolagem?
    internal var _limite: ValueAlignedLimitBehavior

    /// uma unidade só vale para os dois eixos (o que rolar)
    nonisolated public init<T>(unit: T, majorAlignment: MajorValueAlignment<T>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) where T: Plottable, T: Numeric {
        let p = _CPassoRolagem.unidade(_cvalor(unit).continuo ?? 1)
        _x = p; _y = p
        _xMaior = majorAlignment?._passo; _yMaior = majorAlignment?._passo
        _limite = limitBehavior
    }

    nonisolated public init(matching components: DateComponents, majorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) {
        let p = _CPassoRolagem.componentes(components)
        _x = p; _y = p
        _xMaior = majorAlignment?._passo; _yMaior = majorAlignment?._passo
        _limite = limitBehavior
    }

    nonisolated public init<X, Y>(xUnit: X, yUnit: Y, xMajorAlignment: MajorValueAlignment<X>? = nil, yMajorAlignment: MajorValueAlignment<Y>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) where X: Plottable, X: Numeric, Y: Plottable, Y: Numeric {
        _x = .unidade(_cvalor(xUnit).continuo ?? 1)
        _y = .unidade(_cvalor(yUnit).continuo ?? 1)
        _xMaior = xMajorAlignment?._passo; _yMaior = yMajorAlignment?._passo
        _limite = limitBehavior
    }

    nonisolated public init(xMatching xComponents: DateComponents, yMatching yComponents: DateComponents, xMajorAlignment: MajorValueAlignment<Date>? = nil, yMajorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) {
        _x = .componentes(xComponents)
        _y = .componentes(yComponents)
        _xMaior = xMajorAlignment?._passo; _yMaior = yMajorAlignment?._passo
        _limite = limitBehavior
    }

    nonisolated public init<Y>(xMatching xComponents: DateComponents, yUnit: Y, xMajorAlignment: MajorValueAlignment<Date>? = nil, yMajorAlignment: MajorValueAlignment<Y>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) where Y: Plottable, Y: Numeric {
        _x = .componentes(xComponents)
        _y = .unidade(_cvalor(yUnit).continuo ?? 1)
        _xMaior = xMajorAlignment?._passo; _yMaior = yMajorAlignment?._passo
        _limite = limitBehavior
    }

    nonisolated public init<X>(xUnit: X, yMatching yComponents: DateComponents, xMajorAlignment: MajorValueAlignment<X>? = nil, yMajorAlignment: MajorValueAlignment<Date>? = nil, limitBehavior: ValueAlignedLimitBehavior = .automatic) where X: Plottable, X: Numeric {
        _x = .unidade(_cvalor(xUnit).continuo ?? 1)
        _y = .componentes(yComponents)
        _xMaior = xMajorAlignment?._passo; _yMaior = yMajorAlignment?._passo
        _limite = limitBehavior
    }

    public func updateTarget(_ target: inout ScrollTarget, context: ChartScrollTargetBehaviorContext) {
        let proxy = context.chartProxy
        let visivel = context.containerSize
        let inicio = _cOrigemAtual(proxy)
        let limitar: Bool
        switch _limite._tipo {
        case .sempre: limitar = true
        case .nunca: limitar = false
        case .automatico: limitar = _xMaior != nil || _yMaior != nil
        }
        if context.axes.contains(.horizontal), let passo = _x {
            let e = proxy._g.x
            var px = _cAlinhar(target.rect.minX, inicio: inicio.x, escala: e, passo: passo, pagina: visivel.width)
            if limitar {
                let maior = _xMaior ?? .pagina
                let (lo, hi) = _cVizinhosMaiores(inicio.x, inicio: inicio.x, escala: e, passo: maior, pagina: visivel.width)
                px = min(max(px, lo), hi)
            }
            target.rect.origin.x = px
        }
        if context.axes.contains(.vertical), let passo = _y {
            let e = proxy._g.y
            var px = _cAlinhar(target.rect.minY, inicio: inicio.y, escala: e, passo: passo, pagina: visivel.height)
            if limitar {
                let maior = _yMaior ?? .pagina
                let (lo, hi) = _cVizinhosMaiores(inicio.y, inicio: inicio.y, escala: e, passo: maior, pagina: visivel.height)
                px = min(max(px, lo), hi)
            }
            target.rect.origin.y = px
        }
    }
}

// MARK: - paginação

@available(macOS 15.0, iOS 18.0, *)
extension PagingScrollTargetBehavior: ChartScrollTargetBehavior {
    /// para numa página inteira (a área visível do gráfico), no máximo uma página além de onde o gesto começou
    public func updateTarget(_ target: inout ScrollTarget, context: ChartScrollTargetBehaviorContext) {
        let inicio = _cOrigemAtual(context.chartProxy)
        let pagina = context.containerSize
        if context.axes.contains(.horizontal), pagina.width > 0 {
            let atual = (inicio.x / pagina.width).rounded(.down)
            var n = (target.rect.minX / pagina.width).rounded()
            n = min(max(n, atual - 1), atual + 1)
            target.rect.origin.x = n * pagina.width
        }
        if context.axes.contains(.vertical), pagina.height > 0 {
            let atual = (inicio.y / pagina.height).rounded(.down)
            var n = (target.rect.minY / pagina.height).rounded()
            n = min(max(n, atual - 1), atual + 1)
            target.rect.origin.y = n * pagina.height
        }
    }
}

// MARK: - modificador

@available(macOS 15.0, iOS 18.0, *)
extension View {
    nonisolated public func chartScrollTargetBehavior(_ behavior: some ChartScrollTargetBehavior) -> some View {
        let comportamento = _CCaixaComportamento(behavior)
        return _cConfigurar { $0.alvoRolagem = { alvo, ctx in comportamento.ajustar(&alvo, ctx) } }
    }
}

/// Guarda o comportamento (um existencial) para a closure do _CConfig.
internal final class _CCaixaComportamento: @unchecked Sendable {
    let ajustar: (inout ScrollTarget, ChartScrollTargetBehaviorContext) -> Void

    init<B: ChartScrollTargetBehavior>(_ b: B) {
        ajustar = { alvo, ctx in MainActor.assumeIsolated { b.updateTarget(&alvo, context: ctx) } }
    }
}

// MARK: - as contas em pontos do conteúdo

/// Onde a área visível começa no conteúdo inteiro do plot (em pontos), pela escala já deslocada da rolagem.
internal func _cOrigemAtual(_ proxy: ChartProxy) -> CGPoint {
    let ex = proxy._g.x, ey = proxy._g.y
    return CGPoint(x: -min(ex.a, ex.b), y: -min(ey.a, ey.b))
}

/// O valor contínuo no ponto do conteúdo (as datas em segundos desde a data de referência).
private func _cValorNoConteudo(_ px: CGFloat, inicio: CGFloat, escala e: _CEscala) -> Double? {
    let local = px - inicio
    if e.especie == .categoria {
        let n = max(e.categorias.count, 1)
        let largura = (e.b - e.a) / CGFloat(n)
        guard largura != 0 else { return nil }
        return Double((local - min(e.a, e.b)) / abs(largura))
    }
    guard e.b != e.a else { return nil }
    let t = Double((local - e.a) / (e.b - e.a))
    let lo = e.tipo._direto(e.minimo), hi = e.tipo._direto(e.maximo)
    return e.tipo._inverso(lo + t * (hi - lo))
}

/// O ponto do conteúdo de um valor contínuo.
private func _cPontoNoConteudo(_ v: Double, inicio: CGFloat, escala e: _CEscala) -> CGFloat? {
    if e.especie == .categoria {
        let n = max(e.categorias.count, 1)
        return min(e.a, e.b) + CGFloat(v) * abs(e.b - e.a) / CGFloat(n) + inicio
    }
    let cv: _CV = e.especie == .data ? .data(Date(timeIntervalSinceReferenceDate: v)) : .numero(v)
    return e.px(cv).map { $0 + inicio }
}

/// A data que casa com os componentes mais perto de d (para trás ou para a frente).
private func _cDataAlinhada(_ d: Date, _ c: DateComponents, direcao: Int) -> Date? {
    let cal = Calendar.current
    if cal.date(d, matchesComponents: c) { return d }
    let tras = cal.nextDate(after: d, matching: c, matchingPolicy: .nextTime, direction: .backward)
    let frente = cal.nextDate(after: d, matching: c, matchingPolicy: .nextTime, direction: .forward)
    switch direcao {
    case ..<0: return tras
    case 1...: return frente
    default:
        guard let t = tras else { return frente }
        guard let f = frente else { return t }
        return d.timeIntervalSince(t) <= f.timeIntervalSince(d) ? t : f
    }
}

/// O ponto do conteúdo alinhado ao passo mais perto de px.
private func _cAlinhar(_ px: CGFloat, inicio: CGFloat, escala e: _CEscala, passo: _CPassoRolagem, pagina: CGFloat) -> CGFloat {
    switch passo {
    case .pagina:
        guard pagina > 0 else { return px }
        return (px / pagina).rounded() * pagina
    case let .unidade(u):
        guard u > 0, let v = _cValorNoConteudo(px, inicio: inicio, escala: e) else { return px }
        let base = e.especie == .categoria ? 0 : e.minimo
        let alvo = base + ((v - base) / u).rounded() * u
        return _cPontoNoConteudo(alvo, inicio: inicio, escala: e) ?? px
    case let .componentes(c):
        guard e.especie == .data, let v = _cValorNoConteudo(px, inicio: inicio, escala: e),
              let d = _cDataAlinhada(Date(timeIntervalSinceReferenceDate: v), c, direcao: 0) else { return px }
        return _cPontoNoConteudo(d.timeIntervalSinceReferenceDate, inicio: inicio, escala: e) ?? px
    }
}

/// Os alinhamentos maiores logo antes e logo depois de px (o intervalo em que um gesto pode parar).
private func _cVizinhosMaiores(_ px: CGFloat, inicio: CGFloat, escala e: _CEscala, passo: _CPassoRolagem, pagina: CGFloat) -> (CGFloat, CGFloat) {
    switch passo {
    case .pagina:
        guard pagina > 0 else { return (-.infinity, .infinity) }
        let n = (px / pagina).rounded(.down)
        return ((n - (px.truncatingRemainder(dividingBy: pagina) == 0 ? 1 : 0)) * pagina, (n + 1) * pagina)
    case let .unidade(u):
        guard u > 0, let v = _cValorNoConteudo(px, inicio: inicio, escala: e) else { return (-.infinity, .infinity) }
        let base = e.especie == .categoria ? 0 : e.minimo
        let k = ((v - base) / u).rounded(.down)
        let a = _cPontoNoConteudo(base + k * u, inicio: inicio, escala: e) ?? -.infinity
        let b = _cPontoNoConteudo(base + (k + 1) * u, inicio: inicio, escala: e) ?? .infinity
        return (min(a, b), max(a, b))
    case let .componentes(c):
        guard e.especie == .data, let v = _cValorNoConteudo(px, inicio: inicio, escala: e) else { return (-.infinity, .infinity) }
        let d = Date(timeIntervalSinceReferenceDate: v)
        let a = _cDataAlinhada(d, c, direcao: -1).flatMap { _cPontoNoConteudo($0.timeIntervalSinceReferenceDate, inicio: inicio, escala: e) } ?? -.infinity
        let b = _cDataAlinhada(d.addingTimeInterval(1), c, direcao: 1).flatMap { _cPontoNoConteudo($0.timeIntervalSinceReferenceDate, inicio: inicio, escala: e) } ?? .infinity
        return (min(a, b), max(a, b))
    }
}

/// ScrollTarget e ScrollTargetBehaviorContext só têm inits do pacote do SwiftUI do mOS; os dois são montados pelo
/// leiaute dos campos (o mesmo de uma tupla com os mesmos tipos). Se o leiaute mudar, a conferência de tamanho
/// falha e o gráfico só não alinha o fim da rolagem.
private func _cAlvo(_ r: CGRect) -> ScrollTarget? {
    typealias T = (CGRect, UnitPoint?)
    guard MemoryLayout<T>.size == MemoryLayout<ScrollTarget>.size,
          MemoryLayout<T>.alignment == MemoryLayout<ScrollTarget>.alignment else { return nil }
    return unsafeBitCast((r, UnitPoint?.none) as T, to: ScrollTarget.self)
}

private func _cContexto(_ alvo: ScrollTarget, velocidade: CGVector, conteudo: CGSize, conteiner: CGSize, eixos: Axis.Set) -> ScrollTargetBehaviorContext? {
    typealias T = (ScrollTarget, CGVector, CGSize, CGSize, Axis.Set, EnvironmentValues)
    guard MemoryLayout<T>.size == MemoryLayout<ScrollTargetBehaviorContext>.size,
          MemoryLayout<T>.alignment == MemoryLayout<ScrollTargetBehaviorContext>.alignment else { return nil }
    let t: T = (alvo, velocidade, conteudo, conteiner, eixos, EnvironmentValues())
    return unsafeBitCast(t, to: ScrollTargetBehaviorContext.self)
}

/// O fim do arrasto de rolagem do Chart: pede o alvo ao comportamento e anda até ele.
internal func _cAlinharRolagem(_ cfg: _CConfig, _ proxy: ChartProxy, _ rolagem: Binding<CGSize>, W: CGFloat, H: CGFloat, fim: DragGesture.Value) {
    guard let ajustar = cfg.alvoRolagem else { return }
    let horizontal = cfg.eixosRolaveis.contains(.horizontal), vertical = cfg.eixosRolaveis.contains(.vertical)
    guard horizontal || vertical else { return }
    let ex = proxy._g.x, ey = proxy._g.y
    let conteudo = CGSize(width: horizontal ? abs(ex.b - ex.a) : W, height: vertical ? abs(ey.b - ey.a) : H)
    let origem = _cOrigemAtual(proxy)
    // o dedo para a direita leva o conteúdo junto: a área visível volta (a origem diminui)
    let extraX = horizontal ? fim.predictedEndLocation.x - fim.location.x : 0
    let extraY = vertical ? fim.predictedEndLocation.y - fim.location.y : 0
    let maxX = max(conteudo.width - W, 0), maxY = max(conteudo.height - H, 0)
    let proposto = CGPoint(x: min(max(origem.x - extraX, 0), maxX), y: min(max(origem.y + extraY, 0), maxY))
    let eixos: Axis.Set = horizontal && vertical ? [.horizontal, .vertical] : (horizontal ? .horizontal : .vertical)
    // a velocidade prevista pelo gesto, em pontos por segundo (o predictedEnd do arrasto olha ~0,25 s à frente)
    let velocidade = CGVector(dx: -extraX * 4, dy: extraY * 4)
    guard var alvo = _cAlvo(CGRect(origin: proposto, size: CGSize(width: W, height: H))),
          let base = _cContexto(alvo, velocidade: velocidade, conteudo: conteudo, conteiner: CGSize(width: W, height: H), eixos: eixos)
    else { return }
    ajustar(&alvo, ChartScrollTargetBehaviorContext(_base: base, _proxy: proxy))
    let novo = CGPoint(x: min(max(alvo.rect.minX, 0), maxX), y: min(max(alvo.rect.minY, 0), maxY))
    let dx = novo.x - origem.x, dy = novo.y - origem.y
    guard abs(dx) > 0.5 || abs(dy) > 0.5 else { return }
    withAnimation(.easeOut(duration: 0.3)) {
        // ver _aplicarRolagem: no x a rolagem positiva leva o conteúdo para a direita; no y, para cima
        rolagem.wrappedValue = CGSize(width: rolagem.wrappedValue.width - (horizontal ? dx : 0),
                                      height: rolagem.wrappedValue.height + (vertical ? dy : 0))
    }
    if horizontal, let r = cfg.rolagemX, let v = ex.valor(em: dx) { r.set(v) }
    if vertical, let r = cfg.rolagemY, let v = ey.valor(em: H + dy) { r.set(v) }
}

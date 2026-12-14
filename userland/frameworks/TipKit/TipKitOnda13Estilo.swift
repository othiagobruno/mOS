// mOS — TipKit.framework: o desenho da TipView (o balão com a seta, o estilo padrão e o MiniTipViewStyle), o
// protocolo TipViewStyle e a configuração, os modificadores de aparência (fundo, cantos, imagem, estilo), as âncoras
// (tipAnchor / TipView(anchorID:)) e o popoverTip.

public import Foundation
public import OpenSwiftUI
public import CoreGraphics

// MARK: - aparência no ambiente

/// um TipViewStyle com o tipo apagado
struct _MOSEstiloTipCaixa: Sendable {
    let fazer: @MainActor @Sendable (TipViewStyleConfiguration) -> AnyView
}

/// o que os modificadores tip* deixam no ambiente para as TipView de dentro
struct _MOSTipAparencia: @unchecked Sendable {
    var fundo: AnyShapeStyle?
    var raio: CGFloat?
    var antialias = true
    var tamanhoImagem: CGSize?
    var estiloImagem: [AnyShapeStyle] = []
    var interacao: PresentationBackgroundInteraction?
    var estilo: _MOSEstiloTipCaixa?
}

struct _MOSChaveTipAparencia: EnvironmentKey {
    static let defaultValue = _MOSTipAparencia()
}

extension EnvironmentValues {
    var _mosTipAparencia: _MOSTipAparencia {
        get { self[_MOSChaveTipAparencia.self] }
        set { self[_MOSChaveTipAparencia.self] = newValue }
    }
}

extension View {
    /// O fundo das TipView de dentro (no lugar do cinza padrão).
    nonisolated public func tipBackground<S>(_ style: S) -> some View where S: ShapeStyle {
        transformEnvironment(\._mosTipAparencia) { $0.fundo = AnyShapeStyle(style) }
    }

    /// O raio dos cantos do balão das TipView de dentro.
    nonisolated public func tipCornerRadius(_ cornerRadius: CGFloat, antialiased: Bool = true) -> some View {
        transformEnvironment(\._mosTipAparencia) {
            $0.raio = cornerRadius
            $0.antialias = antialiased
        }
    }

    /// Marca esta view como a âncora `id`: uma TipView(anchorID: id) aponta a seta para ela.
    nonisolated public func tipAnchor<AnchorID>(_ id: AnchorID) -> some View where AnchorID: Hashable, AnchorID: Sendable {
        background(GeometryReader { g in
            Color.clear.onAppear { _MOSAncorasTip.shared.gravar(AnyHashable(id), g.frame(in: .global)) }
        })
    }

    /// Se o resto da janela continua clicável com um popoverTip aberto. Com .enabled, um clique fora não fecha
    /// a dica: ela sai quando é fechada ou invalidada.
    nonisolated public func tipBackgroundInteraction(_ interaction: PresentationBackgroundInteraction) -> some View {
        transformEnvironment(\._mosTipAparencia) { $0.interacao = interaction }
    }

    /// O tamanho da imagem das TipView de dentro.
    nonisolated public func tipImageSize(_ size: CGSize) -> some View {
        transformEnvironment(\._mosTipAparencia) { $0.tamanhoImagem = size }
    }

    /// O estilo da imagem das TipView de dentro (no lugar da cor de destaque).
    nonisolated public func tipImageStyle<S>(_ style: S) -> some View where S: ShapeStyle {
        transformEnvironment(\._mosTipAparencia) { $0.estiloImagem = [AnyShapeStyle(style)] }
    }

    nonisolated public func tipImageStyle<S1, S2>(_ primary: S1, _ secondary: S2) -> some View
        where S1: ShapeStyle, S2: ShapeStyle {
        transformEnvironment(\._mosTipAparencia) { $0.estiloImagem = [AnyShapeStyle(primary), AnyShapeStyle(secondary)] }
    }

    nonisolated public func tipImageStyle<S1, S2, S3>(_ primary: S1, _ secondary: S2, _ tertiary: S3) -> some View
        where S1: ShapeStyle, S2: ShapeStyle, S3: ShapeStyle {
        transformEnvironment(\._mosTipAparencia) {
            $0.estiloImagem = [AnyShapeStyle(primary), AnyShapeStyle(secondary), AnyShapeStyle(tertiary)]
        }
    }

    /// O estilo das TipView de dentro.
    nonisolated public func tipViewStyle(_ style: some TipViewStyle) -> some View {
        let caixa = _mosCaixaEstilo(style)
        return transformEnvironment(\._mosTipAparencia) { $0.estilo = caixa }
    }
}

func _mosCaixaEstilo<S: TipViewStyle>(_ s: S) -> _MOSEstiloTipCaixa {
    let c = _MOSCaixaNaoEnviavel(s)
    return _MOSEstiloTipCaixa { cfg in AnyView(c.valor.makeBody(configuration: cfg)) }
}

/// guarda um valor de ator principal para usar só no ator principal
final class _MOSCaixaNaoEnviavel<T>: @unchecked Sendable {
    let valor: T
    init(_ v: T) { valor = v }
}

/// os quadros (em coordenadas globais) das views marcadas com tipAnchor
final class _MOSAncorasTip: @unchecked Sendable {
    static let shared = _MOSAncorasTip()
    private let trava = _MOSMutex()
    private var quadros: [AnyHashable: CGRect] = [:]
    func gravar(_ k: AnyHashable, _ r: CGRect) {
        trava.lock()
        quadros[k] = r
        trava.unlock()
    }
    func quadro(_ k: AnyHashable) -> CGRect? {
        trava.lock()
        defer { trava.unlock() }
        return quadros[k]
    }
}

// MARK: - TipViewStyle

/// O desenho de uma TipView.
@preconcurrency @MainActor
public protocol TipViewStyle {
    typealias Configuration = TipViewStyleConfiguration
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
}

/// O que um TipViewStyle recebe: a dica (e, pelas propriedades, a imagem, o título, a mensagem e as ações).
public struct TipViewStyleConfiguration {
    public let tip: any Tip
    /// o callback de ação da TipView
    let acao: @MainActor @Sendable (Tips.Action) -> Void

    init(tip: any Tip, acao: @escaping @MainActor @Sendable (Tips.Action) -> Void) {
        self.tip = tip
        self.acao = acao
    }
}

extension TipViewStyleConfiguration {
    @preconcurrency @MainActor public var image: Image? { tip.image }
    @preconcurrency @MainActor public var title: Text? { tip.title }
    @preconcurrency @MainActor public var message: Text? { tip.message }
    /// as ações da dica; tocar uma roda o handler dela e depois o callback de ação da TipView
    @preconcurrency @MainActor public var actions: [Tips.Action] {
        let cb = acao
        return tip.actions.enumerated().map { i, a in
            Tips.Action(id: a.id, index: a.index ?? i, label: a.label, handler: {
                a.handler()
                cb(a)
            })
        }
    }
}

extension TipViewStyleConfiguration: @unchecked Sendable {}

/// O estilo padrão do macOS: imagem à esquerda, título, mensagem, as ações embaixo e o botão de fechar.
struct _MOSEstiloPadraoTip: TipViewStyle {
    nonisolated init() {}
    func makeBody(configuration: Configuration) -> some View {
        _MOSTipConteudo(configuration: configuration, compacto: false)
    }
}

/// Um estilo compacto: imagem pequena, título e mensagem numa linha, sem os botões de ação.
@MainActor @preconcurrency
public struct MiniTipViewStyle: TipViewStyle {
    nonisolated init() {}
    @MainActor @preconcurrency
    public func makeBody(configuration: MiniTipViewStyle.Configuration) -> some View {
        _MOSTipConteudo(configuration: configuration, compacto: true)
    }
}

extension TipViewStyle where Self == MiniTipViewStyle {
    nonisolated public static var miniTip: MiniTipViewStyle { MiniTipViewStyle() }
}

extension MiniTipViewStyle: Sendable {}

/// o conteúdo dos dois estilos do sistema
struct _MOSTipConteudo: View {
    let configuration: TipViewStyleConfiguration
    let compacto: Bool
    @Environment(\._mosTipAparencia) private var ap

    var body: some View {
        let tam = ap.tamanhoImagem ?? (compacto ? CGSize(width: 20, height: 20) : CGSize(width: 32, height: 32))
        HStack(alignment: compacto ? .center : .top, spacing: compacto ? 8 : 12) {
            if let img = configuration.image {
                imagem(img).frame(width: tam.width, height: tam.height)
            }
            VStack(alignment: .leading, spacing: compacto ? 2 : 4) {
                if let t = configuration.title { t.font(compacto ? .subheadline : .headline) }
                if let m = configuration.message {
                    m.font(compacto ? .caption : .subheadline).foregroundStyle(.secondary)
                        .fixedSize(horizontal: false, vertical: true)
                }
                if !compacto {
                    let acoes = configuration.actions
                    if !acoes.isEmpty {
                        Divider().padding(.vertical, 4)
                        HStack(spacing: 12) {
                            ForEach(acoes, id: \.id) { a in
                                Button { MainActor.assumeIsolated { a.handler() } } label: { a.label() }.buttonStyle(.borderless)
                            }
                        }
                    }
                }
            }
            Spacer(minLength: 0)
            Button {
                configuration.tip.invalidate(reason: .tipClosed)
            } label: {
                Text("✕").font(compacto ? .caption : .subheadline).foregroundStyle(.tertiary)
            }
            .buttonStyle(.plain)
        }
    }

    @ViewBuilder
    func imagem(_ img: Image) -> some View {
        let e = ap.estiloImagem
        switch e.count {
        case 0: img.resizable().scaledToFit().foregroundStyle(.tint)
        case 1: img.resizable().scaledToFit().foregroundStyle(e[0])
        case 2: img.resizable().scaledToFit().foregroundStyle(e[0], e[1])
        default: img.resizable().scaledToFit().foregroundStyle(e[0], e[1], e[2])
        }
    }
}

// MARK: - o balão

/// O balão da dica: retângulo de cantos redondos com a seta (opcional) numa borda, apontando para fora.
struct _MOSBalaoTip: Shape {
    var borda: Edge?
    var raio: CGFloat
    /// posição do bico ao longo da borda, a partir do começo dela; nil: no meio
    var bico: CGFloat?
    static let seta: CGFloat = 8

    func path(in r: CGRect) -> Path {
        var corpo = r
        let s = Self.seta
        switch borda {
        case .top?: corpo.origin.y += s; corpo.size.height -= s
        case .bottom?: corpo.size.height -= s
        case .leading?: corpo.origin.x += s; corpo.size.width -= s
        case .trailing?: corpo.size.width -= s
        case nil: break
        }
        var p = Path(roundedRect: corpo, cornerRadius: Swift.min(raio, Swift.min(corpo.width, corpo.height) / 2))
        guard let borda else { return p }
        let meia = s
        switch borda {
        case .top, .bottom:
            let x = Swift.min(Swift.max(corpo.minX + raio + meia, corpo.minX + (bico ?? corpo.width / 2)), corpo.maxX - raio - meia)
            let y = borda == .top ? corpo.minY : corpo.maxY
            let ponta = borda == .top ? r.minY : r.maxY
            p.move(to: CGPoint(x: x - meia, y: y))
            p.addLine(to: CGPoint(x: x, y: ponta))
            p.addLine(to: CGPoint(x: x + meia, y: y))
            p.closeSubpath()
        case .leading, .trailing:
            let y = Swift.min(Swift.max(corpo.minY + raio + meia, corpo.minY + (bico ?? corpo.height / 2)), corpo.maxY - raio - meia)
            let x = borda == .leading ? corpo.minX : corpo.maxX
            let ponta = borda == .leading ? r.minX : r.maxX
            p.move(to: CGPoint(x: x, y: y - meia))
            p.addLine(to: CGPoint(x: ponta, y: y))
            p.addLine(to: CGPoint(x: x, y: y + meia))
            p.closeSubpath()
        }
        return p
    }
}

// MARK: - o corpo da TipView

struct _MOSTipCorpo: View {
    let tip: AnyTip?
    let arrowEdge: Edge?
    let isPresented: Binding<Bool>?
    let anchorID: AnyHashable?
    let emPopover: Bool
    let action: @MainActor @Sendable (Tips.Action) -> Void

    @Environment(\._mosTipAparencia) private var ap
    @State private var status: Tips.Status?
    @State private var quadro: CGRect = .zero

    var visivel: Bool {
        guard let tip else { return false }
        if let isPresented, !isPresented.wrappedValue { return false }
        return (status ?? tip.status) == .available
    }

    var body: some View {
        VStack(spacing: 0) {
            if visivel, let tip {
                conteudo(tip)
                    .onAppear {
                        let max = tip.options.compactMap { $0 as? Tips.MaxDisplayCount }.last?.count
                        _MOSTipStore.shared.didDisplay(tip.id, max: max)
                    }
                    .onDisappear { _MOSTipStore.shared.didHide(tip.id) }
            }
        }
        .task(id: tip?.id) {
            guard let tip else { return }
            for await s in tip.statusUpdates {
                status = s
                if s != .available, let isPresented, isPresented.wrappedValue { isPresented.wrappedValue = false }
            }
        }
    }

    @ViewBuilder
    func conteudo(_ tip: AnyTip) -> some View {
        let corpo = corpoEstilo(TipViewStyleConfiguration(tip: tip.base, acao: action))
        if emPopover {
            corpo.padding(14)
        } else {
            let s = _MOSBalaoTip.seta
            let balao = _MOSBalaoTip(borda: arrowEdge, raio: ap.raio ?? 12, bico: bico)
            corpo
                .padding(14)
                .padding(.top, arrowEdge == .top ? s : 0)
                .padding(.bottom, arrowEdge == .bottom ? s : 0)
                .padding(.leading, arrowEdge == .leading ? s : 0)
                .padding(.trailing, arrowEdge == .trailing ? s : 0)
                .background(
                    balao.fill(ap.fundo ?? AnyShapeStyle(Color.gray.opacity(0.14)),
                               style: FillStyle(eoFill: false, antialiased: ap.antialias))
                )
                .background(GeometryReader { g in
                    Color.clear.onAppear { quadro = g.frame(in: .global) }
                })
        }
    }

    /// o body das views roda no ator principal (o SwiftUI do mOS não marca View com @MainActor)
    func corpoEstilo(_ cfg: TipViewStyleConfiguration) -> AnyView {
        let e = ap.estilo
        let c = MainActor.assumeIsolated {
            _MOSCaixaNaoEnviavel(e.map { $0.fazer(cfg) } ?? AnyView(_MOSEstiloPadraoTip().makeBody(configuration: cfg)))
        }
        return c.valor
    }

    /// com anchorID: o bico aponta para o meio da âncora (se ela já foi desenhada)
    var bico: CGFloat? {
        guard let anchorID, let a = _MOSAncorasTip.shared.quadro(anchorID), quadro.width > 0 else { return nil }
        switch arrowEdge {
        case .top?, .bottom?: return a.midX - quadro.minX
        case .leading?, .trailing?: return a.midY - quadro.minY
        case nil: return nil
        }
    }
}

// MARK: - TipView: apresentação e âncora

extension TipView {
    @preconcurrency @MainActor
    public init(_ tip: (any Tip)?, isPresented: Binding<Bool>? = nil, arrowEdge: Edge? = nil,
                action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in })
        where Content == AnyTip {
        self.init(tip: tip.map { AnyTip($0) }, arrowEdge: arrowEdge, isPresented: isPresented, anchorID: nil, action: action)
    }

    @preconcurrency @MainActor
    public init<AnchorID>(_ tip: (any Tip)?, isPresented: Binding<Bool>? = nil, arrowEdge: Edge? = nil,
                          anchorID: AnchorID,
                          action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in })
        where Content == AnyTip, AnchorID: Hashable, AnchorID: Sendable {
        self.init(tip: tip.map { AnyTip($0) }, arrowEdge: arrowEdge, isPresented: isPresented,
                  anchorID: AnyHashable(anchorID), action: action)
    }
}

extension TipView: @unchecked Sendable {}

// MARK: - popoverTip

/// Se a interação de fundo pedida é .enabled (o valor não expõe o tipo; lê pelo reflexo do campo).
func _mosInteracaoLigada(_ i: PresentationBackgroundInteraction?) -> Bool {
    guard let i else { return false }
    for c in Mirror(reflecting: i).children where c.label == "tipo" {
        return String(describing: c.value) == "ligado"
    }
    return false
}

/// a borda da seta de um conjunto: a primeira na ordem topo, baixo, esquerda, direita
func _mosBordaSeta(_ e: Edge.Set) -> Edge {
    if e.contains(.top) { return .top }
    if e.contains(.bottom) { return .bottom }
    if e.contains(.leading) { return .leading }
    if e.contains(.trailing) { return .trailing }
    return .top
}

struct _MOSPopoverTip: ViewModifier {
    let tip: AnyTip?
    let isPresented: Binding<Bool>?
    let anchor: PopoverAttachmentAnchor
    let edge: Edge?
    let action: @MainActor @Sendable (Tips.Action) -> Void

    @Environment(\._mosTipAparencia) private var ap
    @State private var disponivel = false

    func body(content: Content) -> some View {
        let mostrar = Binding<Bool>(
            get: { disponivel && (isPresented?.wrappedValue ?? true) },
            set: { novo in
                if novo {
                    isPresented?.wrappedValue = true
                    return
                }
                // fechado de fora (clique fora do popover): conta como o usuário fechar a dica, a não ser que o
                // fundo continue interativo (tipBackgroundInteraction(.enabled))
                guard !_mosInteracaoLigada(ap.interacao) else { return }
                if let tip, disponivel { tip.invalidate(reason: .tipClosed) }
                disponivel = false
                isPresented?.wrappedValue = false
            })
        return content
            .popover(isPresented: mostrar, attachmentAnchor: anchor, arrowEdge: edge ?? .top) {
                TipView<AnyTip>(tip: tip, arrowEdge: nil, isPresented: nil, anchorID: nil, action: action)
                    .noPopover()
                    .frame(minWidth: 240, idealWidth: 300, maxWidth: 360)
            }
            .task(id: tip?.id) {
                guard let tip else { return }
                for await s in tip.statusUpdates { disponivel = (s == .available) }
            }
    }
}

extension View {
    @preconcurrency
    nonisolated public func popoverTip(_ tip: (any Tip)?, isPresented: Binding<Bool>? = nil,
                                       attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), arrowEdge: Edge? = nil,
                                       action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) -> some View {
        modifier(_MOSPopoverTip(tip: tip.map { AnyTip($0) }, isPresented: isPresented, anchor: attachmentAnchor,
                                edge: arrowEdge, action: action))
    }

    @preconcurrency
    nonisolated public func popoverTip(_ tip: (any Tip)?, isPresented: Binding<Bool>? = nil,
                                       attachmentAnchor: PopoverAttachmentAnchor = .rect(.bounds), arrowEdges: Edge.Set,
                                       action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) -> some View {
        modifier(_MOSPopoverTip(tip: tip.map { AnyTip($0) }, isPresented: isPresented, anchor: attachmentAnchor,
                                edge: _mosBordaSeta(arrowEdges), action: action))
    }
}

extension View {
    @_disfavoredOverload @preconcurrency
    nonisolated public func popoverTip(_ tip: (any Tip)?, arrowEdge: Edge? = nil,
                                       action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) -> some View {
        modifier(_MOSPopoverTip(tip: tip.map { AnyTip($0) }, isPresented: nil, anchor: .rect(.bounds),
                                edge: arrowEdge, action: action))
    }

    @_disfavoredOverload @preconcurrency
    nonisolated public func popoverTip(_ tip: (any Tip)?, arrowEdge: Edge = .top,
                                       action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) -> some View {
        modifier(_MOSPopoverTip(tip: tip.map { AnyTip($0) }, isPresented: nil, anchor: .rect(.bounds),
                                edge: arrowEdge, action: action))
    }

    @_disfavoredOverload @preconcurrency
    nonisolated public func popoverTip<Content>(_ tip: Content, arrowEdge: Edge = .top,
                                                action: @escaping @MainActor @Sendable (Tips.Action) -> Void = { _ in }) -> some View
        where Content: Tip {
        modifier(_MOSPopoverTip(tip: AnyTip(tip), isPresented: nil, anchor: .rect(.bounds), edge: arrowEdge, action: action))
    }

    @_disfavoredOverload
    nonisolated public func popoverTip<Content>(_ tip: Content, arrowEdge: Edge = .top) -> some View where Content: Tip {
        modifier(_MOSPopoverTip(tip: AnyTip(tip), isPresented: nil, anchor: .rect(.bounds), edge: arrowEdge,
                                action: { _ in }))
    }
}

//
//  CoreA_ImageRenderer.swift
//  OpenSwiftUICore
//
//  mOS: o `ImageRenderer` do SwiftUICore (a classe, o `cgImage`, o `render(rasterizationScale:renderer:)`) e o
//  `nsImage` do SwiftUI. O OpenSwiftUI (808ef19d) não tem ImageRenderer. O `nsImage` fica aqui, e não no módulo
//  OpenSwiftUI, porque na Apple ele não tem contexto de extensão
//  ($s7SwiftUI13ImageRendererC02nsC0So7NSImageCSgvg): um membro declarado noutro módulo do mOS ganharia o "AAE".
//  Assinaturas do SwiftUICore.swiftinterface do SDK; o corpo é do mOS.
//
//  Como funciona: o conteúdo roda num StdoutRendererHost próprio (o mesmo host do NSHostingView do mOS), primeiro no
//  tamanho proposto e depois no tamanho que o layout escolheu (sizeThatFits da proposta); a DisplayList sai pelo
//  _mosDisplayListSink, que é trocado só durante a renderização e restaurado depois. O desenho é o do
//  MOSDisplayListDrawing (o da janela), feito dentro de -[NSImage lockFocusFlipped:] (nsImage, cgImage) ou de um
//  NSGraphicsContext sobre o CGContext do chamador (render): o AppKit do libSystem grava esse lote e o reproduz no
//  bitmap (userland/libsystem/appkit_offscreen.c). Na variante nativa, sem AppKit, não há bitmap: cgImage é nil e o
//  render(...) entrega o tamanho sem desenhar.

#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import Foundation
public import OpenCoreGraphicsShims
#if OPENSWIFTUI_OPENCOMBINE
public import OpenCombine
#else
public import Combine
#endif
#if OPENSWIFTUI_MOS_OBJC
public import AppKit
#endif
import MOSBridge

// MARK: - ImageRenderer

/// Um objeto que cria imagens a partir de views do SwiftUI.
@available(OpenSwiftUI_v4_0, *)
final public class ImageRenderer<Content>: ObservableObject where Content: View {
    /// Publica antes de qualquer propriedade de renderização mudar.
    final public let objectWillChange: PassthroughSubject<Void, Never> = PassthroughSubject()

    /// A view raiz renderizada.
    final public var content: Content {
        willSet { objectWillChange.send() }
    }

    /// O tamanho proposto ao conteúdo (por omissão, o tamanho ideal).
    final public var proposedSize: ProposedViewSize = .unspecified {
        willSet { objectWillChange.send() }
    }

    /// A escala da imagem: pixels por ponto.
    final public var scale: CGFloat = 1 {
        willSet { objectWillChange.send() }
    }

    /// Se a imagem é opaca (sem canal alfa).
    final public var isOpaque: Bool = false {
        willSet { objectWillChange.send() }
    }

    /// O espaço de cor de trabalho da composição.
    final public var colorMode: ColorRenderingMode = .nonLinear {
        willSet { objectWillChange.send() }
    }

    /// A faixa dinâmica permitida (nil: a padrão).
    @available(OpenSwiftUI_v5_0, *)
    final public var allowedDynamicRange: Image.DynamicRange? {
        get { _allowedDynamicRange as? Image.DynamicRange }
        set { objectWillChange.send(); _allowedDynamicRange = newValue }
    }

    private var _allowedDynamicRange: Any? = nil

    @usableFromInline
    final internal var observationEnabled: Bool = false

    @inlinable
    final public var isObservationEnabled: Bool {
        get { observationEnabled }
        set { observationEnabled = newValue }
    }

    /// Cria um renderizador para a view dada.
    public init(content view: Content) {
        self.content = view
    }

    /// A imagem renderizada, em pixels (tamanho × `scale`).
    final public var cgImage: CGImage? {
        #if OPENSWIFTUI_MOS_OBJC
        guard let image = _mosRasterize(),
              let raw = mos_send_pp(Unmanaged.passUnretained(image).toOpaque(), "CGImageForProposedRect:context:hints:", nil, nil)
        else { return nil }
        // o CGImage pertence ao cache do NSImage; o retain daqui o mantém depois que o NSImage some
        return Unmanaged<CGImage>.fromOpaque(raw).takeUnretainedValue()
        #else
        return nil
        #endif
    }

    #if OPENSWIFTUI_MOS_OBJC
    /// A imagem renderizada como NSImage (tamanho em pontos; pixels conforme `scale`).
    final public var nsImage: NSImage? {
        _mosRasterize()
    }
    #endif

    /// Desenha o conteúdo num CGContext dado pelo chamador.
    ///
    /// `renderer` recebe o tamanho do conteúdo (em pontos) e uma função que desenha o conteúdo no contexto passado,
    /// com a origem no canto superior esquerdo do conteúdo.
    final public func render(
        rasterizationScale: CGFloat = 1,
        renderer: (CGSize, (CGContext) -> Void) -> Void
    ) {
        guard let rendered = _mosDisplayList() else {
            renderer(.zero, { _ in })
            return
        }
        let (list, size) = rendered
        renderer(size) { context in
            #if OPENSWIFTUI_MOS_OBJC
            let cls = mos_class("NSGraphicsContext")
            let previous = mos_send(cls, "currentContext")
            guard let gc = mos_send_pp(cls, "graphicsContextWithCGContext:flipped:",
                                       Unmanaged.passUnretained(context).toOpaque(),
                                       UnsafeMutableRawPointer(bitPattern: 1))   // flipped: YES (origem em cima)
            else { return }
            _ = mos_send_p(cls, "setCurrentContext:", gc)
            Self._mosDraw(list, scale: 1)
            _ = mos_send_p(cls, "setCurrentContext:", previous)   // a volta reproduz o lote no CGContext
            #else
            _ = (context, list)
            #endif
        }
    }

    // MARK: - mOS

    /// Roda o grafo do conteúdo e devolve a DisplayList e o tamanho escolhido pelo layout (em pontos).
    private func _mosDisplayList() -> (DisplayList, CGSize)? {
        let proposal = _ProposedSize(proposedSize)
        var options = _RendererConfiguration.StdoutOptions()
        options.surface = CGSize(
            width: proposal.width ?? options.surface.width,
            height: proposal.height ?? options.surface.height
        )
        var environment = EnvironmentValues()
        environment.displayScale = scale
        let root = content
        var captured: DisplayList?
        let previous = _mosDisplayListSink
        _mosDisplayListSink = { list, _ in captured = list }
        defer { _mosDisplayListSink = previous }
        let size: CGSize = Update.dispatchImmediately(reason: nil) {
            let host = StdoutRendererHost(rootView: root, environment: environment, options: options)
            host.renderOnce()
            let fitted = host.viewGraph.sizeThatFits(proposal)
            let size = CGSize(width: fitted.width.rounded(.up), height: fitted.height.rounded(.up))
            guard size.width.isFinite, size.height.isFinite, size.width >= 1, size.height >= 1 else {
                return .zero
            }
            if size != options.surface {
                // segunda passada no tamanho escolhido: o conteúdo fica exatamente no quadro da imagem
                host.mosSetSurface(size)
                host.renderOnce()
            }
            return size
        }
        guard size.width >= 1, size.height >= 1, let list = captured else {
            return nil
        }
        return (list, size)
    }

    #if OPENSWIFTUI_MOS_OBJC
    /// Desenha a DisplayList num NSImage do tamanho do conteúdo × `scale`.
    private func _mosRasterize() -> NSImage? {
        guard let rendered = _mosDisplayList() else {
            return nil
        }
        let (list, size) = rendered
        let s = scale > 0 ? scale : 1
        let pixels = NSSize(width: (size.width * s).rounded(.up), height: (size.height * s).rounded(.up))
        let image = NSImage(size: pixels)
        image.lockFocusFlipped(true)
        Self._mosDraw(list, scale: s)
        image.unlockFocus()   // reproduz o lote no bitmap e troca os pixels da imagem
        if s != 1 {
            image.size = NSSize(width: size.width, height: size.height)
        }
        return image
    }

    /// Desenha a DisplayList no destino corrente (a imagem focada ou o NSGraphicsContext corrente).
    private static func _mosDraw(_ list: DisplayList, scale: CGFloat) {
        mos_clip_reset()
        var visitor = MOSDisplayListDrawing.Visitor()
        visitor.append(list: list, transform: CGAffineTransform(scaleX: scale, y: scale), opacity: 1)
        mos_clip_reset()
    }
    #endif
}

@available(*, unavailable)
extension ImageRenderer: Sendable {}
#endif

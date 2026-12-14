// ABI da fatia 2 (módulo de UI), segundo lote: PasteButton, FileDocumentConfiguration, sombra de forma, estilos de
// outras plataformas e chaves de traço. Nomes e assinaturas do swiftinterface do MacOSX.sdk; corpos do mOS.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
@_spi(ForOpenSwiftUIOnly) public import OpenSwiftUICore
public import Foundation
public import UniformTypeIdentifiers
public import CoreTransferable
package import OpenAttributeGraphShims

// MARK: - PasteButton

/// Botão de colar: lê a área de transferência geral e entrega os itens dos tipos pedidos.
@available(macOS 10.15, *)
public struct PasteButton: View {
    /// ação do clique: lê o NSPasteboard geral e chama o callback certo
    let colar: () -> Void

    @available(macOS 11.0, *)
    nonisolated public init(supportedContentTypes: [UTType], payloadAction: @escaping ([NSItemProvider]) -> Void) {
        colar = {
            let p = _MOSPasteboardArrasto.provedores(NSPasteboard.general, supportedContentTypes)
            if !p.isEmpty { payloadAction(p) }
        }
    }

    @available(macOS, introduced: 11.0, deprecated: 100000.0)
    nonisolated public init<Payload>(supportedContentTypes: [UTType], validator: @escaping ([NSItemProvider]) -> Payload?,
                                     payloadAction: @escaping (Payload) -> Void) {
        colar = {
            let p = _MOSPasteboardArrasto.provedores(NSPasteboard.general, supportedContentTypes)
            if !p.isEmpty, let v = validator(p) { payloadAction(v) }
        }
    }

    @available(macOS 13.0, *)
    nonisolated public init<T>(payloadType: T.Type, onPaste: @escaping ([T]) -> Void) where T: Transferable {
        colar = {
            let itens = _MOSPasteboardArrasto.itens(NSPasteboard.general)
            Task { @MainActor in
                let v = await _MOSPasteboardArrasto.importa(itens, como: T.self)
                if !v.isEmpty { onPaste(v) }
                _MOSHostingState.renderAll()
            }
        }
    }

    nonisolated public var body: some View {
        Button(action: colar) {
            Label("Colar", systemImage: "doc.on.clipboard")
        }
    }
}

@available(macOS, introduced: 10.15, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
extension PasteButton {
    nonisolated public init(supportedTypes: [String], payloadAction: @escaping ([NSItemProvider]) -> Void) {
        self.init(supportedContentTypes: supportedTypes.compactMap { UTType($0) }, payloadAction: payloadAction)
    }
    nonisolated public init<Payload>(supportedTypes: [String], validator: @escaping ([NSItemProvider]) -> Payload?,
                                     payloadAction: @escaping (Payload) -> Void) {
        self.init(supportedContentTypes: supportedTypes.compactMap { UTType($0) }, validator: validator, payloadAction: payloadAction)
    }
}

// MARK: - FileDocumentConfiguration

/// O documento aberto numa cena de documento, com a URL e se dá para editar.
@available(macOS 11.0, *)
public struct FileDocumentConfiguration<Document> where Document: FileDocument {
    @Binding public var document: Document
    public var fileURL: URL?
    public var isEditable: Bool

    init(document: Binding<Document>, fileURL: URL?, isEditable: Bool) {
        self._document = document
        self.fileURL = fileURL
        self.isEditable = isEditable
    }
}

@available(macOS 11.0, *)
extension FileDocumentConfiguration: Sendable {}

// MARK: - Sombra de forma

/// A forma preenchida com o estilo de primeiro plano e a sombra aplicada. O mOS monta como
/// `shape.fill().modifier(effect)`.
@available(macOS 11.0, *)
@frozen public struct _ShadowView<Content>: View, PrimitiveView, UnaryView where Content: Shape {
    public var shape: Content
    public var effect: _ShadowEffect

    @inlinable nonisolated public init(shape: Content, effect: _ShadowEffect) {
        self.shape = shape
        self.effect = effect
    }

    nonisolated public static func _makeView(view: _GraphValue<_ShadowView<Content>>, inputs: _ViewInputs) -> _ViewOutputs {
        let corpo = Attribute(_MOSSombraDaForma<Content>(sombra: view.value))
        return _MOSSombraDaForma<Content>.Value._makeView(view: _GraphValue(corpo), inputs: inputs)
    }

    public typealias Body = Never
}

private struct _MOSSombraDaForma<S>: Rule, AsyncAttribute where S: Shape {
    @Attribute var sombra: _ShadowView<S>
    var value: ModifiedContent<_ShapeView<S, ForegroundStyle>, _ShadowEffect> {
        let s = sombra
        return ModifiedContent(content: _ShapeView(shape: s.shape, style: ForegroundStyle()), modifier: s.effect)
    }
}

// MARK: - Estilos de outras plataformas

/// Abas em páginas (iOS, tvOS, watchOS). O TabView do mOS desenha as abas do Mac com qualquer estilo.
@available(macOS, unavailable)
public struct PageTabViewStyle: TabViewStyle {
    public struct IndexDisplayMode: Sendable {
        let valor: UInt8
        public static var automatic: PageTabViewStyle.IndexDisplayMode { IndexDisplayMode(valor: 0) }
        public static var always: PageTabViewStyle.IndexDisplayMode { IndexDisplayMode(valor: 1) }
        public static var never: PageTabViewStyle.IndexDisplayMode { IndexDisplayMode(valor: 2) }
    }
    let indexDisplayMode: IndexDisplayMode
    nonisolated public init(indexDisplayMode: PageTabViewStyle.IndexDisplayMode = .automatic) {
        self.indexDisplayMode = indexDisplayMode
    }
}

/// Lista elíptica do watchOS. No mOS desenha como a lista simples.
@available(macOS, unavailable)
public struct EllipticalListStyle: ListStyle {
    public init() {}
    public var _mosInfo: _MOSListStyleInfo { .init() }
}

/// Botão em cartão do tvOS: no mOS, o botão com fundo arredondado e sombra leve.
@available(macOS, unavailable)
public struct CardButtonStyle: PrimitiveButtonStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: CardButtonStyle.Configuration) -> some View {
        Button(configuration)
            .buttonStyle(.plain)
            .padding(8)
            .background(RoundedRectangle(cornerRadius: 10).fill(Color.gray.opacity(0.2)))
            .shadow(color: .black.opacity(0.2), radius: 4, y: 2)
    }
}

// MARK: - Traços e identificadores

/// Marca de grupo ligado (watchOS).
@available(macOS, unavailable)
public struct _IsLinkedGroupTraitKey {
    public static var _linkedGroup: _IsLinkedGroupTraitKey { _IsLinkedGroupTraitKey() }
}

/// Marcador que as prévias do Xcode põem em volta de uma view; sem membros públicos.
public struct _Previewable {}

/// Identificador que as prévias do Xcode usam para achar a view selecionada no código.
@available(macOS 10.15, *)
public struct __DesignTimeSelectionIdentifier: Hashable {
    public let identifier: String
    public init(_ identifier: String) { self.identifier = identifier }
}
#endif

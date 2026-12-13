// mOS — segundo lote de APIs do SwiftUI.framework que os binários da Apple importam e o upstream OpenSwiftUI não
// declara, com as assinaturas da Apple: título da janela (navigationTitle/Subtitle), SecureField, ColorPicker,
// listas (listRowBackground/Separator/Insets, move/remove por offsets), arrastar e soltar (DropDelegate, onDrop,
// onDrag), fileImporter, onContinuousHover, onLongPressGesture/LongPressGesture, AnyShape e miudezas de
// acessibilidade e de comandos. O que é stub diz no comentário o que fica de fora.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import OpenSwiftUICore
public import CoreGraphics
public import Foundation
public import UniformTypeIdentifiers
public import ObjectiveC

// MARK: - menu e correção automática

@available(macOS 12.0, *)
extension View {
    /// Mostra ou esconde a seta dos Menu de dentro.
    public func menuIndicator(_ visibility: Visibility) -> some View {
        environment(\.menuIndicatorVisibility, visibility)
    }
}

@available(macOS 10.15, *)
extension View {
    /// Liga ou desliga a correção automática dos campos de texto de dentro (o mOS não corrige: só guarda).
    public func disableAutocorrection(_ disable: Bool?) -> some View {
        environment(\.disableAutocorrection, disable)
    }

    @available(macOS 13.0, *)
    public func autocorrectionDisabled(_ disable: Bool = true) -> some View {
        environment(\.disableAutocorrection, disable)
    }
}

// MARK: - título da janela

/// Põe o título (ou o subtítulo) na janela que hospeda a view, como o navigationTitle do macOS.
private struct _MOSWindowTitleModifier: ViewModifier {
    var title: Text
    var subtitle: Bool
    @Environment(\.self) private var environment

    func body(content: Content) -> some View {
        let string = title.resolveString(in: environment)
        return content
            .onAppear { mosSetWindowTitle(string, subtitle: subtitle) }
            .onChange(of: string) { mosSetWindowTitle($0, subtitle: subtitle) }
    }
}

private func mosSetWindowTitle(_ string: String, subtitle: Bool) {
    guard let window = _MOSHostingState.renderingView?.window ?? _mosApp.hosting?.window else { return }
    if subtitle { window.subtitle = string } else { window.title = string }
}

@available(macOS 11.0, *)
extension View {
    /// O título da janela da view.
    public func navigationTitle(_ title: Text) -> some View {
        modifier(_MOSWindowTitleModifier(title: title, subtitle: false))
    }

    public func navigationTitle(_ titleKey: LocalizedStringKey) -> some View {
        navigationTitle(Text(titleKey))
    }

    @_disfavoredOverload
    public func navigationTitle<S>(_ title: S) -> some View where S: StringProtocol {
        navigationTitle(Text(title))
    }

    /// Título editável: no mOS o título só é mostrado (não dá para renomear pela barra).
    @available(macOS 13.0, *)
    public func navigationTitle(_ title: Binding<String>) -> some View {
        navigationTitle(Text(verbatim: title.wrappedValue))
    }

    /// O subtítulo da janela da view.
    public func navigationSubtitle(_ subtitle: Text) -> some View {
        modifier(_MOSWindowTitleModifier(title: subtitle, subtitle: true))
    }

    public func navigationSubtitle(_ subtitleKey: LocalizedStringKey) -> some View {
        navigationSubtitle(Text(subtitleKey))
    }

    @_disfavoredOverload
    public func navigationSubtitle<S>(_ subtitle: S) -> some View where S: StringProtocol {
        navigationSubtitle(Text(subtitle))
    }
}

// MARK: - coleções por offsets (List.onMove/onDelete)

extension MutableCollection {
    /// Move os elementos dos offsets dados para antes do elemento do offset `destination`, como a Apple.
    public mutating func move(fromOffsets source: IndexSet, toOffset destination: Int) {
        let moving = source.map { self[index(startIndex, offsetBy: $0)] }
        var rest: [Element] = []
        var target = destination
        for (i, e) in enumerated() {
            if source.contains(i) {
                if i < destination { target -= 1 }
            } else {
                rest.append(e)
            }
        }
        rest.insert(contentsOf: moving, at: Swift.max(0, Swift.min(target, rest.count)))
        var i = startIndex
        for e in rest {
            self[i] = e
            formIndex(after: &i)
        }
    }
}

// (remove(atOffsets:) já vem do OpenSwiftUICore)

// MARK: - linhas de List

/// O fundo de uma linha de List (o `listRowBackground` grava este traço; a List do mOS o desenha atrás da linha).
@usableFromInline
struct ListRowBackgroundTraitKey: _ViewTraitKey {
    @usableFromInline
    static var defaultValue: AnyView? { nil }
}

// (EnvironmentValues.defaultMinListRowHeight mora no OpenSwiftUICore: SwiftUI/Core/MOSCoreEnvironment.swift)

@available(macOS 10.15, *)
extension View {
    /// A view atrás desta linha de List.
    @inlinable
    public func listRowBackground<V>(_ view: V?) -> some View where V: View {
        _trait(ListRowBackgroundTraitKey.self, view.map { AnyView($0) })
    }

    /// Separadores entre linhas. A List do mOS não desenha separadores: sem efeito.
    @available(macOS 13.0, *)
    public func listRowSeparator(_ visibility: Visibility, edges: VerticalEdge.Set = .all) -> some View { self }

    @available(macOS 13.0, *)
    public func listRowSeparatorTint(_ color: Color?, edges: VerticalEdge.Set = .all) -> some View { self }

    @available(macOS 13.0, *)
    public func listSectionSeparator(_ visibility: Visibility, edges: VerticalEdge.Set = .all) -> some View { self }

    /// O recuo de uma linha de List (o mOS aplica como padding nas bordas dadas).
    @available(macOS 15.0, *)
    public func listRowInsets(_ edges: Edge.Set = .all, _ length: CGFloat?) -> some View {
        padding(edges, length)
    }
}

// MARK: - SecureField

/// Um campo de texto que mostra pontos no lugar do texto digitado.
@available(macOS 10.15, *)
public struct SecureField<Label>: View where Label: View {
    var text: Binding<String>
    var prompt: Text?
    var label: Label
    var onCommit: () -> Void = {}

    public var body: some View {
        TextField(text: mosMaskedBinding(text), prompt: prompt) { label }
            .onSubmit(onCommit)
    }
}

/// O texto mascarado: o campo vê um ponto por caractere; o que o usuário digita depois dos pontos (ou o apagar no
/// fim) volta para o texto de verdade. Editar no meio dos pontos substitui do ponto editado em diante.
private func mosMaskedBinding(_ text: Binding<String>) -> Binding<String> {
    Binding(get: {
        String(repeating: "\u{2022}", count: text.wrappedValue.count)
    }, set: { masked in
        let real = text.wrappedValue
        let kept = masked.prefix { $0 == "\u{2022}" }.count
        let typed = masked.dropFirst(kept).filter { $0 != "\u{2022}" }
        text.wrappedValue = String(real.prefix(min(kept, real.count))) + typed
    })
}

@available(macOS 10.15, *)
extension SecureField {
    @available(macOS 12.0, *)
    public init(text: Binding<String>, prompt: Text? = nil, @ViewBuilder label: () -> Label) {
        self.text = text
        self.prompt = prompt
        self.label = label()
    }
}

@available(macOS 10.15, *)
extension SecureField where Label == Text {
    public init(_ titleKey: LocalizedStringKey, text: Binding<String>) {
        self.init(text: text, prompt: nil, label: Text(titleKey))
    }

    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>) where S: StringProtocol {
        self.init(text: text, prompt: nil, label: Text(title))
    }

    @available(macOS 12.0, *)
    public init(_ titleKey: LocalizedStringKey, text: Binding<String>, prompt: Text?) {
        self.init(text: text, prompt: prompt, label: Text(titleKey))
    }

    @available(macOS 12.0, *)
    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>, prompt: Text?) where S: StringProtocol {
        self.init(text: text, prompt: prompt, label: Text(title))
    }

    @available(macOS, deprecated: 100000.0, message: "Use onSubmit(of:_:) instead.")
    public init(_ titleKey: LocalizedStringKey, text: Binding<String>, onCommit: @escaping () -> Void) {
        self.init(text: text, prompt: nil, label: Text(titleKey))
        self.onCommit = onCommit
    }

    @available(macOS, deprecated: 100000.0, message: "Use onSubmit(of:_:) instead.")
    @_disfavoredOverload
    public init<S>(_ title: S, text: Binding<String>, onCommit: @escaping () -> Void) where S: StringProtocol {
        self.init(text: text, prompt: nil, label: Text(title))
        self.onCommit = onCommit
    }
}

extension SecureField {
    init(text: Binding<String>, prompt: Text?, label: Label) {
        self.text = text
        self.prompt = prompt
        self.label = label
    }
}

// MARK: - ColorPicker

/// Um controle que mostra a cor escolhida. No mOS o painel de cores (NSColorPanel) não existe: o controle mostra o
/// rótulo e a amostra da cor do binding, e o clique não abre seletor (stub honesto do painel).
@available(macOS 11.0, *)
public struct ColorPicker<Label>: View where Label: View {
    var selection: Binding<Color>
    var supportsOpacity: Bool
    var label: Label

    public init(selection: Binding<Color>, supportsOpacity: Bool = true, @ViewBuilder label: () -> Label) {
        self.selection = selection
        self.supportsOpacity = supportsOpacity
        self.label = label()
    }

    public init(selection: Binding<CGColor>, supportsOpacity: Bool = true, @ViewBuilder label: () -> Label) {
        self.selection = Binding(get: { Color(cgColor: selection.wrappedValue) }, set: { _ in })
        self.supportsOpacity = supportsOpacity
        self.label = label()
    }

    public var body: some View {
        HStack(spacing: 6) {
            label
            RoundedRectangle(cornerRadius: 4)
                .fill(selection.wrappedValue)
                .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color.gray.opacity(0.6), lineWidth: 1))
                .frame(width: 38, height: 20)
        }
    }
}

@available(macOS 11.0, *)
extension ColorPicker where Label == Text {
    public init(_ titleKey: LocalizedStringKey, selection: Binding<Color>, supportsOpacity: Bool = true) {
        self.init(selection: selection, supportsOpacity: supportsOpacity) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Color>, supportsOpacity: Bool = true) where S: StringProtocol {
        self.init(selection: selection, supportsOpacity: supportsOpacity) { Text(title) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<CGColor>, supportsOpacity: Bool = true) {
        self.init(selection: selection, supportsOpacity: supportsOpacity) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<CGColor>, supportsOpacity: Bool = true) where S: StringProtocol {
        self.init(selection: selection, supportsOpacity: supportsOpacity) { Text(title) }
    }
}

// MARK: - arrastar e soltar

/// O que um soltar vai fazer com os dados.
@available(macOS 10.15, *)
public enum DropOperation: Equatable {
    case cancel
    case forbidden
    case copy
    case move
    @available(macOS 13.0, *)
    case delete
}

/// A resposta de um DropDelegate durante o arrasto.
@available(macOS 10.15, *)
public struct DropProposal: Equatable {
    public let operation: DropOperation

    public init(operation: DropOperation) {
        self.operation = operation
    }
}

/// O estado de um arrasto sobre uma view. O window server do mOS não entrega arrastos entre views ao SwiftUI, então
/// nenhum DropInfo chega a ser criado: o tipo existe para os delegates dos apps compilarem e ligarem.
@available(macOS 10.15, *)
public struct DropInfo {
    var providers: [NSItemProvider]

    /// Onde está o arrasto, no espaço da view.
    public private(set) var location: CGPoint

    public func hasItemsConforming(to contentTypes: [UTType]) -> Bool { !providers.isEmpty && !contentTypes.isEmpty }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `types` instead.")
    public func hasItemsConforming(to types: [String]) -> Bool { !providers.isEmpty && !types.isEmpty }

    public func itemProviders(for contentTypes: [UTType]) -> [NSItemProvider] { contentTypes.isEmpty ? [] : providers }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `types` instead.")
    public func itemProviders(for types: [String]) -> [NSItemProvider] { types.isEmpty ? [] : providers }
}

/// Um tipo que trata um soltar sobre uma view.
@available(macOS 10.15, *)
public protocol DropDelegate {
    func validateDrop(info: DropInfo) -> Bool
    func performDrop(info: DropInfo) -> Bool
    func dropEntered(info: DropInfo)
    func dropUpdated(info: DropInfo) -> DropProposal?
    func dropExited(info: DropInfo)
}

@available(macOS 10.15, *)
extension DropDelegate {
    public func validateDrop(info: DropInfo) -> Bool { info.hasItemsConforming(to: [UTType.item]) }
    public func dropEntered(info: DropInfo) {}
    public func dropUpdated(info: DropInfo) -> DropProposal? { nil }
    public func dropExited(info: DropInfo) {}
}

/// Arrastar e soltar no SwiftUI do mOS: a view aceita os modificadores e fica como é. O window server não entrega
/// arrastos ao SwiftUI (sem NSDraggingDestination no NSHostingView do mOS), então `perform`/`delegate` não são
/// chamados e `isTargeted` fica falso. Stub honesto: o app abre e o resto funciona; só soltar não acontece.
@available(macOS 11.0, *)
extension View {
    public func onDrop(of supportedContentTypes: [UTType], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider]) -> Bool) -> some View { self }

    public func onDrop(of supportedContentTypes: [UTType], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider], CGPoint) -> Bool) -> some View { self }

    public func onDrop(of supportedContentTypes: [UTType], delegate: DropDelegate) -> some View { self }

    /// Começar um arrasto: o mOS não arrasta dados entre apps pelo SwiftUI (o provedor não é pedido).
    public func onDrag(_ data: @escaping () -> NSItemProvider) -> some View { self }

    @available(macOS 12.0, *)
    public func onDrag<V>(_ data: @escaping () -> NSItemProvider, @ViewBuilder preview: () -> V) -> some View where V: View { self }
}

@available(macOS 10.15, *)
extension View {
    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider]) -> Bool) -> some View { self }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], isTargeted: Binding<Bool>?,
                       perform action: @escaping ([NSItemProvider], CGPoint) -> Bool) -> some View { self }

    @available(macOS, deprecated: 100000.0, message: "Provide `UTType`s as the `supportedContentTypes` instead.")
    public func onDrop(of supportedTypes: [String], delegate: DropDelegate) -> some View { self }
}

// MARK: - fileImporter

/// Mostra o painel de abrir arquivos quando `isPresented` vira verdadeiro. O NSOpenPanel do mOS
/// (userland/libsystem/appkit_extra.c) ainda responde sempre Cancelar, então o importador fecha (isPresented volta a
/// falso) sem chamar `onCompletion`, que é o que a Apple faz quando o usuário cancela. Stub honesto do painel.
private struct _MOSFileImporterModifier: ViewModifier {
    var isPresented: Binding<Bool>
    var contentTypes: [UTType]
    var multiple: Bool
    var completion: (Result<[URL], Error>) -> Void

    func body(content: Content) -> some View {
        content.onChange(of: isPresented.wrappedValue) { presented in
            if presented { isPresented.wrappedValue = false }
        }
    }
}

@available(macOS 11.0, *)
extension View {
    public func fileImporter(isPresented: Binding<Bool>, allowedContentTypes: [UTType],
                             allowsMultipleSelection: Bool,
                             onCompletion: @escaping (_ result: Result<[URL], Error>) -> Void) -> some View {
        modifier(_MOSFileImporterModifier(isPresented: isPresented, contentTypes: allowedContentTypes,
                                          multiple: allowsMultipleSelection, completion: onCompletion))
    }

    public func fileImporter(isPresented: Binding<Bool>, allowedContentTypes: [UTType],
                             onCompletion: @escaping (_ result: Result<URL, Error>) -> Void) -> some View {
        modifier(_MOSFileImporterModifier(isPresented: isPresented, contentTypes: allowedContentTypes, multiple: false) { r in
            switch r {
            case .success(let urls): if let u = urls.first { onCompletion(.success(u)) }
            case .failure(let e): onCompletion(.failure(e))
            }
        })
    }
}

// MARK: - hover contínuo

/// A fase de um hover contínuo.
@available(macOS 13.0, *)
@frozen
public enum HoverPhase: Equatable {
    /// O ponteiro está sobre a view, no ponto dado. No mOS o ponto é sempre .zero (o hover só avisa entrada/saída).
    case active(CGPoint)
    case ended
}

@available(macOS 13.0, *)
extension View {
    public func onContinuousHover(coordinateSpace: CoordinateSpace = .local,
                                  perform action: @escaping (HoverPhase) -> Void) -> some View {
        onHover { inside in action(inside ? .active(.zero) : .ended) }
    }

    @available(macOS 14.0, *)
    public func onContinuousHover<C>(coordinateSpace: C = .local,
                                     perform action: @escaping (HoverPhase) -> Void) -> some View where C: CoordinateSpaceProtocol {
        onHover { inside in action(inside ? .active(.zero) : .ended) }
    }
}

// MARK: - toque longo

/// Um gesto que termina quando o toque dura `minimumDuration`. O mOS não tem relógio de gesto: o gesto termina no
/// toque (é um TapGesture), e `minimumDuration`/`maximumDistance` ficam guardados.
@available(macOS 10.15, *)
public struct LongPressGesture: Gesture {
    public var minimumDuration: Double
    public var maximumDistance: CGFloat

    public init(minimumDuration: Double = 0.5, maximumDistance: CGFloat = 10) {
        self.minimumDuration = minimumDuration
        self.maximumDistance = maximumDistance
    }

    public typealias Value = Bool

    public var body: some Gesture<Bool> {
        TapGesture().map { true }
    }
}

@available(macOS 10.15, *)
extension View {
    public func onLongPressGesture(minimumDuration: Double = 0.5, maximumDistance: CGFloat = 10,
                                   perform action: @escaping () -> Void,
                                   onPressingChanged: ((Bool) -> Void)? = nil) -> some View {
        onTapGesture { onPressingChanged?(true); action(); onPressingChanged?(false) }
    }

    public func onLongPressGesture(minimumDuration: Double = 0.5, maximumDistance: CGFloat = 10,
                                   pressing: ((Bool) -> Void)? = nil,
                                   perform action: @escaping () -> Void) -> some View {
        onTapGesture { pressing?(true); action(); pressing?(false) }
    }
}

// MARK: - AnyShape

/// Uma forma com o tipo apagado.
@available(macOS 13.0, *)
public struct AnyShape: Shape, @unchecked Sendable {
    let pathIn: (CGRect) -> Path

    public init<S>(_ shape: S) where S: Shape {
        pathIn = { shape.path(in: $0) }
    }

    public func path(in rect: CGRect) -> Path { pathIn(rect) }
}

// MARK: - acessibilidade e comandos

@available(macOS 10.15, *)
extension ModifiedContent where Modifier == AccessibilityAttachmentModifier {
    /// Esconde a view dos leitores de tela (o mOS não tem leitor de tela: a view fica como é).
    public func accessibilityHidden(_ hidden: Bool) -> ModifiedContent<Content, Modifier> { self }
}

// (Text.accessibilityLabel mora no OpenSwiftUICore: SwiftUI/Core/MOSCoreEnvironment.swift)

@available(macOS 10.15, *)
extension View {
    /// Roda `action` com o Delete quando a view tem o foco. O roteador de teclas do mOS não entrega o Delete aos
    /// comandos do SwiftUI: sem efeito por ora.
    public func onDeleteCommand(perform action: (() -> Void)?) -> some View { self }

    /// Responde a um seletor da cadeia de respondedores. Sem efeito no mOS (os menus do app não mandam seletores ao
    /// SwiftUI).
    public func onCommand(_ selector: Selector, perform action: (() -> Void)?) -> some View { self }

    @available(macOS 13.0, *)
    public func presentationDragIndicator(_ visibility: Visibility) -> some View { self }
}
// MARK: - PresentationDetent (as alturas de uma folha; no macOS a folha tem a altura do conteúdo)

@available(macOS 13.0, *)
public struct PresentationDetent: Hashable, Sendable {
    enum Kind: Hashable { case medium, large, fraction(CGFloat), height(CGFloat), custom(ObjectIdentifier) }
    var kind: Kind

    public static let medium = PresentationDetent(kind: .medium)
    public static let large = PresentationDetent(kind: .large)
    public static func fraction(_ fraction: CGFloat) -> PresentationDetent { .init(kind: .fraction(fraction)) }
    public static func height(_ height: CGFloat) -> PresentationDetent { .init(kind: .height(height)) }
    public static func custom<D>(_ type: D.Type) -> PresentationDetent where D: CustomPresentationDetent {
        .init(kind: .custom(ObjectIdentifier(type)))
    }

    @dynamicMemberLookup
    public struct Context {
        var environment: EnvironmentValues
        public var maxDetentValue: CGFloat
        public subscript<T>(dynamicMember keyPath: KeyPath<EnvironmentValues, T>) -> T { environment[keyPath: keyPath] }
    }
}

@available(macOS 13.0, *)
public protocol CustomPresentationDetent {
    static func height(in context: Self.Context) -> CGFloat?
}

@available(macOS 13.0, *)
extension CustomPresentationDetent {
    public typealias Context = PresentationDetent.Context
}

@available(macOS 13.0, *)
extension View {
    /// As alturas em que a folha pode parar. No macOS (e no mOS) a folha tem a altura do conteúdo: não muda nada.
    public func presentationDetents(_ detents: Set<PresentationDetent>) -> some View { self }

    /// Idem, com a altura escolhida num binding (o mOS não troca o valor).
    public func presentationDetents(_ detents: Set<PresentationDetent>, selection: Binding<PresentationDetent>) -> some View {
        self
    }
}

#endif

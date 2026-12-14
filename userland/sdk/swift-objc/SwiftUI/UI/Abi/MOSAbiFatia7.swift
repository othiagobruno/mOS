// ABI da fatia 7 (módulo de UI): tipos e modificadores de cena da API pública do SwiftUI que faltavam no mOS. Os
// nomes e as assinaturas seguem o swiftinterface do MacOSX.sdk; os corpos são do mOS. Cada nome mangled foi
// conferido com `nm` contra a lista do .tbd do SDK antes de entrar aqui.
public import Foundation
public import OpenSwiftUICore

// MARK: - TabViewCustomization

/// As personalizações que a pessoa fez num TabView: quais abas aparecem na barra lateral e a ordem das abas de cada
/// seção. É um valor Codable, para o app guardar com @AppStorage/@SceneStorage. O TabView do mOS ainda não lê este
/// valor (a barra lateral mostra todas as abas na ordem do código), mas o valor guarda, compara e serializa de verdade.
@available(macOS 15.0, *)
public struct TabViewCustomization: Equatable, Sendable, Codable {
    // visibilidade na barra lateral por id de aba (0 automático, 1 visível, 2 oculta) e ordem das abas por seção
    var visibilidades: [String: UInt8] = [:]
    var ordens: [String: [String]] = [:]

    public init() {}

    /// A personalização de uma aba.
    @available(macOS 15.4, *)
    public struct TabCustomization {
        public var sidebarVisibility: Visibility
        /// No Mac a aba não tem barra de abas própria: segue a visibilidade da barra lateral.
        public var tabBarVisibility: Visibility { sidebarVisibility }
    }

    /// A personalização de uma seção: a ordem das abas que a pessoa arrumou (nil se nunca mexeu).
    @available(macOS 15.4, *)
    public struct SectionCustomization {
        var ordem: [String]?
        public var tabOrder: [String]? { ordem }
        public mutating func resetTabOrder() { ordem = nil }
    }

    @available(macOS 15.4, *)
    public subscript(tab id: String) -> TabCustomization {
        get { TabCustomization(sidebarVisibility: Self.visibilidade(visibilidades[id])) }
        set { visibilidades[id] = Self.codigo(newValue.sidebarVisibility) }
    }

    @available(macOS 15.4, *)
    public subscript(section id: String) -> SectionCustomization {
        get { SectionCustomization(ordem: ordens[id]) }
        set { ordens[id] = newValue.ordem }
    }

    public mutating func resetVisibility() { visibilidades.removeAll() }

    public mutating func resetSectionOrder() { ordens.removeAll() }

    public subscript(sectionID id: String) -> [String]? { ordens[id] }

    public subscript(sidebarVisibility id: String) -> Visibility {
        get { Self.visibilidade(visibilidades[id]) }
        set { visibilidades[id] = Self.codigo(newValue) }
    }

    public subscript(tabBarVisibility id: String) -> Visibility { Self.visibilidade(visibilidades[id]) }

    public mutating func resetSectionOrder(for sectionID: String) { ordens[sectionID] = nil }

    public static func == (a: TabViewCustomization, b: TabViewCustomization) -> Bool {
        a.visibilidades == b.visibilidades && a.ordens == b.ordens
    }

    private enum Chaves: String, CodingKey { case visibilidades, ordens }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: Chaves.self)
        try c.encode(visibilidades, forKey: .visibilidades)
        try c.encode(ordens, forKey: .ordens)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: Chaves.self)
        visibilidades = try c.decodeIfPresent([String: UInt8].self, forKey: .visibilidades) ?? [:]
        ordens = try c.decodeIfPresent([String: [String]].self, forKey: .ordens) ?? [:]
    }

    private static func visibilidade(_ c: UInt8?) -> Visibility {
        switch c {
        case 1: return .visible
        case 2: return .hidden
        default: return .automatic
        }
    }

    private static func codigo(_ v: Visibility) -> UInt8 {
        switch v {
        case .visible: return 1
        case .hidden: return 2
        default: return 0
        }
    }
}

// MARK: - DragDropPreviewsFormation

/// Como as prévias de vários itens arrastados se arrumam (pilha, lista...). O arrasto do mOS mostra uma prévia só;
/// o valor guarda a escolha e se descreve pelo nome.
@available(macOS 26.0, *)
public struct DragDropPreviewsFormation: Sendable, Hashable {
    let codigo: UInt8
    public static let `default` = DragDropPreviewsFormation(codigo: 0)
    public static let none = DragDropPreviewsFormation(codigo: 1)
    public static let pile = DragDropPreviewsFormation(codigo: 2)
    public static let list = DragDropPreviewsFormation(codigo: 3)
    public static let stack = DragDropPreviewsFormation(codigo: 4)

    public static func == (a: DragDropPreviewsFormation, b: DragDropPreviewsFormation) -> Bool { a.codigo == b.codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 26.0, *)
extension DragDropPreviewsFormation: CustomStringConvertible {
    public var description: String {
        switch codigo {
        case 1: return "none"
        case 2: return "pile"
        case 3: return "list"
        case 4: return "stack"
        default: return "default"
        }
    }
}

// MARK: - ListItemTint

/// A tinta de um item de lista: fixa, preferida (o sistema pode trocar) ou monocromática.
@available(macOS 11.0, *)
public struct ListItemTint: Sendable {
    enum Tipo: Sendable {
        case fixa(Color)
        case preferida(Color)
        case monocromatica
    }
    let tipo: Tipo

    public static func fixed(_ tint: Color) -> ListItemTint { ListItemTint(tipo: .fixa(tint)) }
    public static func preferred(_ tint: Color) -> ListItemTint { ListItemTint(tipo: .preferida(tint)) }
    public static let monochrome = ListItemTint(tipo: .monocromatica)

    /// A cor que a lista usa para o item (a monocromática é a cor primária do texto).
    var cor: Color {
        switch tipo {
        case let .fixa(c), let .preferida(c): return c
        case .monocromatica: return .primary
        }
    }
}

// MARK: - NavigationBarItem

/// O item da barra de navegação (iOS). No Mac só o modo de título existe, para o código compilar igual.
@available(macOS 10.15, *)
public struct NavigationBarItem: Sendable {
    /// O tamanho do título na barra de navegação.
    public enum TitleDisplayMode: Sendable, Hashable {
        case automatic
        case inline
        case large
    }
}

// MARK: - TypeSelectEquivalentKey

/// O traço de view com o texto que a seleção por digitação (type select) da lista usa para achar a linha.
@available(macOS 13.0, *)
@usableFromInline
internal struct TypeSelectEquivalentKey: _ViewTraitKey {
    @inlinable internal static var defaultValue: Text? { nil }
    @usableFromInline
    internal typealias Value = Text?
}

// MARK: - MultiDatePicker

/// Escolhe um conjunto de datas: um calendário (DatePicker de data) e o botão que põe ou tira o dia escolhido do
/// conjunto; abaixo, os dias escolhidos em ordem, cada um com o botão de tirar. Os limites, quando há, recusam dias
/// de fora.
@available(macOS 13.0, *)
public struct MultiDatePicker<Label>: View where Label: View {
    var selecao: Binding<Set<DateComponents>>
    var inicio: Date?
    var fim: Date?   // exclusivo
    var rotulo: Label

    public var body: some View {
        _MOSMultiDatePickerCorpo(selecao: selecao, inicio: inicio, fim: fim, rotulo: rotulo)
    }
}

@available(macOS 13.0, *)
extension MultiDatePicker {
    public init(selection: Binding<Set<DateComponents>>, @ViewBuilder label: () -> Label) {
        self.init(selecao: selection, inicio: nil, fim: nil, rotulo: label())
    }

    public init(selection: Binding<Set<DateComponents>>, in bounds: Range<Date>, @ViewBuilder label: () -> Label) {
        self.init(selecao: selection, inicio: bounds.lowerBound, fim: bounds.upperBound, rotulo: label())
    }

    public init(selection: Binding<Set<DateComponents>>, in bounds: PartialRangeFrom<Date>, @ViewBuilder label: () -> Label) {
        self.init(selecao: selection, inicio: bounds.lowerBound, fim: nil, rotulo: label())
    }

    public init(selection: Binding<Set<DateComponents>>, in bounds: PartialRangeUpTo<Date>, @ViewBuilder label: () -> Label) {
        self.init(selecao: selection, inicio: nil, fim: bounds.upperBound, rotulo: label())
    }
}

@available(macOS 13.0, *)
extension MultiDatePicker where Label == Text {
    public init(_ titleKey: LocalizedStringKey, selection: Binding<Set<DateComponents>>) {
        self.init(selection: selection) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Set<DateComponents>>, in bounds: Range<Date>) {
        self.init(selection: selection, in: bounds) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Set<DateComponents>>, in bounds: PartialRangeFrom<Date>) {
        self.init(selection: selection, in: bounds) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Set<DateComponents>>, in bounds: PartialRangeUpTo<Date>) {
        self.init(selection: selection, in: bounds) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Set<DateComponents>>) where S: StringProtocol {
        self.init(selection: selection) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Set<DateComponents>>, in bounds: Range<Date>) where S: StringProtocol {
        self.init(selection: selection, in: bounds) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Set<DateComponents>>, in bounds: PartialRangeFrom<Date>) where S: StringProtocol {
        self.init(selection: selection, in: bounds) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Set<DateComponents>>, in bounds: PartialRangeUpTo<Date>) where S: StringProtocol {
        self.init(selection: selection, in: bounds) { Text(title) }
    }
}

/// O dia civil local (ano, mês, dia) de uma data, pelos dias desde 1970-01-01 (algoritmo de Howard Hinnant).
private func _mosDiaCivil(_ d: Date) -> (ano: Int, mes: Int, dia: Int, dias: Int) {
    let local = Int(d.timeIntervalSince1970.rounded(.down)) + TimeZone.current.secondsFromGMT(for: d)
    let dias = local >= 0 ? local / 86_400 : (local - 86_399) / 86_400
    let z = dias + 719_468
    let era = (z >= 0 ? z : z - 146_096) / 146_097
    let doe = z - era * 146_097
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100)
    let mp = (5 * doy + 2) / 153
    let dia = doy - (153 * mp + 2) / 5 + 1
    let mes = mp < 10 ? mp + 3 : mp - 9
    let ano = yoe + era * 400 + (mes <= 2 ? 1 : 0)
    return (ano, mes, dia, dias)
}

/// Dias desde 1970-01-01 de uma data civil (o inverso de _mosDiaCivil).
private func _mosDiasDe(ano: Int, mes: Int, dia: Int) -> Int {
    let y = mes <= 2 ? ano - 1 : ano
    let era = (y >= 0 ? y : y - 399) / 400
    let yoe = y - era * 400
    let mp = mes > 2 ? mes - 3 : mes + 9
    let doy = (153 * mp + 2) / 5 + dia - 1
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy
    return era * 146_097 + doe - 719_468
}

@available(macOS 13.0, *)
struct _MOSMultiDatePickerCorpo<Label: View>: View {
    var selecao: Binding<Set<DateComponents>>
    var inicio: Date?
    var fim: Date?
    var rotulo: Label
    @State private var dia = Date()

    private func permitido(_ d: Date) -> Bool {
        let n = _mosDiaCivil(d).dias
        if let inicio, n < _mosDiaCivil(inicio).dias { return false }
        // o limite de cima é exclusivo: o dia que contém o instante `fim` só entra se `fim` não for meia-noite
        if let fim, d >= fim { return false }
        return true
    }

    private func alternar() {
        guard permitido(dia) else { return }
        let c = _mosDiaCivil(dia)
        var s = selecao.wrappedValue
        // compara só ano/mês/dia: o app pode ter posto componentes com calendário ou fuso
        if let achado = s.first(where: { $0.year == c.ano && $0.month == c.mes && $0.day == c.dia }) {
            s.remove(achado)
        } else {
            var novo = DateComponents()
            novo.year = c.ano
            novo.month = c.mes
            novo.day = c.dia
            s.insert(novo)
        }
        selecao.wrappedValue = s
    }

    private struct Escolhido: Identifiable {
        var componentes: DateComponents
        var dias: Int
        var id: Int { dias }
        var texto: String {
            let d = componentes.day ?? 1, m = componentes.month ?? 1
            return (d < 10 ? "0\(d)" : "\(d)") + "/" + (m < 10 ? "0\(m)" : "\(m)") + "/\(componentes.year ?? 0)"
        }
    }

    private var escolhidos: [Escolhido] {
        selecao.wrappedValue.compactMap { c -> Escolhido? in
            guard let a = c.year, let m = c.month, let d = c.day else { return nil }
            return Escolhido(componentes: c, dias: _mosDiasDe(ano: a, mes: m, dia: d))
        }
        .sorted { $0.dias < $1.dias }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            rotulo
            HStack {
                DatePicker(selection: $dia, displayedComponents: [.date]) { EmptyView() }
                Button(action: alternar) { Text(verbatim: "+/−") }
                    .disabled(!permitido(dia))
            }
            ForEach(escolhidos) { e in
                HStack {
                    Text(verbatim: e.texto)
                    Spacer()
                    Button(action: {
                        var s = selecao.wrappedValue
                        s.remove(e.componentes)
                        selecao.wrappedValue = s
                    }) { Text(verbatim: "×") }
                }
            }
        }
    }
}

// MARK: - PresentationPlacement

/// Onde uma apresentação (folha, popover) se posiciona na janela.
@available(macOS 27.0, *)
public struct PresentationPlacement: Hashable, Sendable {
    let codigo: UInt8
    public static let automatic = PresentationPlacement(codigo: 0)
    public static let leading = PresentationPlacement(codigo: 1)
    public static let center = PresentationPlacement(codigo: 2)
    public static let trailing = PresentationPlacement(codigo: 3)

    public static func == (a: PresentationPlacement, b: PresentationPlacement) -> Bool { a.codigo == b.codigo }
    public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

// MARK: - FrameResizePosition

/// A borda ou o canto por onde a janela é redimensionada.
@available(macOS 15.0, *)
@frozen public enum FrameResizePosition: Int8, CaseIterable, Sendable {
    case top
    case leading
    case bottom
    case trailing
    case topLeading
    case topTrailing
    case bottomLeading
    case bottomTrailing
}

// MARK: - UtilityWindow

/// Uma janela utilitária (painel flutuante) com identificador. O mOS abre como uma janela única (Window), sem o
/// nível flutuante do painel.
@available(macOS 15.0, *)
public struct UtilityWindow<Content>: Scene where Content: View {
    var titulo: Text
    var id: String
    var conteudo: Content

    public init(_ title: Text, id: String, @ViewBuilder content: () -> Content) {
        self.titulo = title
        self.id = id
        self.conteudo = content()
    }

    public init(_ titleKey: LocalizedStringKey, id: String, @ViewBuilder content: () -> Content) {
        self.init(Text(titleKey), id: id, content: content)
    }

    @_disfavoredOverload
    public init<S>(_ title: S, id: String, @ViewBuilder content: () -> Content) where S: StringProtocol {
        self.init(Text(title), id: id, content: content)
    }

    public var body: some Scene {
        Window(titulo, id: id) { conteudo }
    }
}

// MARK: - ImportFromDevicesCommands

/// Os comandos de importar foto/documento de um iPhone ou iPad próximo. O mOS não tem a câmera de continuidade:
/// o grupo fica vazio.
@available(macOS 12.0, *)
public struct ImportFromDevicesCommands: Commands {
    public init() {}
    public var body: some Commands { EmptyCommands() }
}

// MARK: - Modificadores de cena

// Estes modificadores mudam a janela, o diálogo ou o lançador de documentos do macOS. A janela do mOS não tem
// esses recursos (sobreposições do sistema, diálogo de cena, lançador de documentos): a cena volta como está.
@available(macOS 10.15, *)
extension Scene {
    public func persistentSystemOverlays(_ preferredVisibility: Visibility) -> some Scene { self }

    public func dialogSeverity(_ severity: DialogSeverity) -> some Scene { self }

    public func dialogIcon(_ icon: Image?) -> some Scene { self }

    public func dialogSuppressionToggle(isSuppressed: Binding<Bool>) -> some Scene { self }

    public func dialogSuppressionToggle(_ label: Text, isSuppressed: Binding<Bool>) -> some Scene { self }

    public func dialogSuppressionToggle(_ titleKey: LocalizedStringKey, isSuppressed: Binding<Bool>) -> some Scene {
        self
    }

    @_disfavoredOverload
    public func dialogSuppressionToggle<S>(_ title: S, isSuppressed: Binding<Bool>) -> some Scene
        where S: StringProtocol { self }

    public func documentLaunchTitle(_ title: Text) -> some Scene { self }

    public func documentLaunchTitle(_ titleKey: LocalizedStringKey) -> some Scene { self }

    @_disfavoredOverload
    public func documentLaunchTitle(_ titleResource: LocalizedStringResource) -> some Scene { self }

    @_disfavoredOverload
    public func documentLaunchTitle<S>(_ title: S) -> some Scene where S: StringProtocol { self }

    public func documentLaunchSubtitle(_ subtitle: Text) -> some Scene { self }

    public func documentLaunchSubtitle(_ subtitleKey: LocalizedStringKey) -> some Scene { self }

    @_disfavoredOverload
    public func documentLaunchSubtitle(_ subtitleResource: LocalizedStringResource) -> some Scene { self }

    @_disfavoredOverload
    public func documentLaunchSubtitle<S>(_ subtitle: S) -> some Scene where S: StringProtocol { self }

    /// O mOS guarda o @AppStorage sempre no UserDefaults padrão: a cena volta como está.
    public func defaultAppStorage(_ store: UserDefaults) -> some Scene { self }

    /// As cenas que o app pede para tirar da tela (o mOS tem uma cena com janela só).
    public func _orderOutScenes(_ sceneIdentifierProvider: @escaping () -> Set<String>) -> some Scene { self }

    /// Põe os comandos na cena. Os comandos do mOS não entram no menu (Replace/.../CommandGroup.swift), então
    /// substituir e acrescentar dão no mesmo.
    public func commandsReplaced<Content>(@CommandsBuilder content: () -> Content) -> some Scene
        where Content: Commands {
        commands(content: content)
    }
}

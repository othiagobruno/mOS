// mOS — DatePicker, DatePickerStyle (com os estilos do macOS), DisclosureGroupStyle e swipeActions com as assinaturas
// da Apple (o upstream OpenSwiftUI não os tem).
//
// DatePicker: o estilo padrão do mOS é um campo com a data (dd/mm/aaaa) e a hora (hh:mm) no fuso local e setas que
// andam um dia ou uma hora, respeitando o intervalo. Não há calendário gráfico: .graphical, .field, .stepperField e
// .compact desenham o mesmo campo. Um DatePickerStyle do app é chamado com makeBody(configuration:).
//
// swipeActions: o mOS não tem gesto de deslizar em linhas de lista, então o modificador não muda a view (stub honesto).
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation

// MARK: - DatePickerComponents

@available(macOS 10.15, *)
public struct DatePickerComponents: OptionSet, Sendable {
    public let rawValue: UInt
    public init(rawValue: UInt) { self.rawValue = rawValue }
    public static let hourAndMinute = DatePickerComponents(rawValue: 1 << 2 | 1 << 3)
    public static let date = DatePickerComponents(rawValue: 1 << 4 | 1 << 5 | 1 << 6)
}

// MARK: - DatePickerStyle

@available(macOS 13.0, *)
public struct DatePickerStyleConfiguration {
    public struct Label: View {
        var base: AnyView
        public var body: some View { base }
    }
    public let label: Label
    @Binding public var selection: Date
    public var minimumDate: Date?
    public var maximumDate: Date?
    public var displayedComponents: DatePickerComponents
}

@available(macOS 10.15, *)
public struct _DatePickerStyleLabel: View {
    var base: AnyView
    public var body: some View { base }
}

@available(macOS 10.15, *)
public protocol DatePickerStyle {
    associatedtype Body: View
    @available(macOS 13.0, *)
    @ViewBuilder func makeBody(configuration: Self.Configuration) -> Self.Body
    @available(macOS 13.0, *)
    typealias Configuration = DatePickerStyleConfiguration
    associatedtype _Body: View = EmptyView
    @ViewBuilder func _body(configuration: DatePicker<Self._Label>) -> Self._Body
    typealias _Label = _DatePickerStyleLabel
}

@available(macOS 10.15, *)
extension DatePickerStyle where Self._Body == EmptyView {
    public func _body(configuration: DatePicker<Self._Label>) -> EmptyView { EmptyView() }
}

@available(macOS 10.15, *)
public struct DefaultDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { _MOSDateField(configuration: configuration) }
}

@available(macOS 10.15, *)
public struct FieldDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { _MOSDateField(configuration: configuration) }
}

@available(macOS 10.15, *)
public struct StepperFieldDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { _MOSDateField(configuration: configuration) }
}

@available(macOS 10.15, *)
public struct GraphicalDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { _MOSDateField(configuration: configuration) }
}

@available(macOS 10.15.4, *)
public struct CompactDatePickerStyle: DatePickerStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View { _MOSDateField(configuration: configuration) }
}

@available(macOS 10.15, *)
extension DatePickerStyle where Self == DefaultDatePickerStyle {
    public static var automatic: DefaultDatePickerStyle { .init() }
}

@available(macOS 10.15, *)
extension DatePickerStyle where Self == FieldDatePickerStyle {
    public static var field: FieldDatePickerStyle { .init() }
}

@available(macOS 10.15, *)
extension DatePickerStyle where Self == StepperFieldDatePickerStyle {
    public static var stepperField: StepperFieldDatePickerStyle { .init() }
}

@available(macOS 10.15, *)
extension DatePickerStyle where Self == GraphicalDatePickerStyle {
    public static var graphical: GraphicalDatePickerStyle { .init() }
}

@available(macOS 10.15.4, *)
extension DatePickerStyle where Self == CompactDatePickerStyle {
    public static var compact: CompactDatePickerStyle { .init() }
}

private struct MOSDatePickerStyleKey: EnvironmentKey {
    static var defaultValue: (any DatePickerStyle)? { nil }
}

extension EnvironmentValues {
    var _mosDatePickerStyle: (any DatePickerStyle)? {
        get { self[MOSDatePickerStyleKey.self] }
        set { self[MOSDatePickerStyleKey.self] = newValue }
    }
}

@available(macOS 10.15, *)
extension View {
    /// O estilo dos DatePicker de dentro.
    public func datePickerStyle<S>(_ style: S) -> some View where S: DatePickerStyle {
        environment(\._mosDatePickerStyle, style)
    }
}

private func mosStyleBody<S: DatePickerStyle>(_ style: S, _ configuration: DatePickerStyleConfiguration) -> AnyView {
    AnyView(style.makeBody(configuration: configuration))
}

// MARK: - DatePicker

@available(macOS 10.15, *)
public struct DatePicker<Label>: View where Label: View {
    public typealias Components = DatePickerComponents

    var label: Label
    var selection: Binding<Date>
    var minimumDate: Date?
    var maximumDate: Date?
    var displayedComponents: Components
    @Environment(\._mosDatePickerStyle) private var style

    init(label: Label, selection: Binding<Date>, minimumDate: Date?, maximumDate: Date?, displayedComponents: Components) {
        self.label = label
        self.selection = selection
        self.minimumDate = minimumDate
        self.maximumDate = maximumDate
        self.displayedComponents = displayedComponents
    }

    public var body: some View {
        let configuration = DatePickerStyleConfiguration(
            label: .init(base: AnyView(label)), selection: selection,
            minimumDate: minimumDate, maximumDate: maximumDate, displayedComponents: displayedComponents)
        if let style {
            return mosStyleBody(style, configuration)
        }
        return AnyView(_MOSDateField(configuration: configuration))
    }
}

@available(macOS 10.15, *)
extension DatePicker {
    public init(selection: Binding<Date>, displayedComponents: Components = [.hourAndMinute, .date],
                @ViewBuilder label: () -> Label) {
        self.init(label: label(), selection: selection, minimumDate: nil, maximumDate: nil,
                  displayedComponents: displayedComponents)
    }

    public init(selection: Binding<Date>, in range: ClosedRange<Date>, displayedComponents: Components = [.hourAndMinute, .date],
                @ViewBuilder label: () -> Label) {
        self.init(label: label(), selection: selection, minimumDate: range.lowerBound, maximumDate: range.upperBound,
                  displayedComponents: displayedComponents)
    }

    public init(selection: Binding<Date>, in range: PartialRangeFrom<Date>, displayedComponents: Components = [.hourAndMinute, .date],
                @ViewBuilder label: () -> Label) {
        self.init(label: label(), selection: selection, minimumDate: range.lowerBound, maximumDate: nil,
                  displayedComponents: displayedComponents)
    }

    public init(selection: Binding<Date>, in range: PartialRangeThrough<Date>, displayedComponents: Components = [.hourAndMinute, .date],
                @ViewBuilder label: () -> Label) {
        self.init(label: label(), selection: selection, minimumDate: nil, maximumDate: range.upperBound,
                  displayedComponents: displayedComponents)
    }
}

@available(macOS 10.15, *)
extension DatePicker where Label == Text {
    public init(_ titleKey: LocalizedStringKey, selection: Binding<Date>, displayedComponents: Components = [.hourAndMinute, .date]) {
        self.init(selection: selection, displayedComponents: displayedComponents) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Date>, in range: ClosedRange<Date>,
                displayedComponents: Components = [.hourAndMinute, .date]) {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Date>, in range: PartialRangeFrom<Date>,
                displayedComponents: Components = [.hourAndMinute, .date]) {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(titleKey) }
    }

    public init(_ titleKey: LocalizedStringKey, selection: Binding<Date>, in range: PartialRangeThrough<Date>,
                displayedComponents: Components = [.hourAndMinute, .date]) {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(titleKey) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Date>, displayedComponents: Components = [.hourAndMinute, .date])
        where S: StringProtocol {
        self.init(selection: selection, displayedComponents: displayedComponents) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Date>, in range: ClosedRange<Date>,
                   displayedComponents: Components = [.hourAndMinute, .date]) where S: StringProtocol {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Date>, in range: PartialRangeFrom<Date>,
                   displayedComponents: Components = [.hourAndMinute, .date]) where S: StringProtocol {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(title) }
    }

    @_disfavoredOverload
    public init<S>(_ title: S, selection: Binding<Date>, in range: PartialRangeThrough<Date>,
                   displayedComponents: Components = [.hourAndMinute, .date]) where S: StringProtocol {
        self.init(selection: selection, in: range, displayedComponents: displayedComponents) { Text(title) }
    }
}

// MARK: - o campo de data do mOS

/// Data civil a partir dos dias desde 1970-01-01 (algoritmo de Howard Hinnant).
private func mosCivil(_ days: Int) -> (year: Int, month: Int, day: Int) {
    let z = days + 719_468
    let era = (z >= 0 ? z : z - 146_096) / 146_097
    let doe = z - era * 146_097
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365
    let y = yoe + era * 400
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100)
    let mp = (5 * doy + 2) / 153
    let d = doy - (153 * mp + 2) / 5 + 1
    let m = mp < 10 ? mp + 3 : mp - 9
    return (m <= 2 ? y + 1 : y, m, d)
}

private func mosTwo(_ n: Int) -> String { n < 10 ? "0\(n)" : "\(n)" }

struct _MOSDateField: View {
    var configuration: DatePickerStyleConfiguration

    private func parts(_ date: Date) -> (date: String, time: String) {
        let local = Int(date.timeIntervalSince1970.rounded(.down)) + TimeZone.current.secondsFromGMT(for: date)
        let days = local >= 0 ? local / 86_400 : (local - 86_399) / 86_400
        let secs = local - days * 86_400
        let c = mosCivil(days)
        return ("\(mosTwo(c.day))/\(mosTwo(c.month))/\(c.year)", "\(mosTwo(secs / 3600)):\(mosTwo(secs % 3600 / 60))")
    }

    private func step(_ seconds: TimeInterval) {
        var next = configuration.selection.addingTimeInterval(seconds)
        if let lo = configuration.minimumDate, next < lo { next = lo }
        if let hi = configuration.maximumDate, next > hi { next = hi }
        configuration.selection = next
    }

    private func field(_ text: String, by seconds: TimeInterval) -> some View {
        HStack(spacing: 2) {
            Text(text)
                .padding(.horizontal, 5)
                .padding(.vertical, 2)
                .background(RoundedRectangle(cornerRadius: 4).stroke(Color.gray.opacity(0.5), lineWidth: 1))
            VStack(spacing: 0) {
                Button { step(seconds) } label: { Text("▴").font(.caption2) }.buttonStyle(.plain)
                Button { step(-seconds) } label: { Text("▾").font(.caption2) }.buttonStyle(.plain)
            }
        }
    }

    var body: some View {
        let p = parts(configuration.selection)
        return HStack(spacing: 6) {
            configuration.label
            if configuration.displayedComponents.contains(.date) { field(p.date, by: 86_400) }
            if configuration.displayedComponents.contains(.hourAndMinute) { field(p.time, by: 3600) }
        }
    }
}

// MARK: - DisclosureGroupStyle

@available(macOS 13.0, *)
public protocol DisclosureGroupStyle {
    associatedtype Body: View
    @ViewBuilder func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = DisclosureGroupStyleConfiguration
}

@available(macOS 13.0, *)
public struct AutomaticDisclosureGroupStyle: DisclosureGroupStyle {
    public init() {}
    public func makeBody(configuration: Configuration) -> some View {
        _MOSDisclosureBody(label: configuration.label, content: configuration.content,
                           isExpanded: configuration.$isExpanded)
    }
}

@available(macOS 13.0, *)
extension DisclosureGroupStyle where Self == AutomaticDisclosureGroupStyle {
    public static var automatic: AutomaticDisclosureGroupStyle { .init() }
}

private struct MOSDisclosureStyleKey: EnvironmentKey {
    static var defaultValue: (any DisclosureGroupStyle)? { nil }
}

extension EnvironmentValues {
    var _mosDisclosureGroupStyle: (any DisclosureGroupStyle)? {
        get { self[MOSDisclosureStyleKey.self] }
        set { self[MOSDisclosureStyleKey.self] = newValue }
    }
}

@available(macOS 13.0, *)
extension View {
    /// O estilo dos DisclosureGroup de dentro.
    public func disclosureGroupStyle<S>(_ style: S) -> some View where S: DisclosureGroupStyle {
        environment(\._mosDisclosureGroupStyle, style)
    }
}

func _mosDisclosureStyleBody<S: DisclosureGroupStyle>(_ style: S, _ configuration: DisclosureGroupStyleConfiguration) -> AnyView {
    AnyView(style.makeBody(configuration: configuration))
}

/// O desenho do macOS: triângulo de abrir e fechar e o conteúdo recuado.
struct _MOSDisclosureBody<L: View, C: View>: View {
    var label: L
    var content: C
    var isExpanded: Binding<Bool>

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            Button { isExpanded.wrappedValue.toggle() } label: {
                HStack(spacing: 4) {
                    Text(isExpanded.wrappedValue ? "▾" : "▸").frame(width: 12)
                    label
                }
            }
            .buttonStyle(.plain)
            if isExpanded.wrappedValue {
                VStack(alignment: .leading, spacing: 4) { content }.padding(.leading, 16)
            }
        }
    }
}

// MARK: - swipeActions

@available(macOS 12.0, *)
extension View {
    /// Ações de deslizar numa linha de lista. O mOS não tem o gesto: a view fica como está.
    public func swipeActions<T>(edge: HorizontalEdge = .trailing, allowsFullSwipe: Bool = true,
                                @ViewBuilder content: () -> T) -> some View where T: View {
        self
    }
}
#endif

// mOS — lote 45 do SwiftUI (Core): o ArrangementView do SwiftUICore do SDK (duas views, a principal e a secundária,
// arrumadas por um ArrangementViewStyle), com os nomes do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - .split (SplitArrangementViewStyle): lado a lado com um divisor, ou uma sobre a outra se os eixos forem só o
//    vertical. É também o .automatic.
//  - .overlay (OverlayArrangementViewStyle): a secundária sobre a principal.
//  - O arrangementViewStyle(_:) põe o estilo no ambiente; o ArrangementView lê de lá e chama makeBody.
//  - Os modificadores de ajuste (splitArrangementLayoutRatio/Size, overlayArrangementEdge) seguem sem efeito, como no
//    MOSLote14Core.swift.
//  - O Core do mOS compila sem _Concurrency: o protocolo e as views ficam sem @MainActor (o nome não muda).
//  - O SDK usa o @ContentBuilder, que o mOS não tem; os inits usam o @ViewBuilder (o nome também não muda).
public import Foundation
public import CoreGraphics

// MARK: - Configuração

@available(macOS 26.0, *)
public struct ArrangementViewStyleConfiguration {
    public struct Primary: View, PrimitiveView {
        let vista: AnyView
        var _mosVista: AnyView { vista }
        public static func _makeView(view: _GraphValue<Primary>, inputs: _ViewInputs) -> _ViewOutputs {
            AnyView._makeView(view: view[\._mosVista], inputs: inputs)
        }
        // sem este, a lista de views (um HStack, um VStack) cai no corpo Never e o processo para
        public static func _makeViewList(view: _GraphValue<Primary>, inputs: _ViewListInputs) -> _ViewListOutputs {
            AnyView._makeViewList(view: view[\._mosVista], inputs: inputs)
        }
        public typealias Body = Never
    }

    public struct Secondary: View, PrimitiveView {
        let vista: AnyView
        var _mosVista: AnyView { vista }
        public static func _makeView(view: _GraphValue<Secondary>, inputs: _ViewInputs) -> _ViewOutputs {
            AnyView._makeView(view: view[\._mosVista], inputs: inputs)
        }
        // sem este, a lista de views (um HStack, um VStack) cai no corpo Never e o processo para
        public static func _makeViewList(view: _GraphValue<Secondary>, inputs: _ViewListInputs) -> _ViewListOutputs {
            AnyView._makeViewList(view: view[\._mosVista], inputs: inputs)
        }
        public typealias Body = Never
    }

    let _primary: Primary
    let _secondary: Secondary

    public var primary: Primary { _primary }
    public var secondary: Secondary { _secondary }
}

@available(macOS 26.0, *)
extension ArrangementViewStyleConfiguration.Primary: Sendable {}
@available(macOS 26.0, *)
extension ArrangementViewStyleConfiguration.Secondary: Sendable {}

// MARK: - Estilo

@available(macOS 26.0, *)
public protocol ArrangementViewStyle {
    associatedtype Body: View
    typealias Configuration = ArrangementViewStyleConfiguration
    @ViewBuilder func makeBody(configuration: Self.Configuration) -> Self.Body
}

/// O estilo do ambiente, sem o tipo.
struct _MOSArrangementStyleBox {
    let corpo: (ArrangementViewStyleConfiguration) -> AnyView
}

struct _MOSArrangementStyleKey: EnvironmentKey {
    static var defaultValue: _MOSArrangementStyleBox? { nil }
}

extension EnvironmentValues {
    var _mosArrangementStyle: _MOSArrangementStyleBox? {
        get { self[_MOSArrangementStyleKey.self] }
        set { self[_MOSArrangementStyleKey.self] = newValue }
    }
}

extension View {
    @available(macOS 26.0, *)
    nonisolated public func arrangementViewStyle(_ style: some ArrangementViewStyle) -> some View {
        environment(\._mosArrangementStyle, _MOSArrangementStyleBox { AnyView(style.makeBody(configuration: $0)) })
    }
}

// MARK: - A view

@available(macOS 26.0, *)
nonisolated public struct ArrangementView<Primary, Secondary>: View where Primary: View, Secondary: View {
    let _primary: Primary
    let _secondary: Secondary
    @Environment(\._mosArrangementStyle) private var estilo

    nonisolated public init(@ViewBuilder primary: () -> Primary, @ViewBuilder secondary: () -> Secondary) {
        _primary = primary()
        _secondary = secondary()
    }

    nonisolated public var body: some View {
        let config = ArrangementViewStyleConfiguration(
            _primary: .init(vista: AnyView(_primary)), _secondary: .init(vista: AnyView(_secondary)))
        if let estilo {
            estilo.corpo(config)
        } else {
            AnyView(AutomaticArrangementViewStyle().makeBody(configuration: config))
        }
    }
}

@available(macOS 26.0, *)
extension ArrangementView where Primary == ArrangementViewStyleConfiguration.Primary,
                                Secondary == ArrangementViewStyleConfiguration.Secondary {
    nonisolated public init(_ configuration: ArrangementViewStyleConfiguration) {
        _primary = configuration.primary
        _secondary = configuration.secondary
    }
}

// MARK: - Estilos prontos

@available(macOS 26.0, *)
nonisolated public struct SplitArrangementViewStyle: ArrangementViewStyle {
    var eixos: Axis.Set = .horizontal

    nonisolated public init() {}

    nonisolated public func axes(_ axes: Axis.Set) -> SplitArrangementViewStyle {
        var s = self
        s.eixos = axes
        return s
    }

    nonisolated public func makeBody(configuration: Configuration) -> some View {
        if eixos == .vertical {
            VStack(spacing: 0) {
                configuration.primary
                Rectangle().fill(Color.gray.opacity(0.3)).frame(height: 1)
                configuration.secondary
            }
        } else {
            HStack(spacing: 0) {
                configuration.primary
                Rectangle().fill(Color.gray.opacity(0.3)).frame(width: 1)
                configuration.secondary
            }
        }
    }
}

@available(macOS 26.0, *)
extension ArrangementViewStyle where Self == SplitArrangementViewStyle {
    nonisolated public static var split: SplitArrangementViewStyle { .init() }
}

@available(macOS 26.0, *)
nonisolated public struct OverlayArrangementViewStyle: ArrangementViewStyle {
    var eixos: Axis.Set = [.horizontal, .vertical]

    nonisolated public init() {}

    nonisolated public func axes(_ axes: Axis.Set) -> OverlayArrangementViewStyle {
        var s = self
        s.eixos = axes
        return s
    }

    nonisolated public func makeBody(configuration: Configuration) -> some View {
        ZStack {
            configuration.primary
            configuration.secondary
        }
    }
}

@available(macOS 26.0, *)
extension ArrangementViewStyle where Self == OverlayArrangementViewStyle {
    nonisolated public static var overlay: OverlayArrangementViewStyle { .init() }
}

@available(macOS 26.0, *)
nonisolated public struct AutomaticArrangementViewStyle: ArrangementViewStyle {
    nonisolated public init() {}

    nonisolated public func makeBody(configuration: Configuration) -> some View {
        SplitArrangementViewStyle().makeBody(configuration: configuration)
    }
}

@available(macOS 26.0, *)
extension ArrangementViewStyle where Self == AutomaticArrangementViewStyle {
    nonisolated public static var automatic: AutomaticArrangementViewStyle { .init() }
}

// mOS — a parte do SwiftUICore que o Core Data do SwiftUI usa: o `EnvironmentValues.managedObjectContext` e o
// contexto padrão do ambiente. Fica neste módulo porque o EnvironmentValues é dele: o nome mangled sai sem contexto
// de extensão ($s7SwiftUI17EnvironmentValuesV20managedObjectContext...), como no SDK. Os property wrappers estão em
// UI/MOSFrenteCompat.swift. Dentro de `#if canImport(CoreData)`: no build completo o SwiftUI pode compilar antes do
// CoreData.
#if canImport(CoreData)
public import Foundation
public import CoreData

/// O contexto padrão do ambiente. No macOS é um contexto sem coordenador, em que a busca falha; aqui é um contexto de
/// fila principal sem coordenador, em que a busca devolve vazio.
package enum _MOSContextoCoreData {
    // NSMainQueueConcurrencyType = 2 (o `.mainQueue` Swift é do overlay Swift do CoreData, que este módulo não lê)
    nonisolated(unsafe) package static let padrao =
        NSManagedObjectContext(__concurrencyType: NSManagedObjectContextConcurrencyType(rawValue: 2)!)
}

private struct _MOSManagedObjectContextKey: EnvironmentKey {
    static var defaultValue: NSManagedObjectContext { _MOSContextoCoreData.padrao }
}

@available(OpenSwiftUI_v1_0, *)
extension EnvironmentValues {
    /// O contexto do Core Data que os FetchRequest desta hierarquia usam.
    public var managedObjectContext: NSManagedObjectContext {
        get { self[_MOSManagedObjectContextKey.self] }
        set { self[_MOSManagedObjectContextKey.self] = newValue }
    }
}
#endif

// MARK: - GraphicsContext: formas públicas do SDK que faltavam
//
// Sobre o gravador do Canvas do mOS (Core/MOSGraphicsContext.swift). Os filtros novos são guardados como os outros
// (o mOS não aplica filtro de camada). Os shadings viram os casos que o armazenamento do OpenSwiftUI já tem:
// shader e backdrop pelos próprios casos, malha de gradiente como estilo. A medida do texto usa o mesmo motor de
// texto que desenha o Canvas (MOSTextLayout), com a fonte padrão do corpo (13 pt) e o texto resolvido sem ambiente.

public import CoreGraphics

@available(macOS 12.0, *)
extension GraphicsContext.Filter {
    public static func alphaMultiply(_ color: Color) -> GraphicsContext.Filter { .init(kind: "alphaMultiply") }
    public static func colorMatrix(_ matrix: ColorMatrix, isPremultiplied: Bool) -> GraphicsContext.Filter {
        .init(kind: "colorMatrix")
    }
    public static func colorShader(_ shader: Shader) -> GraphicsContext.Filter { .init(kind: "colorShader") }
    public static func distortionShader(_ shader: Shader, maxSampleOffset: CGSize) -> GraphicsContext.Filter {
        .init(kind: "distortionShader")
    }
    public static func layerShader(_ shader: Shader, maxSampleOffset: CGSize) -> GraphicsContext.Filter {
        .init(kind: "layerShader")
    }
}

@available(macOS 12.0, *)
extension GraphicsContext.Shading {
    /// O fundo atrás da camada. O mOS não lê o que já foi desenhado: sai transparente.
    public static var backdrop: GraphicsContext.Shading {
        .init(storage: .backdrop(Color.Resolved(colorSpace: .sRGB, red: 0, green: 0, blue: 0, opacity: 0)))
    }
    public static func shader(_ shader: Shader, bounds: CGRect = .zero) -> GraphicsContext.Shading {
        .init(storage: .shader(shader, bounds))
    }
    public static func meshGradient(_ mesh: MeshGradient) -> GraphicsContext.Shading {
        .init(storage: .style(AnyShapeStyle(mesh)))
    }
    public static func radialGradient(_ gradient: Gradient, startCenter: CGPoint, startRadius: CGFloat,
                                      endCenter: CGPoint, endRadius: CGFloat,
                                      options: GraphicsContext.GradientOptions = GraphicsContext.GradientOptions())
        -> GraphicsContext.Shading {
        .init(storage: .gradient(.gradient(gradient),
                                 geometry: .radial2(startCenter, startRadius, endCenter, endRadius), options: options))
    }
}

@available(macOS 12.0, *)
extension GraphicsContext.ResolvedText {
    private var _mosTexto: String { text._resolveText(in: EnvironmentValues()) }
    private static let _mosCorpo: CGFloat = 13

    /// O tamanho do texto quebrado dentro de `size`, como o Canvas o desenha.
    public func measure(in size: CGSize) -> CGSize {
        MOSTextLayout.boundingRect(_mosTexto, maxSize: size, size: Self._mosCorpo).size
    }
    /// A linha de base da primeira linha, medida do topo.
    public func firstBaseline(in size: CGSize) -> CGFloat {
        let linha = MOSTextLayout.boundingRect("Ag", maxSize: size, size: Self._mosCorpo).height
        return (linha * 0.8).rounded()
    }
    /// A linha de base da última linha, medida do topo.
    public func lastBaseline(in size: CGSize) -> CGFloat {
        let linha = MOSTextLayout.boundingRect("Ag", maxSize: size, size: Self._mosCorpo).height
        return measure(in: size).height - (linha * 0.2).rounded()
    }
}

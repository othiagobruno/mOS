// mOS — Color a partir de um ShapeStyle que resolve para Color.Resolved (macOS 15): a cor resolvida no ambiente padrão.
import OpenCoreGraphicsShims

extension Color {
    public init<T>(_ color: T) where T: Hashable, T: ShapeStyle, T.Resolved == Color.Resolved {
        self.init(color.resolve(in: EnvironmentValues()))
    }
}

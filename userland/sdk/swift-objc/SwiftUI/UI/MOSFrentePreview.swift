// mOS — os inits da Preview que levam um corpo de View (a macro #Preview chama estes). A Preview do
// DeveloperToolsSupport guarda o corpo; o mOS não tem o canvas do Xcode e não a desenha. O tipo do corpo leva
// @_Concurrency.MainActor por extenso: o build tira o "@MainActor" dos fontes, e o nome da Apple tem o ator no tipo.
public import DeveloperToolsSupport
public import OpenSwiftUICore

extension Preview {
    @MainActor
    public init(_ name: String? = nil, traits: PreviewTrait<Preview.ViewTraits>...,
                body: @escaping @_Concurrency.MainActor () -> any View) {
        self.init(_mosNome: name, tracos: traits, corpo: { body() })
    }

    @MainActor
    public init<T>(_ name: String? = nil, traits: PreviewTrait<Preview.ViewTraits>..., arguments: [T],
                   @ViewBuilder body: @escaping @_Concurrency.MainActor (T) -> any View) {
        self.init(_mosNome: name, tracos: traits, corpo: arguments.first.map { primeiro in { body(primeiro) } })
    }
}

// mOS — lote 49 do SwiftUI: nomes públicos do SwiftUI do macOS que o mOS ainda não exportava, com as assinaturas do
// x86_64-apple-macos.swiftinterface.
//  - AsyncImage(request:...), do SDK do macOS 27: carrega pela URL do pedido. Os cabeçalhos e o método do URLRequest
//    ficam de fora, porque o carregador do AsyncImage do mOS só recebe a URL.
//  - _AsyncImageConditionalContent: a imagem carregada ou o placeholder.
//  - SliderTick com rótulo de texto (LocalizedStringKey, LocalizedStringResource ou String).
public import Foundation
public import CoreGraphics
public import OpenSwiftUICore

// MARK: - AsyncImage(request:)

@available(macOS 27.0, *)
nonisolated public struct _AsyncImageConditionalContent<Content, Placeholder>: View where Content: View, Placeholder: View {
    enum Estado {
        case conteudo(Content)
        case placeholder(Placeholder)
    }
    var estado: Estado

    nonisolated public var body: some View {
        switch estado {
        case let .conteudo(c): c
        case let .placeholder(p): p
        }
    }
}

@available(macOS 27.0, *)
extension AsyncImage {
    nonisolated public init(request: URLRequest, scale: CGFloat = 1) where Content == Image {
        self.init(url: request.url, scale: scale)
    }

    nonisolated public init<I, P>(request: URLRequest?, scale: CGFloat = 1,
                                  @ViewBuilder content: @escaping (Image) -> I,
                                  @ViewBuilder placeholder: @escaping () -> P)
    where Content == _AsyncImageConditionalContent<I, P>, I: View, P: View {
        self.init(url: request?.url, scale: scale, transaction: Transaction()) { (phase: AsyncImagePhase) -> _AsyncImageConditionalContent<I, P> in
            if let imagem = phase.image {
                return _AsyncImageConditionalContent<I, P>(estado: .conteudo(content(imagem)))
            }
            return _AsyncImageConditionalContent<I, P>(estado: .placeholder(placeholder()))
        }
    }

    nonisolated public init(request: URLRequest?, scale: CGFloat = 1, transaction: Transaction = Transaction(),
                            @ViewBuilder content: @escaping (AsyncImagePhase) -> Content) {
        self.init(url: request?.url, scale: scale, transaction: transaction, content: content)
    }
}

// MARK: - SliderTick com rótulo de texto

@available(macOS 26.0, *)
extension SliderTick {
    public init(_ titleKey: LocalizedStringKey, _ value: V) {
        self.init(value) { Text(titleKey) }
    }
    @_disfavoredOverload public init(_ titleResource: LocalizedStringResource, _ value: V) {
        self.init(value) { Text(titleResource) }
    }
    @_disfavoredOverload public init<S>(_ title: S, _ value: V) where S: StringProtocol {
        self.init(value) { Text(title) }
    }
}

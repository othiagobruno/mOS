// A fase de rolagem (na Apple mora no SwiftUICore, com @_originallyDefinedIn SwiftUI; o nome mangled é SwiftUI.).
public import Foundation

@available(macOS 15.0, *)
@frozen public enum ScrollPhase: Equatable {
    case idle
    case tracking
    case interacting
    case decelerating
    case animating

    /// Verdadeiro em qualquer fase menos a parada.
    public var isScrolling: Bool { self != .idle }
}

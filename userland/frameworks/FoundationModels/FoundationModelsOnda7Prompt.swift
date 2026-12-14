// mOS — FoundationModels: Prompt e Instructions, os protocolos que viram um e outro e os result builders.
// Assinaturas do FoundationModels.swiftinterface do SDK; os dois tipos guardam os segmentos do Transcript que vão para
// a sessão (texto, conteúdo estruturado e anexos).

import Foundation

// MARK: - Prompt

public struct Prompt: Sendable {
    var segmentos: [Transcript.Segment]

    init(segmentos: [Transcript.Segment]) { self.segmentos = segmentos }

    /// O texto do prompt, um segmento por linha (o que o modelo receberia).
    var textoPlano: String { segmentos.map { $0.description }.joined(separator: "\n") }
}

extension Prompt {
    public init(_ content: some PromptRepresentable) {
        self = content.promptRepresentation
    }

    @usableFromInline
    internal init<each P: PromptRepresentable>(_ components: repeat each P) {
        var out: [Transcript.Segment] = []
        for c in repeat each components { out += c.promptRepresentation.segmentos }
        self.init(segmentos: out)
    }
}

public protocol PromptRepresentable {
    @PromptBuilder var promptRepresentation: Prompt { get }
}

extension Prompt: PromptRepresentable {
    public var promptRepresentation: Prompt { return self }
}

extension String: PromptRepresentable {
    public var promptRepresentation: Prompt { return Prompt(segmentos: [Transcript.Segment.deTexto(self)]) }
}

extension Array: PromptRepresentable where Element: PromptRepresentable {
    public var promptRepresentation: Prompt {
        var out: [Transcript.Segment] = []
        for e in self { out += e.promptRepresentation.segmentos }
        return Prompt(segmentos: out)
    }
}

@resultBuilder
public struct PromptBuilder {}

extension PromptBuilder {
    @inlinable
    public static func buildBlock<each P: PromptRepresentable>(_ components: repeat each P) -> Prompt {
        Prompt(repeat each components)
    }

    @inlinable
    public static func buildArray(_ prompts: [some PromptRepresentable]) -> Prompt {
        Prompt(prompts)
    }

    @inlinable
    public static func buildEither(first component: some PromptRepresentable) -> Prompt {
        Prompt(component)
    }

    @inlinable
    public static func buildEither(second component: some PromptRepresentable) -> Prompt {
        Prompt(component)
    }

    @inlinable
    public static func buildOptional(_ component: Prompt?) -> Prompt {
        component ?? Prompt()
    }

    @inlinable
    public static func buildLimitedAvailability(_ prompt: some PromptRepresentable) -> Prompt {
        Prompt(prompt)
    }

    @_disfavoredOverload @inlinable
    public static func buildExpression<P: PromptRepresentable>(_ expression: P) -> P {
        expression
    }

    @inlinable
    public static func buildExpression(_ expression: Prompt) -> Prompt {
        expression
    }
}

extension Prompt {
    public init(@PromptBuilder _ content: () throws -> Prompt) rethrows {
        self = try content()
    }
}

// MARK: - Instructions

public struct Instructions: Sendable {
    var segmentos: [Transcript.Segment]

    init(segmentos: [Transcript.Segment]) { self.segmentos = segmentos }
}

extension Instructions {
    public init(_ content: some InstructionsRepresentable) {
        self = content.instructionsRepresentation
    }

    @usableFromInline
    internal init<each I: InstructionsRepresentable>(_ components: repeat each I) {
        var out: [Transcript.Segment] = []
        for c in repeat each components { out += c.instructionsRepresentation.segmentos }
        self.init(segmentos: out)
    }
}

public protocol InstructionsRepresentable {
    @InstructionsBuilder var instructionsRepresentation: Instructions { get }
}

extension Instructions: InstructionsRepresentable {
    public var instructionsRepresentation: Instructions { return self }
}

extension String: InstructionsRepresentable {
    public var instructionsRepresentation: Instructions {
        return Instructions(segmentos: [Transcript.Segment.deTexto(self)])
    }
}

extension Array: InstructionsRepresentable where Element: InstructionsRepresentable {
    public var instructionsRepresentation: Instructions {
        var out: [Transcript.Segment] = []
        for e in self { out += e.instructionsRepresentation.segmentos }
        return Instructions(segmentos: out)
    }
}

@resultBuilder
public struct InstructionsBuilder {}

extension InstructionsBuilder {
    @inlinable
    public static func buildBlock<each I: InstructionsRepresentable>(_ components: repeat each I) -> Instructions {
        Instructions(repeat each components)
    }

    @inlinable
    public static func buildArray(_ instructions: [some InstructionsRepresentable]) -> Instructions {
        Instructions(instructions)
    }

    @inlinable
    public static func buildEither(first component: some InstructionsRepresentable) -> Instructions {
        Instructions(component)
    }

    @inlinable
    public static func buildEither(second component: some InstructionsRepresentable) -> Instructions {
        Instructions(component)
    }

    @inlinable
    public static func buildOptional(_ instructions: Instructions?) -> Instructions {
        instructions ?? Instructions()
    }

    @inlinable
    public static func buildLimitedAvailability(_ instructions: some InstructionsRepresentable) -> Instructions {
        Instructions(instructions)
    }

    @_disfavoredOverload @inlinable
    public static func buildExpression<I: InstructionsRepresentable>(_ expression: I) -> I {
        expression
    }

    @inlinable
    public static func buildExpression(_ expression: Instructions) -> Instructions {
        expression
    }
}

extension Instructions {
    public init(@InstructionsBuilder _ content: () throws -> Instructions) rethrows {
        self = try content()
    }
}

// MARK: - Anexos (macOS 27): dados que entram no prompt ou nas instruções

public protocol DataAttachmentRepresentable: Sendable {
    init(_ attachment: Transcript.DataAttachment) throws
    var transcriptRepresentation: Transcript.DataAttachment { get }
}

public struct Attachment<Content> {
    var segmento: Transcript.AttachmentSegment

    init(segmento: Transcript.AttachmentSegment) { self.segmento = segmento }
}

extension Attachment where Content: DataAttachmentRepresentable {
    public init(_ content: Content) {
        self.init(segmento: Transcript.AttachmentSegment(content: .data(content.transcriptRepresentation)))
    }
}

extension Attachment {
    public func label(_ label: String) -> Attachment<Content> {
        var s = segmento
        s.label = label
        return Attachment<Content>(segmento: s)
    }
}

extension Attachment: PromptRepresentable, InstructionsRepresentable {
    public var promptRepresentation: Prompt { return Prompt(segmentos: [.attachment(segmento)]) }
    public var instructionsRepresentation: Instructions { return Instructions(segmentos: [.attachment(segmento)]) }
}

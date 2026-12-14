// mOS — AppIntentsTypeSupport (macOS 27): os protocolos IntentValueExpressing / IntentValueConvertible /
// IntentValueConvertibleWrapper, o contêiner de valor do App Intents (IntentValueContainer) e a expressão que o
// sistema avalia (IntentValueExpression), com as conformidades dos tipos do Swift, do Foundation e do CoreLocation.
//
// O macOS não publica o conteúdo do contêiner: na interface ele é opaco (só Equatable e Sendable). Aqui ele guarda o
// valor numa árvore própria (Valor), com a mesma igualdade estrutural: dois contêineres são iguais quando guardam o
// mesmo tipo de valor com o mesmo conteúdo. O AppIntents (o framework de cima) monta e lê o contêiner pelas entradas
// @_spi(AppIntentsTypeSupport), como o da Apple faz pelas suas.
// Código próprio; só os nomes e as assinaturas vêm do SDK.

public import Foundation

// MARK: - Protocolos

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public protocol IntentValueExpressing: Sendable {
    func makeExpression() -> IntentValueExpression
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public protocol IntentValueConvertible: IntentValueExpressing {
    func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension IntentValueConvertible {
    /// A expressão de um valor convertível é o próprio valor, convertido no contexto padrão.
    public func makeExpression() -> IntentValueExpression {
        IntentValueExpression(valor: .constante(makeContainer(context: IntentValueContainer.ConversionContext())))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public protocol IntentValueConvertibleWrapper: IntentValueConvertible {
    associatedtype BaseValue: IntentValueConvertible
    init(baseValue: Self.BaseValue) throws
    var baseValue: Self.BaseValue { get }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension IntentValueConvertibleWrapper {
    /// Um tipo que embrulha outro se converte como o valor de base.
    public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        baseValue.makeContainer(context: context)
    }
}

// MARK: - Contêiner

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public struct IntentValueContainer: Sendable, Equatable {
    /// O contexto da conversão: quem pede (a origem) e se o valor vai para exibição ou para ser guardado.
    public struct ConversionContext: Sendable, Hashable {
        @_spi(AppIntentsTypeSupport) public var origem: String?
        @_spi(AppIntentsTypeSupport) public var paraExibicao: Bool

        @_spi(AppIntentsTypeSupport) public init(origem: String? = nil, paraExibicao: Bool = false) {
            self.origem = origem
            self.paraExibicao = paraExibicao
        }

        public static func == (lhs: ConversionContext, rhs: ConversionContext) -> Bool {
            lhs.origem == rhs.origem && lhs.paraExibicao == rhs.paraExibicao
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(origem)
            hasher.combine(paraExibicao)
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }

    @_spi(AppIntentsTypeSupport) public let valor: Valor

    @_spi(AppIntentsTypeSupport) public init(valor: Valor) {
        self.valor = valor
    }

    public static func == (lhs: IntentValueContainer, rhs: IntentValueContainer) -> Bool {
        lhs.valor == rhs.valor
    }

    /// A árvore de valores que o contêiner carrega.
    @_spi(AppIntentsTypeSupport) public indirect enum Valor: @unchecked Sendable, Equatable {
        case nulo
        case booleano(Bool)
        case inteiro(Int64, bits: Int)
        case real(Double)
        case texto(String)
        case textoAtribuido(AttributedString)
        case data(Date)
        case componentesDeData(DateComponents)
        case intervaloDeDatas(DateInterval)
        case duracao(Duration)
        case url(URL)
        case nomeDePessoa(PersonNameComponents)
        case medida(valor: Double, unidade: String)
        case lugar(CLPlacemark)
        case lista([IntentValueContainer])
        case conjunto([IntentValueContainer])
        case entidade(AttributedEntityIdentifier)

        public static func == (a: Valor, b: Valor) -> Bool {
            switch (a, b) {
            case (.nulo, .nulo): return true
            case let (.booleano(x), .booleano(y)): return x == y
            case let (.inteiro(x, bx), .inteiro(y, by)): return x == y && bx == by
            case let (.real(x), .real(y)): return x == y
            case let (.texto(x), .texto(y)): return x == y
            case let (.textoAtribuido(x), .textoAtribuido(y)): return x == y
            case let (.data(x), .data(y)): return x == y
            case let (.componentesDeData(x), .componentesDeData(y)): return x == y
            case let (.intervaloDeDatas(x), .intervaloDeDatas(y)): return x == y
            case let (.duracao(x), .duracao(y)): return x == y
            case let (.url(x), .url(y)): return x == y
            case let (.nomeDePessoa(x), .nomeDePessoa(y)): return x == y
            case let (.medida(vx, ux), .medida(vy, uy)): return vx == vy && ux == uy
            case let (.lugar(x), .lugar(y)): return x === y || x.isEqual(y)
            case let (.lista(x), .lista(y)): return x == y
            case let (.conjunto(x), .conjunto(y)):
                // conjunto: a ordem dos elementos não conta
                guard x.count == y.count else { return false }
                var resto = y
                for e in x {
                    guard let i = resto.firstIndex(of: e) else { return false }
                    resto.remove(at: i)
                }
                return true
            case let (.entidade(x), .entidade(y)): return x == y
            default: return false
            }
        }
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension IntentValueContainer: IntentValueExpressing {
    public func makeExpression() -> IntentValueExpression {
        IntentValueExpression(valor: .constante(self))
    }
}

// MARK: - Expressão

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public struct IntentValueExpression: Sendable {
    /// A expressão é um valor já convertido, ou uma coleção de expressões (uma lista de valores opcionais que ainda
    /// serão resolvidos, por exemplo).
    @_spi(AppIntentsTypeSupport) public indirect enum Termo: Sendable {
        case constante(IntentValueContainer)
        case lista([IntentValueExpression])
        case conjunto([IntentValueExpression])
        case nulo
    }

    @_spi(AppIntentsTypeSupport) public let valor: Termo

    @_spi(AppIntentsTypeSupport) public init(valor: Termo) {
        self.valor = valor
    }

    /// O valor da expressão, avaliado no contexto padrão.
    @_spi(AppIntentsTypeSupport) public func avaliar() -> IntentValueContainer {
        switch valor {
        case .constante(let c): return c
        case .lista(let l): return IntentValueContainer(valor: .lista(l.map { $0.avaliar() }))
        case .conjunto(let l): return IntentValueContainer(valor: .conjunto(l.map { $0.avaliar() }))
        case .nulo: return IntentValueContainer(valor: .nulo)
        }
    }
}

// MARK: - Identificadores atribuídos

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public struct AttributedEntityIdentifier: Equatable, Sendable {
    public let entityType: AttributedTypeIdentifier
    public let instanceIdentifier: String

    public init(entityType: AttributedTypeIdentifier, instanceIdentifier: String) {
        self.entityType = entityType
        self.instanceIdentifier = instanceIdentifier
    }

    public static func == (a: AttributedEntityIdentifier, b: AttributedEntityIdentifier) -> Bool {
        a.entityType == b.entityType && a.instanceIdentifier == b.instanceIdentifier
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
public struct AttributedTypeIdentifier: Equatable, Sendable {
    public let bundleIdentifier: String?
    public let persistentIdentifier: String

    public init(persistentIdentifier: String, bundleIdentifier: String? = nil) {
        self.persistentIdentifier = persistentIdentifier
        self.bundleIdentifier = bundleIdentifier
    }

    public static func == (a: AttributedTypeIdentifier, b: AttributedTypeIdentifier) -> Bool {
        a.persistentIdentifier == b.persistentIdentifier && a.bundleIdentifier == b.bundleIdentifier
    }
}

// MARK: - Coleções e opcional

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Array: IntentValueConvertible where Element: IntentValueConvertible {
    public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .lista(map { $0.makeContainer(context: context) }))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Array: IntentValueExpressing where Element: IntentValueConvertible {
    public func makeExpression() -> IntentValueExpression {
        IntentValueExpression(valor: .lista(map { $0.makeExpression() }))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Set: IntentValueConvertible where Element: IntentValueConvertible {
    public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .conjunto(map { $0.makeContainer(context: context) }))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Set: IntentValueExpressing where Element: IntentValueConvertible {
    public func makeExpression() -> IntentValueExpression {
        IntentValueExpression(valor: .conjunto(map { $0.makeExpression() }))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Optional: IntentValueConvertible where Wrapped: IntentValueConvertible {
    public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        switch self {
        case .some(let v): return v.makeContainer(context: context)
        case .none: return IntentValueContainer(valor: .nulo)
        }
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Optional: IntentValueExpressing where Wrapped: IntentValueExpressing {
    public func makeExpression() -> IntentValueExpression {
        switch self {
        case .some(let v): return v.makeExpression()
        case .none: return IntentValueExpression(valor: .nulo)
        }
    }
}

// MARK: - Tipos do Swift, do Foundation e do CoreLocation

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension AttributedString: IntentValueConvertible {
    public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        // para exibição o texto vai com os atributos; para guardar, só os caracteres
        if context.paraExibicao { return IntentValueContainer(valor: .textoAtribuido(self)) }
        return IntentValueContainer(valor: .textoAtribuido(AttributedString(String(characters))))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Bool: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .booleano(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Date: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .data(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension DateComponents: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .componentesDeData(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Double: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .real(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Int: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .inteiro(Int64(self), bits: Int.bitWidth))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Int8: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .inteiro(Int64(self), bits: 8))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Int16: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .inteiro(Int64(self), bits: 16))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Int32: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .inteiro(Int64(self), bits: 32))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Int64: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .inteiro(self, bits: 64))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension CLPlacemark: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .lugar(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension String: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .texto(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension URL: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .url(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Never: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        switch self {}
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension DateInterval: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .intervaloDeDatas(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Duration: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .duracao(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension PersonNameComponents: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .nomeDePessoa(self))
    }
}

@available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
extension Measurement: IntentValueConvertible {
    @_spi(AppIntentsTypeSupport) public func makeContainer(context: IntentValueContainer.ConversionContext) -> IntentValueContainer {
        IntentValueContainer(valor: .medida(valor: value, unidade: String(unit.symbol)))
    }
}

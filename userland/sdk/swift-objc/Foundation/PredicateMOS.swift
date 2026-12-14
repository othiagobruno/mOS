// mOS — overlay Foundation: o que o #Predicate da Apple tem fora do FoundationEssentials do swift-foundation.
//
// O núcleo (Predicate, PredicateExpressions, PredicateBindings, PredicateError, Expression e os build_* que a macro
// #Predicate gera) vem do swift-foundation. O tools/build-swift-foundation-objc.sh liga com MOS_PREDICATE os blocos
// `#if FOUNDATION_FRAMEWORK` que só pedem API pública: PredicateEvaluate, StringCaseInsensitiveCompare,
// StringLocalizedCompare, StringLocalizedStandardContains e Predicate(all:)/Predicate(any:). Aqui ficam:
//
// - Predicate e Expression como Codable. A Apple arquiva o predicado com o PredicateCodableConfiguration, que depende
//   de um módulo privado de reflexão (ReflectionInternal) para remontar tipos genéricos. Sem ele, o encode e o decode
//   lançam erro, como o PredicateExpressions.KeyPath do próprio swift-foundation fora do Foundation da Apple. A
//   conformidade existe porque a Apple a declara (e o PredicateExpressions.Value<Predicate> do Predicate(all:) pede).
// - NSExpression(format:_:) e NSExpression(forKeyPath:) com KeyPath, sobre o NSExpression do libSystem.

// MARK: - Codable (lança erro: sem arquivamento de predicado)

@available(macOS 14, iOS 17, tvOS 17, watchOS 10, *)
extension Predicate: Codable {
    public func encode(to encoder: Encoder) throws {
        throw EncodingError.invalidValue(self, .init(codingPath: encoder.codingPath,
                                                     debugDescription: "Encoding Predicate is not supported"))
    }

    public init(from decoder: Decoder) throws {
        throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath,
                                                debugDescription: "Decoding Predicate is not supported"))
    }
}

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension Expression: Codable {
    public func encode(to encoder: Encoder) throws {
        throw EncodingError.invalidValue(self, .init(codingPath: encoder.codingPath,
                                                     debugDescription: "Encoding Expression is not supported"))
    }

    public init(from decoder: Decoder) throws {
        throw DecodingError.dataCorrupted(.init(codingPath: decoder.codingPath,
                                                debugDescription: "Decoding Expression is not supported"))
    }
}

// MARK: - NSExpression

extension NSExpression {
    /// os argumentos vão como objetos pelo +expressionWithFormat:argumentArray:, como no init(format:_:) do NSPredicate
    public convenience init(format expressionFormat: __shared String, _ args: CVarArg...) {
        let (f, objs) = _mosPredicateArguments(expressionFormat, args)
        self.init(format: _mosNSString(f), argumentArray: objs._bridgeToObjectiveC())
    }

    /// o caminho KVC do KeyPath (\.a.b vira "a.b"); só vale para propriedades @objc, como na Apple
    public convenience init<Root, Value>(forKeyPath keyPath: KeyPath<Root, Value>) {
        guard let path = keyPath._kvcKeyPathString else {
            fatalError("Could not extract a String from KeyPath \(keyPath)")
        }
        self.init(forKeyPath: _mosNSString(path))
    }
}

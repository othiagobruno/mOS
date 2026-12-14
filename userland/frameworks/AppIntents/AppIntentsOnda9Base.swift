// mOS — AppIntents, onda 9: o que os inicializadores de @Parameter e @Property guardam além do título e do padrão
// (a unidade, o diálogo de pedido, o provedor de opções, o identificador e a chave do Spotlight, o leitor da propriedade)
// e o construtor de resolvedores. Sem Siri nem Atalhos no mOS ninguém mostra esses metadados ao usuário, mas o app lê
// de volta o que declarou (unit, dateKind, controlStyle...) e o valor das propriedades calculadas, como no macOS.

import Foundation

// ---------------------------------------------------------------- o que cada inicializador guarda

struct _MosExtrasParametro {
    var opcoes: [String: Any] = [:]
    mutating func guardar(_ itens: [(String, Any)]) {
        for (k, v) in itens { opcoes[k] = v }
    }
    /// o primeiro rótulo presente; um valor opcional vazio conta como ausente
    func valor<T>(_ chaves: [String]) -> T? {
        for c in chaves {
            if let v = opcoes[c] { return v as? T }
        }
        return nil
    }
}

struct _MosExtrasPropriedade<Value> {
    var opcoes: [String: Any] = [:]
    var identificador: String?
    var chaveIndice: AnyKeyPath?
    var chaveCustom: Any?
    var leitor: ((Any) -> Value?)?
    var leitorAssincrono: ((Any) async throws -> Value?)?
    var gravavel = false
    mutating func guardar(_ itens: [(String, Any)]) {
        for (k, v) in itens { opcoes[k] = v }
    }
}

extension IntentParameter {
    /// o padrão do init no tipo desembrulhado do parâmetro (nil quando o app não deu padrão)
    static func _mosPadrao<T>(_ v: T) -> Value.UnwrappedType? { (v as Any) as? Value.UnwrappedType }
    /// defaultValue + unidade dos parâmetros de medida; sem unidade, a unidade base da dimensão
    static func _mosMedida<U: Dimension>(_ v: Double?, _ u: U?) -> Measurement<U>? {
        guard let v else { return nil }
        return Measurement(value: v, unit: u ?? U.baseUnit())
    }
}

extension IntentParameter where Value.ValueType == Swift.Duration {
    /// defaultValue + unidade dos parâmetros de duração; sem unidade, segundos
    static func _mosDuracao(_ v: Double?, _ u: DurationUnit?) -> Swift.Duration? {
        guard let v else { return nil }
        let s: Double
        switch u ?? .seconds {
        case .hours: s = v * 3600
        case .minutes: s = v * 60
        case .seconds: s = v
        case .milliseconds: s = v / 1e3
        case .microseconds: s = v / 1e6
        case .nanoseconds: s = v / 1e9
        case .picoseconds: s = v / 1e12
        }
        return .seconds(s)
    }
}

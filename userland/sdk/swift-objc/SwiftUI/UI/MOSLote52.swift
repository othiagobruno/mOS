// mOS — lote 52 do SwiftUI: mais nomes que os apps do corpus importam (docs/swiftui-imports-faltam.tsv).
//  - SceneStorage de qualquer tipo Codable: o valor vai codificado em JSON (Data) na mesma caixa por cena;
//  - FocusedValue de um objeto Observable pelo tipo: começa sem valor (o mOS não publica objetos focados por tipo).
public import Foundation
public import Observation
public import OpenSwiftUICore

extension SceneStorage where Value: Decodable, Value: Encodable {
    public init(wrappedValue: Value, _ key: String) {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec(
            { ($0 as? NSData).flatMap { try? JSONDecoder().decode(Value.self, from: $0 as Data) } },
            { (try? JSONEncoder().encode($0)).map { $0 as NSData } }))
    }
}

extension FocusedValue {
    public init(_ objectType: Value.Type) where Value: AnyObject, Value: Observable {
        content = .value(nil)
    }
}

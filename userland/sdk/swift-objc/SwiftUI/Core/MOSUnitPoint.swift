// O formato de duas coordenadas é o mesmo que o das propriedades codificadas por proxy.
extension UnitPoint: Codable {
    public init(from decoder: any Decoder) throws {
        self = try CodableUnitPoint(from: decoder).base
    }

    public func encode(to encoder: any Encoder) throws {
        try codingProxy.encode(to: encoder)
    }
}

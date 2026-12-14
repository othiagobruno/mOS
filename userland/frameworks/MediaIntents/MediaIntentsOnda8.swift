// mOS — MediaIntents: o pedido de busca de áudio (AudioSearch) que o sistema passa a um app de música por um intent
// de reprodução, com o critério (texto livre ou endereços). Assinaturas do MediaIntents.swiftinterface do SDK; código
// do mOS. O resto do framework (resultados, sinais de seleção, busca de vídeo, grupos de aparelhos da casa) não tem
// declaração pública no SDK.
public import Foundation

/// Uma busca de áudio pedida ao app: o que o usuário pediu para tocar.
@available(iOS 27.0, macOS 27.0, watchOS 27.0, visionOS 27.0, tvOS 27.0, *)
public struct AudioSearch: Codable, Equatable, Hashable, Sendable {
    /// o que buscar
    public var criteria: AudioSearch.Criteria

    /// Os resultados do Spotlight não são mais usados (o tipo do parâmetro é [Never]: só a lista vazia cabe nele);
    /// fica só o critério.
    @available(*, deprecated, message: "spotlightSearchResults is no longer used; pass criteria only")
    @_disfavoredOverload
    public init(criteria: AudioSearch.Criteria, spotlightSearchResults: [Never]) {
        self.init(criteria: criteria)
    }

    public init(criteria: AudioSearch.Criteria) {
        self.criteria = criteria
    }
}

@available(iOS 27.0, macOS 27.0, watchOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension AudioSearch {
    /// O critério de uma busca de áudio.
    public enum Criteria: Codable, Equatable, Hashable, Sendable {
        /// o pedido não disse o que tocar (o app escolhe, por exemplo o que tocou por último)
        case unspecified
        /// o texto que o usuário falou ou digitou
        case searchQuery(String)
        /// os endereços dos itens a tocar
        case url([URL])
    }
}

// mOS — overlay Swift do CoreSpotlight: as sequências assíncronas das consultas (CSSearchQuery.results,
// CSUserQuery.responses e .suggestions), os itens e as sugestões identificáveis, o userEngaged e o texto atribuído
// da sugestão. As consultas são as do libSystem do mOS: procuram nos itens que o próprio processo indexou no
// CSSearchableIndex (corespotlight_classes.c e corespotlight_onda12.c); a sequência começa a consulta no primeiro
// next() e termina com o completionHandler (ou lança o erro dele, como o CSSearchQueryErrorDomain do macOS).

import Foundation

public struct SearchableItem: @unchecked Sendable {
  public let item: CSSearchableItem
  init(item: CSSearchableItem) { self.item = item }
}

extension CSSuggestion {
  /// O texto da sugestão (o mOS gera sugestões sem atributos de formatação)
  public var localizedAttributedSuggestion: AttributedString {
    AttributedString(_csTexto(__localizedAttributedSuggestion.string))
  }
}

func _csTexto(_ s: NSString) -> String { String._unconditionallyBridgeFromObjectiveC(s) }

/// ordem dos itens: a do compareByRank (o mais usado primeiro), depois o identificador
func _csAntes(_ a: CSSearchableItem, _ b: CSSearchableItem) -> Bool {
  let r = a.compare(byRank: b)
  if r != .orderedSame { return r == .orderedAscending }
  return _csTexto(a.uniqueIdentifier) < _csTexto(b.uniqueIdentifier)
}

func _csAntes(_ a: CSSuggestion, _ b: CSSuggestion) -> Bool {
  let r = a.compare(byRank: b)
  if r != .orderedSame { return r == .orderedAscending }
  return a.compare(b) == .orderedAscending
}

/// a fila entre os blocos da consulta (chamados na fila da consulta) e o next() assíncrono
final class _CSFila<T>: @unchecked Sendable {
  private var fluxo: AsyncThrowingStream<T, any Error>.Iterator?
  private let partida: (AsyncThrowingStream<T, any Error>.Continuation) -> Void
  init(_ partida: @escaping (AsyncThrowingStream<T, any Error>.Continuation) -> Void) { self.partida = partida }
  func proximo() async throws -> T? {
    if fluxo == nil {
      let s = AsyncThrowingStream<T, any Error>(bufferingPolicy: .unbounded) { partida($0) }
      fluxo = s.makeAsyncIterator()
    }
    return try await fluxo!.next()
  }
}

extension CSSearchQuery {
  public struct Results: AsyncSequence, @unchecked Sendable {
    public struct Item: Identifiable, Hashable, Equatable, Comparable, @unchecked Sendable {
      public var id: String { _csTexto(item.uniqueIdentifier) }
      public var item: CSSearchableItem
      public static func < (lhs: CSSearchQuery.Results.Item, rhs: CSSearchQuery.Results.Item) -> Bool { _csAntes(lhs.item, rhs.item) }
      public static func > (lhs: CSSearchQuery.Results.Item, rhs: CSSearchQuery.Results.Item) -> Bool { _csAntes(rhs.item, lhs.item) }
      public static func == (lhs: CSSearchQuery.Results.Item, rhs: CSSearchQuery.Results.Item) -> Bool { lhs.id == rhs.id }
      public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }
    public typealias AsyncIterator = CSSearchQuery.Results.Iterator
    public typealias Element = CSSearchQuery.Results.Item
    public struct Iterator: AsyncIteratorProtocol {
      let fila: _CSFila<CSSearchQuery.Results.Item>
      public mutating func next() async throws -> CSSearchQuery.Results.Item? { try await fila.proximo() }
      public typealias Element = CSSearchQuery.Results.Item
    }
    let consulta: CSSearchQuery
    public func makeAsyncIterator() -> CSSearchQuery.Results.Iterator {
      let q = consulta
      return Iterator(fila: _CSFila { c in
        q.foundItemsHandler = { itens in for i in itens { c.yield(Item(item: i as! CSSearchableItem)) } }
        q.completionHandler = { erro in
          if let erro { c.finish(throwing: erro) } else { c.finish() }
        }
        q.start()
      })
    }
  }

  public var results: CSSearchQuery.Results { Results(consulta: self) }
}

extension CSUserQuery {
  public struct Item: Identifiable, Hashable, Equatable, Comparable, @unchecked Sendable {
    public var id: String { _csTexto(item.uniqueIdentifier) }
    public var item: CSSearchableItem
    public static func < (lhs: CSUserQuery.Item, rhs: CSUserQuery.Item) -> Bool { _csAntes(lhs.item, rhs.item) }
    public static func > (lhs: CSUserQuery.Item, rhs: CSUserQuery.Item) -> Bool { _csAntes(rhs.item, lhs.item) }
    public static func == (lhs: CSUserQuery.Item, rhs: CSUserQuery.Item) -> Bool { lhs.id == rhs.id }
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
  }

  public struct Suggestion: Identifiable, Hashable, Comparable, @unchecked Sendable {
    /// o texto da sugestão
    public var id: String { _csTexto(suggestion.__localizedAttributedSuggestion.string) }
    public var suggestion: CSSuggestion
    public static func < (lhs: CSUserQuery.Suggestion, rhs: CSUserQuery.Suggestion) -> Bool { _csAntes(lhs.suggestion, rhs.suggestion) }
    public static func > (lhs: CSUserQuery.Suggestion, rhs: CSUserQuery.Suggestion) -> Bool { _csAntes(rhs.suggestion, lhs.suggestion) }
    public static func == (lhs: CSUserQuery.Suggestion, rhs: CSUserQuery.Suggestion) -> Bool { lhs.id == rhs.id }
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
  }

  public struct Responses: AsyncSequence, @unchecked Sendable {
    public enum Response: Identifiable, Hashable, Equatable, @unchecked Sendable {
      case item(CSUserQuery.Item)
      case suggestion(CSUserQuery.Suggestion)
      public var id: String {
        switch self {
        case .item(let i): return i.id
        case .suggestion(let s): return s.id
        }
      }
      public static func == (a: CSUserQuery.Responses.Response, b: CSUserQuery.Responses.Response) -> Bool {
        switch (a, b) {
        case (.item(let x), .item(let y)): return x == y
        case (.suggestion(let x), .suggestion(let y)): return x == y
        default: return false
        }
      }
      public func hash(into hasher: inout Hasher) {
        switch self {
        case .item(let i): hasher.combine(0); hasher.combine(i)
        case .suggestion(let s): hasher.combine(1); hasher.combine(s)
        }
      }
    }
    public typealias AsyncIterator = CSUserQuery.Responses.Iterator
    public typealias Element = CSUserQuery.Responses.Response
    public struct Iterator: AsyncIteratorProtocol {
      let fila: _CSFila<CSUserQuery.Responses.Element>
      public mutating func next() async throws -> CSUserQuery.Responses.Element? { try await fila.proximo() }
      public typealias Element = CSUserQuery.Responses.Element
    }
    let consulta: CSUserQuery
    public func makeAsyncIterator() -> CSUserQuery.Responses.Iterator {
      let q = consulta
      return Iterator(fila: _CSFila { c in
        q.foundItemsHandler = { itens in for i in itens { c.yield(.item(Item(item: i as! CSSearchableItem))) } }
        q.foundSuggestionsHandler = { sugestoes in for s in sugestoes { c.yield(.suggestion(Suggestion(suggestion: s as! CSSuggestion))) } }
        q.completionHandler = { erro in
          if let erro { c.finish(throwing: erro) } else { c.finish() }
        }
        q.start()
      })
    }
  }

  public struct Suggestions: AsyncSequence, @unchecked Sendable {
    public typealias AsyncIterator = CSUserQuery.Suggestions.Iterator
    public typealias Element = CSUserQuery.Suggestion
    public struct Iterator: AsyncIteratorProtocol {
      let fila: _CSFila<CSUserQuery.Suggestions.Element>
      public mutating func next() async throws -> CSUserQuery.Suggestions.Element? { try await fila.proximo() }
      public typealias Element = CSUserQuery.Suggestions.Element
    }
    let consulta: CSUserQuery
    public func makeAsyncIterator() -> CSUserQuery.Suggestions.Iterator {
      let q = consulta
      return Iterator(fila: _CSFila { c in
        q.foundSuggestionsHandler = { sugestoes in for s in sugestoes { c.yield(Suggestion(suggestion: s as! CSSuggestion)) } }
        q.completionHandler = { erro in
          if let erro { c.finish(throwing: erro) } else { c.finish() }
        }
        q.start()
      })
    }
  }

  public var responses: CSUserQuery.Responses { Responses(consulta: self) }
  public var suggestions: CSUserQuery.Suggestions { Suggestions(consulta: self) }

  public func userEngaged(_ item: CSUserQuery.Item, visibleItems: [CSUserQuery.Item], interaction: CSUserQuery.UserInteractionKind) {
    __userEngaged(with: item.item, visibleItems: visibleItems.map { $0.item }._bridgeToObjectiveC(), userInteractionType: interaction)
  }

  public func userEngaged(_ suggestion: CSUserQuery.Suggestion, visibleSuggestions: [CSUserQuery.Suggestion],
                          interaction: CSUserQuery.UserInteractionKind) {
    __userEngaged(with: suggestion.suggestion, visibleSuggestions: visibleSuggestions.map { $0.suggestion }._bridgeToObjectiveC(),
                  userInteractionType: interaction)
  }
}

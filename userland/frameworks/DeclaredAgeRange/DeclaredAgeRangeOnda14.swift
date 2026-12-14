// mOS — DeclaredAgeRange.framework (onda 14): o AgeRangeService (faixa etária declarada da conta, controles parentais
// ativos, recursos exigidos pela regulação local), a ação de ambiente requestAgeRange e a de aviso de atualização
// relevante, com as declarações do DeclaredAgeRange.swiftinterface do SDK.
//
// No macOS a faixa etária vem da Conta Apple (declarada pelo usuário ou pelo responsável no Compartilhamento Familiar)
// e o pedido mostra uma folha do sistema. O mOS não tem Conta Apple: faz o que o macOS faz sem conta. O pedido valida
// os limites de idade (um pedido inválido lança .invalidRequest, como no macOS) e, sem conta, lança .notAvailable;
// a conta não é elegível aos recursos de idade e nenhum recurso regulatório é exigido.
// SignificantUpdateAction é só de iOS no SDK; aqui fica sem o @available(macOS, unavailable).
public import Foundation
public import AppKit
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"

public struct AgeRangeService {
    public static let shared: AgeRangeService = AgeRangeService()

    internal init() {}

    public enum Error: LocalizedError {
        case notAvailable
        case invalidRequest
        case invalidAccount
        case declinedOnboarding
        case network
    }

    public enum AgeRangeDeclaration: Sendable {
        case selfDeclared
        case guardianDeclared
        @available(*, deprecated, renamed: "confirmed")
        case checkedByOtherMethod
        @available(*, deprecated, renamed: "confirmed")
        case guardianCheckedByOtherMethod
        @available(*, deprecated, renamed: "confirmed")
        case governmentIDChecked
        @available(*, deprecated, renamed: "confirmed")
        case guardianGovernmentIDChecked
        @available(*, deprecated, renamed: "confirmed")
        case paymentChecked
        @available(*, deprecated, renamed: "confirmed")
        case guardianPaymentChecked
        case confirmed
    }

    public struct ParentalControls: OptionSet, Sendable {
        public let rawValue: Int

        public static let communicationLimits = ParentalControls(rawValue: 1 << 0)
        @available(macOS, deprecated: 26.4, message: "Use requiredRegulatoryFeatures to check for significantAppChangeRequiresParentalConsent instead")
        public static let significantAppChangeApprovalRequired = ParentalControls(rawValue: 1 << 1)

        public init(rawValue: Int) { self.rawValue = rawValue }

        /// os nomes dos controles ativos, separados por vírgula ("" sem nenhum)
        public var description: String {
            var nomes: [String] = []
            if contains(.communicationLimits) { nomes.append("communicationLimits") }
            if rawValue & (1 << 1) != 0 { nomes.append("significantAppChangeApprovalRequired") }
            return nomes.joined(separator: ", ")
        }

        public typealias ArrayLiteralElement = ParentalControls
        public typealias Element = ParentalControls
        public typealias RawValue = Int
    }

    public struct AgeRange: Sendable {
        public var lowerBound: Int?
        public var upperBound: Int?
        public var ageRangeDeclaration: AgeRangeDeclaration?
        public var activeParentalControls: ParentalControls

        internal init(lowerBound: Int?, upperBound: Int?, ageRangeDeclaration: AgeRangeDeclaration?,
                      activeParentalControls: ParentalControls) {
            self.lowerBound = lowerBound
            self.upperBound = upperBound
            self.ageRangeDeclaration = ageRangeDeclaration
            self.activeParentalControls = activeParentalControls
        }
    }

    public enum Response {
        case declinedSharing
        case sharing(range: AgeRange)
    }

    public enum RegulatoryFeature: Hashable, Sendable {
        case significantAppChangeRequiresAdultNotification
        case significantAppChangeRequiresParentalConsent
        case declaredAgeRangeRequired
    }

    /// Pede a faixa etária da conta com até três limites de idade. A folha do sistema abriria sobre `window`.
    public func requestAgeRange(ageGates threshold1: Int, _ threshold2: Int? = nil, _ threshold3: Int? = nil,
                                in window: NSWindow) async throws -> Response {
        try await _pedir([threshold1, threshold2, threshold3].compactMap { $0 })
    }

    /// Sem Conta Apple a conta não é elegível aos recursos de idade.
    public var isEligibleForAgeFeatures: Bool {
        get async throws { _DARConta.atual != nil }
    }

    /// Os recursos que a regulação da região da conta exige; sem conta, nenhum.
    public var requiredRegulatoryFeatures: Set<RegulatoryFeature> {
        get async throws { _DARConta.atual?.recursos ?? [] }
    }

    /// os limites precisam ser idades positivas, em ordem crescente e com pelo menos dois anos entre eles (as
    /// faixas resultantes têm de ter dois anos ou mais); depois, sem conta, o serviço não está disponível
    internal func _pedir(_ limites: [Int]) async throws -> Response {
        guard !limites.isEmpty, limites.allSatisfy({ $0 > 0 }) else { throw Error.invalidRequest }
        for (a, b) in zip(limites, limites.dropFirst()) where b - a < 2 { throw Error.invalidRequest }
        guard let conta = _DARConta.atual else { throw Error.notAvailable }
        return conta.resposta(limites)
    }
}

/// A Conta Apple com a idade declarada. O mOS não tem Conta Apple: `atual` é sempre nil, e todos os caminhos acima
/// tomam o ramo "sem conta" do macOS.
internal struct _DARConta {
    var idade: Int
    var declaracao: AgeRangeService.AgeRangeDeclaration
    var controles: AgeRangeService.ParentalControls
    var recursos: Set<AgeRangeService.RegulatoryFeature>

    static var atual: _DARConta? { nil }

    /// a faixa entre os limites pedidos que contém a idade
    func resposta(_ limites: [Int]) -> AgeRangeService.Response {
        var baixo: Int? = nil
        var alto: Int? = nil
        for l in limites {
            if idade >= l { baixo = l } else { alto = l - 1; break }
        }
        return .sharing(range: .init(lowerBound: baixo, upperBound: alto, ageRangeDeclaration: declaracao,
                                     activeParentalControls: controles))
    }
}

/// A ação de ambiente requestAgeRange: pede a faixa etária sobre a janela da cena.
public struct DeclaredAgeRangeAction {
    internal init() {}

    public func callAsFunction(ageGates threshold1: Int, _ threshold2: Int? = nil, _ threshold3: Int? = nil) async throws -> AgeRangeService.Response {
        try await AgeRangeService.shared._pedir([threshold1, threshold2, threshold3].compactMap { $0 })
    }
}

extension EnvironmentValues {
    public var requestAgeRange: DeclaredAgeRangeAction {
        get { DeclaredAgeRangeAction() }
    }
}

/// A ação de ambiente que avisa o responsável de uma atualização relevante do app (iOS). Sem Conta Apple não há a
/// quem avisar: lança .notAvailable; uma descrição vazia é um pedido inválido.
public struct SignificantUpdateAction {
    internal init() {}

    public func callAsFunction(updateDescription: String) async throws {
        guard !updateDescription.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else {
            throw AgeRangeService.Error.invalidRequest
        }
        guard _DARConta.atual != nil else { throw AgeRangeService.Error.notAvailable }
    }
}

extension EnvironmentValues {
    public var showSignificantUpdateAcknowledgment: SignificantUpdateAction {
        get { SignificantUpdateAction() }
    }
}

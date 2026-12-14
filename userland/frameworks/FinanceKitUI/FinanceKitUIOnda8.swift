// mOS — FinanceKitUI.framework: o TransactionPicker, o AddOrderToWalletButton e o pedido de autorização das
// extensões de conexão financeira.
//
// As views são desenhadas com o SwiftUI do mOS e falam com o FinanceStore do overlay do FinanceKit
// (userland/sdk/swift-objc/FinanceKit). Num Mac os dados do Wallet e os pedidos não existem: a consulta de
// transações lança FinanceError.dataRestricted e o seletor mostra o aviso de dados restritos (com Cancelar, como a
// DataRestrictedTransactionPickerView da Apple); o botão de pedido chama FinanceStore.saveOrder(signedArchive:) e
// entrega o erro dele ao onCompletion. Nada aqui inventa transação ou pedido.
// Fora daqui: FinancialConnectionUIExtension, FinancialConnectionUIExtensionScene e
// FinancialConnectionUIExtensionAuthorizationScene (o ExtensionKit do mOS é compilado contra uma interface própria
// do SwiftUI, que não se importa junto com o OpenSwiftUI).
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import FinanceKit

// MARK: - TransactionPicker

@available(iOS 18, *)
@MainActor @preconcurrency
public struct TransactionPicker<Label>: View where Label: View {
    internal let _selecao: Binding<[FinanceKit.Transaction]>
    internal let _rotulo: Label
    @State internal var _aberto = false

    @MainActor @preconcurrency
    public init(selection: Binding<[FinanceKit.Transaction]>, @ViewBuilder label: () -> Label) {
        _selecao = selection
        _rotulo = label()
    }

    @MainActor @preconcurrency
    public var body: some View {
        Button(action: { _aberto = true }) { _rotulo }
            .sheet(isPresented: $_aberto) {
                _MOSSeletorDeTransacoes(selecao: _selecao, aberto: $_aberto)
            }
    }
}

extension TransactionPicker: Sendable {}

@available(iOS 18, *)
extension View {
    @MainActor @preconcurrency
    public func transactionPicker(isPresented: Binding<Bool>, selection: Binding<[FinanceKit.Transaction]>) -> some View {
        sheet(isPresented: isPresented) {
            _MOSSeletorDeTransacoes(selecao: selection, aberto: isPresented)
        }
    }
}

/// a folha do seletor: carrega as transações do FinanceStore; sem acesso mostra o aviso de dados restritos
internal struct _MOSSeletorDeTransacoes: View {
    let selecao: Binding<[FinanceKit.Transaction]>
    let aberto: Binding<Bool>
    @State var transacoes: [FinanceKit.Transaction]? = nil
    @State var restrito = false
    @State var marcadas: Set<UUID> = []

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Escolher transações").font(.headline)
            if restrito {
                Text("Os dados financeiros não estão disponíveis neste dispositivo.")
                    .foregroundStyle(.secondary)
            } else if let lista = transacoes {
                if lista.isEmpty {
                    Text("Nenhuma transação.").foregroundStyle(.secondary)
                } else {
                    ScrollView {
                        VStack(alignment: .leading, spacing: 6) {
                            ForEach(lista) { t in
                                _MOSLinhaDeTransacao(transacao: t, marcada: marcadas.contains(t.id)) {
                                    if marcadas.contains(t.id) { marcadas.remove(t.id) } else { marcadas.insert(t.id) }
                                }
                            }
                        }
                    }
                }
            } else {
                ProgressView()
            }
            HStack {
                Spacer()
                Button("Cancelar") { aberto.wrappedValue = false }
                if !restrito {
                    Button("Confirmar") {
                        selecao.wrappedValue = (transacoes ?? []).filter { marcadas.contains($0.id) }
                        aberto.wrappedValue = false
                    }
                    .disabled(marcadas.isEmpty)
                }
            }
        }
        .padding(16)
        .frame(minWidth: 320, minHeight: 200)
        .task {
            do {
                let lista = try await FinanceStore.shared.transactions(query: TransactionQuery())
                transacoes = lista
                marcadas = Set(selecao.wrappedValue.map(\.id))
            } catch {
                restrito = true
            }
        }
    }
}

internal struct _MOSLinhaDeTransacao: View {
    let transacao: FinanceKit.Transaction
    let marcada: Bool
    let alterna: () -> Void

    var body: some View {
        Button(action: alterna) {
            HStack {
                Image(systemName: marcada ? "checkmark.circle.fill" : "circle")
                VStack(alignment: .leading) {
                    Text(transacao.merchantName ?? transacao.transactionDescription)
                    Text(transacao.transactionDate, style: .date).font(.caption).foregroundStyle(.secondary)
                }
                Spacer()
                Text("\(transacao.transactionAmount.amount.description) \(transacao.transactionAmount.currencyCode)")
            }
        }
    }
}

// MARK: - AddOrderToWalletButton

@available(iOS 17, *)
public struct AddOrderToWalletButtonStyle: Sendable {
    internal let _contorno: Bool
    public static let black = AddOrderToWalletButtonStyle(_contorno: false)
    public static let blackOutline = AddOrderToWalletButtonStyle(_contorno: true)
}

internal struct _MOSChaveDoEstiloDePedido: EnvironmentKey {
    static let defaultValue: AddOrderToWalletButtonStyle = .black
}

extension EnvironmentValues {
    internal var _mosEstiloDePedido: AddOrderToWalletButtonStyle {
        get { self[_MOSChaveDoEstiloDePedido.self] }
        set { self[_MOSChaveDoEstiloDePedido.self] = newValue }
    }
}

@available(iOS 17.0, *)
extension View {
    @MainActor @preconcurrency
    public func addOrderToWalletButtonStyle(_ style: AddOrderToWalletButtonStyle) -> some View {
        environment(\._mosEstiloDePedido, style)
    }
}

@available(iOS 17, *)
@MainActor @preconcurrency
public struct AddOrderToWalletButton: View {
    internal let _arquivo: Data
    internal let _aoTerminar: (Result<FinanceStore.SaveOrderResult, any Error>) -> Void
    @Environment(\._mosEstiloDePedido) internal var _estilo: AddOrderToWalletButtonStyle
    @State internal var _salvando = false

    @MainActor @preconcurrency
    public init(signedArchive: Data,
                onCompletion: @escaping (Result<FinanceStore.SaveOrderResult, any Error>) -> Void) {
        _arquivo = signedArchive
        _aoTerminar = onCompletion
    }

    @MainActor @preconcurrency
    public var body: some View {
        Button(action: _salva) {
            HStack(spacing: 6) {
                Image(systemName: "wallet.pass")
                Text("Adicionar à Carteira")
            }
            .font(.system(size: 15, weight: .semibold))
            .foregroundStyle(_estilo._contorno ? Color.black : Color.white)
            .padding(.horizontal, 16)
            .padding(.vertical, 10)
            .background(
                RoundedRectangle(cornerRadius: 8)
                    .fill(_estilo._contorno ? Color.white : Color.black)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 8)
                    .stroke(Color.black, lineWidth: _estilo._contorno ? 1 : 0)
            )
        }
        .buttonStyle(.plain)
        .disabled(_salvando)
    }

    internal func _salva() {
        _salvando = true
        let arquivo = _arquivo
        let fim = _aoTerminar
        Task { @MainActor in
            do {
                let r = try await FinanceStore.shared.saveOrder(signedArchive: arquivo)
                fim(.success(r))
            } catch {
                fim(.failure(error))
            }
            _salvando = false
        }
    }
}

extension AddOrderToWalletButton: Sendable {}

// MARK: - autorização das extensões de conexão financeira

@available(iOS 17, *)
public typealias FinancialConnectionExtensionAuthorizationParams = [String: String]

@available(iOS 17, *)
public protocol FinancialConnectionUIExtensionProviding {
    func authorize(_ request: FinancialConnectionExtensionAuthorizationRequest)
}

@available(iOS 17, *)
public struct FinancialConnectionExtensionAuthorizationResult: Codable, Sendable {
    public let params: FinancialConnectionExtensionAuthorizationParams

    public init(params: FinancialConnectionExtensionAuthorizationParams) { self.params = params }

    enum CodingKeys: String, CodingKey { case params }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(params, forKey: .params)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        params = try c.decode(FinancialConnectionExtensionAuthorizationParams.self, forKey: .params)
    }
}

/// o pedido que o sistema entrega à extensão: ela completa com o resultado ou com um erro, uma vez só
@available(iOS 17, *)
public struct FinancialConnectionExtensionAuthorizationRequest {
    public var params: FinancialConnectionExtensionAuthorizationParams
    public typealias CompletionHandlerResult = Result<FinancialConnectionExtensionAuthorizationResult, any Error>
    public typealias CompletionHandler = @Sendable (CompletionHandlerResult) -> Void

    internal let _fim: _MOSUmaVez

    internal init(params: FinancialConnectionExtensionAuthorizationParams, completionHandler: @escaping CompletionHandler) {
        self.params = params
        _fim = _MOSUmaVez(completionHandler)
    }

    public func complete(authorizationResult: FinancialConnectionExtensionAuthorizationResult) {
        _fim.chama(.success(authorizationResult))
    }

    public func complete(error: any Error) {
        _fim.chama(.failure(error))
    }
}

/// guarda o tratador do pedido e só o chama na primeira vez (as outras são ignoradas, como no sistema)
internal final class _MOSUmaVez: @unchecked Sendable {
    private var tratador: FinancialConnectionExtensionAuthorizationRequest.CompletionHandler?
    init(_ t: @escaping FinancialConnectionExtensionAuthorizationRequest.CompletionHandler) { tratador = t }
    func chama(_ r: FinancialConnectionExtensionAuthorizationRequest.CompletionHandlerResult) {
        let t = tratador
        tratador = nil
        t?(r)
    }
}

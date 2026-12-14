// mOS — _StoreKit_SwiftUI (o overlay cruzado StoreKit + SwiftUI): estados das tarefas, as tarefas de produto, de
// direito e de assinatura, as folhas da App Store e as ações do ambiente (purchase, requestReview,
// displayStoreKitMessage).
//
// Tudo fala com o StoreKit 2 do mOS (userland/frameworks/StoreKit), que não tem loja por baixo: Product.products(for:)
// e as compras lançam StoreKitError.networkError, os direitos atuais são nil e o status de assinatura lança o mesmo
// erro. Por isso as tarefas entregam .loading e depois .failure (ou .success(nil) para o direito), e as folhas que
// dependem da conta da App Store (gerenciar assinaturas, reembolso, resgate de código) mostram que a loja não
// respondeu ou terminam com o erro, como num Mac sem conexão com a App Store.
// Fora daqui (os tipos não existem no StoreKit do mOS): subscriptionPromotionalOffer(offer:signature:),
// preferredSubscriptionPricingTerms(_:), appStoreMerchandising(isPresented:kind:onDismiss:),
// offerCodeRedemption(options:isPresented:onCompletion:) e a compra de AdvancedCommerceProduct.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
@_exported public import StoreKit

/// o erro da loja ausente, o mesmo que o StoreKit do mOS lança (-1009, sem conexão)
internal var _mosSemLoja: StoreKitError { .networkError(URLError(.notConnectedToInternet)) }

// MARK: - estados

public enum EntitlementTaskState<Value> {
    case loading
    case failure(any Error)
    case success(Value)
}

extension EntitlementTaskState: Sendable where Value: Sendable {}

extension EntitlementTaskState {
    public var value: Value? {
        if case .success(let v) = self { return v }
        return nil
    }
}

extension EntitlementTaskState where Value == VerificationResult<StoreKit.Transaction>? {
    public var transaction: VerificationResult<StoreKit.Transaction>? {
        if case .success(let v) = self { return v }
        return nil
    }
}

extension EntitlementTaskState {
    public func map<NewValue>(_ transform: (Value) throws -> NewValue) rethrows -> EntitlementTaskState<NewValue> {
        switch self {
        case .loading: return .loading
        case .failure(let e): return .failure(e)
        case .success(let v): return .success(try transform(v))
        }
    }

    public func map<NewValue>(_ transform: (Value) async throws -> NewValue) async rethrows -> EntitlementTaskState<NewValue> {
        switch self {
        case .loading: return .loading
        case .failure(let e): return .failure(e)
        case .success(let v): return .success(try await transform(v))
        }
    }

    public func flatMap<NewValue>(_ transform: (Value) throws -> EntitlementTaskState<NewValue>) rethrows -> EntitlementTaskState<NewValue> {
        switch self {
        case .loading: return .loading
        case .failure(let e): return .failure(e)
        case .success(let v): return try transform(v)
        }
    }

    public func flatMap<NewValue>(_ transform: (Value) async throws -> EntitlementTaskState<NewValue>) async rethrows -> EntitlementTaskState<NewValue> {
        switch self {
        case .loading: return .loading
        case .failure(let e): return .failure(e)
        case .success(let v): return try await transform(v)
        }
    }
}

extension Product {
    public enum TaskState: Sendable {
        case loading
        case unavailable
        case failure(any Error)
        case success(Product)
    }

    public enum CollectionTaskState: Sendable {
        case loading
        case failure(any Error)
        case success([Product], unavailable: [Product.ID])
    }
}

extension Product.TaskState {
    public var product: Product? {
        if case .success(let p) = self { return p }
        return nil
    }
}

extension Product.CollectionTaskState {
    public var products: [Product]? {
        if case .success(let p, _) = self { return p }
        return nil
    }
}

extension Product {
    public struct SubscriptionRelationship: OptionSet, Hashable {
        public var rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static let current = SubscriptionRelationship(rawValue: 1 << 0)
        public static let downgrade = SubscriptionRelationship(rawValue: 1 << 1)
        public static let crossgrade = SubscriptionRelationship(rawValue: 1 << 2)
        public static let upgrade = SubscriptionRelationship(rawValue: 1 << 3)
        public static let all: SubscriptionRelationship = [.current, .downgrade, .crossgrade, .upgrade]
        public typealias ArrayLiteralElement = Product.SubscriptionRelationship
        public typealias Element = Product.SubscriptionRelationship
        public typealias RawValue = Int
    }
}

// MARK: - carga dos produtos

internal enum _MOSCarga {
    /// carrega os produtos pedidos e separa os ids que a loja não devolveu
    static func produtos<C: Collection>(_ ids: C) async -> Product.CollectionTaskState where C.Element == Product.ID {
        do {
            let lista = try await Product.products(for: ids)
            let achados = Set(lista.map(\.id))
            return .success(lista, unavailable: ids.filter { !achados.contains($0) })
        } catch {
            return .failure(error)
        }
    }

    static func produto(_ id: Product.ID) async -> Product.TaskState {
        switch await produtos([id]) {
        case .loading: return .loading
        case .failure(let e): return .failure(e)
        case .success(let lista, _): return lista.first.map { .success($0) } ?? .unavailable
        }
    }
}

// MARK: - tarefas

extension View {
    nonisolated public func storeProductTask(for id: Product.ID, priority: TaskPriority = .medium,
                                             action: @escaping (Product.TaskState) async -> ()) -> some View {
        task(id: id, priority: priority) {
            await action(.loading)
            await action(await _MOSCarga.produto(id))
        }
    }

    nonisolated public func storeProductsTask(for ids: some Collection<Product.ID> & Sendable & Equatable,
                                              priority: TaskPriority = .medium,
                                              action: @escaping (Product.CollectionTaskState) async -> ()) -> some View {
        let lista = Array(ids)
        return task(id: lista, priority: priority) {
            await action(.loading)
            await action(await _MOSCarga.produtos(lista))
        }
    }

    /// o direito atual do produto, e de novo a cada transação nova
    nonisolated public func currentEntitlementTask(for productID: String, priority: TaskPriority = .medium,
                                                   action: @escaping (EntitlementTaskState<VerificationResult<StoreKit.Transaction>?>) async -> ()) -> some View {
        task(id: productID, priority: priority) {
            await action(.loading)
            await action(.success(await StoreKit.Transaction.currentEntitlement(for: productID)))
            for await atualizacao in StoreKit.Transaction.updates {
                if case .verified(let t) = atualizacao, t.productID != productID { continue }
                await action(.success(await StoreKit.Transaction.currentEntitlement(for: productID)))
            }
        }
    }

    nonisolated public func subscriptionStatusTask(for groupID: String, priority: TaskPriority = .medium,
                                                   action: @escaping (EntitlementTaskState<[Product.SubscriptionInfo.Status]>) async -> ()) -> some View {
        task(id: groupID, priority: priority) {
            await action(.loading)
            do {
                await action(.success(try await Product.SubscriptionInfo.status(for: groupID)))
            } catch {
                await action(.failure(error))
            }
        }
    }
}

// MARK: - folhas da App Store

/// o aviso de que a App Store não respondeu, com OK para fechar
internal struct _MOSAvisoDaLoja: View {
    let titulo: String
    let fecha: () -> Void

    var body: some View {
        VStack(spacing: 12) {
            Image(systemName: "bag")
                .font(.system(size: 32))
            Text(titulo).font(.headline)
            Text("Não foi possível conectar à App Store.")
                .foregroundStyle(.secondary)
                .multilineTextAlignment(.center)
            Button("OK", action: fecha)
                .keyboardShortcut(.defaultAction)
        }
        .padding(24)
        .frame(minWidth: 320)
    }
}

/// termina uma apresentação logo que ela é pedida, chamando o tratador (a folha do sistema não tem como abrir)
internal struct _MOSApresentacaoRecusada: ViewModifier {
    let apresentada: Binding<Bool>
    let termina: @MainActor () -> Void

    func body(content: Content) -> some View {
        content.onChange(of: apresentada.wrappedValue) { _, agora in
            guard agora else { return }
            apresentada.wrappedValue = false
            MainActor.assumeIsolated { termina() }
        }
    }
}

extension View {
    nonisolated public func manageSubscriptionsSheet(isPresented: Binding<Bool>) -> some View {
        sheet(isPresented: isPresented) {
            _MOSAvisoDaLoja(titulo: "Assinaturas") { isPresented.wrappedValue = false }
        }
    }

    nonisolated public func manageSubscriptionsSheet(isPresented: Binding<Bool>, subscriptionGroupID: String) -> some View {
        sheet(isPresented: isPresented) {
            _MOSAvisoDaLoja(titulo: "Assinaturas") { isPresented.wrappedValue = false }
        }
    }

    /// o pedido de reembolso vai à App Store; sem ela termina com RefundRequestError.failed
    @preconcurrency
    nonisolated public func refundRequestSheet(for transactionID: StoreKit.Transaction.ID, isPresented: Binding<Bool>,
                                               onDismiss: (@MainActor (Result<StoreKit.Transaction.RefundRequestStatus, StoreKit.Transaction.RefundRequestError>) -> ())? = nil) -> some View {
        modifier(_MOSApresentacaoRecusada(apresentada: isPresented) {
            onDismiss?(.failure(.failed))
        })
    }

    /// o resgate de código de oferta é uma folha da App Store; sem ela termina com o erro de rede
    nonisolated public func offerCodeRedemption(isPresented: Binding<Bool>,
                                                onCompletion: @escaping @MainActor (Result<Void, any Error>) -> Void = { _ in }) -> some View {
        modifier(_MOSApresentacaoRecusada(apresentada: isPresented) {
            onCompletion(.failure(_mosSemLoja))
        })
    }
}

// MARK: - compras

internal struct _MOSTratadoresDeCompra {
    var inicio: ((Product) async -> ())?
    var opcoes: ((Product) async -> Set<Product.PurchaseOption>)?
    var fim: ((Product, Result<Product.PurchaseResult, any Error>) async -> ())?
}

internal struct _MOSChaveDosTratadoresDeCompra: EnvironmentKey {
    static let defaultValue = _MOSTratadoresDeCompra()
}

extension EnvironmentValues {
    internal var _mosCompra: _MOSTratadoresDeCompra {
        get { self[_MOSChaveDosTratadoresDeCompra.self] }
        set { self[_MOSChaveDosTratadoresDeCompra.self] = newValue }
    }
}

extension View {
    nonisolated public func onInAppPurchaseStart(perform action: ((Product) async -> ())?) -> some View {
        transformEnvironment(\._mosCompra) { $0.inicio = action }
    }

    nonisolated public func inAppPurchaseOptions(_ options: ((Product) async -> Set<Product.PurchaseOption>)?) -> some View {
        transformEnvironment(\._mosCompra) { $0.opcoes = options }
    }

    nonisolated public func onInAppPurchaseCompletion(perform action: ((Product, Result<Product.PurchaseResult, any Error>) async -> ())?) -> some View {
        transformEnvironment(\._mosCompra) { $0.fim = action }
    }
}

@MainActor @preconcurrency
public struct PurchaseAction {
    internal let _tratadores: _MOSTratadoresDeCompra

    /// a compra pelo StoreKit com os tratadores do ambiente: início, opções extras e o resultado
    @MainActor @preconcurrency
    public func callAsFunction(_ product: Product, options: Set<Product.PurchaseOption> = []) async throws -> Product.PurchaseResult {
        await _tratadores.inicio?(product)
        var todas = options
        if let extra = _tratadores.opcoes { todas.formUnion(await extra(product)) }
        do {
            let r = try await product.purchase(options: todas)
            await _tratadores.fim?(product, .success(r))
            return r
        } catch {
            await _tratadores.fim?(product, .failure(error))
            throw error
        }
    }
}

extension PurchaseAction: Sendable {}

extension EnvironmentValues {
    @MainActor @preconcurrency
    public var purchase: PurchaseAction { PurchaseAction(_tratadores: _mosCompra) }
}

// MARK: - avaliação e mensagens

@MainActor
public struct RequestReviewAction {
    nonisolated internal init() {}

    /// o pedido vai ao SKStoreReviewController do StoreKit; o sistema decide se mostra (no mOS não há App Store
    /// a quem enviar a avaliação, e nada aparece)
    @MainActor
    public func callAsFunction() {
        SKStoreReviewController.requestReview()
    }
}

extension RequestReviewAction: Sendable {}

extension EnvironmentValues {
    public var requestReview: RequestReviewAction { RequestReviewAction() }
}

@MainActor
public struct DisplayMessageAction {
    nonisolated internal init() {}

    /// as mensagens são da App Store, que mostra a folha; sem ela não há como mostrar: o erro de rede da loja
    @MainActor
    public func callAsFunction(_ message: Message) throws {
        throw _mosSemLoja
    }
}

extension DisplayMessageAction: Sendable {}

extension EnvironmentValues {
    public var displayStoreKitMessage: DisplayMessageAction { DisplayMessageAction() }
}

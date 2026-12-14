// mOS — overlay Swift do BackgroundAssets (onda 14), parte 2: o AssetPackManager (o gerente dos pacotes de recursos
// do app), as extensões de download (BADownloaderExtension e ManagedDownloaderExtension, no modelo ExtensionFoundation)
// e o controle exclusivo do BADownloadManager, com as declarações do BackgroundAssets.swiftinterface do SDK.
//
// No macOS o manifesto e os downloads vêm do serviço do sistema (backgroundassets.user), que fala com a App Store ou
// com o servidor do app e chama a extensão de download. O mOS não tem esse serviço: o que depende dele (o manifesto,
// a busca de atualizações, os downloads que ainda não estão no disco) lança o erro que o macOS dá quando a conexão com
// o serviço cai (NSCocoaErrorDomain 4097, "Underlying connection interrupted", medido no Mac). O que é local — estado,
// versão, tamanho, conteúdo e remoção dos pacotes já baixados, e as atualizações de estado das extensões — funciona
// sobre o depósito local (ver BackgroundAssetsOnda14Pacotes.swift).
// O controle exclusivo do BADownloadManager é uma trava do processo: sem o serviço não há outro processo (o app e a
// extensão) com quem disputar.
import Foundation
import ExtensionFoundation
import System

// MARK: - travas e registro

internal final class _BATrava: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>
    init() { m = .allocate(capacity: 1); pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func com<T>(_ f: () throws -> T) rethrows -> T { pthread_mutex_lock(m); defer { pthread_mutex_unlock(m) }; return try f() }
    func tentar() -> Bool { pthread_mutex_trylock(m) == 0 }
    func soltar() { pthread_mutex_unlock(m) }
}

/// o erro que o macOS dá quando a conexão com o serviço do BackgroundAssets cai
internal func _baSemServico() -> NSError {
    NSError(domain: "NSCocoaErrorDomain", code: 4097,
            userInfo: ["NSDebugDescription": "Underlying connection interrupted"])
}

/// as atualizações de estado dos downloads: um fluxo por assinante, filtrado pelo ID do pacote ou não, e os pacotes
/// que o processo já viu num manifesto (para ligar um BADownload ao pacote dele)
internal final class _BARegistro: @unchecked Sendable {
    static let compartilhado = _BARegistro()

    private let trava = _BATrava()
    private var assinantes: [UUID: (id: String?, c: AsyncStream<AssetPackManager.DownloadStatusUpdate>.Continuation)] = [:]
    private var conhecidos: [String: AssetPack] = [:]
    private var lingua: Locale.Language?

    func fluxo(_ id: String?) -> AsyncStream<AssetPackManager.DownloadStatusUpdate> {
        let (s, c) = AsyncStream.makeStream(of: AssetPackManager.DownloadStatusUpdate.self)
        let chave = UUID()
        trava.com { assinantes[chave] = (id, c) }
        c.onTermination = { [weak self] _ in self?.trava.com { _ = self?.assinantes.removeValue(forKey: chave) } }
        return s
    }

    func publicar(_ u: AssetPackManager.DownloadStatusUpdate) {
        let id = u._pacote.id
        let alvos = trava.com { assinantes.values.filter { $0.id == nil || $0.id == id }.map(\.c) }
        for c in alvos { c.yield(u) }
    }

    func encerrar() {
        let todos = trava.com { () -> [AsyncStream<AssetPackManager.DownloadStatusUpdate>.Continuation] in
            let l = assinantes.values.map(\.c); assinantes.removeAll(); return l
        }
        for c in todos { c.finish() }
    }

    func conhecer(_ pacotes: Set<AssetPack>) {
        trava.com { for p in pacotes { conhecidos[p.id] = p } }
    }

    func pacote(_ id: String) -> AssetPack? { trava.com { conhecidos[id] } }

    var linguaResolvida: Locale.Language? {
        get { trava.com { lingua } }
        set { trava.com { lingua = newValue } }
    }
}

/// o controle exclusivo do gerente de downloads (uma trava do processo)
internal let _baControle = _BATrava()

// MARK: - AssetPackManager

public actor AssetPackManager {
    public enum DownloadStatusUpdate: CustomStringConvertible, @unchecked Sendable {
        case began(AssetPack)
        case paused(AssetPack)
        case downloading(AssetPack, Progress)
        case finished(AssetPack)
        case failed(AssetPack, any Error)

        internal var _pacote: AssetPack {
            switch self {
            case .began(let p), .paused(let p), .downloading(let p, _), .finished(let p), .failed(let p, _): return p
            }
        }

        public var description: String {
            switch self {
            case .began(let p): return "Began downloading the asset pack with the ID “\(p.id)”."
            case .paused(let p): return "Paused downloading the asset pack with the ID “\(p.id)”."
            case .downloading(let p, let progresso):
                return "Downloading the asset pack with the ID “\(p.id)” (\(Int((progresso.fractionCompleted * 100).rounded()))%)."
            case .finished(let p): return "Finished downloading the asset pack with the ID “\(p.id)”."
            case .failed(let p, let e): return "Failed to download the asset pack with the ID “\(p.id)”: \(e)"
            }
        }
    }

    public struct LocalAvailabilityError: CustomStringConvertible, LocalizedError {
        public let successes: Set<AssetPack>
        public let failures: [AssetPack: any Error]

        internal init(successes: Set<AssetPack>, failures: [AssetPack: any Error]) {
            self.successes = successes
            self.failures = failures
        }

        public var description: String {
            let falhas = failures.keys.map(\.id).sorted().map { "“\($0)”" }.joined(separator: ", ")
            return "\(failures.count) of \(failures.count + successes.count) asset packs couldn’t be made available locally: \(falhas)."
        }

        public var errorDescription: String? { description }
    }

    public static let shared = AssetPackManager()

    private init() {}

    final public let statusUpdates: some Sendable & AsyncSequence<DownloadStatusUpdate, Never> = _BARegistro.compartilhado.fluxo(nil)

    /// O manifesto vem do serviço do sistema; sem ele, o erro de conexão interrompida.
    public var manifest: AssetPackManifest {
        get async throws { throw _baSemServico() }
    }

    nonisolated public var resolvedLanguage: Locale.Language? {
        get { _BARegistro.compartilhado.linguaResolvida }
        set { _BARegistro.compartilhado.linguaResolvida = newValue }
    }

    public var locallyAvailableLanguages: [Locale.Language] {
        get async {
            var vistos = Set<String>()
            var out: [Locale.Language] = []
            for id in _BADeposito.compartilhado.ids() {
                if let l = _BADeposito.compartilhado.metadados(id)?.language, vistos.insert(_baIdentificador(l)).inserted {
                    out.append(l)
                }
            }
            return out
        }
    }

    /// o estado do pacote do manifesto em relação ao que está no disco
    public func status(relativeTo assetPack: AssetPack) async throws -> AssetPack.Status {
        guard let local = _BADeposito.compartilhado.metadados(assetPack.id) else { return .downloadAvailable }
        if local.version >= assetPack.version { return [.upToDate, .downloaded] }
        return [.updateAvailable, .outOfDate, .downloaded]
    }

    /// o estado do pacote só pelo disco: baixado ou não
    public func localStatus(ofAssetPackWithID assetPackID: String) async -> AssetPack.Status {
        _BADeposito.compartilhado.metadados(assetPackID) == nil ? [] : .downloaded
    }

    nonisolated public func assetPackIsAvailableLocally(withID assetPackID: String) -> Bool {
        _BADeposito.compartilhado.metadados(assetPackID) != nil
    }

    nonisolated public func localVersion(ofAssetPackWithID assetPackID: String) throws -> Int {
        guard let m = _BADeposito.compartilhado.metadados(assetPackID) else {
            throw ManagedBackgroundAssetsError.assetPackNotFound(withID: assetPackID)
        }
        return m.version
    }

    public func localSize(ofAssetPackWithID assetPackID: String, calculationMethod: SizeCalculationMethod) async throws -> Int64 {
        try _BADeposito.compartilhado.tamanho(assetPackID, alocado: calculationMethod == .allocated)
    }

    /// baixa os pacotes da língua preferida e tira os das outras: precisa do manifesto
    public func reconcilePreferredLanguages() async throws {
        _ = try await manifest
    }

    public func ensureLocalAvailability(of assetPack: AssetPack, requireLatestVersion shouldUpdate: Bool = false) async throws {
        if let local = _BADeposito.compartilhado.metadados(assetPack.id), !shouldUpdate || local.version >= assetPack.version {
            return
        }
        _BARegistro.compartilhado.conhecer([assetPack])
        throw _baSemServico()
    }

    public func ensureLocalAvailability(of assetPacks: Set<AssetPack>, requireLatestVersions shouldUpdate: Bool = false) async throws {
        var ok = Set<AssetPack>()
        var falhas: [AssetPack: any Error] = [:]
        for p in assetPacks {
            do {
                try await ensureLocalAvailability(of: p, requireLatestVersion: shouldUpdate)
                ok.insert(p)
            } catch {
                falhas[p] = error
            }
        }
        if !falhas.isEmpty { throw LocalAvailabilityError(successes: ok, failures: falhas) }
    }

    /// compara o manifesto com o disco: precisa do manifesto
    @discardableResult
    public func checkForUpdates() async throws -> (updatingIDs: Set<String>, removedIDs: Set<String>) {
        let m = try await manifest
        let locais = Set(_BADeposito.compartilhado.ids())
        var atualizando = Set<String>()
        for p in m.assetPacks {
            if let v = _BADeposito.compartilhado.metadados(p.id)?.version, v < p.version { atualizando.insert(p.id) }
        }
        return (atualizando, locais.subtracting(m.assetPacks.map(\.id)))
    }

    nonisolated public func statusUpdates(forAssetPackWithID assetPackID: String) -> some Sendable & AsyncSequence<DownloadStatusUpdate, Never> {
        _BARegistro.compartilhado.fluxo(assetPackID)
    }

    nonisolated public func contents(at path: FilePath, searchingInAssetPackWithID assetPackID: String? = nil,
                                     options: Data.ReadingOptions = .mappedIfSafe) throws -> Data {
        try Data(contentsOf: _BADeposito.compartilhado.procurar(path, noPacote: assetPackID), options: options)
    }

    nonisolated public func contents(at path: FilePath, asLocalizedFor language: Locale.Language,
                                     options: Data.ReadingOptions = .mappedIfSafe) throws -> Data {
        try Data(contentsOf: _BADeposito.compartilhado.procurar(path, noPacote: nil, lingua: language), options: options)
    }

    nonisolated public func descriptor(for path: FilePath, searchingInAssetPackWithID assetPackID: String? = nil) throws -> FileDescriptor {
        let u = try _BADeposito.compartilhado.procurar(path, noPacote: assetPackID)
        return try FileDescriptor.open(FilePath(u.path), .readOnly)
    }

    nonisolated public func descriptor(for path: FilePath, asLocalizedFor language: Locale.Language) throws -> FileDescriptor {
        let u = try _BADeposito.compartilhado.procurar(path, noPacote: nil, lingua: language)
        return try FileDescriptor.open(FilePath(u.path), .readOnly)
    }

    nonisolated public func url(for path: FilePath) throws -> URL {
        try _BADeposito.compartilhado.procurar(path, noPacote: nil)
    }

    nonisolated public func url(for path: FilePath, asLocalizedFor language: Locale.Language) throws -> URL {
        try _BADeposito.compartilhado.procurar(path, noPacote: nil, lingua: language)
    }

    public func remove(assetPackWithID assetPackID: String) async throws {
        try _BADeposito.compartilhado.remover(assetPackID)
    }

    @available(macOS, introduced: 26, deprecated: 27, message: "Use the manager’s manifest property’s value’s assetPacks property.")
    public var allAssetPacks: Set<AssetPack> {
        get async throws { try await manifest.assetPacks }
    }

    @available(macOS, introduced: 26, deprecated: 27, message: "Call assetPack(withID:) on the manager’s manifest property’s value.")
    public func assetPack(withID id: String) async throws -> AssetPack {
        guard let p = try await manifest.assetPack(withID: id) else { throw ManagedBackgroundAssetsError.assetPackNotFound(withID: id) }
        return p
    }

    @available(macOS, introduced: 26, deprecated: 26.4, message: "Use status(relativeTo:) instead.")
    public func status(ofAssetPackWithID assetPackID: String) async throws -> AssetPack.Status {
        let m = try await manifest
        guard let p = m.assetPack(withID: assetPackID) else { throw ManagedBackgroundAssetsError.assetPackNotFound(withID: assetPackID) }
        return try await status(relativeTo: p)
    }

    @available(macOS, introduced: 26, deprecated: 26.4, renamed: "ensureLocalAvailability(of:requireLatestVersion:)")
    @_disfavoredOverload public func ensureLocalAvailability(of assetPack: AssetPack) async throws {
        try await ensureLocalAvailability(of: assetPack, requireLatestVersion: false)
    }
}

// MARK: - as extensões de download

@MainActor @preconcurrency public protocol BADownloaderExtensionConfiguration: AppExtensionConfiguration {
}

@MainActor @preconcurrency public protocol ManagedDownloaderExtensionConfiguration: BADownloaderExtensionConfiguration {
    associatedtype DownloadManagerDelegateType: BADownloadManagerDelegate, Sendable
    nonisolated static var downloadManagerDelegate: DownloadManagerDelegateType { get }
}

public protocol BADownloaderExtension: AppExtension {
    func downloads(for request: BAContentRequest, manifestURL: URL, extensionInfo: BAAppExtensionInfo) -> Set<BADownload>
    func backgroundDownload(_ download: BADownload, didReceive challenge: URLAuthenticationChallenge) async -> (NSURLSessionAuthChallengeDisposition, URLCredential?)
    func backgroundDownload(_ failedDownload: BADownload, failedWithError error: any Error)
    func backgroundDownload(_ finishedDownload: BADownload, finishedWithFileURL fileURL: URL)
    @available(macOS, introduced: 13.0, deprecated: 13.3, message: "extensionWillTerminate will not be invoked in all applicable circumstances and should not be relied upon.")
    func extensionWillTerminate()
}

public protocol ManagedDownloaderExtension: BADownloaderExtension where Self.Configuration: ManagedDownloaderExtensionConfiguration {
    func shouldDownload(_ assetPack: AssetPack) -> Bool
}

/// a configuração das extensões de download: aceita as conexões XPC do serviço e as mantém vivas
@MainActor internal class _BAConfiguracao: BADownloaderExtensionConfiguration {
    nonisolated private let trava = _BATrava()
    nonisolated(unsafe) private var conexoes: [NSXPCConnection] = []

    nonisolated init() {}

    nonisolated func accept(connection: NSXPCConnection) -> Bool {
        trava.com { conexoes.append(connection) }
        connection.resume()
        return true
    }
}

/// a das extensões gerenciadas: o delegado do gerente de downloads leva as notícias ao AssetPackManager
@MainActor internal final class _BAConfiguracaoGerenciada: _BAConfiguracao, ManagedDownloaderExtensionConfiguration {
    nonisolated static var downloadManagerDelegate: _BADelegadoGerenciado { _BADelegadoGerenciado.compartilhado }
}

internal final class _BADelegadoGerenciado: NSObject, BADownloadManagerDelegate, @unchecked Sendable {
    static let compartilhado = _BADelegadoGerenciado()

    override init() { super.init() }

    func downloadDidBegin(_ download: BADownload) {
        if let p = _BARegistro.compartilhado.pacote(download.identifier as String) { _BARegistro.compartilhado.publicar(.began(p)) }
    }

    func downloadDidPause(_ download: BADownload) {
        if let p = _BARegistro.compartilhado.pacote(download.identifier as String) { _BARegistro.compartilhado.publicar(.paused(p)) }
    }

    func download(_ download: BADownload, didWriteBytes bytesWritten: Int64, totalBytesWritten: Int64,
                  totalBytesExpectedToWrite totalExpectedBytes: Int64) {
        guard let p = _BARegistro.compartilhado.pacote(download.identifier as String) else { return }
        let progresso = Progress(totalUnitCount: max(totalExpectedBytes, Int64(p.downloadSize)))
        progresso.completedUnitCount = totalBytesWritten
        _BARegistro.compartilhado.publicar(.downloading(p, progresso))
    }

    func download(_ download: BADownload, failedWithError error: NSError) {
        _baFalhou(download, error)
    }

    func download(_ download: BADownload, finishedWithFileURL fileURL: NSURL) {
        _baTerminou(download, fileURL as URL)
    }
}

internal func _baFalhou(_ download: BADownload, _ error: any Error) {
    if let p = _BARegistro.compartilhado.pacote(download.identifier as String) { _BARegistro.compartilhado.publicar(.failed(p, error)) }
}

/// guarda o arquivo de um pacote conhecido no depósito; o de um download que não é de pacote é apagado (o sistema
/// apaga o arquivo depois que a extensão retorna)
internal func _baTerminou(_ download: BADownload, _ fileURL: URL) {
    guard let p = _BARegistro.compartilhado.pacote(download.identifier as String) else {
        try? FileManager.default.removeItem(at: fileURL)
        return
    }
    do {
        try _BADeposito.compartilhado.instalar(fileURL, como: p)
        _BARegistro.compartilhado.publicar(.finished(p))
    } catch {
        _BARegistro.compartilhado.publicar(.failed(p, error))
    }
}

extension BADownloaderExtension {
    /// Por padrão, nenhum download a agendar.
    public func downloads(for request: BAContentRequest, manifestURL: URL, extensionInfo: BAAppExtensionInfo) -> Set<BADownload> {
        []
    }

    /// Por padrão, o tratamento padrão do sistema para o desafio de autenticação.
    public func backgroundDownload(_ download: BADownload, didReceive challenge: URLAuthenticationChallenge) async -> (NSURLSessionAuthChallengeDisposition, URLCredential?) {
        (.performDefaultHandling, nil)
    }

    /// Por padrão, avisa os assinantes de estado do pacote do download, se for de um pacote.
    public func backgroundDownload(_ failedDownload: BADownload, failedWithError error: any Error) {
        _baFalhou(failedDownload, error)
    }

    /// Por padrão, o arquivo de um pacote vai para o depósito local; o de outro download é apagado.
    public func backgroundDownload(_ finishedDownload: BADownload, finishedWithFileURL fileURL: URL) {
        _baTerminou(finishedDownload, fileURL)
    }

    /// Por padrão, encerra os fluxos de estado dos downloads do processo.
    public func extensionWillTerminate() {
        _BARegistro.compartilhado.encerrar()
    }
}

extension BADownloaderExtension {
    public var configuration: some BADownloaderExtensionConfiguration {
        _BAConfiguracao()
    }
}

extension ManagedDownloaderExtension {
    public var configuration: some ManagedDownloaderExtensionConfiguration {
        _BAConfiguracaoGerenciada()
    }

    /// Por padrão, todos os pacotes.
    public func shouldDownload(_ assetPack: AssetPack) -> Bool { true }

    /// Os downloads do pedido: os pacotes do manifesto (no grupo de apps BAAppGroupID do Info.plist) que entram no
    /// pedido e que shouldDownload(_:) aceita.
    public func downloads(for request: BAContentRequest, manifestURL: URL, extensionInfo: BAAppExtensionInfo) -> Set<BADownload> {
        guard let grupo = _BADeposito.grupoDoApp,
              let m = try? AssetPackManifest(contentsOf: manifestURL, appGroupID: grupo) else { return [] }
        return Set(m.assetPacks.filter { $0._entra(em: request) && shouldDownload($0) }.map { $0.download(for: request) })
    }

    public func backgroundDownload(_ download: BADownload, didReceive challenge: URLAuthenticationChallenge) async -> (NSURLSessionAuthChallengeDisposition, URLCredential?) {
        (.performDefaultHandling, nil)
    }

    public func backgroundDownload(_ failedDownload: BADownload, failedWithError error: any Error) {
        _baFalhou(failedDownload, error)
    }

    public func backgroundDownload(_ finishedDownload: BADownload, finishedWithFileURL fileURL: URL) {
        _baTerminou(finishedDownload, fileURL)
    }
}

// MARK: - BADownloadManager

/// o erro de quando o controle exclusivo não vem até a data pedida (ETIMEDOUT)
internal func _baSemControle(_ data: Date) -> NSError {
    NSError(domain: "NSPOSIXErrorDomain", code: Int(ETIMEDOUT),
            userInfo: ["NSDebugDescription": "Exclusive control over the download manager couldn’t be acquired before \(data)."])
}

extension BADownloadManager {
    final public func withExclusiveControl<ReturnType>(_ body: @escaping () throws -> sending ReturnType) async throws -> sending ReturnType {
        try await withExclusiveControl(before: .distantFuture, body)
    }

    final public func withExclusiveControl<ReturnType>(before date: Date, _ body: @escaping () throws -> sending ReturnType) async throws -> sending ReturnType {
        while !_baControle.tentar() {
            if Date() >= date { throw _baSemControle(date) }
            try await Task.sleep(nanoseconds: 1_000_000)
        }
        defer { _baControle.soltar() }
        return try body()
    }
}

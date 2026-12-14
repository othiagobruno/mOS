// mOS — overlay Swift do BrowserEngineKit (onda 14): o ambiente de mídia de uma página (captura e reprodução no
// processo de conteúdo web) e o monitor de downloads, com as declarações do BrowserEngineKit.swiftinterface do
// MacOSX.sdk (no SDK os dois são só do iOS, mas o framework do Mac exporta os símbolos).
//
//  - MediaEnvironment é identificado pela URL da página e atravessa processos pela representação XPC (um dicionário
//    com a URL); activate/suspend pedem a mesma asserção do RunningBoard que ProcessCapability.request(), que o mOS
//    não tem (o erro de BrowserEngineKitOnda14Processos.swift); makeCaptureSession devolve uma AVCaptureSession do
//    libSystem (avcapture.c);
//  - BEDownloadMonitor acompanha o Progress de um download. Com useDownloadsFolder, beginMonitoring cria o
//    marcador em ~/Downloads com o nome do destino e devolve a Location dele (URL e bookmark do libSystem); quando o
//    Progress termina, o arquivo de destinationURL toma o lugar do marcador e o finalFileCreatedHandler recebe a
//    Location final (nil se o download foi cancelado ou o arquivo não apareceu). Sem useDownloadsFolder o arquivo fica
//    onde está e beginMonitoring devolve nil. O token da Live Activity (createAccessToken) é do ActivityKit, que o
//    mOS não tem: nil.
import Foundation
import UniformTypeIdentifiers

// ---------------------------------------------------------------- ambiente de mídia

public struct MediaEnvironment {
    internal let _pagina: URL

    public init(webPage url: URL) { _pagina = url }

    /// a chave do dicionário XPC com a URL da página
    internal static let _chave = "webPage"

    public init(xpcRepresentation: xpc_object_t) throws {
        guard let c = xpc_dictionary_get_string(xpcRepresentation, Self._chave),
              let u = URL(string: String(cString: c)) else { throw _BEErro.processo() }
        _pagina = u
    }

    public func createXPCRepresentation() -> xpc_object_t {
        let d = xpc_dictionary_create(nil, nil, 0)
        xpc_dictionary_set_string(d, Self._chave, _pagina.absoluteString)
        return d
    }

    public func activate() throws { throw _BEErro.assercao(.mediaPlaybackAndCapture(environment: self)) }

    public func suspend() throws { throw _BEErro.assercao(.mediaPlaybackAndCapture(environment: self)) }

    public func makeCaptureSession() throws -> AVCaptureSession { AVCaptureSession() }
}

/// a classe ObjC por trás do MediaEnvironment no processo de conteúdo web
public class BEMediaEnvironment: NSObject {
    internal let _ambiente: MediaEnvironment
    internal init(_ a: MediaEnvironment) { _ambiente = a }

    @objc deinit {}
}

// ---------------------------------------------------------------- monitor de downloads

@objc(BEDownloadMonitor) public class BEDownloadMonitor: NSObject, Identifiable, @unchecked Sendable {
    @objc(BEDownloadMonitorLocation) public class Location: NSObject, @unchecked Sendable {
        @objc final public let url: URL
        @objc final public let bookmarkData: Data

        internal init(url: URL) {
            self.url = url
            bookmarkData = (try? (url as NSURL)._mosBookmarkData(options: 0, includingResourceValuesForKeys: nil,
                                                                 relativeTo: nil)).map { $0 as Data } ?? Data()
        }

        @objc deinit {}
    }

    @objc(identifier) final public let id: UUID
    @objc final public let sourceURL: URL
    @objc final public let destinationURL: URL
    internal let _progresso: Progress
    internal let _token: Data
    private let _trava = _BETrava()
    private var _pasta = false
    private var _tipo: UTType?
    private var _aoCriar: (@Sendable (Location?) -> Void)?
    private var _marcador: URL?
    private var _vigiando = false

    @objc(initWithSourceURL:destinationURL:observedProgress:liveActivityAccessToken:)
    public init(sourceURL: URL, destinationURL: URL, observedProgress: Progress, liveActivityAccessToken: Data) {
        id = UUID()
        self.sourceURL = sourceURL
        self.destinationURL = destinationURL
        _progresso = observedProgress
        _token = liveActivityAccessToken
        super.init()
    }

    @objc(useDownloadsFolderWithPlaceholderType:finalFileCreatedHandler:)
    public func useDownloadsFolder(placeholderType: UTType? = nil,
                                   finalFileCreatedHandler: @escaping @Sendable (Location?) -> Void) {
        _trava.lock()
        _pasta = true
        _tipo = placeholderType
        _aoCriar = finalFileCreatedHandler
        _trava.unlock()
    }

    /// ~/Downloads/<nome do destino>; a extensão do tipo do marcador entra quando o nome não tem nenhuma
    internal func _urlDoMarcador() -> URL {
        var nome = destinationURL.lastPathComponent
        if nome.isEmpty { nome = sourceURL.lastPathComponent }
        if nome.isEmpty { nome = id.uuidString }
        if !nome.contains("."), let ext = _tipo?.preferredFilenameExtension { nome += "." + ext }
        let casa = NSHomeDirectory() as String
        return URL(fileURLWithPath: casa).appendingPathComponent("Downloads").appendingPathComponent(nome)
    }

    @objc(beginMonitoring:) public func beginMonitoring() async throws -> Location? {
        _trava.lock()
        let pasta = _pasta
        _trava.unlock()
        guard pasta else { return nil }
        let u = _urlDoMarcador()
        mkdir(u.deletingLastPathComponent().path, 0o755)
        let fd = open(u.path, O_WRONLY | O_CREAT, 0o644)
        guard fd >= 0 else { throw NSError(domain: NSPOSIXErrorDomain, code: Int(errno), userInfo: nil) }
        close(fd)
        _vigiar(u)
        return Location(url: u)
    }

    @objc(resumeMonitoring:completionHandler:) public func resumeMonitoring(placeholderURL: URL) async throws {
        guard access(placeholderURL.path, F_OK) == 0 else {
            throw NSError(domain: NSPOSIXErrorDomain, code: Int(ENOENT), userInfo: nil)
        }
        _vigiar(placeholderURL)
    }

    @objc(createAccessToken) public static func createAccessToken() -> Data? { nil }

    /// acompanha o Progress (de 250 em 250 ms) até ele terminar ou ser cancelado
    private func _vigiar(_ marcador: URL) {
        _trava.lock()
        _marcador = marcador
        let ja = _vigiando
        _vigiando = true
        _trava.unlock()
        if ja { return }
        DispatchQueue.global().async { self._passo() }
    }

    private func _passo() {
        if _progresso.isCancelled { _concluir(sucesso: false); return }
        if _progresso.isFinished || _progresso.fractionCompleted >= 1 { _concluir(sucesso: true); return }
        DispatchQueue.global().asyncAfter(deadline: .now() + .milliseconds(250)) { self._passo() }
    }

    private func _concluir(sucesso: Bool) {
        _trava.lock()
        let marcador = _marcador
        let h = _aoCriar
        _vigiando = false
        _trava.unlock()
        guard let marcador else { return }
        var final: Location?
        if sucesso, access(destinationURL.path, F_OK) == 0 {
            if destinationURL.standardizedFileURL.path == marcador.standardizedFileURL.path
                || rename(destinationURL.path, marcador.path) == 0 {
                final = Location(url: marcador)
            }
        } else {
            unlink(marcador.path)
        }
        h?(final)
    }

    @objc deinit {}
}

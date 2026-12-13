// mOS — overlay Swift do WebKit (/usr/lib/swift/libswiftWebKit.dylib, como no macOS): as formas Swift da Apple
// (Result, async/await, CGRect?) sobre os métodos ObjC do WebKit.m. tools/build-frameworks-objc.sh
// (swift-overlay-path, swift-needs: Foundation; iface/Network.swift dá o nome mangled do ProxyConfiguration).

@_exported import WebKit
import Foundation
import Network

// o completionHandler ObjC entrega (dados, erro); o Swift quer Result. Sem os dois, um erro genérico do WKErrorDomain
private func _mosWebKitResult(_ data: NSData?, _ error: NSError?) -> Result<Data, Error> {
    if let data = data { return .success(data as Data) }
    return .failure(error ?? NSError(domain: "WKErrorDomain", code: 1, userInfo: nil))
}

extension WKPDFConfiguration {
    /// O retângulo da página a exportar; nil (CGRectNull no ObjC) é a página inteira.
    public var rect: CGRect? {
        get { let r = __rect; return r.isNull ? nil : r }
        set { __rect = newValue ?? .null }
    }
}

// o mOS não tem proxy por armazenamento de dados (a rede sai pelo mnet do sistema, com o proxy do sistema): a lista
// é aceita e descartada, e a leitura é vazia. Guardar o valor pediria os metadados do ProxyConfiguration, que só o
// Network do app teria (o mOS não tem o overlay Swift do Network)
extension WKWebsiteDataStore {
    public var proxyConfigurations: [ProxyConfiguration] {
        get { [] }
        set { _ = newValue }
    }
}

extension WKWebView {
    public func createPDF(configuration: WKPDFConfiguration = .init(), completionHandler: @escaping (Result<Data, Error>) -> Void) {
        __createPDF(with: configuration) { data, error in completionHandler(_mosWebKitResult(data as NSData?, error as NSError?)) }
    }

    public func createWebArchiveData(completionHandler: @escaping (Result<Data, Error>) -> Void) {
        __createWebArchiveData { data, error in completionHandler(_mosWebKitResult(data as NSData?, error as NSError?)) }
    }

    public func find(_ string: String, configuration: WKFindConfiguration = .init(), completionHandler: @escaping (WKFindResult) -> Void) {
        __find(string as NSString, with: configuration, completionHandler: completionHandler)
    }

    public func pdf(configuration: WKPDFConfiguration = .init()) async throws -> Data {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Data, Error>) in
            __createPDF(with: configuration, completionHandler: { data, error in k.resume(with: _mosWebKitResult(data as NSData?, error as NSError?)) })
        }
    }

    public func evaluateJavaScript(_ javaScript: String, in frame: WKFrameInfo? = nil, contentWorld: WKContentWorld) async throws -> Any? {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Any?, Error>) in
            // o rótulo explícito escolhe a forma com bloco (a importada como async seria a outra)
            __evaluateJavaScript(javaScript as NSString, inFrame: frame, in: contentWorld, completionHandler: { value, error in
                if let error = error { k.resume(throwing: error) } else { k.resume(returning: value) }
            })
        }
    }
}

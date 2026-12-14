// mOS — overlay Foundation: o resto da API de URL do Foundation da Apple que o swift-foundation deixa atrás de
// FOUNDATION_FRAMEWORK: as pastas padrão (documentsDirectory...), init(for:in:...), os itens prometidos, os valores
// temporários de recurso, os arquivos de bookmark e o literal de arquivo (#fileLiteral).

import Darwin

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
extension URL {
    private static func _mosDir(_ d: FileManager.SearchPathDirectory, _ m: FileManager.SearchPathDomainMask) -> URL {
        // o FileManager do swift-foundation conhece as pastas do mOS; sem resposta, a pasta pessoal
        FileManager.default.urls(for: d, in: m).first ?? URL.homeDirectory
    }

    public static var cachesDirectory: URL { _mosDir(.cachesDirectory, .userDomainMask) }
    public static var applicationDirectory: URL { _mosDir(.applicationDirectory, .localDomainMask) }
    public static var libraryDirectory: URL { _mosDir(.libraryDirectory, .userDomainMask) }
    public static var userDirectory: URL { _mosDir(.userDirectory, .localDomainMask) }
    public static var documentsDirectory: URL { _mosDir(.documentDirectory, .userDomainMask) }
    public static var desktopDirectory: URL { _mosDir(.desktopDirectory, .userDomainMask) }
    public static var applicationSupportDirectory: URL { _mosDir(.applicationSupportDirectory, .userDomainMask) }
    public static var downloadsDirectory: URL { _mosDir(.downloadsDirectory, .userDomainMask) }
    public static var moviesDirectory: URL { _mosDir(.moviesDirectory, .userDomainMask) }
    public static var musicDirectory: URL { _mosDir(.musicDirectory, .userDomainMask) }
    public static var picturesDirectory: URL { _mosDir(.picturesDirectory, .userDomainMask) }
    public static var sharedPublicDirectory: URL { _mosDir(.sharedPublicDirectory, .userDomainMask) }
    @available(macOS 13.0, iOS 16.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public static var trashDirectory: URL { _mosDir(.trashDirectory, .userDomainMask) }

    public init(for directory: FileManager.SearchPathDirectory, in domain: FileManager.SearchPathDomainMask,
                appropriateFor url: URL? = nil, create shouldCreate: Bool = false) throws {
        self = try FileManager.default.url(for: directory, in: domain, appropriateFor: url, create: shouldCreate)
    }
}

/// os valores de setTemporaryResourceValue(_:forKey:): valem para a URL (pelo caminho absoluto) até o processo acabar,
/// e resourceValues(forKeys:) os devolve por cima dos lidos do disco, como o cache do NSURL no macOS
internal enum _MOSTemporaryResourceValues {
    nonisolated(unsafe) private static var table: [String: [URLResourceKey: Any]] = [:]
    nonisolated(unsafe) private static var lock = pthread_mutex_t()
    nonisolated(unsafe) private static var lockReady = false
    private static let once: Void = { pthread_mutex_init(&lock, nil); lockReady = true }()

    private static func locked<T>(_ f: () -> T) -> T {
        _ = once
        pthread_mutex_lock(&lock)
        defer { pthread_mutex_unlock(&lock) }
        return f()
    }

    static func set(_ v: Any, _ k: URLResourceKey, for url: URL) {
        let id = url.standardizedFileURL.absoluteString
        locked { table[id, default: [:]][k] = v }
    }

    static func values(for url: URL) -> [URLResourceKey: Any] {
        let id = url.standardizedFileURL.absoluteString
        return locked { table[id] ?? [:] }
    }
}

extension URL {
    /// itens prometidos são do iCloud; no mOS todo item é local, então vale o mesmo que checkResourceIsReachable()
    public func checkPromisedItemIsReachable() throws -> Bool { try checkResourceIsReachable() }

    public func promisedItemResourceValues(forKeys keys: Set<URLResourceKey>) throws -> URLResourceValues {
        try resourceValues(forKeys: keys)
    }

    @preconcurrency
    public mutating func setTemporaryResourceValue(_ value: any Sendable, forKey key: URLResourceKey) {
        _MOSTemporaryResourceValues.set(value, key, for: self)
    }

    /// grava o bookmark num arquivo (no macOS vira um arquivo de apelido; aqui guarda os bytes do bookmark do mOS)
    public static func writeBookmarkData(_ data: Data, to url: URL) throws {
        try data.write(to: url, options: .atomic)
    }

    public static func bookmarkData(withContentsOf url: URL) throws -> Data {
        let d = try Data(contentsOf: url)
        guard URL._mosURLFromBookmark(d) != nil else { throw CocoaError(.fileReadCorruptFile, userInfo: [NSURLErrorKey: url]) }
        return d
    }
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension URL: _ExpressibleByFileReferenceLiteral {
    /// #fileLiteral(resourceName:): o recurso de mesmo nome no bundle principal
    public init(fileReferenceLiteralResourceName name: String) {
        let b = Bundle.main
        if let u = b.url(forResource: _mosNSString(name), withExtension: nil) {
            self = URL._unconditionallyBridgeFromObjectiveC(u)
        } else {
            self = URL(fileURLWithPath: name, relativeTo: URL._unconditionallyBridgeFromObjectiveC(b.bundleURL))
        }
    }
}

public typealias _FileReferenceLiteralType = URL

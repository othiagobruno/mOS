// mOS — UniformTypeIdentifiers, onda 14: o resto das constantes de UTCoreTypes, init?(identifier:allowUndeclared:),
// version e referenceURL (lidos da declaração do tipo no Launch Services do mOS), UTTagClass com Equatable/Hashable,
// descrições e Codable explícitos, a conformidade ReferenceConvertible, as funções de URL que acrescentam extensão
// pelo tipo e as extensões do NSItemProvider por UTType. Só acrescenta ao UTType.swift (o SwiftUI importa o módulo).

// a declaração do tipo (UTTypeIdentifier, UTTypeConformsTo, UTTypeTagSpecification, UTTypeVersion,
// UTTypeReferenceURL...), a mesma que o Launch Services devolve ao Carbon (cs_legacy.c); devolve +1
@_silgen_name("UTTypeCopyDeclaration") internal func _mos_UTTypeCopyDeclaration(_ uti: NSString) -> NSDictionary?

// MARK: - constantes do UTCoreTypes que faltavam (identificadores do framework do sistema)

extension UTType {
    public static var ahap: UTType { UTType(_unchecked: "com.apple.haptics.ahap") }
    public static var appleArchive: UTType { UTType(_unchecked: "com.apple.archive") }
    public static var appleProtectedMPEG4Audio: UTType { UTType(_unchecked: "com.apple.protected-mpeg-4-audio") }
    public static var arReferenceObject: UTType { UTType(_unchecked: "com.apple.arobject") }
    public static var assemblyLanguageSource: UTType { UTType(_unchecked: "public.assembly-source") }
    public static var avi: UTType { UTType(_unchecked: "public.avi") }
    public static var binaryPropertyList: UTType { UTType(_unchecked: "com.apple.binary-property-list") }
    public static var bookmark: UTType { UTType(_unchecked: "public.bookmark") }
    public static var bz2: UTType { UTType(_unchecked: "public.bzip2-archive") }
    public static var cHeader: UTType { UTType(_unchecked: "public.c-header") }
    public static var cPlusPlusHeader: UTType { UTType(_unchecked: "public.c-plus-plus-header") }
    public static var cPlusPlusSource: UTType { UTType(_unchecked: "public.c-plus-plus-source") }
    public static var cSource: UTType { UTType(_unchecked: "public.c-source") }
    public static var contact: UTType { UTType(_unchecked: "public.contact") }
    public static var css: UTType { UTType(_unchecked: "public.css") }
    public static var dng: UTType { UTType(_unchecked: "com.adobe.raw-image") }
    public static var epub: UTType { UTType(_unchecked: "org.idpf.epub-container") }
    public static var exr: UTType { UTType(_unchecked: "com.ilm.openexr-image") }
    public static var framework: UTType { UTType(_unchecked: "com.apple.framework") }
    public static var geoJSON: UTType { UTType(_unchecked: "public.geojson") }
    public static var heics: UTType { UTType(_unchecked: "public.heics") }
    public static var internetLocation: UTType { UTType(_unchecked: "com.apple.internet-location") }
    public static var internetShortcut: UTType { UTType(_unchecked: "com.apple.web-internet-location") }
    public static var jpegxl: UTType { UTType(_unchecked: "public.jpeg-xl") }
    public static var linkPresentationMetadata: UTType { UTType(_unchecked: "com.apple.linkpresentation.metadata") }
    public static var m3uPlaylist: UTType { UTType(_unchecked: "public.m3u-playlist") }
    public static var makefile: UTType { UTType(_unchecked: "public.make-source") }
    public static var markdown: UTType { UTType(_unchecked: "net.daringfireball.markdown") }
    public static var midi: UTType { UTType(_unchecked: "public.midi-audio") }
    public static var mountPoint: UTType { UTType(_unchecked: "com.apple.mount-point") }
    public static var mpeg2Video: UTType { UTType(_unchecked: "public.mpeg-2-video") }
    public static var objectiveCPlusPlusSource: UTType { UTType(_unchecked: "public.objective-c-plus-plus-source") }
    public static var objectiveCSource: UTType { UTType(_unchecked: "public.objective-c-source") }
    public static var playlist: UTType { UTType(_unchecked: "public.playlist") }
    public static var pluginBundle: UTType { UTType(_unchecked: "com.apple.plugin") }
    public static var quickLookGenerator: UTType { UTType(_unchecked: "com.apple.quicklook-generator") }
    public static var realityFile: UTType { UTType(_unchecked: "com.apple.reality") }
    public static var sceneKitScene: UTType { UTType(_unchecked: "com.apple.scenekit.scene") }
    public static var spotlightImporter: UTType { UTType(_unchecked: "com.apple.metadata-importer") }
    public static var systemPreferencesPane: UTType { UTType(_unchecked: "com.apple.systempreference.prefpane") }
    public static var tarArchive: UTType { UTType(_unchecked: "public.tar-archive") }
    public static var threeDContent: UTType { UTType(_unchecked: "public.3d-content") }
    public static var toDoItem: UTType { UTType(_unchecked: "public.to-do-item") }
    public static var urlBookmarkData: UTType { UTType(_unchecked: "com.apple.bookmark") }
    public static var usd: UTType { UTType(_unchecked: "com.pixar.universal-scene-description") }
    public static var usdz: UTType { UTType(_unchecked: "com.pixar.universal-scene-description-mobile") }
    public static var x509Certificate: UTType { UTType(_unchecked: "public.x509-certificate") }
    public static var xmlPropertyList: UTType { UTType(_unchecked: "com.apple.xml-property-list") }
    public static var xpcService: UTType { UTType(_unchecked: "com.apple.xpc-service") }
}

// MARK: - identificador sem declaração, versão e URL de referência

extension UTType {
    /// Com allowUndeclared, um identificador que o sistema não declara vale como está (um tipo não declarado, que só
    /// conforma a si mesmo); sem ele, é o mesmo que init?(_:). O identificador vazio nunca vale.
    @available(macOS 27.0, iOS 27.0, watchOS 27.0, tvOS 27.0, visionOS 27.0, *)
    public init?(identifier: String, allowUndeclared: Bool) {
        if let t = UTType(identifier) { self = t; return }
        guard allowUndeclared, !identifier.isEmpty, !identifier.contains(where: { $0.isWhitespace || $0 == "/" }) else { return nil }
        self.init(_unchecked: identifier)
    }

    internal var _declaracao: NSDictionary? { _mos_UTTypeCopyDeclaration(_ns(identifier)) }

    /// UTTypeVersion da declaração (número ou texto com um inteiro); nil quando a declaração não traz versão
    public var version: Int? {
        guard let v = _declaracao?.object(forKey: _ns("UTTypeVersion")) else { return nil }
        if let n = v as? NSNumber { return n.intValue }
        if let s = v as? NSString { return Int(_sw(s).split(separator: ".").first.map(String.init) ?? "") }
        return nil
    }

    /// UTTypeReferenceURL da declaração (a página que documenta o formato); nil quando ela não traz
    public var referenceURL: URL? {
        guard let v = _declaracao?.object(forKey: _ns("UTTypeReferenceURL")) else { return nil }
        if let u = v as? NSURL { return u as URL }
        if let s = v as? NSString { return URL(string: _sw(s)) }
        return nil
    }
}

// MARK: - ReferenceConvertible (a classe de referência é a UTType do libSystem, que implementa NSCopying)

extension UTType: ReferenceConvertible {
    public typealias ReferenceType = _UTTypeObjC
}

// MARK: - UTTagClass: igualdade, hash, descrição e Codable como na Apple (pelo rawValue)

extension UTTagClass {
    public static func == (lhs: UTTagClass, rhs: UTTagClass) -> Bool { lhs.rawValue == rhs.rawValue }
    public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
}

extension UTTagClass: CustomStringConvertible, CustomDebugStringConvertible {
    public var description: String { rawValue }
    public var debugDescription: String { rawValue }
}

extension UTTagClass: Codable {
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.singleValueContainer()
        try c.encode(rawValue)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.singleValueContainer()
        self.init(rawValue: try c.decode(String.self))
    }
}

// MARK: - URL: acrescentar a extensão do tipo

extension URL {
    public mutating func appendPathComponent(_ partialName: String, conformingTo contentType: UTType) {
        self = appendingPathComponent(partialName, conformingTo: contentType)
    }

    /// acrescenta a extensão preferida do tipo, a não ser que o último componente já tenha uma extensão desse tipo
    public func appendingPathExtension(for contentType: UTType) -> URL {
        let ext = pathExtension
        if !ext.isEmpty, let t = UTType(filenameExtension: ext), t.conforms(to: contentType) { return self }
        guard let pref = contentType.preferredFilenameExtension else { return self }
        return appendingPathExtension(pref)
    }

    public mutating func appendPathExtension(for contentType: UTType) {
        self = appendingPathExtension(for: contentType)
    }
}

// indisponíveis na Apple (a mensagem manda usar URL); o corpo só existe para o símbolo, nunca é chamado do Swift
extension String {
    @available(*, unavailable, message: "Use appendingPathExtension(for:) on URL instead.")
    public func appendingPathExtension(for contentType: UTType) -> Never {
        fatalError("Use appendingPathExtension(for:) on URL instead.")
    }

    @available(*, unavailable, message: "Use appendingPathComponent(_:conformingTo:) on URL instead.")
    public func appendingPathComponent(_ partialName: String, conformingTo contentType: UTType) -> Never {
        fatalError("Use appendingPathComponent(_:conformingTo:) on URL instead.")
    }
}

// MARK: - NSItemProvider por UTType

// esta variante do Foundation não faz a ponte Data/URL/Error <-> NSData/NSURL/NSError nas APIs ObjC sozinha
@inline(__always) private func _dado(_ d: NSData?) -> Data? { d.map { Data._unconditionallyBridgeFromObjectiveC($0) } }
@inline(__always) private func _url(_ u: NSURL?) -> URL? { u.map { URL._unconditionallyBridgeFromObjectiveC($0) } }
@inline(__always) private func _erro(_ e: (any Error)?) -> NSError? { e.map { _convertErrorToNSError($0) } }

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension NSItemProvider {
    /// O provedor de um arquivo: registra a representação de arquivo com o tipo dado (sem tipo, o da extensão do
    /// arquivo; sem extensão conhecida, public.data) e sugere o nome do arquivo.
    public convenience init(contentsOf fileURL: URL, contentType: UTType?, openInPlace: Bool = false,
                            coordinated: Bool = false, visibility: NSItemProviderRepresentationVisibility = .all) {
        self.init()
        let tipo = contentType ?? (fileURL.pathExtension.isEmpty ? nil : UTType(filenameExtension: fileURL.pathExtension)) ?? .data
        let nome = fileURL.deletingPathExtension().lastPathComponent
        if !nome.isEmpty { suggestedName = _ns(nome) }
        registerFileRepresentation(for: tipo, visibility: visibility, openInPlace: openInPlace) { pronto in
            pronto(fileURL, coordinated, nil)
            return nil
        }
    }

    public func registerDataRepresentation(for contentType: UTType, visibility: NSItemProviderRepresentationVisibility = .all,
                                           loadHandler: @escaping @Sendable (@escaping (Data?, (any Error)?) -> Void) -> Progress?) {
        registerDataRepresentation(forTypeIdentifier: _ns(contentType.identifier), visibility: visibility) { (pronto: @escaping (NSData?, NSError?) -> Void) -> Progress? in
            loadHandler { d, e in pronto(d?._bridgeToObjectiveC(), _erro(e)) }
        }
    }

    public func registerFileRepresentation(for contentType: UTType, visibility: NSItemProviderRepresentationVisibility = .all,
                                           openInPlace: Bool = false,
                                           loadHandler: @escaping @Sendable (@escaping (URL?, Bool, (any Error)?) -> Void) -> Progress?) {
        registerFileRepresentation(forTypeIdentifier: _ns(contentType.identifier), fileOptions: openInPlace ? .openInPlace : [],
                                   visibility: visibility) { (pronto: @escaping (NSURL?, Bool, NSError?) -> Void) -> Progress? in
            loadHandler { u, coordenado, e in pronto(u?._bridgeToObjectiveC(), coordenado, _erro(e)) }
        }
    }

    public func loadDataRepresentation(for contentType: UTType,
                                       completionHandler: @escaping @Sendable (Data?, (any Error)?) -> Void) -> Progress {
        loadDataRepresentation(forTypeIdentifier: _ns(contentType.identifier)) { d, e in completionHandler(_dado(d), e) }
    }

    /// openInPlace pede o arquivo original (o handler recebe true quando é ele); senão, uma cópia temporária
    public func loadFileRepresentation(for contentType: UTType, openInPlace: Bool = false,
                                       completionHandler: @escaping @Sendable (URL?, Bool, (any Error)?) -> Void) -> Progress {
        if openInPlace {
            // o libSystem sempre devolve o progresso quando há handler; o nil do header só vale sem ele
            let p = loadInPlaceFileRepresentation(forTypeIdentifier: _ns(contentType.identifier)) { u, noLugar, e in
                completionHandler(_url(u), noLugar, e)
            }
            return p ?? Progress(totalUnitCount: 0)
        }
        return loadFileRepresentation(forTypeIdentifier: _ns(contentType.identifier)) { u, e in
            completionHandler(_url(u), false, e)
        }
    }
}

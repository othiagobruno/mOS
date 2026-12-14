// mOS — Foundation (fase 5, marco B): URLResourceValues e os membros de URL que dependem dele (resourceValues,
// bookmarks, acesso com escopo de segurança).
// Tudo no mesmo módulo do URL, como na Apple (os nomes mangled batem).
// Os valores vêm do FileManager do swift-foundation (stat/lstat). O mOS ainda não tem bookmarks nem aliases do Finder:
// um "bookmark" daqui guarda o caminho em UTF-8, e um alias resolve para o próprio arquivo.

fileprivate func _mosKey(_ s: String) -> URLResourceKey { URLResourceKey(rawValue: _mosNSString(s)) }   // rawValue é NSString aqui

public struct URLResourceValues {
    internal var _values: [URLResourceKey: Any] = [:]
    internal var _keys: Set<URLResourceKey> = []

    public init() {}

    internal init(values: [URLResourceKey: Any]) {
        _values = values
        _keys = Set(values.keys)
    }

    public var allValues: [URLResourceKey: Any] { _values }

    internal func _get<T>(_ k: String) -> T? { _values[_mosKey(k)] as? T }
    internal mutating func _set(_ k: String, _ v: Any?) {
        let key = _mosKey(k)
        _keys.insert(key)
        _values[key] = v
    }

    public var name: String? { get { _get("NSURLNameKey") } set { _set("NSURLNameKey", newValue) } }
    public var localizedName: String? { _get("NSURLLocalizedNameKey") }
    public var isRegularFile: Bool? { _get("NSURLIsRegularFileKey") }
    public var isDirectory: Bool? { _get("NSURLIsDirectoryKey") }
    public var isSymbolicLink: Bool? { _get("NSURLIsSymbolicLinkKey") }
    public var isVolume: Bool? { _get("NSURLIsVolumeKey") }
    public var isPackage: Bool? { get { _get("NSURLIsPackageKey") } set { _set("NSURLIsPackageKey", newValue) } }
    @available(macOS 10.11, iOS 9.0, watchOS 2.0, tvOS 9.0, *)
    public var isApplication: Bool? { _get("NSURLIsApplicationKey") }
    @available(macOS 10.11, *)
    public var applicationIsScriptable: Bool? { _get("NSURLApplicationIsScriptableKey") }
    public var isSystemImmutable: Bool? { _get("NSURLIsSystemImmutableKey") }
    public var isUserImmutable: Bool? { get { _get("NSURLIsUserImmutableKey") } set { _set("NSURLIsUserImmutableKey", newValue) } }
    public var isHidden: Bool? { get { _get("NSURLIsHiddenKey") } set { _set("NSURLIsHiddenKey", newValue) } }
    public var hasHiddenExtension: Bool? { get { _get("NSURLHasHiddenExtensionKey") } set { _set("NSURLHasHiddenExtensionKey", newValue) } }
    public var creationDate: Date? { get { _get("NSURLCreationDateKey") } set { _set("NSURLCreationDateKey", newValue) } }
    public var contentAccessDate: Date? { get { _get("NSURLContentAccessDateKey") } set { _set("NSURLContentAccessDateKey", newValue) } }
    public var contentModificationDate: Date? { get { _get("NSURLContentModificationDateKey") } set { _set("NSURLContentModificationDateKey", newValue) } }
    public var attributeModificationDate: Date? { _get("NSURLAttributeModificationDateKey") }
    public var linkCount: Int? { _get("NSURLLinkCountKey") }
    public var parentDirectory: URL? { _get("NSURLParentDirectoryURLKey") }
    public var volume: URL? { _get("NSURLVolumeURLKey") }
    @available(watchOS, introduced: 2.0, deprecated: 100000.0, message: "Use .contentType instead")
    @available(tvOS, introduced: 9.0, deprecated: 100000.0, message: "Use .contentType instead")
    @available(visionOS, introduced: 1.0, deprecated: 100000.0, message: "Use .contentType instead")
    public var typeIdentifier: String? { _get("NSURLTypeIdentifierKey") }
    public var localizedTypeDescription: String? { _get("NSURLLocalizedTypeDescriptionKey") }
    public var labelNumber: Int? { get { _get("NSURLLabelNumberKey") } set { _set("NSURLLabelNumberKey", newValue) } }
    public var localizedLabel: String? { _get("NSURLLocalizedLabelKey") }
    /// o par (dispositivo, inode) como NSNumber: identifica o arquivo enquanto o volume estiver montado
    public var fileResourceIdentifier: (NSCopying & NSSecureCoding & NSObjectProtocol)? { _get("NSURLFileResourceIdentifierKey") as NSNumber? }
    public var volumeIdentifier: (NSCopying & NSSecureCoding & NSObjectProtocol)? { _get("NSURLVolumeIdentifierKey") }
    @available(macOS 13.3, iOS 16.4, tvOS 16.4, watchOS 9.4, *)
    public var fileIdentifier: UInt64? { _get("NSURLFileIdentifierKey") }
    @available(macOS 11.0, iOS 14.0, tvOS 14.0, watchOS 7.0, *)
    public var fileContentIdentifier: Int64? { _get("NSURLFileContentIdentifierKey") }
    public var preferredIOBlockSize: Int? { _get("NSURLPreferredIOBlockSizeKey") }
    public var isReadable: Bool? { _get("NSURLIsReadableKey") }
    public var isWritable: Bool? { _get("NSURLIsWritableKey") }
    public var isExecutable: Bool? { _get("NSURLIsExecutableKey") }
    public var fileSecurity: NSFileSecurity? { get { _get("NSURLFileSecurityKey") } set { _set("NSURLFileSecurityKey", newValue) } }
    /// o mOS não tem backup; o valor fica só no URLResourceValues
    public var isExcludedFromBackup: Bool? { get { _get("NSURLIsExcludedFromBackupKey") } set { _set("NSURLIsExcludedFromBackupKey", newValue) } }
    public var tagNames: [String]? { get { _get("NSURLTagNamesKey") } set { _set("NSURLTagNamesKey", newValue) } }
    @available(macOS 26.0, *)
    public var path: String? { _get("_NSURLPathKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var canonicalPath: String? { _get("NSURLCanonicalPathKey") }
    public var isMountTrigger: Bool? { _get("NSURLIsMountTriggerKey") }
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var generationIdentifier: (NSCopying & NSSecureCoding & NSObjectProtocol)? { _get("NSURLGenerationIdentifierKey") }
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var documentIdentifier: Int? { _get("NSURLDocumentIdentifierKey") }
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var addedToDirectoryDate: Date? { _get("NSURLAddedToDirectoryDateKey") }
    @available(macOS 10.10, *)
    public var quarantineProperties: [String : Any]? { get { _get("NSURLQuarantinePropertiesKey") } set { _set("NSURLQuarantinePropertiesKey", newValue) } }
    @available(macOS 11.0, iOS 14.0, tvOS 14.0, watchOS 7.0, *)
    public var mayHaveExtendedAttributes: Bool? { _get("NSURLMayHaveExtendedAttributesKey") }
    @available(macOS 11.0, iOS 14.0, tvOS 14.0, watchOS 7.0, *)
    public var isPurgeable: Bool? { _get("NSURLIsPurgeableKey") }
    @available(macOS 11.0, iOS 14.0, tvOS 14.0, watchOS 7.0, *)
    public var isSparse: Bool? { _get("NSURLIsSparseKey") }
    @available(macOS 11.0, iOS 14.0, tvOS 14.0, watchOS 7.0, *)
    public var mayShareFileContent: Bool? { _get("NSURLMayShareFileContentKey") }
    public var fileResourceType: URLFileResourceType? { _get("NSURLFileResourceTypeKey") }
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
    public var directoryEntryCount: Int? { _get("NSURLDirectoryEntryCountKey") }
    public var volumeLocalizedFormatDescription: String? { _get("NSURLVolumeLocalizedFormatDescriptionKey") }
    public var volumeTotalCapacity: Int? { _get("NSURLVolumeTotalCapacityKey") }
    public var volumeAvailableCapacity: Int? { _get("NSURLVolumeAvailableCapacityKey") }
    /// sem purga de cache no mOS: é o mesmo espaço livre do volume
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var volumeAvailableCapacityForImportantUsage: Int64? { _get("NSURLVolumeAvailableCapacityForImportantUsageKey") }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var volumeAvailableCapacityForOpportunisticUsage: Int64? { _get("NSURLVolumeAvailableCapacityForOpportunisticUsageKey") }
    public var volumeResourceCount: Int? { _get("NSURLVolumeResourceCountKey") }
    public var volumeSupportsPersistentIDs: Bool? { _get("NSURLVolumeSupportsPersistentIDsKey") }
    public var volumeSupportsSymbolicLinks: Bool? { _get("NSURLVolumeSupportsSymbolicLinksKey") }
    public var volumeSupportsHardLinks: Bool? { _get("NSURLVolumeSupportsHardLinksKey") }
    public var volumeSupportsJournaling: Bool? { _get("NSURLVolumeSupportsJournalingKey") }
    public var volumeIsJournaling: Bool? { _get("NSURLVolumeIsJournalingKey") }
    public var volumeSupportsSparseFiles: Bool? { _get("NSURLVolumeSupportsSparseFilesKey") }
    public var volumeSupportsZeroRuns: Bool? { _get("NSURLVolumeSupportsZeroRunsKey") }
    public var volumeSupportsCaseSensitiveNames: Bool? { _get("NSURLVolumeSupportsCaseSensitiveNamesKey") }
    public var volumeSupportsCasePreservedNames: Bool? { _get("NSURLVolumeSupportsCasePreservedNamesKey") }
    public var volumeSupportsRootDirectoryDates: Bool? { _get("NSURLVolumeSupportsRootDirectoryDatesKey") }
    public var volumeSupportsVolumeSizes: Bool? { _get("NSURLVolumeSupportsVolumeSizesKey") }
    public var volumeSupportsRenaming: Bool? { _get("NSURLVolumeSupportsRenamingKey") }
    public var volumeSupportsAdvisoryFileLocking: Bool? { _get("NSURLVolumeSupportsAdvisoryFileLockingKey") }
    public var volumeSupportsExtendedSecurity: Bool? { _get("NSURLVolumeSupportsExtendedSecurityKey") }
    public var volumeIsBrowsable: Bool? { _get("NSURLVolumeIsBrowsableKey") }
    public var volumeMaximumFileSize: Int? { _get("NSURLVolumeMaximumFileSizeKey") }
    public var volumeIsEjectable: Bool? { _get("NSURLVolumeIsEjectableKey") }
    public var volumeIsRemovable: Bool? { _get("NSURLVolumeIsRemovableKey") }
    public var volumeIsInternal: Bool? { _get("NSURLVolumeIsInternalKey") }
    public var volumeIsAutomounted: Bool? { _get("NSURLVolumeIsAutomountedKey") }
    public var volumeIsLocal: Bool? { _get("NSURLVolumeIsLocalKey") }
    public var volumeIsReadOnly: Bool? { _get("NSURLVolumeIsReadOnlyKey") }
    public var volumeCreationDate: Date? { _get("NSURLVolumeCreationDateKey") }
    public var volumeURLForRemounting: URL? { _get("NSURLVolumeURLForRemountingKey") }
    public var volumeUUIDString: String? { _get("NSURLVolumeUUIDStringKey") }
    public var volumeName: String? { get { _get("NSURLVolumeNameKey") } set { _set("NSURLVolumeNameKey", newValue) } }
    public var volumeLocalizedName: String? { _get("NSURLVolumeLocalizedNameKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeIsEncrypted: Bool? { _get("NSURLVolumeIsEncryptedKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeIsRootFileSystem: Bool? { _get("NSURLVolumeIsRootFileSystemKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeSupportsCompression: Bool? { _get("NSURLVolumeSupportsCompressionKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeSupportsFileCloning: Bool? { _get("NSURLVolumeSupportsFileCloningKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeSupportsSwapRenaming: Bool? { _get("NSURLVolumeSupportsSwapRenamingKey") }
    @available(macOS 10.12, iOS 10.0, tvOS 10.0, watchOS 3.0, *)
    public var volumeSupportsExclusiveRenaming: Bool? { _get("NSURLVolumeSupportsExclusiveRenamingKey") }
    @available(macOS 10.13, iOS 11.0, tvOS 11.0, watchOS 4.0, *)
    public var volumeSupportsImmutableFiles: Bool? { _get("NSURLVolumeSupportsImmutableFilesKey") }
    @available(macOS 10.13, iOS 11.0, tvOS 11.0, watchOS 4.0, *)
    public var volumeSupportsAccessPermissions: Bool? { _get("NSURLVolumeSupportsAccessPermissionsKey") }
    @available(macOS 13.3, iOS 16.4, tvOS 16.4, watchOS 9.4, *)
    public var volumeTypeName: String? { _get("NSURLVolumeTypeNameKey") }
    @available(macOS 13.3, iOS 16.4, tvOS 16.4, watchOS 9.4, *)
    public var volumeSubtype: Int? { _get("NSURLVolumeSubtypeKey") }
    @available(macOS 13.3, iOS 16.4, tvOS 16.4, watchOS 9.4, *)
    public var volumeMountFromLocation: String? { _get("NSURLVolumeMountFromLocationKey") }
    /// o mOS não tem iCloud Drive: os itens locais não são ubíquos e o estado de download fica nil, como no macOS
    public var isUbiquitousItem: Bool? { _get("NSURLIsUbiquitousItemKey") }
    public var ubiquitousItemHasUnresolvedConflicts: Bool? { _get("NSURLUbiquitousItemHasUnresolvedConflictsKey") }
    public var ubiquitousItemIsDownloading: Bool? { _get("NSURLUbiquitousItemIsDownloadingKey") }
    public var ubiquitousItemIsUploaded: Bool? { _get("NSURLUbiquitousItemIsUploadedKey") }
    public var ubiquitousItemIsUploading: Bool? { _get("NSURLUbiquitousItemIsUploadingKey") }
    public var ubiquitousItemDownloadingStatus: URLUbiquitousItemDownloadingStatus? { _get("NSURLUbiquitousItemDownloadingStatusKey") }
    public var ubiquitousItemDownloadingError: NSError? { _get("NSURLUbiquitousItemDownloadingErrorKey") }
    public var ubiquitousItemUploadingError: NSError? { _get("NSURLUbiquitousItemUploadingErrorKey") }
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var ubiquitousItemDownloadRequested: Bool? { _get("NSURLUbiquitousItemDownloadRequestedKey") }
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var ubiquitousItemContainerDisplayName: String? { _get("NSURLUbiquitousItemContainerDisplayNameKey") }
    @available(macOS 11.3, iOS 14.5, watchOS 7.4, tvOS 14.5, *)
    public var ubiquitousItemIsExcludedFromSync: Bool? { get { _get("NSURLUbiquitousItemIsExcludedFromSyncKey") } set { _set("NSURLUbiquitousItemIsExcludedFromSyncKey", newValue) } }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var ubiquitousItemIsShared: Bool? { _get("NSURLUbiquitousItemIsSharedKey") }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var ubiquitousSharedItemCurrentUserRole: URLUbiquitousSharedItemRole? { _get("NSURLUbiquitousSharedItemCurrentUserRoleKey") }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var ubiquitousSharedItemCurrentUserPermissions: URLUbiquitousSharedItemPermissions? { _get("NSURLUbiquitousSharedItemCurrentUserPermissionsKey") }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var ubiquitousSharedItemOwnerNameComponents: PersonNameComponents? { _get("NSURLUbiquitousSharedItemOwnerNameComponentsKey") }
    @available(macOS 10.13, iOS 11.0, *)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var ubiquitousSharedItemMostRecentEditorNameComponents: PersonNameComponents? { _get("NSURLUbiquitousSharedItemMostRecentEditorNameComponentsKey") }
    @available(macOS 11.0, iOS 9.0, *)
    public var fileProtection: URLFileProtection? { _get("NSURLFileProtectionKey") }
    public var fileSize: Int? { _get("NSURLFileSizeKey") }
    public var fileAllocatedSize: Int? { _get("NSURLFileAllocatedSizeKey") }
    public var totalFileSize: Int? { _get("NSURLTotalFileSizeKey") }
    public var totalFileAllocatedSize: Int? { _get("NSURLTotalFileAllocatedSizeKey") }
    public var isAliasFile: Bool? { _get("NSURLIsAliasFileKey") }
}

extension URLResourceValues {
    /// o mOS não tem File Provider: os itens locais não têm controles de sincronia (nil, como num volume local do macOS)
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, visionOS 26, *)
    public var ubiquitousItemSupportedSyncControls: NSFileManagerSupportedSyncControls? {
        (_get("NSURLUbiquitousItemSupportedSyncControlsKey") as NSNumber?).map { NSFileManagerSupportedSyncControls(rawValue: $0.uintValue) }
    }
    @available(macOS 26, iOS 26, tvOS 26, watchOS 26, visionOS 26, *)
    public var ubiquitousItemIsSyncPaused: Bool? { _get("NSURLUbiquitousItemIsSyncPausedKey") }
}

extension URL {
    /// os valores pedidos (todos os que o mOS sabe calcular vêm juntos, como cache)
    public func resourceValues(forKeys keys: Set<URLResourceKey>) throws -> URLResourceValues {
        guard isFileURL else { throw CocoaError(.fileReadUnsupportedScheme) }
        let p = path
        let fm = FileManager.default
        var isDir: Bool = false
        guard fm.fileExists(atPath: p, isDirectory: &isDir) || (try? fm.destinationOfSymbolicLink(atPath: p)) != nil else {
            throw CocoaError(.fileReadNoSuchFile)
        }
        var v = URLResourceValues()
        let attrs = (try? fm.attributesOfItem(atPath: p)) ?? [:]
        let type = attrs[.type] as? FileAttributeType
        v._set("NSURLNameKey", lastPathComponent)
        v._set("NSURLLocalizedNameKey", lastPathComponent)
        v._set("_NSURLPathKey", p)
        v._set("NSURLCanonicalPathKey", resolvingSymlinksInPath().path)
        v._set("NSURLIsDirectoryKey", isDir)
        v._set("NSURLIsRegularFileKey", type == .typeRegular || (!isDir && type == nil))
        v._set("NSURLIsSymbolicLinkKey", type == .typeSymbolicLink)
        v._set("NSURLIsAliasFileKey", type == .typeSymbolicLink)
        v._set("NSURLIsPackageKey", isDir && ["app", "bundle", "framework", "plugin"].contains(pathExtension))
        v._set("NSURLIsHiddenKey", lastPathComponent.hasPrefix("."))
        v._set("NSURLIsReadableKey", fm.isReadableFile(atPath: p))
        v._set("NSURLIsWritableKey", fm.isWritableFile(atPath: p))
        v._set("NSURLIsExecutableKey", fm.isExecutableFile(atPath: p))
        v._set("NSURLHasHiddenExtensionKey", false)
        v._set("NSURLIsUbiquitousItemKey", false)
        if let n = attrs[.size] as? Int { v._set("NSURLFileSizeKey", n) }
        else if let n = attrs[.size] as? UInt64 { v._set("NSURLFileSizeKey", Int(n)) }
        if let d = attrs[.creationDate] as? Date { v._set("NSURLCreationDateKey", d) }
        if let d = attrs[.modificationDate] as? Date { v._set("NSURLContentModificationDateKey", d) }
        v._set("NSURLTypeIdentifierKey", isDir ? "public.folder" : _mosUTI(pathExtension))
        if let d = attrs[.modificationDate] as? Date { v._set("NSURLContentAccessDateKey", d) }
        if let n = v.fileSize {
            let alloc = (n + 4095) / 4096 * 4096   // blocos de 4 KiB, como no FAT/HFS+ do mOS
            v._set("NSURLTotalFileSizeKey", n)
            v._set("NSURLFileAllocatedSizeKey", alloc)
            v._set("NSURLTotalFileAllocatedSizeKey", alloc)
        }
        let dev = (attrs[.systemNumber] as? UInt).map(UInt64.init) ?? 0
        let ino = (attrs[.systemFileNumber] as? UInt64) ?? 0
        if ino != 0 { v._set("NSURLFileResourceIdentifierKey", NSNumber(value: (dev << 48) ^ ino)) }
        if ino != 0 { v._set("NSURLFileIdentifierKey", ino) }
        let rtype: URLFileResourceType
        switch type {
        case .typeDirectory?: rtype = .directory
        case .typeRegular?: rtype = .regular
        case .typeSymbolicLink?: rtype = .symbolicLink
        case .typeSocket?: rtype = .socket
        case .typeCharacterSpecial?: rtype = .characterSpecial
        case .typeBlockSpecial?: rtype = .blockSpecial
        default: rtype = isDir ? .directory : .unknown
        }
        v._set("NSURLFileResourceTypeKey", rtype)
        if let n = attrs[.referenceCount] as? Int { v._set("NSURLLinkCountKey", n) }
        else if let n = attrs[.referenceCount] as? UInt { v._set("NSURLLinkCountKey", Int(n)) }
        if let imm = attrs[.immutable] as? Bool { v._set("NSURLIsUserImmutableKey", imm); v._set("NSURLIsSystemImmutableKey", false) }
        v._set("NSURLParentDirectoryURLKey", deletingLastPathComponent())
        v._set("NSURLIsApplicationKey", isDir && pathExtension == "app")
        v._set("NSURLPreferredIOBlockSizeKey", 4096)
        if isDir, let items = try? fm.contentsOfDirectory(atPath: p) { v._set("NSURLDirectoryEntryCountKey", items.count) }
        // o volume: "/" ou o ponto de montagem em /Volumes/<nome> (os discos extras do mOS, como o MOS-APPS)
        let comps = resolvingSymlinksInPath().pathComponents
        let volPath = comps.count >= 3 && comps[1] == "Volumes" ? "/Volumes/" + comps[2] : "/"
        let volURL = URL(fileURLWithPath: volPath, isDirectory: true)
        v._set("NSURLVolumeURLKey", volURL)
        v._set("NSURLIsVolumeKey", resolvingSymlinksInPath().path == volPath)
        let volName = volPath == "/" ? "mOS" : comps[2]
        v._set("NSURLVolumeNameKey", volName)
        v._set("NSURLVolumeLocalizedNameKey", volName)
        v._set("NSURLVolumeIsLocalKey", true)
        v._set("NSURLVolumeIsReadOnlyKey", !fm.isWritableFile(atPath: volPath))
        v._set("NSURLVolumeIsRootFileSystemKey", volPath == "/")
        v._set("NSURLVolumeIsInternalKey", volPath == "/")
        if let fs = try? fm.attributesOfFileSystem(forPath: p) {
            let total = (fs[.systemSize] as? UInt64) ?? (fs[.systemSize] as? Int).map(UInt64.init)
            let free = (fs[.systemFreeSize] as? UInt64) ?? (fs[.systemFreeSize] as? Int).map(UInt64.init)
            if let total { v._set("NSURLVolumeTotalCapacityKey", Int(clamping: total)) }
            if let free {
                v._set("NSURLVolumeAvailableCapacityKey", Int(clamping: free))
                v._set("NSURLVolumeAvailableCapacityForImportantUsageKey", Int64(clamping: free))
            }
        }
        // os valores temporários de setTemporaryResourceValue(_:forKey:) valem por cima dos lidos do disco
        for (k, val) in _MOSTemporaryResourceValues.values(for: self) { v._keys.insert(k); v._values[k] = val }
        return v
    }

    /// para URL de arquivo: verdadeiro se o item existe; senão lança o erro de leitura do Cocoa
    public func checkResourceIsReachable() throws -> Bool {
        guard isFileURL else { throw CocoaError(.fileReadUnsupportedScheme) }
        if FileManager.default.fileExists(atPath: path) { return true }
        throw CocoaError(.fileReadNoSuchFile, userInfo: [NSURLErrorKey: self])
    }

    /// o mOS ainda não guarda atributos extras (extensão oculta, datas): aceita e não muda nada
    public mutating func setResourceValues(_ values: URLResourceValues) throws {
        guard isFileURL else { throw CocoaError(.fileWriteUnsupportedScheme) }
    }

    public mutating func removeCachedResourceValue(forKey key: URLResourceKey) {}
    public mutating func removeAllCachedResourceValues() {}

    public static func resourceValues(forKeys keys: Set<URLResourceKey>, fromBookmarkData data: Data) -> URLResourceValues? {
        guard let u = _mosURLFromBookmark(data) else { return nil }
        return try? u.resourceValues(forKeys: keys)
    }

    public init(resolvingBookmarkData data: __shared Data, options: BookmarkResolutionOptions = [], relativeTo url: __shared URL? = nil,
                bookmarkDataIsStale: inout Bool) throws {
        guard let u = URL._mosURLFromBookmark(data) else { throw CocoaError(.fileReadCorruptFile) }
        bookmarkDataIsStale = false
        self = u
    }

    public init(resolvingAliasFileAt url: __shared URL, options: BookmarkResolutionOptions = []) throws {
        self = url.resolvingSymlinksInPath()
    }

    public func bookmarkData(options: BookmarkCreationOptions = [], includingResourceValuesForKeys keys: Set<URLResourceKey>? = nil,
                             relativeTo url: URL? = nil) throws -> Data {
        guard isFileURL else { throw CocoaError(.fileReadUnsupportedScheme) }
        return Data(("mos-bookmark:" + path).utf8)
    }

    public func startAccessingSecurityScopedResource() -> Bool { true }
    public func stopAccessingSecurityScopedResource() {}

    internal static func _mosURLFromBookmark(_ data: Data) -> URL? {
        let s = String(decoding: data, as: UTF8.self)
        guard s.hasPrefix("mos-bookmark:") else { return nil }
        return URL(fileURLWithPath: String(s.dropFirst("mos-bookmark:".count)))
    }
}

/// identificador de tipo pela extensão (o mínimo; o UTType do libSystem é a fonte completa)
fileprivate func _mosUTI(_ ext: String) -> String {
    switch ext.lowercased() {
    case "txt", "text": return "public.plain-text"
    case "sql": return "public.sql"
    case "csv": return "public.comma-separated-values-text"
    case "json": return "public.json"
    case "png": return "public.png"
    case "jpg", "jpeg": return "public.jpeg"
    case "pdf": return "com.adobe.pdf"
    case "html", "htm": return "public.html"
    case "app": return "com.apple.application-bundle"
    case "": return "public.data"
    default: return "public.data"
    }
}

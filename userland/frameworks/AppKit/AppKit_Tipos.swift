// mOS — tipos Swift do AppKit do macOS 15 a 26 que não dependem de outra parte do overlay: direções e cursores de
// redimensionamento (NSHorizontalDirection, NSCursor.FrameResizeDirection), códigos de erro do AppKit no CocoaError,
// NSItemBadge, sugestões de campo de texto (NSSuggestionItem, NSTextSuggestionsDelegate), as invalidações
// combinadas do @Invalidating, @NSWindowController.WindowLoading, NSAppKitVersion, NSScreen e o preenchimento de
// listas de retângulos. As declarações seguem o AppKit.swiftinterface do SDK; os corpos chamam o AppKit do libSystem.mos.

import Foundation

// MARK: - direções

@frozen public enum NSHorizontalDirection: Int8, CaseIterable, Codable {
    case left
    case right

    /// Um conjunto de direções; os bits são os de NSHorizontalDirections do Objective-C (1 << 0, 1 << 1).
    @frozen public struct Set: OptionSet, Equatable, Hashable {
        public typealias Element = NSHorizontalDirection.Set
        public typealias RawValue = Int8
        public let rawValue: Int8
        public init(rawValue: Int8) { self.rawValue = rawValue }
        public static let left = Set(rawValue: 1 << 0)
        public static let right = Set(rawValue: 1 << 1)
        public static let all: Set = [.left, .right]
        public init(_ direction: NSHorizontalDirection) { self.init(rawValue: 1 << direction.rawValue) }
    }
}

extension NSHorizontalDirection.Set {
    public func contains(_ member: NSHorizontalDirection) -> Bool { contains(Self(member)) }
    @discardableResult
    public mutating func insert(_ newMember: __owned NSHorizontalDirection) -> (inserted: Bool, memberAfterInsert: NSHorizontalDirection) {
        let r = insert(Self(newMember))
        return (r.inserted, newMember)
    }
    @discardableResult
    public mutating func remove(_ member: NSHorizontalDirection) -> NSHorizontalDirection? { remove(Self(member)) == nil ? nil : member }
    @discardableResult
    public mutating func update(with newMember: __owned NSHorizontalDirection) -> NSHorizontalDirection? { update(with: Self(newMember)) == nil ? nil : newMember }
}

extension NSHorizontalDirection {
    /// A direção do começo da linha: esquerda da esquerda para a direita, direita no sentido contrário.
    public static func leading(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSHorizontalDirection {
        layoutDirection == .rightToLeft ? .right : .left
    }
    public static func trailing(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSHorizontalDirection {
        layoutDirection == .rightToLeft ? .left : .right
    }
}

@frozen public enum NSVerticalDirection: Int8, CaseIterable, Codable {
    case up
    case down

    /// Um conjunto de direções; os bits são os de NSVerticalDirections do Objective-C (1 << 0, 1 << 1).
    @frozen public struct Set: OptionSet, Equatable, Hashable {
        public typealias Element = NSVerticalDirection.Set
        public typealias RawValue = Int8
        public let rawValue: Int8
        public init(rawValue: Int8) { self.rawValue = rawValue }
        public static let up = Set(rawValue: 1 << 0)
        public static let down = Set(rawValue: 1 << 1)
        public static let all: Set = [.up, .down]
        public init(_ direction: NSVerticalDirection) { self.init(rawValue: 1 << direction.rawValue) }
    }
}

extension NSVerticalDirection.Set {
    public func contains(_ member: NSVerticalDirection) -> Bool { contains(Self(member)) }
    @discardableResult
    public mutating func insert(_ newMember: __owned NSVerticalDirection) -> (inserted: Bool, memberAfterInsert: NSVerticalDirection) {
        let r = insert(Self(newMember))
        return (r.inserted, newMember)
    }
    @discardableResult
    public mutating func remove(_ member: NSVerticalDirection) -> NSVerticalDirection? { remove(Self(member)) == nil ? nil : member }
    @discardableResult
    public mutating func update(with newMember: __owned NSVerticalDirection) -> NSVerticalDirection? { update(with: Self(newMember)) == nil ? nil : newMember }
}

// MARK: - cursores de redimensionamento (appkit_cursor.c)

extension NSCursor {
    public class func columnResize(directions: NSHorizontalDirection.Set) -> NSCursor {
        __mosColumnResize(directions: UInt(directions.rawValue))
    }
    public class func rowResize(directions: NSVerticalDirection.Set) -> NSCursor {
        __mosRowResize(directions: UInt(directions.rawValue))
    }

    public enum FrameResizeDirection: Int8, CaseIterable {
        case inward
        case outward

        /// Os bits são os de NSCursorFrameResizeDirections (Inward 1 << 0, Outward 1 << 1).
        public struct Set: OptionSet, Equatable, Hashable {
            public typealias Element = FrameResizeDirection.Set
            public typealias RawValue = Int8
            public let rawValue: Int8
            public init(rawValue: Int8) { self.rawValue = rawValue }
            public static let inward = Set(rawValue: 1 << 0)
            public static let outward = Set(rawValue: 1 << 1)
            public static let all: Set = [.inward, .outward]
            public init(_ direction: FrameResizeDirection) { self.init(rawValue: 1 << direction.rawValue) }
        }
    }

    public class func frameResize(position: FrameResizePosition, directions: FrameResizeDirection.Set) -> NSCursor {
        __mosFrameResize(position: position, directions: UInt(directions.rawValue))
    }
}

extension NSCursor.FrameResizeDirection.Set {
    public func contains(_ member: NSCursor.FrameResizeDirection) -> Bool { contains(Self(member)) }
    @discardableResult
    public mutating func insert(_ newMember: __owned NSCursor.FrameResizeDirection) -> (inserted: Bool, memberAfterInsert: NSCursor.FrameResizeDirection) {
        let r = insert(Self(newMember))
        return (r.inserted, newMember)
    }
    @discardableResult
    public mutating func remove(_ member: NSCursor.FrameResizeDirection) -> NSCursor.FrameResizeDirection? {
        remove(Self(member)) == nil ? nil : member
    }
    @discardableResult
    public mutating func update(with newMember: __owned NSCursor.FrameResizeDirection) -> NSCursor.FrameResizeDirection? {
        update(with: Self(newMember)) == nil ? nil : newMember
    }
}

extension NSCursor.FrameResizePosition: CaseIterable {
    public static var allCases: [NSCursor.FrameResizePosition] {
        [.top, .left, .bottom, .right, .topLeft, .topRight, .bottomLeft, .bottomRight]
    }
}

extension NSCursor.FrameResizePosition {
    public static func leading(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .right : .left
    }
    public static func trailing(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .left : .right
    }
    public static func topLeading(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .topRight : .topLeft
    }
    public static func topTrailing(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .topLeft : .topRight
    }
    public static func bottomLeading(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .bottomRight : .bottomLeft
    }
    public static func bottomTrailing(relativeTo layoutDirection: NSUserInterfaceLayoutDirection) -> NSCursor.FrameResizePosition {
        layoutDirection == .rightToLeft ? .bottomLeft : .bottomRight
    }
}

// MARK: - CocoaError: os códigos do AppKit em NSCocoaErrorDomain (AppKitErrors.h)

extension CocoaError.Code {
    public static var textReadInapplicableDocumentType: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    public static var textWriteInapplicableDocumentType: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    public static var serviceApplicationNotFound: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    public static var serviceApplicationLaunchFailed: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    public static var serviceRequestTimedOut: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    public static var serviceInvalidPasteboardData: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    public static var serviceMalformedServiceDictionary: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    public static var serviceMiscellaneousError: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    public static var sharingServiceNotConfigured: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
    public static var fontAssetDownloadError: CocoaError.Code { CocoaError.Code(rawValue: 66304) }
}

extension CocoaError.Code {
    @available(*, deprecated, renamed: "textReadInapplicableDocumentType")
    public static var textReadInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    @available(*, deprecated, renamed: "textWriteInapplicableDocumentType")
    public static var textWriteInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    @available(*, deprecated, renamed: "serviceApplicationNotFound")
    public static var serviceApplicationNotFoundError: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    @available(*, deprecated, renamed: "serviceApplicationLaunchFailed")
    public static var serviceApplicationLaunchFailedError: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    @available(*, deprecated, renamed: "serviceRequestTimedOut")
    public static var serviceRequestTimedOutError: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    @available(*, deprecated, renamed: "serviceInvalidPasteboardData")
    public static var serviceInvalidPasteboardDataError: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    @available(*, deprecated, renamed: "serviceMalformedServiceDictionary")
    public static var serviceMalformedServiceDictionaryError: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    @available(*, deprecated, renamed: "serviceMiscellaneousError")
    public static var serviceMiscellaneous: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    @available(*, deprecated, renamed: "sharingServiceNotConfigured")
    public static var sharingServiceNotConfiguredError: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
}

extension CocoaError {
    public static var textReadInapplicableDocumentType: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    public static var textWriteInapplicableDocumentType: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    public static var serviceApplicationNotFound: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    public static var serviceApplicationLaunchFailed: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    public static var serviceRequestTimedOut: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    public static var serviceInvalidPasteboardData: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    public static var serviceMalformedServiceDictionary: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    public static var serviceMiscellaneous: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    public static var sharingServiceNotConfigured: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
    public static var fontAssetDownloadError: CocoaError.Code { CocoaError.Code(rawValue: 66304) }
}

extension CocoaError {
    @available(*, deprecated, renamed: "textReadInapplicableDocumentType")
    public static var textReadInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    @available(*, deprecated, renamed: "textWriteInapplicableDocumentType")
    public static var textWriteInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    @available(*, deprecated, renamed: "serviceApplicationNotFound")
    public static var serviceApplicationNotFoundError: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    @available(*, deprecated, renamed: "serviceApplicationLaunchFailed")
    public static var serviceApplicationLaunchFailedError: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    @available(*, deprecated, renamed: "serviceRequestTimedOut")
    public static var serviceRequestTimedOutError: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    @available(*, deprecated, renamed: "serviceInvalidPasteboardData")
    public static var serviceInvalidPasteboardDataError: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    @available(*, deprecated, renamed: "serviceMalformedServiceDictionary")
    public static var serviceMalformedServiceDictionaryError: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    @available(*, deprecated, renamed: "serviceMiscellaneous")
    public static var serviceMiscellaneousError: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    @available(*, deprecated, renamed: "sharingServiceNotConfigured")
    public static var sharingServiceNotConfiguredError: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
}

extension CocoaError {
    @available(*, deprecated, renamed: "textReadInapplicableDocumentType")
    public static var TextReadInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    @available(*, deprecated, renamed: "textWriteInapplicableDocumentType")
    public static var TextWriteInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    @available(*, deprecated, renamed: "serviceApplicationNotFound")
    public static var ServiceApplicationNotFoundError: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    @available(*, deprecated, renamed: "serviceApplicationLaunchFailed")
    public static var ServiceApplicationLaunchFailedError: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    @available(*, deprecated, renamed: "serviceRequestTimedOut")
    public static var ServiceRequestTimedOutError: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    @available(*, deprecated, renamed: "serviceInvalidPasteboardData")
    public static var ServiceInvalidPasteboardDataError: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    @available(*, deprecated, renamed: "serviceMalformedServiceDictionary")
    public static var ServiceMalformedServiceDictionaryError: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    @available(*, deprecated, renamed: "serviceMiscellaneous")
    public static var ServiceMiscellaneousError: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    @available(*, deprecated, renamed: "sharingServiceNotConfigured")
    public static var SharingServiceNotConfiguredError: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
}

extension CocoaError.Code {
    @available(*, deprecated, renamed: "textReadInapplicableDocumentType")
    public static var TextReadInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 65806) }
    @available(*, deprecated, renamed: "textWriteInapplicableDocumentType")
    public static var TextWriteInapplicableDocumentTypeError: CocoaError.Code { CocoaError.Code(rawValue: 66062) }
    @available(*, deprecated, renamed: "serviceApplicationNotFound")
    public static var ServiceApplicationNotFoundError: CocoaError.Code { CocoaError.Code(rawValue: 66560) }
    @available(*, deprecated, renamed: "serviceApplicationLaunchFailed")
    public static var ServiceApplicationLaunchFailedError: CocoaError.Code { CocoaError.Code(rawValue: 66561) }
    @available(*, deprecated, renamed: "serviceRequestTimedOut")
    public static var ServiceRequestTimedOutError: CocoaError.Code { CocoaError.Code(rawValue: 66562) }
    @available(*, deprecated, renamed: "serviceInvalidPasteboardData")
    public static var ServiceInvalidPasteboardDataError: CocoaError.Code { CocoaError.Code(rawValue: 66563) }
    @available(*, deprecated, renamed: "serviceMalformedServiceDictionary")
    public static var ServiceMalformedServiceDictionaryError: CocoaError.Code { CocoaError.Code(rawValue: 66564) }
    @available(*, deprecated, renamed: "serviceMiscellaneous")
    public static var ServiceMiscellaneousError: CocoaError.Code { CocoaError.Code(rawValue: 66800) }
    @available(*, deprecated, renamed: "sharingServiceNotConfigured")
    public static var SharingServiceNotConfiguredError: CocoaError.Code { CocoaError.Code(rawValue: 67072) }
}

extension CocoaError {
    /// Faixas inclusivas de AppKitErrors.h (NSServiceErrorMinimum...NSServiceErrorMaximum e as outras).
    public var isServiceError: Bool { (66560...66817).contains(code.rawValue) }
    public var isSharingServiceError: Bool { (67072...67327).contains(code.rawValue) }
    public var isTextReadWriteError: Bool { (65792...66303).contains(code.rawValue) }
    public var isFontError: Bool { (66304...66335).contains(code.rawValue) }
}

// MARK: - NSAppKitVersion

extension NSAppKitVersion: _AppKitKitNumericRawRepresentable {}

extension NSAppKitVersion {
    @available(*, deprecated, renamed: "macOS10_14")
    public static var number10_14: NSAppKitVersion { NSAppKitVersion(rawValue: 1671) }
    @available(*, deprecated, renamed: "macOS10_14_1")
    public static var number10_14_1: NSAppKitVersion { NSAppKitVersion(rawValue: 1671.1) }
    @available(*, deprecated, renamed: "macOS10_14_2")
    public static var number10_14_2: NSAppKitVersion { NSAppKitVersion(rawValue: 1671.2) }
    @available(*, deprecated, renamed: "macOS10_14_3")
    public static var number10_14_3: NSAppKitVersion { NSAppKitVersion(rawValue: 1671.3) }
    @available(*, deprecated, renamed: "macOS10_14_4")
    public static var number10_14_4: NSAppKitVersion { NSAppKitVersion(rawValue: 1671.4) }
    @available(*, deprecated, renamed: "macOS10_14_5")
    public static var number10_14_5: NSAppKitVersion { NSAppKitVersion(rawValue: 1671.5) }
    @available(*, deprecated, renamed: "macOS10_15")
    public static var number10_15: NSAppKitVersion { NSAppKitVersion(rawValue: 1894) }
}

// MARK: - NSScreen

extension NSScreen {
    /// As áreas da tela ao lado da câmera embutida na borda de cima. As telas do mOS não têm esse recorte: nil, como
    /// no macOS para uma tela sem ele.
    public var auxiliaryTopLeftArea: CGRect? { nil }
    public var auxiliaryTopRightArea: CGRect? { nil }

    /// O CGDirectDisplayID da tela: o "NSScreenNumber" de deviceDescription (cgdisplay.c).
    public var cgDirectDisplayID: UInt32? {
        (deviceDescription.object(forKey: "NSScreenNumber" as NSString) as? NSNumber)?.unsignedIntValue
    }
}

// MARK: - preenchimento e recorte de listas de retângulos (NSRectFillList..., NSRectClipList)

extension Sequence where Element == CGRect {
    public func fill(using operation: NSCompositingOperation = .sourceOver) {
        let rects = Array(self)
        rects.withUnsafeBufferPointer { b in
            if let p = b.baseAddress { NSRectFillListUsingOperation(p, b.count, operation) }
        }
    }
    public func clip() {
        let rects = Array(self)
        rects.withUnsafeBufferPointer { b in
            if let p = b.baseAddress { NSRectClipList(p, b.count) }
        }
    }
}

extension Sequence where Element == (CGRect, gray: CGFloat) {
    /// Cada retângulo com o seu tom de cinza (0 preto, 1 branco).
    public func fill(using operation: NSCompositingOperation = .sourceOver) {
        let pairs = Array(self)
        let rects = pairs.map { $0.0 }
        let colors = pairs.map { NSColor(white: $0.gray, alpha: 1) }
        rects.withUnsafeBufferPointer { r in
            colors.withUnsafeBufferPointer { c in
                if let rp = r.baseAddress, let cp = c.baseAddress { NSRectFillListWithColorsUsingOperation(rp, cp, r.count, operation) }
            }
        }
    }
}

extension Sequence where Element == (CGRect, NSColor) {
    public func fill(using operation: NSCompositingOperation = .sourceOver) {
        let pairs = Array(self)
        let rects = pairs.map { $0.0 }
        let colors = pairs.map { $0.1 }
        rects.withUnsafeBufferPointer { r in
            colors.withUnsafeBufferPointer { c in
                if let rp = r.baseAddress, let cp = c.baseAddress { NSRectFillListWithColorsUsingOperation(rp, cp, r.count, operation) }
            }
        }
    }
}

// MARK: - NSMenuItem.sectionHeader(withTitle:) (o nome antigo)

extension NSMenuItem {
    @available(*, deprecated, renamed: "sectionHeader(title:)")
    public static func sectionHeader(withTitle title: String) -> NSMenuItem { sectionHeader(title: title) }
}

// MARK: - @Invalidating com várias invalidações

extension NSView.Invalidations {
    /// Duas invalidações feitas em ordem; as de 3 a 10 argumentos do @Invalidating se aninham nela.
    public struct Tuple<Invalidation1, Invalidation2>: NSViewInvalidating
        where Invalidation1: NSViewInvalidating, Invalidation2: NSViewInvalidating {
        internal let _first: Invalidation1
        internal let _second: Invalidation2
        public init(_ invalidation1: Invalidation1, _ invalidation2: Invalidation2) {
            _first = invalidation1
            _second = invalidation2
        }
        public func invalidate(view: NSView) {
            _first.invalidate(view: view)
            _second.invalidate(view: view)
        }
    }
}

extension NSView.Invalidating {
    public init<InvalidationType1, InvalidationType2>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2)
        where InvalidationType == NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(invalidation1, invalidation2)
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, InvalidationType3>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), invalidation3)
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4))
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, InvalidationType5>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), invalidation5)
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5, InvalidationType6>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5, _ invalidation6: InvalidationType6)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, NSView.Invalidations.Tuple<InvalidationType5, InvalidationType6>>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating, InvalidationType6: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), NSView.Invalidations.Tuple(invalidation5, invalidation6))
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5, InvalidationType6, InvalidationType7>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5, _ invalidation6: InvalidationType6, _ invalidation7: InvalidationType7)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType5, InvalidationType6>, InvalidationType7>>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating, InvalidationType6: NSViewInvalidating, InvalidationType7: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation5, invalidation6), invalidation7))
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5, InvalidationType6, InvalidationType7, InvalidationType8>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5, _ invalidation6: InvalidationType6, _ invalidation7: InvalidationType7, _ invalidation8: InvalidationType8)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType5, InvalidationType6>, NSView.Invalidations.Tuple<InvalidationType7, InvalidationType8>>>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating, InvalidationType6: NSViewInvalidating, InvalidationType7: NSViewInvalidating, InvalidationType8: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation5, invalidation6), NSView.Invalidations.Tuple(invalidation7, invalidation8)))
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5, InvalidationType6, InvalidationType7, InvalidationType8, InvalidationType9>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5, _ invalidation6: InvalidationType6, _ invalidation7: InvalidationType7, _ invalidation8: InvalidationType8, _ invalidation9: InvalidationType9)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType5, InvalidationType6>, NSView.Invalidations.Tuple<InvalidationType7, InvalidationType8>>>, InvalidationType9>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating, InvalidationType6: NSViewInvalidating, InvalidationType7: NSViewInvalidating, InvalidationType8: NSViewInvalidating, InvalidationType9: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation5, invalidation6), NSView.Invalidations.Tuple(invalidation7, invalidation8))), invalidation9)
    }
    public init<InvalidationType1, InvalidationType2, InvalidationType3, InvalidationType4, InvalidationType5, InvalidationType6, InvalidationType7, InvalidationType8, InvalidationType9, InvalidationType10>(wrappedValue: Value, _ invalidation1: InvalidationType1, _ invalidation2: InvalidationType2, _ invalidation3: InvalidationType3, _ invalidation4: InvalidationType4, _ invalidation5: InvalidationType5, _ invalidation6: InvalidationType6, _ invalidation7: InvalidationType7, _ invalidation8: InvalidationType8, _ invalidation9: InvalidationType9, _ invalidation10: InvalidationType10)
        where InvalidationType == NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType1, InvalidationType2>, NSView.Invalidations.Tuple<InvalidationType3, InvalidationType4>>, NSView.Invalidations.Tuple<NSView.Invalidations.Tuple<InvalidationType5, InvalidationType6>, NSView.Invalidations.Tuple<InvalidationType7, InvalidationType8>>>, NSView.Invalidations.Tuple<InvalidationType9, InvalidationType10>>, InvalidationType1: NSViewInvalidating, InvalidationType2: NSViewInvalidating, InvalidationType3: NSViewInvalidating, InvalidationType4: NSViewInvalidating, InvalidationType5: NSViewInvalidating, InvalidationType6: NSViewInvalidating, InvalidationType7: NSViewInvalidating, InvalidationType8: NSViewInvalidating, InvalidationType9: NSViewInvalidating, InvalidationType10: NSViewInvalidating {
        _value = wrappedValue
        _invalidation = NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation1, invalidation2), NSView.Invalidations.Tuple(invalidation3, invalidation4)), NSView.Invalidations.Tuple(NSView.Invalidations.Tuple(invalidation5, invalidation6), NSView.Invalidations.Tuple(invalidation7, invalidation8))), NSView.Invalidations.Tuple(invalidation9, invalidation10))
    }
}

// MARK: - @NSViewController.ViewLoading com valor inicial, @NSWindowController.WindowLoading

extension NSViewController.ViewLoading {
    public init(wrappedValue: Value) { self.init(); _stored = wrappedValue }
}

extension NSWindowController {
    /// Property wrapper para outlets e valores que só existem depois de a janela carregar: ler carrega a janela.
    @propertyWrapper
    public struct WindowLoading<Value> {
        internal var _stored: Value?

        public init() { _stored = nil }
        public init(wrappedValue: Value) { _stored = wrappedValue }

        @available(*, unavailable, message: "@NSWindowController.WindowLoading só vale em propriedades de um NSWindowController")
        public var wrappedValue: Value {
            get { fatalError("@NSWindowController.WindowLoading só vale em propriedades de um NSWindowController") }
            set { fatalError("@NSWindowController.WindowLoading só vale em propriedades de um NSWindowController") }
        }

        public static subscript<EnclosingSelf: NSWindowController>(
            _enclosingInstance observed: EnclosingSelf,
            wrapped wrappedKeyPath: ReferenceWritableKeyPath<EnclosingSelf, Value>,
            storage storageKeyPath: ReferenceWritableKeyPath<EnclosingSelf, WindowLoading<Value>>
        ) -> Value {
            get {
                _ = observed.window   // como no macOS: ler a janela a carrega (loadWindow, windowDidLoad)
                guard let value = observed[keyPath: storageKeyPath]._stored else {
                    fatalError("@NSWindowController.WindowLoading: o valor não foi definido ao carregar a janela")
                }
                return value
            }
            set { observed[keyPath: storageKeyPath]._stored = newValue }
        }
    }
}

// MARK: - NSItemBadge, NSToolbarItem.badge

/// O selo de um item de barra de ferramentas: um número, um texto ou só o indicador.
public struct NSItemBadge: Equatable {
    internal enum _Kind: Equatable { case indicator, count(Int), text(String) }
    internal var _kind: _Kind
    @_spi(AppKitInterno) public var foregroundColor: NSColor?
    @_spi(AppKitInterno) public var backgroundColor: NSColor?

    internal init(_kind: _Kind) { self._kind = _kind }
    @_spi(AppKitInterno) public init(count: Int) { self.init(_kind: .count(count)) }
    @_spi(AppKitInterno) public init(text: String) { self.init(_kind: .text(text)) }

    public static func count(_ count: Int) -> NSItemBadge { NSItemBadge(count: count) }
    public static func text(_ text: String) -> NSItemBadge { NSItemBadge(text: text) }
    public static var indicator: NSItemBadge = NSItemBadge(_kind: .indicator)

    /// O texto mostrado: o número em decimal, o texto, ou vazio no indicador.
    public var text: String {
        switch _kind {
        case .indicator: return ""
        case .count(let n): return String(n)
        case .text(let t): return t
        }
    }
    @_spi(AppKitInterno) public var stringValue: String { text }

    public static func == (lhs: NSItemBadge, rhs: NSItemBadge) -> Bool {
        lhs._kind == rhs._kind && lhs.foregroundColor == rhs.foregroundColor && lhs.backgroundColor == rhs.backgroundColor
    }
}

/// Caixa ObjC para guardar um valor Swift como objeto associado.
internal final class _AKCaixa<T>: NSObject {
    let valor: T
    init(_ valor: T) { self.valor = valor }
}

private var _akChaveSelo: UInt8 = 0

extension NSToolbarItem {
    /// O selo do item. A barra de ferramentas do libSystem não desenha selos: o valor fica guardado no item (objeto
    /// associado) e volta na leitura.
    public var badge: NSItemBadge? {
        get { (__mos_ak_assoc_get(self, &_akChaveSelo) as? _AKCaixa<NSItemBadge>)?.valor }
        set { __mos_ak_assoc_set(self, &_akChaveSelo, newValue.map { _AKCaixa($0) }) }
    }
}

// MARK: - sugestões de campo de texto (macOS 15)

public struct NSSuggestionItem<SuggestionItemType> {
    public var representedValue: SuggestionItemType
    public var attributedTitle: AttributedString
    public var attributedSecondaryTitle: AttributedString?
    public var toolTip: String?
    public var image: NSImage?

    public var title: String {
        get { String(attributedTitle.characters) }
        set { attributedTitle = AttributedString(newValue) }
    }
    public var secondaryTitle: String? {
        get { attributedSecondaryTitle.map { String($0.characters) } }
        set { attributedSecondaryTitle = newValue.map { AttributedString($0) } }
    }

    public init(representedValue: SuggestionItemType, title: String) {
        self.init(representedValue: representedValue, attributedTitle: AttributedString(title))
    }
    public init(representedValue: SuggestionItemType, attributedTitle: AttributedString) {
        self.representedValue = representedValue
        self.attributedTitle = attributedTitle
    }
}

extension NSSuggestionItem: Equatable where SuggestionItemType: Equatable {
    public static func == (lhs: NSSuggestionItem<SuggestionItemType>, rhs: NSSuggestionItem<SuggestionItemType>) -> Bool {
        lhs.representedValue == rhs.representedValue && lhs.attributedTitle == rhs.attributedTitle
            && lhs.attributedSecondaryTitle == rhs.attributedSecondaryTitle && lhs.toolTip == rhs.toolTip && lhs.image == rhs.image
    }
}

extension NSSuggestionItem: Hashable where SuggestionItemType: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(representedValue)
        hasher.combine(attributedTitle)
        hasher.combine(attributedSecondaryTitle)
        hasher.combine(toolTip)
    }
}

public struct NSSuggestionItemSection<SuggestionItemType> {
    public typealias Item = NSSuggestionItem<SuggestionItemType>
    public var title: String?
    public var items: [Item]
    public init(title: String?, items: [Item]) {
        self.title = title
        self.items = items
    }
    public init(items: [Item]) { self.init(title: nil, items: items) }
}

extension NSSuggestionItemSection: Equatable where SuggestionItemType: Equatable {
    public static func == (a: NSSuggestionItemSection<SuggestionItemType>, b: NSSuggestionItemSection<SuggestionItemType>) -> Bool {
        a.title == b.title && a.items == b.items
    }
}

extension NSSuggestionItemSection: Hashable where SuggestionItemType: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(title)
        hasher.combine(items)
    }
}

public struct NSSuggestionItemResponse<SuggestionItemType> {
    public typealias Item = NSSuggestionItem<SuggestionItemType>
    public typealias ItemSection = NSSuggestionItemSection<SuggestionItemType>

    public enum Phase: Equatable, Hashable {
        case intermediate
        case final
    }
    public enum Highlight: Equatable, Hashable {
        case automatic
        case firstSelectableItem
    }

    public var itemSections: [ItemSection]
    public var phase: Phase = .final
    public var preferredHighlight: Highlight = .automatic

    public init(itemSections: [ItemSection]) { self.itemSections = itemSections }
    public init(items: [Item]) { self.init(itemSections: [ItemSection(items: items)]) }
    public init() { self.init(itemSections: []) }
}

extension NSSuggestionItemResponse: Equatable where SuggestionItemType: Equatable {
    public static func == (a: NSSuggestionItemResponse<SuggestionItemType>, b: NSSuggestionItemResponse<SuggestionItemType>) -> Bool {
        a.itemSections == b.itemSections && a.phase == b.phase && a.preferredHighlight == b.preferredHighlight
    }
}

extension NSSuggestionItemResponse: Hashable where SuggestionItemType: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(itemSections)
        hasher.combine(phase)
        hasher.combine(preferredHighlight)
    }
}

@MainActor
public protocol NSTextSuggestionsDelegate<SuggestionItemType>: AnyObject {
    associatedtype SuggestionItemType
    typealias Item = NSSuggestionItem<SuggestionItemType>
    typealias ItemSection = NSSuggestionItemSection<SuggestionItemType>
    typealias ItemResponse = NSSuggestionItemResponse<SuggestionItemType>

    func textField(_ textField: NSTextField, provideUpdatedSuggestions responseHandler: @escaping (ItemResponse) -> Void)
    func textField(_ textField: NSTextField, textCompletionFor item: Item) -> String?
    func textField(_ textField: NSTextField, didSelect item: Item)
    /// Requisito SPI do macOS 27 (só no .tbd, fora da interface pública): o clique no botão à direita do cabeçalho de
    /// uma seção. Devolve se tratou o clique. O mOS não desenha esse botão e nunca chama o método.
    func _textField(_ textField: NSTextField, didSelectTrailingHeaderButtonFor section: ItemSection) -> Bool
}

extension NSTextSuggestionsDelegate {
    /// Sem completar o texto (o padrão documentado).
    public func textField(_ textField: NSTextField, textCompletionFor item: Item) -> String? { nil }
    public func textField(_ textField: NSTextField, didSelect item: Item) {}
    /// Por padrão o clique não é tratado.
    public func _textField(_ textField: NSTextField, didSelectTrailingHeaderButtonFor section: ItemSection) -> Bool { false }
}

/// Duas fontes de sugestões em sequência: as seções da primeira e depois as da segunda. A resposta combinada é final
/// quando as duas são; o realce preferido é o da primeira. Escolher ou completar um item vai para a fonte que o deu.
@MainActor
internal final class _AKSugestoesJuntas<A: NSTextSuggestionsDelegate, B: NSTextSuggestionsDelegate, T: Hashable>: NSTextSuggestionsDelegate {
    typealias SuggestionItemType = T
    let a: A, b: B
    let deA: (NSSuggestionItem<A.SuggestionItemType>) -> NSSuggestionItem<T>
    let deB: (NSSuggestionItem<B.SuggestionItemType>) -> NSSuggestionItem<T>
    let paraA: (NSSuggestionItem<T>) -> NSSuggestionItem<A.SuggestionItemType>?
    let paraB: (NSSuggestionItem<T>) -> NSSuggestionItem<B.SuggestionItemType>?
    var ultimaA: NSSuggestionItemResponse<T>?
    var ultimaB: NSSuggestionItemResponse<T>?

    init(_ a: A, _ b: B,
         deA: @escaping (NSSuggestionItem<A.SuggestionItemType>) -> NSSuggestionItem<T>,
         deB: @escaping (NSSuggestionItem<B.SuggestionItemType>) -> NSSuggestionItem<T>,
         paraA: @escaping (NSSuggestionItem<T>) -> NSSuggestionItem<A.SuggestionItemType>?,
         paraB: @escaping (NSSuggestionItem<T>) -> NSSuggestionItem<B.SuggestionItemType>?) {
        self.a = a; self.b = b; self.deA = deA; self.deB = deB; self.paraA = paraA; self.paraB = paraB
    }

    private func converter<S>(_ r: NSSuggestionItemResponse<S>, _ f: (NSSuggestionItem<S>) -> NSSuggestionItem<T>) -> NSSuggestionItemResponse<T> {
        var out = NSSuggestionItemResponse<T>(itemSections: r.itemSections.map { NSSuggestionItemSection(title: $0.title, items: $0.items.map(f)) })
        // Phase e Highlight são aninhados no tipo genérico: os de <S> e os de <T> são tipos distintos
        out.phase = r.phase == .final ? .final : .intermediate
        out.preferredHighlight = r.preferredHighlight == .automatic ? .automatic : .firstSelectableItem
        return out
    }

    func textField(_ textField: NSTextField, provideUpdatedSuggestions responseHandler: @escaping (NSSuggestionItemResponse<T>) -> Void) {
        ultimaA = nil
        ultimaB = nil
        let emitir: () -> Void = { [unowned self] in
            var r = NSSuggestionItemResponse<T>(itemSections: (self.ultimaA?.itemSections ?? []) + (self.ultimaB?.itemSections ?? []))
            r.phase = (self.ultimaA?.phase == .final && self.ultimaB?.phase == .final) ? .final : .intermediate
            r.preferredHighlight = self.ultimaA?.preferredHighlight ?? self.ultimaB?.preferredHighlight ?? .automatic
            responseHandler(r)
        }
        a.textField(textField, provideUpdatedSuggestions: { [unowned self] r in self.ultimaA = self.converter(r, self.deA); emitir() })
        b.textField(textField, provideUpdatedSuggestions: { [unowned self] r in self.ultimaB = self.converter(r, self.deB); emitir() })
    }

    private func daPrimeira(_ item: NSSuggestionItem<T>) -> Bool {
        ultimaA?.itemSections.contains { $0.items.contains(item) } ?? false
    }

    func textField(_ textField: NSTextField, textCompletionFor item: NSSuggestionItem<T>) -> String? {
        if daPrimeira(item), let i = paraA(item) { return a.textField(textField, textCompletionFor: i) }
        if let i = paraB(item) { return b.textField(textField, textCompletionFor: i) }
        return nil
    }
    func textField(_ textField: NSTextField, didSelect item: NSSuggestionItem<T>) {
        if daPrimeira(item), let i = paraA(item) { a.textField(textField, didSelect: i); return }
        if let i = paraB(item) { b.textField(textField, didSelect: i) }
    }
}

internal func _akTrocarValor<S, T>(_ item: NSSuggestionItem<S>, _ valor: T) -> NSSuggestionItem<T> {
    var out = NSSuggestionItem<T>(representedValue: valor, attributedTitle: item.attributedTitle)
    out.attributedSecondaryTitle = item.attributedSecondaryTitle
    out.toolTip = item.toolTip
    out.image = item.image
    return out
}

extension NSTextSuggestionsDelegate where SuggestionItemType: Hashable {
    public func appending(_ other: some NSTextSuggestionsDelegate<SuggestionItemType>) -> some NSTextSuggestionsDelegate<SuggestionItemType> {
        _AKSugestoesJuntas<Self, _, SuggestionItemType>(self, other, deA: { $0 }, deB: { $0 }, paraA: { $0 }, paraB: { $0 })
    }

    @_disfavoredOverload
    public func appending<T>(_ other: some NSTextSuggestionsDelegate<T>) -> some NSTextSuggestionsDelegate<AnyHashable> where T: Hashable {
        _AKSugestoesJuntas<Self, _, AnyHashable>(self, other,
                           deA: { _akTrocarValor($0, AnyHashable($0.representedValue)) },
                           deB: { _akTrocarValor($0, AnyHashable($0.representedValue)) },
                           paraA: { i in (i.representedValue.base as? SuggestionItemType).map { _akTrocarValor(i, $0) } },
                           paraB: { i in (i.representedValue.base as? T).map { _akTrocarValor(i, $0) } })
    }
}

internal final class _AKFraco: NSObject {
    weak var objeto: AnyObject?
    init(_ objeto: AnyObject?) { self.objeto = objeto }
}

private var _akChaveSugestoes: UInt8 = 0

extension NSTextField {
    /// A fonte das sugestões do campo (referência fraca, como no macOS). O campo de texto do libSystem ainda não abre
    /// a lista de sugestões: o delegate fica guardado no campo e volta na leitura.
    public var suggestionsDelegate: (any NSTextSuggestionsDelegate)? {
        get { (__mos_ak_assoc_get(self, &_akChaveSugestoes) as? _AKFraco)?.objeto as? any NSTextSuggestionsDelegate }
        set { __mos_ak_assoc_set(self, &_akChaveSugestoes, _AKFraco(newValue)) }
    }
}

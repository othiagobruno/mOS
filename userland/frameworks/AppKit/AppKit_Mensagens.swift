// mOS — as mensagens de notificação tipadas do AppKit do macOS 26 (NSWindow.DidBecomeKeyMessage,
// NSWorkspace.DidLaunchApplicationMessage...): cada struct leva o nome da notificação ObjC (o mesmo texto que o
// libSystem.mos posta, appkit.c e appkit_consts.c), as propriedades e, onde o SDK declara, makeMessage(_:) e
// makeNotification(_:), que leem e escrevem o object e as chaves do userInfo documentadas nos headers.
// Gerado a partir do AppKit.swiftinterface do SDK (só as declarações; os corpos são do mOS).
// Fica de fora a conformidade com NotificationCenter.MainActorMessage/AsyncMessage: o Foundation do mOS ainda não
// compila o NotificationCenter do swift-foundation (tools/build-swift-foundation-objc.sh), e sem o protocolo as
// extensões MessageIdentifier (.didBecomeKey...) também não existem.

import Foundation

// MARK: - leitura do userInfo (as chaves chegam como String ou NSString, e os números como Int ou NSNumber)

internal func _akInfo(_ n: Notification, _ key: String) -> Any? {
    guard let info = n.userInfo else { return nil }
    for (k, v) in info {
        if let s = k.base as? String, s == key { return v }
        if let s = k.base as? NSString, (s as String) == key { return v }
    }
    return nil
}
internal func _akInt(_ v: Any?) -> Int? {
    if let i = v as? Int { return i }
    if let n = v as? NSNumber { return n.integerValue }
    return nil
}
internal func _akDouble(_ v: Any?) -> Double? {
    if let x = v as? Double { return x }
    if let x = v as? CGFloat { return Double(x) }
    if let n = v as? NSNumber { return n.doubleValue }
    return nil
}
internal func _akString(_ v: Any?) -> String? {
    if let s = v as? String { return s }
    if let s = v as? NSString { return s as String }
    return nil
}
internal func _akURL(_ v: Any?) -> URL? {
    if let u = v as? URL { return u }
    if let u = v as? NSURL { return u as URL }
    return nil
}

extension NSTextView {
    /// NSTextDidBeginEditingNotification
    public struct DidBeginEditingMessage {
        public typealias Subject = NSText
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextDidBeginEditingNotification" as NSString) }
        public var text: NSText
        public init(text: NSText) {
            self.text = text
        }
    }
    /// NSTextDidEndEditingNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidEndEditingMessage {
        public typealias Subject = NSText
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextDidEndEditingNotification" as NSString) }
        public var text: NSText
        public var textMovement: Int?
        public init(text: NSText, textMovement: Int? = nil) {
            self.text = text
            self.textMovement = textMovement
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextView.DidEndEditingMessage? {
            guard notification.name == name else { return nil }
            guard let text = notification.object as? NSText else { return nil }
            let textMovement: Int? = _akInt(_akInfo(notification, "NSTextMovement"))
            return NSTextView.DidEndEditingMessage(text: text, textMovement: textMovement)
        }
        @MainActor public static func makeNotification(_ message: NSTextView.DidEndEditingMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.textMovement { info["NSTextMovement"] = NSNumber(value: v) }
            return Notification(name: name, object: message.text, userInfo: info)
        }
    }
    /// NSTextDidChangeNotification
    public struct DidChangeMessage {
        public typealias Subject = NSText
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextDidChangeNotification" as NSString) }
        public var text: NSText
        public init(text: NSText) {
            self.text = text
        }
    }
    /// NSTextViewWillChangeNotifyingTextViewNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillChangeNotifyingTextViewMessage {
        public typealias Subject = NSTextView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextViewWillChangeNotifyingTextViewNotification" as NSString) }
        public var textView: NSTextView
        public var oldNotifyingTextView: NSTextView?
        public var newNotifyingTextView: NSTextView?
        public init(textView: NSTextView, oldNotifyingTextView: NSTextView? = nil, newNotifyingTextView: NSTextView? = nil) {
            self.textView = textView
            self.oldNotifyingTextView = oldNotifyingTextView
            self.newNotifyingTextView = newNotifyingTextView
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextView.WillChangeNotifyingTextViewMessage? {
            guard notification.name == name else { return nil }
            guard let textView = notification.object as? NSTextView else { return nil }
            let oldNotifyingTextView: NSTextView? = _akInfo(notification, "NSOldNotifyingTextView") as? NSTextView
            let newNotifyingTextView: NSTextView? = _akInfo(notification, "NSNewNotifyingTextView") as? NSTextView
            return NSTextView.WillChangeNotifyingTextViewMessage(textView: textView, oldNotifyingTextView: oldNotifyingTextView, newNotifyingTextView: newNotifyingTextView)
        }
        @MainActor public static func makeNotification(_ message: NSTextView.WillChangeNotifyingTextViewMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.oldNotifyingTextView { info["NSOldNotifyingTextView"] = v }
            if let v = message.newNotifyingTextView { info["NSNewNotifyingTextView"] = v }
            return Notification(name: name, object: message.textView, userInfo: info)
        }
    }
    /// NSTextViewDidChangeSelectionNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeSelectionMessage {
        public typealias Subject = NSTextView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextViewDidChangeSelectionNotification" as NSString) }
        public var textView: NSTextView
        public var oldSelectedCharacterRange: NSRange?
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextView.DidChangeSelectionMessage? {
            guard notification.name == name else { return nil }
            guard let textView = notification.object as? NSTextView else { return nil }
            let oldSelectedCharacterRange: NSRange? = (_akInfo(notification, "NSOldSelectedCharacterRange") as? NSValue)?.rangeValue
            return NSTextView.DidChangeSelectionMessage(textView: textView, oldSelectedCharacterRange: oldSelectedCharacterRange)
        }
        @MainActor public static func makeNotification(_ message: NSTextView.DidChangeSelectionMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.oldSelectedCharacterRange { info["NSOldSelectedCharacterRange"] = NSValue(range: v) }
            return Notification(name: name, object: message.textView, userInfo: info)
        }
    }
    /// NSTextViewDidChangeTypingAttributesNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeTypingAttributesMessage {
        public typealias Subject = NSTextView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextViewDidChangeTypingAttributesNotification" as NSString) }
        public var textView: NSTextView
        public init(textView: NSTextView) {
            self.textView = textView
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextView.DidChangeTypingAttributesMessage? {
            guard notification.name == name else { return nil }
            guard let textView = notification.object as? NSTextView else { return nil }
            return NSTextView.DidChangeTypingAttributesMessage(textView: textView)
        }
        @MainActor public static func makeNotification(_ message: NSTextView.DidChangeTypingAttributesMessage) -> Notification {
            return Notification(name: name, object: message.textView, userInfo: nil)
        }
    }
}

extension NSScrollView {
    /// NSScrollViewWillStartLiveMagnifyNotification
    public struct WillStartLiveMagnifyMessage {
        public typealias Subject = NSScrollView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScrollViewWillStartLiveMagnifyNotification" as NSString) }
        public var scrollView: NSScrollView
        public init(scrollView: NSScrollView) {
            self.scrollView = scrollView
        }
    }
    /// NSScrollViewDidEndLiveMagnifyNotification
    public struct DidEndLiveMagnifyMessage {
        public typealias Subject = NSScrollView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScrollViewDidEndLiveMagnifyNotification" as NSString) }
        public var scrollView: NSScrollView
        public init(scrollView: NSScrollView) {
            self.scrollView = scrollView
        }
    }
    /// NSScrollViewWillStartLiveScrollNotification
    public struct WillStartLiveScrollMessage {
        public typealias Subject = NSScrollView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScrollViewWillStartLiveScrollNotification" as NSString) }
        public var scrollView: NSScrollView
        public init(scrollView: NSScrollView) {
            self.scrollView = scrollView
        }
    }
    /// NSScrollViewDidLiveScrollNotification
    public struct DidLiveScrollMessage {
        public typealias Subject = NSScrollView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScrollViewDidLiveScrollNotification" as NSString) }
        public var scrollView: NSScrollView
        public init(scrollView: NSScrollView) {
            self.scrollView = scrollView
        }
    }
    /// NSScrollViewDidEndLiveScrollNotification
    public struct DidEndLiveScrollMessage {
        public typealias Subject = NSScrollView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScrollViewDidEndLiveScrollNotification" as NSString) }
        public var scrollView: NSScrollView
        public init(scrollView: NSScrollView) {
            self.scrollView = scrollView
        }
    }
}

extension NSSpellChecker {
    /// NSSpellCheckerDidChangeAutomaticSpellingCorrectionNotification
    public struct DidChangeAutomaticSpellingCorrectionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticSpellingCorrectionNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticTextReplacementNotification
    public struct DidChangeAutomaticTextReplacementMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticTextReplacementNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticQuoteSubstitutionNotification
    public struct DidChangeAutomaticQuoteSubstitutionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticQuoteSubstitutionNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticDashSubstitutionNotification
    public struct DidChangeAutomaticDashSubstitutionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticDashSubstitutionNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticCapitalizationNotification
    public struct DidChangeAutomaticCapitalizationMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticCapitalizationNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticPeriodSubstitutionNotification
    public struct DidChangeAutomaticPeriodSubstitutionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticPeriodSubstitutionNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticTextCompletionNotification
    public struct DidChangeAutomaticTextCompletionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticTextCompletionNotification" as NSString) }
        public init() {
        }
    }
    /// NSSpellCheckerDidChangeAutomaticInlinePredictionNotification
    public struct DidChangeAutomaticInlinePredictionMessage {
        public typealias Subject = NSSpellChecker
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSpellCheckerDidChangeAutomaticInlinePredictionNotification" as NSString) }
        public init() {
        }
    }
}

extension NSColorList {
    /// NSColorListDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeMessage {
        public typealias Subject = NSColorList
        public static var name: Notification.Name { Notification.Name(rawValue: "NSColorListDidChangeNotification" as NSString) }
        public var colorList: NSColorList
        public init(colorList: NSColorList) {
            self.colorList = colorList
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSColorList.DidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let colorList = notification.object as? NSColorList else { return nil }
            return NSColorList.DidChangeMessage(colorList: colorList)
        }
        @MainActor public static func makeNotification(_ message: NSColorList.DidChangeMessage) -> Notification {
            return Notification(name: name, object: message.colorList, userInfo: nil)
        }
    }
}

extension NSScreen {
    /// NSScreenColorSpaceDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColorSpaceDidChangeMessage {
        public typealias Subject = NSScreen
        public static var name: Notification.Name { Notification.Name(rawValue: "NSScreenColorSpaceDidChangeNotification" as NSString) }
        public var screen: NSScreen
        public init(screen: NSScreen) {
            self.screen = screen
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSScreen.ColorSpaceDidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let screen = notification.object as? NSScreen else { return nil }
            return NSScreen.ColorSpaceDidChangeMessage(screen: screen)
        }
        @MainActor public static func makeNotification(_ message: NSScreen.ColorSpaceDidChangeMessage) -> Notification {
            return Notification(name: name, object: message.screen, userInfo: nil)
        }
    }
}

extension NSOutlineView {
    /// NSOutlineViewSelectionDidChangeNotification
    public struct SelectionDidChangeMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewSelectionDidChangeNotification" as NSString) }
        public var outlineView: NSOutlineView
        public init(outlineView: NSOutlineView) {
            self.outlineView = outlineView
        }
    }
    /// NSOutlineViewColumnDidMoveNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColumnDidMoveMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewColumnDidMoveNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var oldColumn: Int
        public var newColumn: Int
        public init(outlineView: NSOutlineView, oldColumn: Int, newColumn: Int) {
            self.outlineView = outlineView
            self.oldColumn = oldColumn
            self.newColumn = newColumn
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSOutlineView.ColumnDidMoveMessage? {
            guard notification.name == name else { return nil }
            guard let outlineView = notification.object as? NSOutlineView else { return nil }
            guard let oldColumn: Int = _akInt(_akInfo(notification, "NSOldColumn")) else { return nil }
            guard let newColumn: Int = _akInt(_akInfo(notification, "NSNewColumn")) else { return nil }
            return NSOutlineView.ColumnDidMoveMessage(outlineView: outlineView, oldColumn: oldColumn, newColumn: newColumn)
        }
        @MainActor public static func makeNotification(_ message: NSOutlineView.ColumnDidMoveMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSOldColumn"] = NSNumber(value: message.oldColumn)
            info["NSNewColumn"] = NSNumber(value: message.newColumn)
            return Notification(name: name, object: message.outlineView, userInfo: info)
        }
    }
    /// NSOutlineViewColumnDidResizeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColumnDidResizeMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewColumnDidResizeNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var tableColumn: NSTableColumn
        public var oldWidth: CGFloat
        public init(outlineView: NSOutlineView, tableColumn: NSTableColumn, oldWidth: CGFloat) {
            self.outlineView = outlineView
            self.tableColumn = tableColumn
            self.oldWidth = oldWidth
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSOutlineView.ColumnDidResizeMessage? {
            guard notification.name == name else { return nil }
            guard let outlineView = notification.object as? NSOutlineView else { return nil }
            guard let tableColumn: NSTableColumn = _akInfo(notification, "NSTableColumn") as? NSTableColumn else { return nil }
            guard let oldWidth: CGFloat = _akDouble(_akInfo(notification, "NSOldWidth")).map({ CGFloat($0) }) else { return nil }
            return NSOutlineView.ColumnDidResizeMessage(outlineView: outlineView, tableColumn: tableColumn, oldWidth: oldWidth)
        }
        @MainActor public static func makeNotification(_ message: NSOutlineView.ColumnDidResizeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSTableColumn"] = message.tableColumn
            info["NSOldWidth"] = NSNumber(value: Double(message.oldWidth))
            return Notification(name: name, object: message.outlineView, userInfo: info)
        }
    }
    /// NSOutlineViewSelectionIsChangingNotification
    public struct SelectionIsChangingMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewSelectionIsChangingNotification" as NSString) }
        public var outlineView: NSOutlineView
        public init(outlineView: NSOutlineView) {
            self.outlineView = outlineView
        }
    }
    /// NSOutlineViewItemWillExpandNotification
    public struct ItemWillExpandMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewItemWillExpandNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var item: Any
        public init(outlineView: NSOutlineView, item: Any) {
            self.outlineView = outlineView
            self.item = item
        }
    }
    /// NSOutlineViewItemDidExpandNotification
    public struct ItemDidExpandMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewItemDidExpandNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var item: Any
        public init(outlineView: NSOutlineView, item: Any) {
            self.outlineView = outlineView
            self.item = item
        }
    }
    /// NSOutlineViewItemWillCollapseNotification
    public struct ItemWillCollapseMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewItemWillCollapseNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var item: Any
        public init(outlineView: NSOutlineView, item: Any) {
            self.outlineView = outlineView
            self.item = item
        }
    }
    /// NSOutlineViewItemDidCollapseNotification
    public struct ItemDidCollapseMessage {
        public typealias Subject = NSOutlineView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSOutlineViewItemDidCollapseNotification" as NSString) }
        public var outlineView: NSOutlineView
        public var item: Any
        public init(outlineView: NSOutlineView, item: Any) {
            self.outlineView = outlineView
            self.item = item
        }
    }
}

extension NSApplication {
    /// NSApplicationShouldBeginSuppressingHighDynamicRangeContentNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ShouldBeginSuppressingHighDynamicRangeContent {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationShouldBeginSuppressingHighDynamicRangeContentNotification" as NSString) }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSApplication.ShouldBeginSuppressingHighDynamicRangeContent? {
            guard notification.name == name else { return nil }
            return NSApplication.ShouldBeginSuppressingHighDynamicRangeContent()
        }
        @MainActor public static func makeNotification(_ message: NSApplication.ShouldBeginSuppressingHighDynamicRangeContent) -> Notification {
            return Notification(name: name, object: NSApplication.shared, userInfo: nil)
        }
    }
    /// NSApplicationShouldEndSuppressingHighDynamicRangeContentNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ShouldEndSuppressingHighDynamicRangeContent {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationShouldEndSuppressingHighDynamicRangeContentNotification" as NSString) }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSApplication.ShouldEndSuppressingHighDynamicRangeContent? {
            guard notification.name == name else { return nil }
            return NSApplication.ShouldEndSuppressingHighDynamicRangeContent()
        }
        @MainActor public static func makeNotification(_ message: NSApplication.ShouldEndSuppressingHighDynamicRangeContent) -> Notification {
            return Notification(name: name, object: NSApplication.shared, userInfo: nil)
        }
    }
    /// NSApplicationDidBecomeActiveNotification
    public struct DidBecomeActiveMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidBecomeActiveNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidChangeOcclusionStateNotification
    public struct DidChangeOcclusionStateMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidChangeOcclusionStateNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidChangeScreenParametersNotification
    public struct DidChangeScreenParametersMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidChangeScreenParametersNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidFinishRestoringWindowsNotification
    public struct DidFinishRestoringWindowsMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidFinishRestoringWindowsNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidHideNotification
    public struct DidHideMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidHideNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidResignActiveNotification
    public struct DidResignActiveMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidResignActiveNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidUnhideNotification
    public struct DidUnhideMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidUnhideNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationDidUpdateNotification
    public struct DidUpdateWindowsMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationDidUpdateNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillBecomeActiveNotification
    public struct WillBecomeActiveMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillBecomeActiveNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillFinishLaunchingNotification
    public struct WillFinishLaunchingMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillFinishLaunchingNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillHideNotification
    public struct WillHideMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillHideNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillResignActiveNotification
    public struct WillResignActiveMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillResignActiveNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillTerminateNotification
    public struct WillTerminateMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillTerminateNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillUnhideNotification
    public struct WillUnhideMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillUnhideNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationWillUpdateNotification
    public struct WillUpdateWindowsMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationWillUpdateNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationProtectedDataDidBecomeAvailableNotification
    public struct ProtectedDataDidBecomeAvailableMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationProtectedDataDidBecomeAvailableNotification" as NSString) }
        public init() {
        }
    }
    /// NSApplicationProtectedDataWillBecomeUnavailableNotification
    public struct ProtectedDataWillBecomeUnavailableMessage {
        public typealias Subject = NSApplication
        public static var name: Notification.Name { Notification.Name(rawValue: "NSApplicationProtectedDataWillBecomeUnavailableNotification" as NSString) }
        public init() {
        }
    }
}

extension NSWorkspace {
    /// NSWorkspaceDidHideApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidHideApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidHideApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidHideApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidHideApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidHideApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidUnhideApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidUnhideApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidUnhideApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidUnhideApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidUnhideApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidUnhideApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceWillLaunchApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillLaunchApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceWillLaunchApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.WillLaunchApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.WillLaunchApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.WillLaunchApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidLaunchApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidLaunchApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidLaunchApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidLaunchApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidLaunchApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidLaunchApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceWillSleepNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillSleepMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceWillSleepNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.WillSleepMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.WillSleepMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.WillSleepMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceDidWakeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidWakeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidWakeNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidWakeMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.DidWakeMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidWakeMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceDidTerminateApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidTerminateApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidTerminateApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidTerminateApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidTerminateApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidTerminateApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidMountNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidMountVolumeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidMountNotification" as NSString) }
        public var localizedVolumeName: String
        public var volumeURL: URL
        public init(localizedVolumeName: String, volumeURL: URL) {
            self.localizedVolumeName = localizedVolumeName
            self.volumeURL = volumeURL
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidMountVolumeMessage? {
            guard notification.name == name else { return nil }
            guard let localizedVolumeName: String = _akString(_akInfo(notification, "NSWorkspaceVolumeLocalizedNameKey")) else { return nil }
            guard let volumeURL: URL = _akURL(_akInfo(notification, "NSWorkspaceVolumeURLKey")) else { return nil }
            return NSWorkspace.DidMountVolumeMessage(localizedVolumeName: localizedVolumeName, volumeURL: volumeURL)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidMountVolumeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceVolumeLocalizedNameKey"] = message.localizedVolumeName as NSString
            info["NSWorkspaceVolumeURLKey"] = message.volumeURL as NSURL
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceWillUnmountNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillUnmountVolumeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceWillUnmountNotification" as NSString) }
        public var localizedVolumeName: String
        public var volumeURL: URL
        public init(localizedVolumeName: String, volumeURL: URL) {
            self.localizedVolumeName = localizedVolumeName
            self.volumeURL = volumeURL
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.WillUnmountVolumeMessage? {
            guard notification.name == name else { return nil }
            guard let localizedVolumeName: String = _akString(_akInfo(notification, "NSWorkspaceVolumeLocalizedNameKey")) else { return nil }
            guard let volumeURL: URL = _akURL(_akInfo(notification, "NSWorkspaceVolumeURLKey")) else { return nil }
            return NSWorkspace.WillUnmountVolumeMessage(localizedVolumeName: localizedVolumeName, volumeURL: volumeURL)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.WillUnmountVolumeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceVolumeLocalizedNameKey"] = message.localizedVolumeName as NSString
            info["NSWorkspaceVolumeURLKey"] = message.volumeURL as NSURL
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidUnmountNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidUnmountVolumeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidUnmountNotification" as NSString) }
        public var localizedVolumeName: String
        public var volumeURL: URL
        public init(localizedVolumeName: String, volumeURL: URL) {
            self.localizedVolumeName = localizedVolumeName
            self.volumeURL = volumeURL
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidUnmountVolumeMessage? {
            guard notification.name == name else { return nil }
            guard let localizedVolumeName: String = _akString(_akInfo(notification, "NSWorkspaceVolumeLocalizedNameKey")) else { return nil }
            guard let volumeURL: URL = _akURL(_akInfo(notification, "NSWorkspaceVolumeURLKey")) else { return nil }
            return NSWorkspace.DidUnmountVolumeMessage(localizedVolumeName: localizedVolumeName, volumeURL: volumeURL)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidUnmountVolumeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceVolumeLocalizedNameKey"] = message.localizedVolumeName as NSString
            info["NSWorkspaceVolumeURLKey"] = message.volumeURL as NSURL
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidActivateApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidActivateApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidActivateApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidActivateApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidActivateApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidActivateApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidDeactivateApplicationNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidDeactivateApplicationMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidDeactivateApplicationNotification" as NSString) }
        public var application: NSRunningApplication
        public init(application: NSRunningApplication) {
            self.application = application
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidDeactivateApplicationMessage? {
            guard notification.name == name else { return nil }
            guard let application: NSRunningApplication = _akInfo(notification, "NSWorkspaceApplicationKey") as? NSRunningApplication else { return nil }
            return NSWorkspace.DidDeactivateApplicationMessage(application: application)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidDeactivateApplicationMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceApplicationKey"] = message.application
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceDidRenameVolumeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidRenameVolumeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidRenameVolumeNotification" as NSString) }
        public var localizedVolumeName: String
        public var volumeURL: URL
        public var oldLocalizedVolumeName: String
        public var oldVolumeURL: URL
        public init(localizedVolumeName: String, volumeURL: URL, oldLocalizedVolumeName: String, oldVolumeURL: URL) {
            self.localizedVolumeName = localizedVolumeName
            self.volumeURL = volumeURL
            self.oldLocalizedVolumeName = oldLocalizedVolumeName
            self.oldVolumeURL = oldVolumeURL
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidRenameVolumeMessage? {
            guard notification.name == name else { return nil }
            guard let localizedVolumeName: String = _akString(_akInfo(notification, "NSWorkspaceVolumeLocalizedNameKey")) else { return nil }
            guard let volumeURL: URL = _akURL(_akInfo(notification, "NSWorkspaceVolumeURLKey")) else { return nil }
            guard let oldLocalizedVolumeName: String = _akString(_akInfo(notification, "NSWorkspaceVolumeOldLocalizedNameKey")) else { return nil }
            guard let oldVolumeURL: URL = _akURL(_akInfo(notification, "NSWorkspaceVolumeOldURLKey")) else { return nil }
            return NSWorkspace.DidRenameVolumeMessage(localizedVolumeName: localizedVolumeName, volumeURL: volumeURL, oldLocalizedVolumeName: oldLocalizedVolumeName, oldVolumeURL: oldVolumeURL)
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidRenameVolumeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSWorkspaceVolumeLocalizedNameKey"] = message.localizedVolumeName as NSString
            info["NSWorkspaceVolumeURLKey"] = message.volumeURL as NSURL
            info["NSWorkspaceVolumeOldLocalizedNameKey"] = message.oldLocalizedVolumeName as NSString
            info["NSWorkspaceVolumeOldURLKey"] = message.oldVolumeURL as NSURL
            return Notification(name: name, object: NSWorkspace.shared, userInfo: info)
        }
    }
    /// NSWorkspaceSessionDidBecomeActiveNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct SessionDidBecomeActiveMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceSessionDidBecomeActiveNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.SessionDidBecomeActiveMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.SessionDidBecomeActiveMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.SessionDidBecomeActiveMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceSessionDidResignActiveNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct SessionDidResignActiveMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceSessionDidResignActiveNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.SessionDidResignActiveMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.SessionDidResignActiveMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.SessionDidResignActiveMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceDidChangeFileLabelsNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeFileLabelsMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceDidChangeFileLabelsNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.DidChangeFileLabelsMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.DidChangeFileLabelsMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.DidChangeFileLabelsMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceScreensDidSleepNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ScreensDidSleepMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceScreensDidSleepNotification" as NSString) }
        public init() {
        }
        public static func makeMessage(_ notification: Notification) -> NSWorkspace.ScreensDidSleepMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.ScreensDidSleepMessage()
        }
        public static func makeNotification(_ message: NSWorkspace.ScreensDidSleepMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceScreensDidWakeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ScreensDidWakeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceScreensDidWakeNotification" as NSString) }
        public init() {
        }
        public static func makeMessage(_ notification: Notification) -> NSWorkspace.ScreensDidWakeMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.ScreensDidWakeMessage()
        }
        public static func makeNotification(_ message: NSWorkspace.ScreensDidWakeMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceActiveSpaceDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ActiveSpaceDidChangeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceActiveSpaceDidChangeNotification" as NSString) }
        public init() {
        }
        public static func makeMessage(_ notification: Notification) -> NSWorkspace.ActiveSpaceDidChangeMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.ActiveSpaceDidChangeMessage()
        }
        public static func makeNotification(_ message: NSWorkspace.ActiveSpaceDidChangeMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
    /// NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct AccessibilityDisplayOptionsDidChangeMessage {
        public typealias Subject = NSWorkspace
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWorkspace.AccessibilityDisplayOptionsDidChangeMessage? {
            guard notification.name == name else { return nil }
            return NSWorkspace.AccessibilityDisplayOptionsDidChangeMessage()
        }
        @MainActor public static func makeNotification(_ message: NSWorkspace.AccessibilityDisplayOptionsDidChangeMessage) -> Notification {
            return Notification(name: name, object: NSWorkspace.shared, userInfo: nil)
        }
    }
}

extension NSColorPanel {
    /// NSColorPanelColorDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColorDidChangeMessage {
        public typealias Subject = NSColorPanel
        public static var name: Notification.Name { Notification.Name(rawValue: "NSColorPanelColorDidChangeNotification" as NSString) }
        public var colorPanel: NSColorPanel
        public init(colorPanel: NSColorPanel) {
            self.colorPanel = colorPanel
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSColorPanel.ColorDidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let colorPanel = notification.object as? NSColorPanel else { return nil }
            return NSColorPanel.ColorDidChangeMessage(colorPanel: colorPanel)
        }
        @MainActor public static func makeNotification(_ message: NSColorPanel.ColorDidChangeMessage) -> Notification {
            return Notification(name: name, object: message.colorPanel, userInfo: nil)
        }
    }
}

extension NSColor {
    /// NSSystemColorsDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct SystemColorsDidChangeMessage {
        public typealias Subject = NSColor
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSystemColorsDidChangeNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSColor.SystemColorsDidChangeMessage? {
            guard notification.name == name else { return nil }
            return NSColor.SystemColorsDidChangeMessage()
        }
        @MainActor public static func makeNotification(_ message: NSColor.SystemColorsDidChangeMessage) -> Notification {
            return Notification(name: name, object: nil, userInfo: nil)
        }
    }
}

extension NSFont {
    /// NSFontSetChangedNotification
    public struct FontSetChangedMessage {
        public typealias Subject = NSFont
        public static var name: Notification.Name { Notification.Name(rawValue: "NSFontSetChangedNotification" as NSString) }
        public init() {
        }
    }
}

extension NSSplitView {
    /// NSSplitViewWillResizeSubviewsNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillResizeSubviewsMessage {
        public typealias Subject = NSSplitView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSplitViewWillResizeSubviewsNotification" as NSString) }
        public var splitView: NSSplitView
        public var dividerIndex: Int?
        public var userResize: Bool
        public init(splitView: NSSplitView, dividerIndex: Int? = nil, userResize: Bool? = nil) {
            self.splitView = splitView
            self.dividerIndex = dividerIndex
            // sem valor explícito, conta como do usuário quando há índice de divisor (é quando o AppKit o põe no userInfo)
            self.userResize = userResize ?? (dividerIndex != nil)
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSSplitView.WillResizeSubviewsMessage? {
            guard notification.name == name else { return nil }
            guard let splitView = notification.object as? NSSplitView else { return nil }
            let dividerIndex: Int? = _akInt(_akInfo(notification, "NSSplitViewDividerIndex"))
            // o AppKit só põe o índice do divisor quando o usuário arrasta (e, desde o macOS 12, em todo redimensionamento): sem chave própria, o índice presente conta como redimensionamento do usuário
            let userResize = dividerIndex != nil
            return NSSplitView.WillResizeSubviewsMessage(splitView: splitView, dividerIndex: dividerIndex, userResize: userResize)
        }
        @MainActor public static func makeNotification(_ message: NSSplitView.WillResizeSubviewsMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.dividerIndex { info["NSSplitViewDividerIndex"] = NSNumber(value: v) }
            return Notification(name: name, object: message.splitView, userInfo: info)
        }
    }
    /// NSSplitViewDidResizeSubviewsNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidResizeSubviewsMessage {
        public typealias Subject = NSSplitView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSSplitViewDidResizeSubviewsNotification" as NSString) }
        public var splitView: NSSplitView
        public var dividerIndex: Int?
        public var userResize: Bool
        public init(splitView: NSSplitView, dividerIndex: Int? = nil, userResize: Bool? = nil) {
            self.splitView = splitView
            self.dividerIndex = dividerIndex
            // sem valor explícito, conta como do usuário quando há índice de divisor (é quando o AppKit o põe no userInfo)
            self.userResize = userResize ?? (dividerIndex != nil)
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSSplitView.DidResizeSubviewsMessage? {
            guard notification.name == name else { return nil }
            guard let splitView = notification.object as? NSSplitView else { return nil }
            let dividerIndex: Int? = _akInt(_akInfo(notification, "NSSplitViewDividerIndex"))
            // o AppKit só põe o índice do divisor quando o usuário arrasta (e, desde o macOS 12, em todo redimensionamento): sem chave própria, o índice presente conta como redimensionamento do usuário
            let userResize = dividerIndex != nil
            return NSSplitView.DidResizeSubviewsMessage(splitView: splitView, dividerIndex: dividerIndex, userResize: userResize)
        }
        @MainActor public static func makeNotification(_ message: NSSplitView.DidResizeSubviewsMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.dividerIndex { info["NSSplitViewDividerIndex"] = NSNumber(value: v) }
            return Notification(name: name, object: message.splitView, userInfo: info)
        }
    }
}

extension NSScroller {
    /// NSPreferredScrollerStyleDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct PreferredScrollerStyleDidChangeMessage {
        public typealias Subject = NSScroller
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPreferredScrollerStyleDidChangeNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSScroller.PreferredScrollerStyleDidChangeMessage? {
            guard notification.name == name else { return nil }
            return NSScroller.PreferredScrollerStyleDidChangeMessage()
        }
        @MainActor public static func makeNotification(_ message: NSScroller.PreferredScrollerStyleDidChangeMessage) -> Notification {
            return Notification(name: name, object: nil, userInfo: nil)
        }
    }
}

extension NSRuleEditor {
    /// NSRuleEditorRowsDidChangeNotification
    public struct RowsDidChangeMessage {
        public typealias Subject = NSRuleEditor
        public static var name: Notification.Name { Notification.Name(rawValue: "NSRuleEditorRowsDidChangeNotification" as NSString) }
        public var ruleEditor: NSRuleEditor
        public init(ruleEditor: NSRuleEditor) {
            self.ruleEditor = ruleEditor
        }
    }
}

extension NSImageRep {
    /// NSImageRepRegistryDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct RegistryDidChangeMessage {
        public typealias Subject = NSImageRep
        public static var name: Notification.Name { Notification.Name(rawValue: "NSImageRepRegistryDidChangeNotification" as NSString) }
        public var imageRep: NSImageRep
        public init(imageRep: NSImageRep) {
            self.imageRep = imageRep
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSImageRep.RegistryDidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let imageRep = notification.object as? NSImageRep else { return nil }
            return NSImageRep.RegistryDidChangeMessage(imageRep: imageRep)
        }
        @MainActor public static func makeNotification(_ message: NSImageRep.RegistryDidChangeMessage) -> Notification {
            return Notification(name: name, object: message.imageRep, userInfo: nil)
        }
    }
}

extension NSPopover {
    /// NSPopoverWillShowNotification
    public struct WillShowMessage {
        public typealias Subject = NSPopover
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopoverWillShowNotification" as NSString) }
        public var popover: NSPopover
        public init(popover: NSPopover) {
            self.popover = popover
        }
    }
    /// NSPopoverDidShowNotification
    public struct DidShowMessage {
        public typealias Subject = NSPopover
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopoverDidShowNotification" as NSString) }
        public var popover: NSPopover
        public init(popover: NSPopover) {
            self.popover = popover
        }
    }
    /// NSPopoverWillCloseNotification
    public struct WillCloseMessage {
        public typealias Subject = NSPopover
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopoverWillCloseNotification" as NSString) }
        public var popover: NSPopover
        public var closeReason: NSPopover.CloseReason
        public init(popover: NSPopover, closeReason: NSPopover.CloseReason) {
            self.popover = popover
            self.closeReason = closeReason
        }
    }
    /// NSPopoverDidCloseNotification
    public struct DidCloseMessage {
        public typealias Subject = NSPopover
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopoverDidCloseNotification" as NSString) }
        public var popover: NSPopover
        public var closeReason: NSPopover.CloseReason
        public init(popover: NSPopover, closeReason: NSPopover.CloseReason) {
            self.popover = popover
            self.closeReason = closeReason
        }
    }
}

extension NSHelpManager {
    /// NSContextHelpModeDidActivateNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ContextHelpModeDidActivateMessage {
        public typealias Subject = NSHelpManager
        public static var name: Notification.Name { Notification.Name(rawValue: "NSContextHelpModeDidActivateNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSHelpManager.ContextHelpModeDidActivateMessage? {
            guard notification.name == name else { return nil }
            return NSHelpManager.ContextHelpModeDidActivateMessage()
        }
        @MainActor public static func makeNotification(_ message: NSHelpManager.ContextHelpModeDidActivateMessage) -> Notification {
            return Notification(name: name, object: nil, userInfo: nil)
        }
    }
    /// NSContextHelpModeDidDeactivateNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ContextHelpModeDidDeactivateMessage {
        public typealias Subject = NSHelpManager
        public static var name: Notification.Name { Notification.Name(rawValue: "NSContextHelpModeDidDeactivateNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSHelpManager.ContextHelpModeDidDeactivateMessage? {
            guard notification.name == name else { return nil }
            return NSHelpManager.ContextHelpModeDidDeactivateMessage()
        }
        @MainActor public static func makeNotification(_ message: NSHelpManager.ContextHelpModeDidDeactivateMessage) -> Notification {
            return Notification(name: name, object: nil, userInfo: nil)
        }
    }
}

extension NSTableView {
    /// NSTableViewSelectionDidChangeNotification
    public struct SelectionDidChangeMessage {
        public typealias Subject = NSTableView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTableViewSelectionDidChangeNotification" as NSString) }
        public var tableView: NSTableView
        public init(tableView: NSTableView) {
            self.tableView = tableView
        }
    }
    /// NSTableViewColumnDidMoveNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColumnDidMoveMessage {
        public typealias Subject = NSTableView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTableViewColumnDidMoveNotification" as NSString) }
        public var tableView: NSTableView
        public var oldColumn: Int
        public var newColumn: Int
        public init(tableView: NSTableView, oldColumn: Int, newColumn: Int) {
            self.tableView = tableView
            self.oldColumn = oldColumn
            self.newColumn = newColumn
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTableView.ColumnDidMoveMessage? {
            guard notification.name == name else { return nil }
            guard let tableView = notification.object as? NSTableView else { return nil }
            guard let oldColumn: Int = _akInt(_akInfo(notification, "NSOldColumn")) else { return nil }
            guard let newColumn: Int = _akInt(_akInfo(notification, "NSNewColumn")) else { return nil }
            return NSTableView.ColumnDidMoveMessage(tableView: tableView, oldColumn: oldColumn, newColumn: newColumn)
        }
        @MainActor public static func makeNotification(_ message: NSTableView.ColumnDidMoveMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSOldColumn"] = NSNumber(value: message.oldColumn)
            info["NSNewColumn"] = NSNumber(value: message.newColumn)
            return Notification(name: name, object: message.tableView, userInfo: info)
        }
    }
    /// NSTableViewColumnDidResizeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColumnDidResizeMessage {
        public typealias Subject = NSTableView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTableViewColumnDidResizeNotification" as NSString) }
        public var tableView: NSTableView
        public var tableColumn: NSTableColumn
        public var oldWidth: CGFloat
        public init(tableView: NSTableView, tableColumn: NSTableColumn, oldWidth: CGFloat) {
            self.tableView = tableView
            self.tableColumn = tableColumn
            self.oldWidth = oldWidth
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTableView.ColumnDidResizeMessage? {
            guard notification.name == name else { return nil }
            guard let tableView = notification.object as? NSTableView else { return nil }
            guard let tableColumn: NSTableColumn = _akInfo(notification, "NSTableColumn") as? NSTableColumn else { return nil }
            guard let oldWidth: CGFloat = _akDouble(_akInfo(notification, "NSOldWidth")).map({ CGFloat($0) }) else { return nil }
            return NSTableView.ColumnDidResizeMessage(tableView: tableView, tableColumn: tableColumn, oldWidth: oldWidth)
        }
        @MainActor public static func makeNotification(_ message: NSTableView.ColumnDidResizeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSTableColumn"] = message.tableColumn
            info["NSOldWidth"] = NSNumber(value: Double(message.oldWidth))
            return Notification(name: name, object: message.tableView, userInfo: info)
        }
    }
    /// NSTableViewSelectionIsChangingNotification
    public struct SelectionIsChangingMessage {
        public typealias Subject = NSTableView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTableViewSelectionIsChangingNotification" as NSString) }
        public var tableView: NSTableView
        public init(tableView: NSTableView) {
            self.tableView = tableView
        }
    }
}

extension NSFontCollection {
    /// NSFontCollectionDidChange (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeMessage {
        public typealias Subject = NSFontCollection
        public static var name: Notification.Name { Notification.Name(rawValue: "NSFontCollectionDidChange" as NSString) }
        public var fontCollection: NSFontCollection
        public var action: NSFontCollection.ActionTypeKey
        public var collectionName: String?
        public var oldName: String?
        public var visibility: NSFontCollection.Visibility?
        public init(fontCollection: NSFontCollection, action: NSFontCollection.ActionTypeKey, collectionName: String? = nil, oldName: String? = nil, visibility: NSFontCollection.Visibility? = nil) {
            self.fontCollection = fontCollection
            self.action = action
            self.collectionName = collectionName
            self.oldName = oldName
            self.visibility = visibility
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSFontCollection.DidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let fontCollection = notification.object as? NSFontCollection else { return nil }
            guard let action: NSFontCollection.ActionTypeKey = _akString(_akInfo(notification, "NSFontCollectionAction")).map({ NSFontCollection.ActionTypeKey(rawValue: $0 as NSString) }) else { return nil }
            let collectionName: String? = _akString(_akInfo(notification, "NSFontCollectionName"))
            let oldName: String? = _akString(_akInfo(notification, "NSFontCollectionOldName"))
            let visibility: NSFontCollection.Visibility? = _akInt(_akInfo(notification, "NSFontCollectionVisibility")).map({ NSFontCollection.Visibility(rawValue: UInt(bitPattern: $0)) })
            return NSFontCollection.DidChangeMessage(fontCollection: fontCollection, action: action, collectionName: collectionName, oldName: oldName, visibility: visibility)
        }
        @MainActor public static func makeNotification(_ message: NSFontCollection.DidChangeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSFontCollectionAction"] = message.action.rawValue
            if let v = message.collectionName { info["NSFontCollectionName"] = v as NSString }
            if let v = message.oldName { info["NSFontCollectionOldName"] = v as NSString }
            if let v = message.visibility { info["NSFontCollectionVisibility"] = NSNumber(value: v.rawValue) }
            return Notification(name: name, object: message.fontCollection, userInfo: info)
        }
    }
}

extension NSTextInputContext {
    /// NSTextInputContextKeyboardSelectionDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct KeyboardSelectionDidChangeMessage {
        public typealias Subject = NSTextInputContext
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextInputContextKeyboardSelectionDidChangeNotification" as NSString) }
        public init() {
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextInputContext.KeyboardSelectionDidChangeMessage? {
            guard notification.name == name else { return nil }
            return NSTextInputContext.KeyboardSelectionDidChangeMessage()
        }
        @MainActor public static func makeNotification(_ message: NSTextInputContext.KeyboardSelectionDidChangeMessage) -> Notification {
            return Notification(name: name, object: nil, userInfo: nil)
        }
    }
}

extension NSWindow {
    /// NSWindowDidBecomeKeyNotification
    public struct DidBecomeKeyMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidBecomeKeyNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidBecomeMainNotification
    public struct DidBecomeMainMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidBecomeMainNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidChangeScreenNotification
    public struct DidChangeScreenMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidChangeScreenNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidDeminiaturizeNotification
    public struct DidDeminiaturizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidDeminiaturizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidExposeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidExposeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidExposeNotification" as NSString) }
        public var window: NSWindow
        public var exposedRect: CGRect
        public init(window: NSWindow, exposedRect: CGRect) {
            self.window = window
            self.exposedRect = exposedRect
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWindow.DidExposeMessage? {
            guard notification.name == name else { return nil }
            guard let window = notification.object as? NSWindow else { return nil }
            guard let exposedRect: CGRect = (_akInfo(notification, "NSExposedRect") as? NSValue)?.rectValue else { return nil }
            return NSWindow.DidExposeMessage(window: window, exposedRect: exposedRect)
        }
        @MainActor public static func makeNotification(_ message: NSWindow.DidExposeMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSExposedRect"] = NSValue(rect: message.exposedRect)
            return Notification(name: name, object: message.window, userInfo: info)
        }
    }
    /// NSWindowDidMiniaturizeNotification
    public struct DidMiniaturizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidMiniaturizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidMoveNotification
    public struct DidMoveMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidMoveNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidResignKeyNotification
    public struct DidResignKeyMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidResignKeyNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidResignMainNotification
    public struct DidResignMainMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidResignMainNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidResizeNotification
    public struct DidResizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidResizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidUpdateNotification
    public struct DidUpdateMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidUpdateNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillCloseNotification
    public struct WillCloseMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillCloseNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillMiniaturizeNotification
    public struct WillMiniaturizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillMiniaturizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillMoveNotification
    public struct WillMoveMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillMoveNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillBeginSheetNotification
    public struct WillBeginSheetMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillBeginSheetNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidEndSheetNotification
    public struct DidEndSheetMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidEndSheetNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidChangeBackingPropertiesNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidChangeBackingPropertiesMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidChangeBackingPropertiesNotification" as NSString) }
        public var window: NSWindow
        public var oldScaleFactor: CGFloat?
        public var oldColorSpace: NSColorSpace?
        public init(window: NSWindow, oldScaleFactor: CGFloat? = nil, oldColorSpace: NSColorSpace? = nil) {
            self.window = window
            self.oldScaleFactor = oldScaleFactor
            self.oldColorSpace = oldColorSpace
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWindow.DidChangeBackingPropertiesMessage? {
            guard notification.name == name else { return nil }
            guard let window = notification.object as? NSWindow else { return nil }
            let oldScaleFactor: CGFloat? = _akDouble(_akInfo(notification, "NSBackingPropertyOldScaleFactorKey")).map({ CGFloat($0) })
            let oldColorSpace: NSColorSpace? = _akInfo(notification, "NSBackingPropertyOldColorSpaceKey") as? NSColorSpace
            return NSWindow.DidChangeBackingPropertiesMessage(window: window, oldScaleFactor: oldScaleFactor, oldColorSpace: oldColorSpace)
        }
        @MainActor public static func makeNotification(_ message: NSWindow.DidChangeBackingPropertiesMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            if let v = message.oldScaleFactor { info["NSBackingPropertyOldScaleFactorKey"] = NSNumber(value: Double(v)) }
            if let v = message.oldColorSpace { info["NSBackingPropertyOldColorSpaceKey"] = v }
            return Notification(name: name, object: message.window, userInfo: info)
        }
    }
    /// NSWindowDidChangeScreenProfileNotification
    public struct DidChangeScreenProfileMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidChangeScreenProfileNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillStartLiveResizeNotification
    public struct WillStartLiveResizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillStartLiveResizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidEndLiveResizeNotification
    public struct DidEndLiveResizeMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidEndLiveResizeNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillEnterFullScreenNotification
    public struct WillEnterFullScreenMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillEnterFullScreenNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidEnterFullScreenNotification
    public struct DidEnterFullScreenMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidEnterFullScreenNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillExitFullScreenNotification
    public struct WillExitFullScreenMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillExitFullScreenNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidExitFullScreenNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidExitFullScreenMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidExitFullScreenNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSWindow.DidExitFullScreenMessage? {
            guard notification.name == name else { return nil }
            guard let window = notification.object as? NSWindow else { return nil }
            return NSWindow.DidExitFullScreenMessage(window: window)
        }
        @MainActor public static func makeNotification(_ message: NSWindow.DidExitFullScreenMessage) -> Notification {
            return Notification(name: name, object: message.window, userInfo: nil)
        }
    }
    /// NSWindowWillEnterVersionBrowserNotification
    public struct WillEnterVersionBrowserMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillEnterVersionBrowserNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidEnterVersionBrowserNotification
    public struct DidEnterVersionBrowserMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidEnterVersionBrowserNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowWillExitVersionBrowserNotification
    public struct WillExitVersionBrowserMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowWillExitVersionBrowserNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidExitVersionBrowserNotification
    public struct DidExitVersionBrowserMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidExitVersionBrowserNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
    /// NSWindowDidChangeOcclusionStateNotification
    public struct DidChangeOcclusionStateMessage {
        public typealias Subject = NSWindow
        public static var name: Notification.Name { Notification.Name(rawValue: "NSWindowDidChangeOcclusionStateNotification" as NSString) }
        public var window: NSWindow
        public init(window: NSWindow) {
            self.window = window
        }
    }
}

extension NSBrowser {
    /// NSBrowserColumnConfigurationDidChangeNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct ColumnConfigurationDidChangeMessage {
        public typealias Subject = NSBrowser
        public static var name: Notification.Name { Notification.Name(rawValue: "NSBrowserColumnConfigurationDidChangeNotification" as NSString) }
        public var browser: NSBrowser
        public init(browser: NSBrowser) {
            self.browser = browser
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSBrowser.ColumnConfigurationDidChangeMessage? {
            guard notification.name == name else { return nil }
            guard let browser = notification.object as? NSBrowser else { return nil }
            return NSBrowser.ColumnConfigurationDidChangeMessage(browser: browser)
        }
        @MainActor public static func makeNotification(_ message: NSBrowser.ColumnConfigurationDidChangeMessage) -> Notification {
            return Notification(name: name, object: message.browser, userInfo: nil)
        }
    }
}

extension NSMenu {
    /// NSMenuWillSendActionNotification
    public struct WillSendActionMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuWillSendActionNotification" as NSString) }
        public var menu: NSMenu
        public init(menu: NSMenu) {
            self.menu = menu
        }
    }
    /// NSMenuDidSendActionNotification
    public struct DidSendActionMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidSendActionNotification" as NSString) }
        public var menu: NSMenu
        public init(menu: NSMenu) {
            self.menu = menu
        }
    }
    /// NSMenuDidAddItemNotification
    public struct DidAddItemMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidAddItemNotification" as NSString) }
        public var menu: NSMenu
        public var itemIndex: Int
        public init(menu: NSMenu, itemIndex: Int) {
            self.menu = menu
            self.itemIndex = itemIndex
        }
    }
    /// NSMenuDidRemoveItemNotification
    public struct DidRemoveItemMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidRemoveItemNotification" as NSString) }
        public var menu: NSMenu
        public var itemIndex: Int
        public init(menu: NSMenu, itemIndex: Int) {
            self.menu = menu
            self.itemIndex = itemIndex
        }
    }
    /// NSMenuDidChangeItemNotification
    public struct DidChangeItemMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidChangeItemNotification" as NSString) }
        public var menu: NSMenu
        public var itemIndex: Int
        public init(menu: NSMenu, itemIndex: Int) {
            self.menu = menu
            self.itemIndex = itemIndex
        }
    }
    /// NSMenuDidBeginTrackingNotification
    public struct DidBeginTrackingMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidBeginTrackingNotification" as NSString) }
        public var menu: NSMenu
        public init(menu: NSMenu) {
            self.menu = menu
        }
    }
    /// NSMenuDidEndTrackingNotification
    public struct DidEndTrackingMessage {
        public typealias Subject = NSMenu
        public static var name: Notification.Name { Notification.Name(rawValue: "NSMenuDidEndTrackingNotification" as NSString) }
        public var menu: NSMenu
        public init(menu: NSMenu) {
            self.menu = menu
        }
    }
}

extension NSView {
    /// NSViewFrameDidChangeNotification
    public struct FrameDidChangeMessage {
        public typealias Subject = NSView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSViewFrameDidChangeNotification" as NSString) }
        public var view: NSView
        public init(view: NSView) {
            self.view = view
        }
    }
    /// NSViewBoundsDidChangeNotification
    public struct BoundsDidChangeMessage {
        public typealias Subject = NSView
        public static var name: Notification.Name { Notification.Name(rawValue: "NSViewBoundsDidChangeNotification" as NSString) }
        public var view: NSView
        public init(view: NSView) {
            self.view = view
        }
    }
}

extension NSToolbar {
    /// NSToolbarWillAddItemNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillAddItemMessage {
        public typealias Subject = NSToolbar
        public static var name: Notification.Name { Notification.Name(rawValue: "NSToolbarWillAddItemNotification" as NSString) }
        public var toolbar: NSToolbar
        public var item: NSToolbarItem
        public var newIndex: Int
        public init(toolbar: NSToolbar, item: NSToolbarItem, newIndex: Int) {
            self.toolbar = toolbar
            self.item = item
            self.newIndex = newIndex
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSToolbar.WillAddItemMessage? {
            guard notification.name == name else { return nil }
            guard let toolbar = notification.object as? NSToolbar else { return nil }
            guard let item: NSToolbarItem = _akInfo(notification, "item") as? NSToolbarItem else { return nil }
            guard let newIndex: Int = _akInt(_akInfo(notification, "newIndex")) else { return nil }
            return NSToolbar.WillAddItemMessage(toolbar: toolbar, item: item, newIndex: newIndex)
        }
        @MainActor public static func makeNotification(_ message: NSToolbar.WillAddItemMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["item"] = message.item
            info["newIndex"] = NSNumber(value: message.newIndex)
            return Notification(name: name, object: message.toolbar, userInfo: info)
        }
    }
    /// NSToolbarDidRemoveItemNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct DidRemoveItemMessage {
        public typealias Subject = NSToolbar
        public static var name: Notification.Name { Notification.Name(rawValue: "NSToolbarDidRemoveItemNotification" as NSString) }
        public var toolbar: NSToolbar
        public var item: NSToolbarItem
        public init(toolbar: NSToolbar, item: NSToolbarItem) {
            self.toolbar = toolbar
            self.item = item
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSToolbar.DidRemoveItemMessage? {
            guard notification.name == name else { return nil }
            guard let toolbar = notification.object as? NSToolbar else { return nil }
            guard let item: NSToolbarItem = _akInfo(notification, "item") as? NSToolbarItem else { return nil }
            return NSToolbar.DidRemoveItemMessage(toolbar: toolbar, item: item)
        }
        @MainActor public static func makeNotification(_ message: NSToolbar.DidRemoveItemMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["item"] = message.item
            return Notification(name: name, object: message.toolbar, userInfo: info)
        }
    }
}

extension NSTextAlternatives {
    /// NSTextAlternativesSelectedAlternativeStringNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct SelectedAlternativeStringMessage {
        public typealias Subject = NSTextAlternatives
        public static var name: Notification.Name { Notification.Name(rawValue: "NSTextAlternativesSelectedAlternativeStringNotification" as NSString) }
        public var textAlternatives: NSTextAlternatives
        public var alternativeString: String
        public init(textAlternatives: NSTextAlternatives, alternativeString: String) {
            self.textAlternatives = textAlternatives
            self.alternativeString = alternativeString
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSTextAlternatives.SelectedAlternativeStringMessage? {
            guard notification.name == name else { return nil }
            guard let textAlternatives = notification.object as? NSTextAlternatives else { return nil }
            guard let alternativeString: String = _akString(_akInfo(notification, "NSAlternativeString")) else { return nil }
            return NSTextAlternatives.SelectedAlternativeStringMessage(textAlternatives: textAlternatives, alternativeString: alternativeString)
        }
        @MainActor public static func makeNotification(_ message: NSTextAlternatives.SelectedAlternativeStringMessage) -> Notification {
            var info: [AnyHashable: Any] = [:]
            info["NSAlternativeString"] = message.alternativeString as NSString
            return Notification(name: name, object: message.textAlternatives, userInfo: info)
        }
    }
}

extension NSControl {
    /// NSControlTextDidBeginEditingNotification
    public struct TextDidBeginEditingMessage {
        public typealias Subject = NSControl
        public static var name: Notification.Name { Notification.Name(rawValue: "NSControlTextDidBeginEditingNotification" as NSString) }
        public var control: NSControl
        public var fieldEditor: NSText
        public init(control: NSControl, fieldEditor: NSText) {
            self.control = control
            self.fieldEditor = fieldEditor
        }
    }
    /// NSControlTextDidChangeNotification
    public struct TextDidChangeMessage {
        public typealias Subject = NSControl
        public static var name: Notification.Name { Notification.Name(rawValue: "NSControlTextDidChangeNotification" as NSString) }
        public var control: NSControl
        public var fieldEditor: NSText
        public init(control: NSControl, fieldEditor: NSText) {
            self.control = control
            self.fieldEditor = fieldEditor
        }
    }
    /// NSControlTextDidEndEditingNotification
    public struct TextDidEndEditingMessage {
        public typealias Subject = NSControl
        public static var name: Notification.Name { Notification.Name(rawValue: "NSControlTextDidEndEditingNotification" as NSString) }
        public var control: NSControl
        public var fieldEditor: NSText
        public init(control: NSControl, fieldEditor: NSText) {
            self.control = control
            self.fieldEditor = fieldEditor
        }
    }
}

extension NSPopUpButtonCell {
    /// NSPopUpButtonCellWillPopUpNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillPopUpMessage {
        public typealias Subject = NSPopUpButtonCell
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopUpButtonCellWillPopUpNotification" as NSString) }
        public var popUpButtonCell: NSPopUpButtonCell
        public init(popUpButtonCell: NSPopUpButtonCell) {
            self.popUpButtonCell = popUpButtonCell
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSPopUpButtonCell.WillPopUpMessage? {
            guard notification.name == name else { return nil }
            guard let popUpButtonCell = notification.object as? NSPopUpButtonCell else { return nil }
            return NSPopUpButtonCell.WillPopUpMessage(popUpButtonCell: popUpButtonCell)
        }
        @MainActor public static func makeNotification(_ message: NSPopUpButtonCell.WillPopUpMessage) -> Notification {
            return Notification(name: name, object: message.popUpButtonCell, userInfo: nil)
        }
    }
}

extension NSPopUpButton {
    /// NSPopUpButtonWillPopUpNotification (conformidade com NotificationCenter.MainActorMessage: fica para quando o Foundation do mOS tiver o protocolo)
    public struct WillPopUpMessage {
        public typealias Subject = NSPopUpButton
        public static var name: Notification.Name { Notification.Name(rawValue: "NSPopUpButtonWillPopUpNotification" as NSString) }
        public var popUpButton: NSPopUpButton
        public init(popUpButton: NSPopUpButton) {
            self.popUpButton = popUpButton
        }
        @MainActor public static func makeMessage(_ notification: Notification) -> NSPopUpButton.WillPopUpMessage? {
            guard notification.name == name else { return nil }
            guard let popUpButton = notification.object as? NSPopUpButton else { return nil }
            return NSPopUpButton.WillPopUpMessage(popUpButton: popUpButton)
        }
        @MainActor public static func makeNotification(_ message: NSPopUpButton.WillPopUpMessage) -> Notification {
            return Notification(name: name, object: message.popUpButton, userInfo: nil)
        }
    }
}

extension NSComboBox {
    /// NSComboBoxSelectionDidChangeNotification
    public struct SelectionDidChangeMessage {
        public typealias Subject = NSComboBox
        public static var name: Notification.Name { Notification.Name(rawValue: "NSComboBoxSelectionDidChangeNotification" as NSString) }
        public var comboBox: NSComboBox
        public init(comboBox: NSComboBox) {
            self.comboBox = comboBox
        }
    }
    /// NSComboBoxSelectionIsChangingNotification
    public struct SelectionIsChangingMessage {
        public typealias Subject = NSComboBox
        public static var name: Notification.Name { Notification.Name(rawValue: "NSComboBoxSelectionIsChangingNotification" as NSString) }
        public var comboBox: NSComboBox
        public init(comboBox: NSComboBox) {
            self.comboBox = comboBox
        }
    }
    /// NSComboBoxWillDismissNotification
    public struct WillDismissMessage {
        public typealias Subject = NSComboBox
        public static var name: Notification.Name { Notification.Name(rawValue: "NSComboBoxWillDismissNotification" as NSString) }
        public var comboBox: NSComboBox
        public init(comboBox: NSComboBox) {
            self.comboBox = comboBox
        }
    }
    /// NSComboBoxWillPopUpNotification
    public struct WillPopUpMessage {
        public typealias Subject = NSComboBox
        public static var name: Notification.Name { Notification.Name(rawValue: "NSComboBoxWillPopUpNotification" as NSString) }
        public var comboBox: NSComboBox
        public init(comboBox: NSComboBox) {
            self.comboBox = comboBox
        }
    }
}

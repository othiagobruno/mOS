// mOS — overlay Foundation: a ponte do DateInterval (FoundationEssentials) com o NSDateInterval do libSystem
// (fdn_formatters.c), como no Foundation da Apple (DateInterval.swift, bloco FOUNDATION_FRAMEWORK). Fica no mesmo
// módulo do tipo, para o nome mangled ser o do macOS ($s10Foundation12DateIntervalV36_unconditionallyBridge...).
// As datas passam por timeIntervalSince1970, como as outras pontes de ValueBridging.swift.

@available(macOS 10.12, iOS 10.0, watchOS 3.0, tvOS 10.0, *)
extension DateInterval: ReferenceConvertible, _ObjectiveCBridgeable {
    public typealias ReferenceType = NSDateInterval

    public static func _getObjectiveCType() -> Any.Type { NSDateInterval.self }

    @_semantics("convertToObjectiveC")
    public func _bridgeToObjectiveC() -> NSDateInterval {
        NSDateInterval(start: start._bridgeToObjectiveC(), duration: duration)
    }

    internal static func _mosDateInterval(_ x: NSDateInterval) -> DateInterval {
        // NSDateInterval aceita duração negativa; o DateInterval do Swift não (precondition no init).
        DateInterval(start: Date(timeIntervalSince1970: x.startDate.timeIntervalSince1970), duration: max(0, x.duration))
    }

    public static func _forceBridgeFromObjectiveC(_ x: NSDateInterval, result: inout DateInterval?) {
        result = _mosDateInterval(x)
    }

    public static func _conditionallyBridgeFromObjectiveC(_ x: NSDateInterval, result: inout DateInterval?) -> Bool {
        result = _mosDateInterval(x)
        return true
    }

    @_effects(readonly)
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSDateInterval?) -> DateInterval {
        guard let source else { return DateInterval() }
        return _mosDateInterval(source)
    }
}

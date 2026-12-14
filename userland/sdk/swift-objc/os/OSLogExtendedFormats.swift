// mOS — interpolações do OSLogMessage que o SDK do macOS 11+ tem e o protótipo do projeto Swift
// (userland/third_party/swift-oslog) não tem: os inteiros de tamanho fixo, os formatos estendidos de Int32
// (%{bool}d, %{time_t}d, %{darwin.errno}d...), o Bool e os ponteiros com tamanho (%{uuid_t}.*P...). Os
// especificadores são os do formato público do os_log; o buffer segue o do protótipo (cabeçalho, tamanho, valor).

import ObjectiveC

// MARK: - Inteiros de tamanho fixo (o protótipo tem Int, Int32 e UInt)

extension OSLogInterpolation {
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> Int8,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> Int16,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> Int64,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> UInt8,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> UInt16,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> UInt32,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> UInt64,
                                             format: OSLogIntegerFormatting = .decimal,
                                             align: OSLogStringAlignment = .none, privacy: OSLogPrivacy = .auto) {
        appendInteger(number, format: format, align: align, privacy: privacy)
    }
}

// MARK: - Formatos estendidos (a ordem dos casos é a do SDK)

public enum OSLogBoolFormat {
    case truth    // true/false (%{bool}d)
    case answer   // YES/NO (%{BOOL}d)
}

public enum OSLogInt32ExtendedFormat {
    case ipv4Address
    case secondsSince1970
    case darwinErrno
    case darwinMode
    case darwinSignal
    case machErrno
    case bitrate
    case bitrateIEC
    case byteCount
    case byteCountIEC
    case truth
    case answer
}

public enum OSLogIntExtendedFormat {
    case bitrate
    case bitrateIEC
    case byteCount
    case byteCountIEC
    case secondsSince1970

    @_semantics("constant_evaluable") @_alwaysEmitIntoClient @_optimize(none)
    internal var tag: String {
        switch self {
        case .bitrate: return "bitrate"
        case .bitrateIEC: return "iec-bitrate"
        case .byteCount: return "bytes"
        case .byteCountIEC: return "iec-bytes"
        case .secondsSince1970: return "time_t"
        @unknown default: return ""
        }
    }
}

public enum OSLogPointerFormat {
    case ipv6Address
    case timeval
    case timespec
    case uuid
    case sockaddr
    case none
}

extension OSLogInterpolation {
    /// "{privacidade,tag}" (ou só um dos dois) entre o % e o especificador de conversão. Sem String.isEmpty: o
    /// avaliador de constantes do compilador só segue as operações de String que o OSLog usa.
    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal func _mosDecoration(_ privacy: OSLogPrivacy, _ tag: String, hasTag: Bool) -> String {
        if let p = privacy.privacySpecifier {
            var s = "{"
            s += p
            if hasTag {
                s += ","
                s += tag
            }
            s += "}"
            return s
        }
        if hasTag {
            var s = "{"
            s += tag
            s += "}"
            return s
        }
        return ""
    }

    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal func getInt32BoolFormat(_ format: OSLogBoolFormat) -> OSLogInt32ExtendedFormat {
        switch format {
        case .truth: return .truth
        case .answer: return .answer
        @unknown default: return .truth
        }
    }

    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal func getExtendedFormatSpecifier(_ format: OSLogInt32ExtendedFormat, _ privacy: OSLogPrivacy) -> String {
        let tag: String
        switch format {
        case .ipv4Address: tag = "network:in_addr"
        case .secondsSince1970: tag = "time_t"
        case .darwinErrno: tag = "darwin.errno"
        case .darwinMode: tag = "darwin.mode"
        case .darwinSignal: tag = "darwin.signal"
        case .machErrno: tag = "mach.errno"
        case .bitrate: tag = "bitrate"
        case .bitrateIEC: tag = "iec-bitrate"
        case .byteCount: tag = "bytes"
        case .byteCountIEC: tag = "iec-bytes"
        case .truth: tag = "bool"
        case .answer: tag = "BOOL"
        @unknown default: tag = "bool"
        }
        var s = "%"
        s += _mosDecoration(privacy, tag, hasTag: true)
        s += "d"
        return s
    }

    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal func getPointerFormatSpecifier(_ format: OSLogPointerFormat, _ privacy: OSLogPrivacy) -> String {
        let tag: String
        var hasTag = true
        switch format {
        case .ipv6Address: tag = "network:in6_addr"
        case .timeval: tag = "timeval"
        case .timespec: tag = "timespec"
        case .uuid: tag = "uuid_t"
        case .sockaddr: tag = "network:sockaddr"
        case .none: tag = ""; hasTag = false
        @unknown default: tag = ""; hasTag = false
        }
        var s = "%"
        s += _mosDecoration(privacy, tag, hasTag: hasTag)
        s += ".*P"
        return s
    }

    /// Int32 com um formato estendido: um escalar de 4 bytes.
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> Int32,
                                             format: OSLogInt32ExtendedFormat, privacy: OSLogPrivacy = .auto) {
        guard argumentCount < maxOSLogArgumentCount else { return }
        formatString += getExtendedFormatSpecifier(format, privacy)
        if privacy.hasMask { appendMaskArgument(privacy) }
        addIntHeaders(privacy, sizeForEncoding(Int32.self))
        arguments.append(number)
        argumentCount += 1
    }

    /// Bool: vai como Int32 (0 ou 1) com %{bool}d ou %{BOOL}d.
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ boolean: @autoclosure @escaping () -> Bool,
                                             format: OSLogBoolFormat = .truth, privacy: OSLogPrivacy = .auto) {
        appendInterpolation(boolean() ? 1 as Int32 : 0, format: getInt32BoolFormat(format), privacy: privacy)
    }

    /// Int com um formato estendido de 64 bits (%{bytes}ld...).
    @_semantics("constant_evaluable") @_alwaysEmitIntoClient @_optimize(none)
    @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ number: @autoclosure @escaping () -> Int,
                                             format: OSLogIntExtendedFormat, privacy: OSLogPrivacy = .auto) {
        guard argumentCount < maxOSLogArgumentCount else { return }
        var s = "%"
        s += _mosDecoration(privacy, format.tag, hasTag: true)
        s += "ld"
        formatString += s
        if privacy.hasMask { appendMaskArgument(privacy) }
        addIntHeaders(privacy, sizeForEncoding(Int.self))
        arguments.append(number)
        argumentCount += 1
    }

    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal mutating func addPointerHeaders(_ privacy: OSLogPrivacy) {
        arguments.append(getArgumentHeader(privacy: privacy, type: .pointer))
        let byteCount = pointerSizeInBytes()
        arguments.append(UInt8(byteCount))
        totalBytesForSerializingArguments += byteCount + 2
        preamble = getUpdatedPreamble(privacy: privacy, isScalar: false)
    }

    /// Um bloco de memória: o tamanho (o * de %.*P) e depois o ponteiro; o log unificado copia os bytes.
    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ pointer: @autoclosure @escaping () -> UnsafeRawPointer,
                                             bytes: @autoclosure @escaping () -> Int,
                                             format: OSLogPointerFormat = .none, privacy: OSLogPrivacy = .auto) {
        guard argumentCount < maxOSLogArgumentCount else { return }
        formatString += getPointerFormatSpecifier(format, privacy)
        appendPrecisionArgument(bytes)
        if privacy.hasMask { appendMaskArgument(privacy) }
        addPointerHeaders(privacy)
        arguments.append(pointer)
        argumentCount += 1
    }

    @_semantics("constant_evaluable") @inlinable @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public mutating func appendInterpolation(_ pointer: @autoclosure @escaping () -> UnsafeRawBufferPointer,
                                             format: OSLogPointerFormat = .none, privacy: OSLogPrivacy = .auto) {
        appendInterpolation(pointer().baseAddress!, bytes: pointer().count, format: format, privacy: privacy)
    }
}

extension OSLogArguments {
    @_semantics("constant_evaluable") @inlinable @_optimize(none)
    internal mutating func append(_ value: @escaping () -> UnsafeRawPointer) {
        argumentClosures.append({ (position, _, _) in
            let p = value()
            let byteCount = pointerSizeInBytes()
            let dest = UnsafeMutableRawBufferPointer(start: position, count: byteCount)
            withUnsafeBytes(of: p) { dest.copyMemory(from: $0) }
            position += byteCount
        })
    }
}

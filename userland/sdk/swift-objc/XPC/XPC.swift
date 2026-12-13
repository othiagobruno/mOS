// mOS — overlay Swift "XPC" da variante com interop ObjC (docs/swift-objc-runtime.md). A API é a do overlay XPC do
// projeto Swift (stdlib/public/Darwin/XPC/XPC.swift, Apache 2.0 com Runtime Library Exception): as macros de
// xpc/xpc.h e xpc/connection.h (XPC_TYPE_*, XPC_ERROR_*, XPC_BOOL_*) viram variáveis globais do módulo XPC.
// O original lê os valores pelos shims em C (_SwiftXPCOverlayShims); aqui não há módulo C do XPC no include do
// overlay, então os endereços vêm do libXPC em C do libSystem do mOS (xpc.c) por dlsym, como as fontes do Dispatch.
//
// Tipos: xpc_type_t (const struct _xpc_type_s *) é OpaquePointer, o mesmo nome que o Swift dá ao ponteiro opaco.
// xpc_object_t é o existencial do protocolo OS_xpc_object (um ponteiro de objeto, contado pelo objc_retain); sem o
// módulo C, os getters dessas variáveis são funções com o nome mangled do SDK que devolvem AnyObject, que tem a mesma
// convenção (um ponteiro +1 em rax), como os inicializadores do overlay os.

import Darwin

// MARK: - endereços do libSystem

/// &_xpc_type_x, &_xpc_error_x...: dados exportados pelo xpc.c do libSystem
@usableFromInline internal func _mos_xpc_sym(_ name: String) -> UnsafeMutableRawPointer {
    guard let p = dlsym(UnsafeMutableRawPointer(bitPattern: -2), name) else { fatalError("XPC: \(name) ausente no libSystem") }
    return p
}

@usableFromInline internal func _mos_xpc_type(_ name: String) -> OpaquePointer { OpaquePointer(_mos_xpc_sym(name)) }

/// os objetos estáticos (erros, booleanos) recebem o isa da classe OS_xpc_object na primeira chamada a uma função xpc_
/// do libSystem; xpc_get_type(NULL) faz só isso e devolve NULL
@_silgen_name("xpc_get_type") internal func _mos_xpc_get_type(_ o: UnsafeMutableRawPointer?) -> OpaquePointer?

@usableFromInline internal func _mos_xpc_static(_ name: String) -> AnyObject {
    _ = _mos_xpc_get_type(nil)
    return unsafeBitCast(_mos_xpc_sym(name), to: AnyObject.self)
}

// MARK: - XPC_TYPE_* (xpc/xpc.h)

public var XPC_TYPE_CONNECTION: OpaquePointer { _mos_xpc_type("_xpc_type_connection") }
public var XPC_TYPE_ENDPOINT: OpaquePointer { _mos_xpc_type("_xpc_type_endpoint") }
public var XPC_TYPE_NULL: OpaquePointer { _mos_xpc_type("_xpc_type_null") }
public var XPC_TYPE_BOOL: OpaquePointer { _mos_xpc_type("_xpc_type_bool") }
public var XPC_TYPE_INT64: OpaquePointer { _mos_xpc_type("_xpc_type_int64") }
public var XPC_TYPE_UINT64: OpaquePointer { _mos_xpc_type("_xpc_type_uint64") }
public var XPC_TYPE_DOUBLE: OpaquePointer { _mos_xpc_type("_xpc_type_double") }
public var XPC_TYPE_DATE: OpaquePointer { _mos_xpc_type("_xpc_type_date") }
public var XPC_TYPE_DATA: OpaquePointer { _mos_xpc_type("_xpc_type_data") }
public var XPC_TYPE_STRING: OpaquePointer { _mos_xpc_type("_xpc_type_string") }
public var XPC_TYPE_UUID: OpaquePointer { _mos_xpc_type("_xpc_type_uuid") }
public var XPC_TYPE_FD: OpaquePointer { _mos_xpc_type("_xpc_type_fd") }
public var XPC_TYPE_SHMEM: OpaquePointer { _mos_xpc_type("_xpc_type_shmem") }
public var XPC_TYPE_ARRAY: OpaquePointer { _mos_xpc_type("_xpc_type_array") }
public var XPC_TYPE_DICTIONARY: OpaquePointer { _mos_xpc_type("_xpc_type_dictionary") }
public var XPC_TYPE_ERROR: OpaquePointer { _mos_xpc_type("_xpc_type_error") }
public var XPC_TYPE_ACTIVITY: OpaquePointer { _mos_xpc_type("_xpc_type_activity") }
public var XPC_TYPE_MACH_SEND: OpaquePointer { _mos_xpc_type("_xpc_type_mach_send") }
public var XPC_TYPE_MACH_RECV: OpaquePointer { _mos_xpc_type("_xpc_type_mach_recv") }
public var XPC_TYPE_RICH_ERROR: OpaquePointer { _mos_xpc_type("_xpc_type_rich_error") }

// MARK: - chaves e constantes (xpc/xpc.h)

/// no SDK são `let`; o símbolo que os clientes chamam é o getter, igual ao de uma `var` só de leitura
public var XPC_ERROR_KEY_DESCRIPTION: UnsafePointer<Int8> {
    _mos_xpc_sym("_xpc_error_key_description").load(as: UnsafePointer<Int8>.self)
}
public var XPC_EVENT_KEY_NAME: UnsafePointer<Int8> {
    _mos_xpc_sym("_xpc_event_key_name").load(as: UnsafePointer<Int8>.self)
}

/// índice "acrescente no fim" do xpc_array_set_*
public var XPC_ARRAY_APPEND: Int { -1 }

// MARK: - objetos estáticos (xpc/xpc.h, xpc/connection.h): getters com o nome do SDK

@_silgen_name("$s3XPC0A10_BOOL_TRUESo13OS_xpc_object_pvg")
public func _mosXPCBoolTrue() -> AnyObject { _mos_xpc_static("_xpc_bool_true") }

@_silgen_name("$s3XPC0A11_BOOL_FALSESo13OS_xpc_object_pvg")
public func _mosXPCBoolFalse() -> AnyObject { _mos_xpc_static("_xpc_bool_false") }

@_silgen_name("$s3XPC0A29_ERROR_CONNECTION_INTERRUPTEDSo13OS_xpc_object_pvg")
public func _mosXPCErrorConnectionInterrupted() -> AnyObject { _mos_xpc_static("_xpc_error_connection_interrupted") }

@_silgen_name("$s3XPC0A25_ERROR_CONNECTION_INVALIDSo13OS_xpc_object_pvg")
public func _mosXPCErrorConnectionInvalid() -> AnyObject { _mos_xpc_static("_xpc_error_connection_invalid") }

@_silgen_name("$s3XPC0A27_ERROR_TERMINATION_IMMINENTSo13OS_xpc_object_pvg")
public func _mosXPCErrorTerminationImminent() -> AnyObject { _mos_xpc_static("_xpc_error_termination_imminent") }

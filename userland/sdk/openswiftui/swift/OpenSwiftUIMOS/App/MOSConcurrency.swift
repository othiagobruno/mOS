// mOS — descritores de protocolo que o OpenSwiftUI procura em tempo de execução. Task, TaskPriority e AsyncStream
// vêm do _Concurrency de verdade (o módulo de UI é compilado com a importação implícita dele).
#if !OPENSWIFTUI_SWIFTUI_RENDERER

@_silgen_name("_mos_pd")
func _mosProtocolPointer(_ which: Int32) -> UnsafeRawPointer

func _observableObjectProtocolDescriptor() -> UnsafeRawPointer { _mosProtocolPointer(0) }
func _commandsProtocolDescriptor() -> UnsafeRawPointer { _mosProtocolPointer(1) }
func _sceneProtocolDescriptor() -> UnsafeRawPointer { _mosProtocolPointer(2) }
func _previewProviderProtocolDescriptor() -> UnsafeRawPointer { _mosProtocolPointer(3) }

#endif

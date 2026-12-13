// mOS — o resto do overlay ObjectiveC do SDK: objc_enumerateClasses (macOS 13) com ObjCClassList e
// ObjCEnumerationImage, e os YES/NO indisponíveis. Assinaturas da interface pública do SDK; implementação do mOS,
// sobre objc_copyClassList, class_getImageName, class_conformsToProtocol e class_getSuperclass do libSystem.

import Darwin

@available(*, unavailable, message: "Use 'Bool' value 'true' instead")
public var YES: ObjCBool { return ObjCBool(true) }

@available(*, unavailable, message: "Use 'Bool' value 'false' instead")
public var NO: ObjCBool { return ObjCBool(false) }

/// De onde objc_enumerateClasses tira as classes: as criadas em tempo de execução (objc_allocateClassPair), as de
/// uma imagem (o identificador do dlopen ou um endereço dentro dela) ou as do cabeçalho Mach-O dado.
@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
public enum ObjCEnumerationImage {
  case dynamicClasses
  case image(UnsafeRawPointer)
  case machHeader(UnsafeRawPointer)
}

@available(*, unavailable)
extension ObjCEnumerationImage: Sendable {}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
public struct ObjCClassList: Sequence {
  public typealias Element = AnyClass

  internal let _classes: [AnyClass]

  public class Iterator: IteratorProtocol {
    internal let _classes: [AnyClass]
    internal var _i = 0
    internal init(_ classes: [AnyClass]) { _classes = classes }
    public func next() -> AnyClass? {
      guard _i < _classes.count else { return nil }
      defer { _i += 1 }
      return _classes[_i]
    }
  }

  public func makeIterator() -> Iterator { return Iterator(_classes) }
}

@available(*, unavailable)
extension ObjCClassList: Sendable {}

/// O caminho da imagem que contém o endereço, como o class_getImageName devolve.
private func _mos_caminhoDaImagem(_ p: UnsafeRawPointer) -> String? {
  var info = Dl_info()
  guard dladdr(p, &info) != 0, let nome = info.dli_fname else { return nil }
  return String(cString: nome)
}

@available(macOS 13.0, iOS 16.0, tvOS 16.0, watchOS 9.0, *)
public func objc_enumerateClasses(
  fromImage: ObjCEnumerationImage = .machHeader(#dsohandle),
  matchingNamePrefix: String? = nil,
  conformingTo: `Protocol`? = nil,
  subclassing: AnyClass? = nil
) -> ObjCClassList {
  let imagem: String?
  let soDinamicas: Bool
  switch fromImage {
  case .dynamicClasses: imagem = nil; soDinamicas = true
  case .image(let p), .machHeader(let p): imagem = _mos_caminhoDaImagem(p); soDinamicas = false
  }
  var achadas: [AnyClass] = []
  var n: UInt32 = 0
  guard let lista = objc_copyClassList(&n) else { return ObjCClassList(_classes: []) }
  defer { free(UnsafeMutableRawPointer(lista)) }
  for i in 0..<Int(n) {
    let cls: AnyClass = lista[i]
    let nomeImg = class_getImageName(cls).map { String(cString: $0) }
    if soDinamicas {
      if nomeImg != nil { continue }
    } else if let imagem = imagem, nomeImg != imagem {
      continue
    }
    if let prefixo = matchingNamePrefix, !String(cString: class_getName(cls)).hasPrefix(prefixo) { continue }
    if let proto = conformingTo, !class_conformsToProtocol(cls, proto) { continue }
    if let base = subclassing {
      var c: AnyClass? = cls
      while let atual = c, atual !== base { c = class_getSuperclass(atual) }
      if c == nil { continue }
    }
    achadas.append(cls)
  }
  return ObjCClassList(_classes: achadas)
}

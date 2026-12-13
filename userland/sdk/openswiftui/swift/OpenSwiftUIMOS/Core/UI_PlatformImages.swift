// mOS — imagens da plataforma (NSImage do AppKit do mOS) para o desenho das imagens do SwiftUI (entra no módulo
// OpenSwiftUICore). Image(nsImage:) (SwiftUI/UI/UI_NSImage.swift) registra o objeto aqui e põe na chave da imagem
// (NamedImage.BitmapKey) um nome reservado; MOSImage.lookup (OpenSwiftUIMOS/Core/MOSImage.swift) reconhece o nome
// e devolve o próprio objeto como alça, que o mos_image_draw desenha como desenha os arquivos do bundle (os dois
// são NSImage, userland/libsystem/swiftbridge_image.c). O registro guarda o objeto fraco: quem o mantém vivo é o
// Image que está no grafo.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
package import Foundation

package enum MOSPlatformImages {
    private final class Entry {
        weak var object: AnyObject?
        let width: Double
        let height: Double
        init(object: AnyObject, width: Double, height: Double) {
            self.object = object
            self.width = width
            self.height = height
        }
    }

    /// Prefixo dos nomes reservados (um nome de arquivo não começa com U+0001).
    package static let prefix = "\u{1}mos.platform-image."

    nonisolated(unsafe) private static var entries: [String: Entry] = [:]

    /// Registra o objeto (com o tamanho em pontos) e devolve o nome que a chave da imagem deve levar.
    package static func name(for object: AnyObject, width: Double, height: Double) -> String {
        let address = UInt(bitPattern: Unmanaged.passUnretained(object).toOpaque())
        let name = prefix + String(address, radix: 16)
        if let entry = entries[name], entry.object === object, entry.width == width, entry.height == height {
            return name
        }
        if entries.count >= 256 {
            entries = entries.filter { $0.value.object != nil }
        }
        entries[name] = Entry(object: object, width: width, height: height)
        return name
    }

    /// O objeto registrado com este nome (alça para o mos_image_draw) e o tamanho dele; nil se o nome não é
    /// reservado ou o objeto já foi liberado.
    package static func lookup(_ name: String) -> (handle: UnsafeMutableRawPointer, width: Double, height: Double)? {
        guard name.hasPrefix(prefix), let entry = entries[name], let object = entry.object else { return nil }
        return (Unmanaged.passUnretained(object).toOpaque(), entry.width, entry.height)
    }
}
#endif

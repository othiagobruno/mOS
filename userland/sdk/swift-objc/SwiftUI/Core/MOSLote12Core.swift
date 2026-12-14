// mOS — lote 12 do SwiftUI: as APIs com tipos do UIKit que o SwiftUI de iOSSupport (Mac Catalyst) exporta e que o
// corpus pede. O mOS serve o mesmo SwiftUI.framework nos dois caminhos, então os nomes ficam aqui, no Core, como os
// membros de Color e Image no SwiftUICore da Apple. Os tipos (UIColor, UIImage, UIKeyboardType) vêm só como nomes do
// AppKit.h do build (sdk/AppKit/AppKit.h): o SwiftUI não liga com o UIKit e fala com os objetos pela ponte ObjC.
//  - Color(uiColor:) e Color(_: UIColor): pela CGColor do UIColor.
//  - Image(uiImage:): pela CGImage e pela escala do UIImage, numa NSImage com uma NSBitmapImageRep.
//  - View.keyboardType(_:): no Mac o teclado é o físico, e o SwiftUI da Apple no Catalyst também não muda nada
//    para o modificador; a view volta como veio.
public import AppKit
public import CoreGraphics
import MOSBridge

@available(macOS 12.0, *)
extension Color {
    /// Uma cor a partir de um UIColor (a CGColor dele; preto se o objeto não responder).
    public init(uiColor: UIColor) {
        let objeto = Unmanaged.passUnretained(uiColor as AnyObject).toOpaque()
        if let cg = mos_send(objeto, "CGColor") {
            self.init(cgColor: Unmanaged<CGColor>.fromOpaque(cg).takeUnretainedValue())
        } else {
            self.init(cgColor: CGColor(gray: 0, alpha: 1))
        }
    }

    public init(_ color: UIColor) {
        self.init(uiColor: color)
    }
}

@available(macOS 12.0, *)
extension Image {
    /// Uma imagem a partir de um UIImage: a CGImage dele numa NSImage do tamanho em pontos (pixels / escala).
    public init(uiImage: UIImage) {
        let objeto = Unmanaged.passUnretained(uiImage as AnyObject).toOpaque()
        let escala = max(mos_send_ret_d(objeto, "scale"), 1)
        guard let cg = mos_send(objeto, "CGImage"),
              let alocado = mos_send(mos_class("NSBitmapImageRep"), "alloc"),
              let rep = mos_send_p(alocado, "initWithCGImage:", cg),
              let imagem = mos_send(mos_send(mos_class("NSImage"), "alloc"), "init")
        else {
            self.init(nsImage: NSImage())
            return
        }
        let cgImagem = Unmanaged<CGImage>.fromOpaque(cg).takeUnretainedValue()
        _ = mos_send_p(imagem, "addRepresentation:", rep)
        mos_release(rep)
        let ns = Unmanaged<NSImage>.fromOpaque(imagem).takeRetainedValue()
        ns.size = CGSize(width: CGFloat(cgImagem.width) / CGFloat(escala),
                         height: CGFloat(cgImagem.height) / CGFloat(escala))
        self.init(nsImage: ns)
    }
}

@available(macOS 12.0, *)
extension View {
    /// O tipo de teclado de um campo de texto. No Mac o teclado é o físico: a view volta como veio.
    nonisolated public func keyboardType(_ type: UIKeyboardType) -> some View {
        self
    }
}

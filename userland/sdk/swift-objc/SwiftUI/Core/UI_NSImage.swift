// mOS — Image(nsImage:) do SwiftUI.framework, com a assinatura da Apple. Mora no módulo OpenSwiftUICore (como
// MOSAppKitCore.swift) para o nome mangled sair sem contexto de extensão ($s7SwiftUI5ImageV02nsC0..., não
// $s7SwiftUI5ImageVAAE02nsC0...). O upstream tem a conversão em NSImageConversions.swift sob canImport(AppKit), que o
// build do mOS desliga; aqui ela é refeita sobre o desenho de imagens do mOS: o NSImage é registrado em
// MOSPlatformImages (OpenSwiftUIMOS/Core/UI_PlatformImages.swift) e o GraphicsImage leva .named(.bitmap(chave)) com o
// nome reservado; o renderer acha o mesmo objeto pela chave e o desenha com mos_image_draw
// (drawInRect:fromRect:operation:fraction: do NSImage do AppKit do mOS). O tamanho é o `size` do NSImage em pontos
// (escala 1), como no macOS.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import Foundation

@available(macOS 10.15, *)
extension Image {
    /// Cria uma imagem do SwiftUI a partir de um NSImage.
    public init(nsImage: NSImage) {
        self.init(MOSNSImageProvider(image: nsImage))
    }
}

/// Provedor de Image(nsImage:): o próprio objeto (igualdade por identidade, como no macOS).
private struct MOSNSImageProvider: ImageProvider {
    var image: NSImage

    static func == (lhs: MOSNSImageProvider, rhs: MOSNSImageProvider) -> Bool {
        lhs.image === rhs.image
    }

    func resolve(in context: ImageResolutionContext) -> Image.Resolved {
        let environment = context.environment
        let size = image.size
        let width = Double(size.width), height = Double(size.height)
        let name = MOSPlatformImages.name(for: image, width: width, height: height)
        let key = NamedImage.BitmapKey(name: name, location: .bundle(Bundle.main), in: environment)
        var graphicsImage = GraphicsImage(
            contents: .named(.bitmap(key)),
            scale: 1,
            unrotatedPixelSize: CGSize(width: width, height: height),
            orientation: .up,
            isTemplate: environment.imageIsTemplate()
        )
        if environment.shouldRedactContent { graphicsImage.redact(in: environment) }
        return Image.Resolved(image: graphicsImage, decorative: false, label: nil)
    }

    func resolveNamedImage(in context: ImageResolutionContext) -> Image.NamedResolved? {
        nil
    }
}
#endif

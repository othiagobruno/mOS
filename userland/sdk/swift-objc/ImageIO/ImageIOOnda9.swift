// mOS — overlay Swift do ImageIO (no SDK da Apple ele mora dentro do próprio framework, em
// /System/Library/Frameworks/ImageIO.framework/Versions/A/ImageIO; tools/build-swift-overlays-sdk.sh).
// O .swiftinterface do SDK (macOS 27) só publica o enum AuxiliaryType, @usableFromInline para o código inlinável dos
// clientes, e dois operadores. Por baixo, a API C do ImageIO do libSystem, declarada em include/ImageIO_mos.h.
@_exported import ImageIO

infix operator *^ : MultiplicationPrecedence
infix operator +^ : AdditionPrecedence

/// Os tipos de dados auxiliares de uma imagem. O valor bruto é o texto da constante kCGImageAuxiliaryDataType* que o
/// CGImageSourceCopyAuxiliaryDataInfoAtIndex e o CGImageDestinationAddAuxiliaryDataInfo recebem (lido do ImageIO do
/// macOS 27, caso a caso; a ordem dos casos é a do SDK, que fixa as etiquetas do enum).
@available(macOS 27.0, iOS 27.0, tvOS 27.0, watchOS 27.0, visionOS 27.0, *)
@usableFromInline
internal enum AuxiliaryType: String {
    case alpha = "kCGImageAuxiliaryDataTypeAlpha"
    case depth = "kCGImageAuxiliaryDataTypeDepth"
    case disparity = "kCGImageAuxiliaryDataTypeDisparity"
    case hdrGainMap = "kCGImageAuxiliaryDataTypeHDRGainMap"
    case isoGainMap = "kCGImageAuxiliaryDataTypeISOGainMap"
    case portraitEffectsMatte = "kCGImageAuxiliaryDataTypePortraitEffectsMatte"
    case semanticSegmentationGlassesMatte = "kCGImageAuxiliaryDataTypeSemanticSegmentationGlassesMatte"
    case semanticSegmentationHairMatte = "kCGImageAuxiliaryDataTypeSemanticSegmentationHairMatte"
    case semanticSegmentationSkinMatte = "kCGImageAuxiliaryDataTypeSemanticSegmentationSkinMatte"
    case semanticSegmentationSkyMatte = "kCGImageAuxiliaryDataTypeSemanticSegmentationSkyMatte"
    case semanticSegmentationTeethMatte = "kCGImageAuxiliaryDataTypeSemanticSegmentationTeethMatte"
}

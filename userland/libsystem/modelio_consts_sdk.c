/*
 * mOS libSystem — ModelIO: as constantes de texto (NSString/CFString) que o framework exporta.
 * Cada uma tem o valor que o ModelIO do macOS guarda nela (lido do próprio framework, não inventado): quem compara
 * a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 * As que aparecem nos headers públicos do SDK vêm primeiro; depois, as exportadas sem header, com o mesmo valor.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

/* headers públicos */
K(MDLVertexAttributeAnisotropy, "anisotropy")
K(MDLVertexAttributeBinormal, "binormal")
K(MDLVertexAttributeBitangent, "bitangent")
K(MDLVertexAttributeColor, "color")
K(MDLVertexAttributeEdgeCrease, "edgeCrease")
K(MDLVertexAttributeJointIndices, "jointIndices")
K(MDLVertexAttributeJointWeights, "jointWeights")
K(MDLVertexAttributeNormal, "normal")
K(MDLVertexAttributeOcclusionValue, "occlusionValue")
K(MDLVertexAttributePosition, "position")
K(MDLVertexAttributeShadingBasisU, "shadingBasisU")
K(MDLVertexAttributeShadingBasisV, "shadingBasisV")
K(MDLVertexAttributeSubdivisionStencil, "subdivisionStencil")
K(MDLVertexAttributeTangent, "tangent")
K(MDLVertexAttributeTextureCoordinate, "textureCoordinate")
K(kUTType3dObject, "public.geometry-definition-format")
K(kUTTypeAlembic, "public.alembic")
K(kUTTypePolygon, "public.polygon-file-format")
K(kUTTypeStereolithography, "public.standard-tesselated-geometry-format")
K(kUTTypeUniversalSceneDescription, "com.pixar.universal-scene-description")
K(kUTTypeUniversalSceneDescriptionMobile, "com.pixar.universal-scene-description-mobile")

/* exportadas sem header */
K(MDLAssetLoadingOptionAssetAtTime, "kMDLAssetAssetAtTime")
K(MDLAssetLoadingOptionBufferAllocator, "kMDLAssetBufferAllocator")
K(MDLAssetLoadingOptionComputeBitangents, "kMDLAssetComputeBitangents")
K(MDLAssetLoadingOptionComputeExtents, "kMDLAssetComputeExtents")
K(MDLAssetLoadingOptionComputeFaceNormals, "kMDLAssetComputeFaceNormals")
K(MDLAssetLoadingOptionComputeTangents, "kMDLAssetComputeTangents")
K(MDLAssetLoadingOptionComputeVertexNormals, "kMDLAssetComputeVertexNormals")
K(MDLAssetLoadingOptionDefaultUSDColorSpace, "kMDLAssetDefaultUSDColorSpace")
K(MDLAssetLoadingOptionDisplayNURBSPatches, "kMDLAssetDisplayNURBSPatches")
K(MDLAssetLoadingOptionNormalSmoothingThreshold, "kMDLAssetNormalSmoothingThreshold")
K(MDLAssetLoadingOptionPreserveExistingNormals, "kMDLAssetPreserveExistingNormals")
K(MDLAssetLoadingOptionPreserveIndexing, "kMDLAssetPreserveIndexing")
K(MDLAssetLoadingOptionPreserveTopology, "kMDLAssetPreserveTopology")
K(MDLAssetLoadingOptionTangentSmoothingThreshold, "kMDLAssetTangentSmoothingThreshold")
K(MDLAssetLoadingOptionTangentUVSet, "kMDLAssetTangentUVSet")
K(MDLAssetLoadingOptionUSDMaterialOverrideDisplayColor, "kMDLAssetUSDMaterialOverrideDisplayColor")
K(MDLAssetLoadingOptionVertexDescriptor, "kMDLAssetVertexDescriptor")
K(MDLVertexAttributeAOCoord, "aoCoord")
K(MDLVertexAttributeLightmapCoord, "lightmapCoord")
K(MDLVertexAttributeUnknown, "unknown")

/*
 * mOS libSystem — ModelIO.framework: os nomes dos atributos de vértice (MDLVertexAttribute*), com os mesmos valores
 * do macOS, que o app passa a MDLVertexDescriptor e a -[MDLMesh vertexAttributeDataForAttributeNamed:].
 * As classes (MDLAsset, MDLMesh, MDLObject) são fachadas em classes_corpus.c: carregar um .obj/.usd não é feito.
 */
#include "foundation.h"

extern cx_class_t NSConstantString_mdl __asm__("__CFConstantStringClassReference");
#define KS(sym, val) static nsstr_t sym##_o = { &NSConstantString_mdl, 0, (char *)val, sizeof(val) - 1 }; id sym = (id)&sym##_o;
KS(MDLVertexAttributeAnisotropy, "anisotropy")
KS(MDLVertexAttributeBinormal, "binormal")
KS(MDLVertexAttributeBitangent, "bitangent")
KS(MDLVertexAttributeColor, "color")
KS(MDLVertexAttributeEdgeCrease, "edgeCrease")
KS(MDLVertexAttributeJointIndices, "jointIndices")
KS(MDLVertexAttributeJointWeights, "jointWeights")
KS(MDLVertexAttributeNormal, "normal")
KS(MDLVertexAttributeOcclusionValue, "occlusionValue")
KS(MDLVertexAttributePosition, "position")
KS(MDLVertexAttributeShadingBasisU, "shadingBasisU")
KS(MDLVertexAttributeShadingBasisV, "shadingBasisV")
KS(MDLVertexAttributeSubdivisionStencil, "subdivisionStencil")
KS(MDLVertexAttributeTangent, "tangent")
KS(MDLVertexAttributeTextureCoordinate, "textureCoordinate")

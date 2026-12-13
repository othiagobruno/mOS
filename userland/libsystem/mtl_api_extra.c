/*
 * mOS libSystem — Metal: o resto da API pública de descritores e tipos (MTL4*, tensores, reflexão de tipos, function
 * stitching, rasterization rate, texture views, MTLIO), as constantes que faltavam e os métodos do device que criam
 * objetos que o Metal por software não tem.
 *
 * Descritores: quase todos são descritores genéricos do metal.c (mtl_def_desc): cada propriedade do header vira um
 * par getter/setter guardado no objeto, com o padrão documentado, -copy, -reset e init com os padrões. As classes que
 * têm comportamento próprio (MTLTensorExtents, MTLRasterizationRateLayerDescriptor/SampleArray, os mapas de planos dos
 * tensores, o MTLLogicalToPhysicalColorAttachmentMap, os inits do function stitching) têm os métodos escritos aqui.
 *
 * O que o Metal por software não executa:
 *  - Metal 4 (MTL4CommandQueue, MTL4Compiler, MTL4ArgumentTable...): -supportsFamily:MTLGPUFamilyMetal4 é NO (metal.c),
 *    então os descritores existem mas -newMTL4CommandQueue e afins devolvem nil, e as variantes com NSError** devolvem
 *    MTLDeviceErrorNotSupported no MTLDeviceErrorDomain, como num device sem a família.
 *  - Tensores, function stitching, filas MTLIO e pools de views: mesma coisa (nil + MTLDeviceErrorNotSupported). O
 *    -newTensorWithDescriptor:error: antes confere o descritor e recusa um inválido com MTLTensorErrorInvalidDescriptor
 *    no MTLTensorDomain, que é o que o macOS faz primeiro.
 *  - Os objetos de reflexão (MTLStructType, MTLArrayType...) existem como classes com as propriedades do header; o
 *    interpretador de shaders do mOS ainda não monta reflexão, então ninguém os devolve por enquanto.
 *
 * MTLIO compression (MTLIOCreateCompressionContext...): grava de verdade. O formato do "pack file" da Apple não é
 * documentado, então o arquivo usa um contêiner próprio do mOS (descrito em mio_flush) com os codecs do libcompression
 * do libSystem (zlib cru, LZFSE, LZ4, LZMA). LZBitmap não tem codec no mOS: o contexto não é criado (NULL), que é o
 * retorno documentado para um tipo inválido.
 */
#include "metalint.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);

#define CLASS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N);
#define XCLASS(N) extern cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N);
#define P_END {0, 0, 0, 0, 0}
#define DONTSAMPLE (~0ull)

/* classes do metal.c usadas como superclasse ou elemento */
XCLASS(MTLAccelerationStructureDescriptor) XCLASS(MTLRenderPassColorAttachmentDescriptorArray)
XCLASS(MTLRenderPassDepthAttachmentDescriptor) XCLASS(MTLRenderPassStencilAttachmentDescriptor)
XCLASS(MTLTileRenderPipelineColorAttachmentDescriptorArray) XCLASS(MTLRasterizationRateMapDescriptor)

/* ---- Metal 4 */
CLASS(MTL4FunctionDescriptor) CLASS(MTL4LibraryFunctionDescriptor) CLASS(MTL4SpecializedFunctionDescriptor)
CLASS(MTL4StitchedFunctionDescriptor) CLASS(MTL4BinaryFunctionDescriptor) CLASS(MTL4LibraryDescriptor)
CLASS(MTL4StaticLinkingDescriptor) CLASS(MTL4PipelineStageDynamicLinkingDescriptor) CLASS(MTL4RenderPipelineDynamicLinkingDescriptor)
CLASS(MTL4PipelineOptions) CLASS(MTL4PipelineDescriptor) CLASS(MTL4ComputePipelineDescriptor)
CLASS(MTL4RenderPipelineColorAttachmentDescriptor) CLASS(MTL4RenderPipelineColorAttachmentDescriptorArray)
CLASS(MTL4RenderPipelineDescriptor) CLASS(MTL4MeshRenderPipelineDescriptor) CLASS(MTL4TileRenderPipelineDescriptor)
CLASS(MTL4MachineLearningPipelineDescriptor) CLASS(MTL4MachineLearningPipelineReflection)
CLASS(MTL4RenderPipelineBinaryFunctionsDescriptor) CLASS(MTL4RenderPassDescriptor) CLASS(MTL4ArgumentTableDescriptor)
CLASS(MTL4CommandAllocatorDescriptor) CLASS(MTL4CommandBufferOptions) CLASS(MTL4CommitOptions) CLASS(MTL4CommandQueueDescriptor)
CLASS(MTL4CompilerDescriptor) CLASS(MTL4CompilerTaskOptions) CLASS(MTL4CounterHeapDescriptor)
CLASS(MTL4PipelineDataSetSerializerDescriptor)
CLASS(MTL4AccelerationStructureDescriptor) CLASS(MTL4AccelerationStructureGeometryDescriptor)
CLASS(MTL4AccelerationStructureTriangleGeometryDescriptor) CLASS(MTL4AccelerationStructureBoundingBoxGeometryDescriptor)
CLASS(MTL4AccelerationStructureMotionTriangleGeometryDescriptor) CLASS(MTL4AccelerationStructureMotionBoundingBoxGeometryDescriptor)
CLASS(MTL4AccelerationStructureCurveGeometryDescriptor) CLASS(MTL4AccelerationStructureMotionCurveGeometryDescriptor)
CLASS(MTL4PrimitiveAccelerationStructureDescriptor) CLASS(MTL4InstanceAccelerationStructureDescriptor)
CLASS(MTL4IndirectInstanceAccelerationStructureDescriptor)
/* ---- descritores e tipos do Metal 3 que faltavam */
CLASS(MTLIOCommandQueueDescriptor) CLASS(MTLResourceViewPoolDescriptor) CLASS(MTLTextureViewDescriptor)
CLASS(MTLRenderPipelineFunctionsDescriptor) CLASS(MTLStitchedLibraryDescriptor)
CLASS(MTLFunctionStitchingAttributeAlwaysInline) CLASS(MTLFunctionStitchingInputNode) CLASS(MTLFunctionStitchingFunctionNode)
CLASS(MTLFunctionStitchingGraph) CLASS(MTLLogicalToPhysicalColorAttachmentMap)
CLASS(MTLResourceStatePassSampleBufferAttachmentDescriptor) CLASS(MTLResourceStatePassSampleBufferAttachmentDescriptorArray)
CLASS(MTLResourceStatePassDescriptor)
CLASS(MTLRasterizationRateSampleArray) CLASS(MTLRasterizationRateLayerDescriptor) CLASS(MTLRasterizationRateLayerArray)
CLASS(MTLType) CLASS(MTLStructType) CLASS(MTLStructMember) CLASS(MTLArrayType) CLASS(MTLPointerType)
CLASS(MTLTextureReferenceType) CLASS(MTLTensorReferenceType) CLASS(MTLTensorAuxiliaryPlaneType)
CLASS(MTLFunctionConstant) CLASS(MTLFunctionReflection)
CLASS(MTLTensorExtents) CLASS(MTLTensorDescriptor) CLASS(MTLTensorAuxiliaryPlaneDescriptor)
CLASS(MTLTensorAuxiliaryPlaneDescriptorMap) CLASS(MTLTensorBufferAttachments) CLASS(MTLSharedTextureHandle)

/* ================================================================ constantes */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } mx_cfconst_t;
#define CFCONST(var, text) static mx_cfconst_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;
CFCONST(MTL4CommandQueueErrorDomain, "MTL4CommandQueueErrorDomain")
CFCONST(MTLDeviceErrorDomain, "MTLDeviceErrorDomain")
CFCONST(MTLTensorDomain, "MTLTensorDomain")
/* nomes dos contadores comuns (MTLCounterSet.counters[].name); o MTLCommonCounterTimestamp ("GPUTimestamp") e os
 * conjuntos estão no metal.c. O device do mOS não tem contadores (counterSets vazio), então os nomes só identificam. */
CFCONST(MTLCommonCounterTessellationInputPatches, "TessellationInputPatches")
CFCONST(MTLCommonCounterVertexInvocations, "VertexInvocations")
CFCONST(MTLCommonCounterPostTessellationVertexInvocations, "PostTessellationVertexInvocations")
CFCONST(MTLCommonCounterClipperInvocations, "ClipperInvocations")
CFCONST(MTLCommonCounterClipperPrimitivesOut, "ClipperPrimitivesOut")
CFCONST(MTLCommonCounterFragmentInvocations, "FragmentInvocations")
CFCONST(MTLCommonCounterFragmentsPassed, "FragmentsPassed")
CFCONST(MTLCommonCounterComputeKernelInvocations, "KernelInvocations")
CFCONST(MTLCommonCounterTotalCycles, "TotalCycles")
CFCONST(MTLCommonCounterVertexCycles, "VertexCycles")
CFCONST(MTLCommonCounterTessellationCycles, "TessellationCycles")
CFCONST(MTLCommonCounterPostTessellationVertexCycles, "PostTessellationVertexCycles")
CFCONST(MTLCommonCounterFragmentCycles, "FragmentCycles")
CFCONST(MTLCommonCounterRenderTargetWriteCycles, "RenderTargetWriteCycles")
CFCONST(NSProcessInfoPerformanceProfileDidChangeNotification, "NSProcessInfoPerformanceProfileDidChangeNotification")

/* MTLDeviceCertification.h: NSDeviceCertification e NSProcessPerformanceProfile são NSInteger opacos (NS_TYPED_ENUM).
 * O mOS não é um device certificado (-isDeviceCertifiedFor: é NO) e o processo roda sempre no perfil padrão. */
const i64 NSDeviceCertificationiPhonePerformanceGaming = 1;
const i64 NSProcessPerformanceProfileDefault = 1;
const i64 NSProcessPerformanceProfileSustained = 2;
static BOOL pi_certified(id s, SEL c, i64 tier) { (void)s; (void)c; (void)tier; return NO; }
static BOOL pi_has_profile(id s, SEL c, i64 p) { (void)s; (void)c; return p == NSProcessPerformanceProfileDefault; }

/* ================================================================ utilidades */
static id d_new_ar(id cls, SEL c) { (void)c; return objc_autorelease(MSG0(id, MSG0(id, cls, "alloc"), "init")); }
static id copy_or_nil(id o) { return o ? MSG0(id, o, "copy") : 0; }
/* guarda uma cópia (propriedades "copy" do header) */
static void set_copy(id o, const char *name, id v) {
    id c = copy_or_nil(v);
    mtl_dseto(o, name, c);
    if (c) objc_release(c);
}
static id mk_err(const void *domain, i64 code, const char *msg) {
    id k = cx_str("NSLocalizedDescription");
    id v = cx_str(msg);
    id info = MSG(id, (id)cx_class_named("NSDictionary"), "dictionaryWithObject:forKey:", v, k);
    objc_release(k);
    objc_release(v);
    return MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", (id)domain, code, info);
}
static void set_err(id *err, id e) { if (err) *err = e; }
static void D(cx_class_t *c, cx_class_t *m, const char *n, const pspec_t *ps, cx_class_t *sup) { mtl_def_desc(c, m, n, ps, sup, 0); }
#define DESC(N, ps) D(&N##_c, &N##_m, #N, ps, 0)
#define DSUB(N, ps, S) D(&N##_c, &N##_m, #N, ps, &S##_c)
#define M(N, s, f) cx_add_method(&N##_c, s, (void *)(f))
#define CM(N, s, f) cx_add_cmethod(&N##_c, s, (void *)(f))

/* layout dos arrays de descritores do metal.c (darr_t) */
typedef struct { cx_class_t *isa; cx_class_t *elem; id it[32]; } xdarr_t;
static void darr_reset(id self, SEL c) {
    (void)c;
    xdarr_t *a = (xdarr_t *)self;
    for (int i = 0; i < 32; i++) if (a->it[i]) { objc_release(a->it[i]); a->it[i] = 0; }
}

/* ================================================================ propriedades */
static const pspec_t ps_none[] = {P_END};
/* MTL4: funções */
static const pspec_t ps4_libfn[] = {{"name", 'o'}, {"library", 'o'}, P_END};
static const pspec_t ps4_specfn[] = {{"functionDescriptor", 'o'}, {"specializedName", 'o'}, {"constantValues", 'o'}, P_END};
static const pspec_t ps4_stitchfn[] = {{"functionGraph", 'o'}, {"functionDescriptors", 'o'}, P_END};
static const pspec_t ps4_binfn[] = {{"name", 'o'}, {"functionDescriptor", 'o'}, {"options", 'u'}, P_END};
static const pspec_t ps4_libdesc[] = {{"source", 'o'}, {"options", 'o'}, {"name", 'o'}, P_END};
static const pspec_t ps4_static[] = {{"functionDescriptors", 'o'}, {"privateFunctionDescriptors", 'o'}, {"groups", 'o'}, P_END};
static const pspec_t ps4_stagelink[] = {{"maxCallStackDepth", 'u', 1}, {"binaryLinkedFunctions", 'o'}, {"preloadedLibraries", 'o'}, P_END};
static const pspec_t ps4_rplink[] = {
    {"vertexLinkingDescriptor", 'O', 0, 0, &MTL4PipelineStageDynamicLinkingDescriptor_c},
    {"fragmentLinkingDescriptor", 'O', 0, 0, &MTL4PipelineStageDynamicLinkingDescriptor_c},
    {"tileLinkingDescriptor", 'O', 0, 0, &MTL4PipelineStageDynamicLinkingDescriptor_c},
    {"objectLinkingDescriptor", 'O', 0, 0, &MTL4PipelineStageDynamicLinkingDescriptor_c},
    {"meshLinkingDescriptor", 'O', 0, 0, &MTL4PipelineStageDynamicLinkingDescriptor_c}, P_END};
/* MTL4: pipelines */
static const pspec_t ps4_popts[] = {{"shaderValidation", 'u'}, {"shaderReflection", 'u'}, P_END};
static const pspec_t ps4_pipe[] = {{"label", 'o'}, {"options", 'o'}, P_END};
static const pspec_t ps4_cpipe[] = {
    {"computeFunctionDescriptor", 'o'}, {"threadGroupSizeIsMultipleOfThreadExecutionWidth", 'b'}, {"maxTotalThreadsPerThreadgroup", 'u'},
    {"requiredThreadsPerThreadgroup", 'z'}, {"supportBinaryLinking", 'b'}, {"staticLinkingDescriptor", 'o'},
    {"supportIndirectCommandBuffers", 'u'}, {"forwardProgressUsage", 'u'}, {"contentionRelief", 'u'}, {"optimizeForPersistentKernel", 'b'}, P_END};
static const pspec_t ps4_rpca[] = {
    {"pixelFormat", 'u'}, {"blendingState", 'u'}, {"sourceRGBBlendFactor", 'u', 1}, {"destinationRGBBlendFactor", 'u', 0},
    {"rgbBlendOperation", 'u'}, {"sourceAlphaBlendFactor", 'u', 1}, {"destinationAlphaBlendFactor", 'u', 0},
    {"alphaBlendOperation", 'u'}, {"writeMask", 'u', 0xF}, P_END};
static const pspec_t ps4_rpipe[] = {
    {"vertexFunctionDescriptor", 'o'}, {"fragmentFunctionDescriptor", 'o'}, {"vertexDescriptor", 'o'}, {"rasterSampleCount", 'u', 1},
    {"alphaToCoverageState", 'u'}, {"alphaToOneState", 'u'}, {"rasterizationEnabled", 'b', 1}, {"maxVertexAmplificationCount", 'u', 1},
    {"colorAttachments", 'A', 0, 0, &MTL4RenderPipelineColorAttachmentDescriptorArray_c}, {"inputPrimitiveTopology", 'u'},
    {"vertexStaticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c},
    {"fragmentStaticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c},
    {"supportVertexBinaryLinking", 'b'}, {"supportFragmentBinaryLinking", 'b'}, {"colorAttachmentMappingState", 'u'},
    {"supportIndirectCommandBuffers", 'u'}, P_END};
static const pspec_t ps4_mesh[] = {
    {"objectFunctionDescriptor", 'o'}, {"meshFunctionDescriptor", 'o'}, {"fragmentFunctionDescriptor", 'o'},
    {"maxTotalThreadsPerObjectThreadgroup", 'u'}, {"maxTotalThreadsPerMeshThreadgroup", 'u'},
    {"requiredThreadsPerObjectThreadgroup", 'z'}, {"requiredThreadsPerMeshThreadgroup", 'z'},
    {"objectThreadgroupSizeIsMultipleOfThreadExecutionWidth", 'b'}, {"meshThreadgroupSizeIsMultipleOfThreadExecutionWidth", 'b'},
    {"payloadMemoryLength", 'u'}, {"maxTotalThreadgroupsPerMeshGrid", 'u'}, {"rasterSampleCount", 'u', 1},
    {"alphaToCoverageState", 'u'}, {"alphaToOneState", 'u'}, {"rasterizationEnabled", 'b', 1}, {"maxVertexAmplificationCount", 'u', 1},
    {"colorAttachments", 'A', 0, 0, &MTL4RenderPipelineColorAttachmentDescriptorArray_c},
    {"objectStaticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c},
    {"meshStaticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c},
    {"fragmentStaticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c},
    {"supportObjectBinaryLinking", 'b'}, {"supportMeshBinaryLinking", 'b'}, {"supportFragmentBinaryLinking", 'b'},
    {"colorAttachmentMappingState", 'u'}, {"supportIndirectCommandBuffers", 'u'}, P_END};
static const pspec_t ps4_tile[] = {
    {"tileFunctionDescriptor", 'o'}, {"rasterSampleCount", 'u', 1},
    {"colorAttachments", 'A', 0, 0, &MTLTileRenderPipelineColorAttachmentDescriptorArray_c},
    {"threadgroupSizeMatchesTileSize", 'b'}, {"maxTotalThreadsPerThreadgroup", 'u'}, {"requiredThreadsPerThreadgroup", 'z'},
    {"staticLinkingDescriptor", 'O', 0, 0, &MTL4StaticLinkingDescriptor_c}, {"supportBinaryLinking", 'b'}, P_END};
/* dimensões de entrada por índice de buffer (31 índices, como os buffers de um estágio) */
#define MLD(i) {"_mosInputDims" #i, 'o'}
static const pspec_t ps4_ml[] = {
    {"label", 'o'}, {"machineLearningFunctionDescriptor", 'o'},
    MLD(0), MLD(1), MLD(2), MLD(3), MLD(4), MLD(5), MLD(6), MLD(7), MLD(8), MLD(9), MLD(10), MLD(11), MLD(12), MLD(13), MLD(14),
    MLD(15), MLD(16), MLD(17), MLD(18), MLD(19), MLD(20), MLD(21), MLD(22), MLD(23), MLD(24), MLD(25), MLD(26), MLD(27), MLD(28),
    MLD(29), MLD(30), P_END};
#undef MLD
static const char *const ml_names[31] = {
    "_mosInputDims0", "_mosInputDims1", "_mosInputDims2", "_mosInputDims3", "_mosInputDims4", "_mosInputDims5", "_mosInputDims6",
    "_mosInputDims7", "_mosInputDims8", "_mosInputDims9", "_mosInputDims10", "_mosInputDims11", "_mosInputDims12", "_mosInputDims13",
    "_mosInputDims14", "_mosInputDims15", "_mosInputDims16", "_mosInputDims17", "_mosInputDims18", "_mosInputDims19", "_mosInputDims20",
    "_mosInputDims21", "_mosInputDims22", "_mosInputDims23", "_mosInputDims24", "_mosInputDims25", "_mosInputDims26", "_mosInputDims27",
    "_mosInputDims28", "_mosInputDims29", "_mosInputDims30"};
static const pspec_t ps4_mlrefl[] = {{"bindings", 'o'}, P_END};
static const pspec_t ps4_binfns[] = {{"vertexAdditionalBinaryFunctions", 'o'}, {"fragmentAdditionalBinaryFunctions", 'o'},
                                     {"tileAdditionalBinaryFunctions", 'o'}, {"objectAdditionalBinaryFunctions", 'o'},
                                     {"meshAdditionalBinaryFunctions", 'o'}, P_END};
static const pspec_t ps4_rpass[] = {
    {"colorAttachments", 'A', 0, 0, &MTLRenderPassColorAttachmentDescriptorArray_c},
    {"depthAttachment", 'O', 0, 0, &MTLRenderPassDepthAttachmentDescriptor_c},
    {"stencilAttachment", 'O', 0, 0, &MTLRenderPassStencilAttachmentDescriptor_c},
    {"renderTargetArrayLength", 'u'}, {"imageblockSampleLength", 'u'}, {"threadgroupMemoryLength", 'u'}, {"tileWidth", 'u'},
    {"tileHeight", 'u'}, {"defaultRasterSampleCount", 'u'}, {"renderTargetWidth", 'u'}, {"renderTargetHeight", 'u'},
    {"rasterizationRateMap", 'o'}, {"visibilityResultBuffer", 'o'}, {"visibilityResultType", 'u'},
    {"supportColorAttachmentMapping", 'b'}, {"_mosSamplePositions", 'o'}, P_END};
/* MTL4: filas, alocadores, compilador */
static const pspec_t ps4_argtab[] = {{"maxBufferBindCount", 'u'}, {"maxTextureBindCount", 'u'}, {"maxSamplerStateBindCount", 'u'},
                                     {"initializeBindings", 'b'}, {"supportAttributeStrides", 'b'}, {"label", 'o'}, P_END};
static const pspec_t ps4_label[] = {{"label", 'o'}, P_END};
static const pspec_t ps4_cbopts[] = {{"logState", 'o'}, P_END};
static pspec_t ps4_commit[] = {{"_mosFeedbackHandlers", 'O'}, P_END};       /* cls (NSMutableArray) no registro */
static const pspec_t ps4_queue[] = {{"label", 'o'}, {"feedbackQueue", 'w'}, P_END};
static const pspec_t ps4_compiler[] = {{"label", 'o'}, {"pipelineDataSetSerializer", 'o'}, P_END};
static const pspec_t ps4_ctopts[] = {{"lookupArchives", 'o'}, P_END};
static const pspec_t ps4_cheap[] = {{"type", 'u'}, {"count", 'u'}, P_END};
static const pspec_t ps4_pdss[] = {{"configuration", 'u'}, P_END};
/* MTL4: acceleration structures (os buffers são MTL4BufferRange {endereço GPU, tamanho}) */
static const pspec_t ps4_asgeom[] = {{"intersectionFunctionTableOffset", 'u'}, {"opaque", 'b', 1}, {"allowDuplicateIntersectionFunctionInvocation", 'b', 1},
    {"label", 'o'}, {"primitiveDataBuffer", 'r'}, {"primitiveDataStride", 'u'}, {"primitiveDataElementSize", 'u'}, P_END};
static const pspec_t ps4_astri[] = {{"vertexBuffer", 'r'}, {"vertexFormat", 'u', 30}, {"vertexStride", 'u', 12}, {"indexBuffer", 'r'},
    {"indexType", 'u', 1}, {"triangleCount", 'u'}, {"transformationMatrixBuffer", 'r'}, {"transformationMatrixLayout", 'u'}, P_END};
static const pspec_t ps4_asbox[] = {{"boundingBoxBuffer", 'r'}, {"boundingBoxStride", 'u', 24}, {"boundingBoxCount", 'u'}, P_END};
static const pspec_t ps4_asmtri[] = {{"vertexBuffers", 'r'}, {"vertexFormat", 'u', 30}, {"vertexStride", 'u', 12}, {"indexBuffer", 'r'},
    {"indexType", 'u', 1}, {"triangleCount", 'u'}, {"transformationMatrixBuffer", 'r'}, {"transformationMatrixLayout", 'u'}, P_END};
static const pspec_t ps4_asmbox[] = {{"boundingBoxBuffers", 'r'}, {"boundingBoxStride", 'u', 24}, {"boundingBoxCount", 'u'}, P_END};
static const pspec_t ps4_ascurve[] = {{"controlPointBuffer", 'r'}, {"controlPointCount", 'u'}, {"controlPointStride", 'u'},
    {"controlPointFormat", 'u', 30}, {"radiusBuffer", 'r'}, {"radiusFormat", 'u', 28}, {"radiusStride", 'u', 4}, {"indexBuffer", 'r'},
    {"indexType", 'u', 1}, {"segmentCount", 'u'}, {"segmentControlPointCount", 'u', 4}, {"curveType", 'u'}, {"curveBasis", 'u'},
    {"curveEndCaps", 'u'}, P_END};
static const pspec_t ps4_asmcurve[] = {{"controlPointBuffers", 'r'}, {"controlPointCount", 'u'}, {"controlPointStride", 'u'},
    {"controlPointFormat", 'u', 30}, {"radiusBuffers", 'r'}, {"radiusFormat", 'u', 28}, {"radiusStride", 'u', 4}, {"indexBuffer", 'r'},
    {"indexType", 'u', 1}, {"segmentCount", 'u'}, {"segmentControlPointCount", 'u', 4}, {"curveType", 'u'}, {"curveBasis", 'u'},
    {"curveEndCaps", 'u'}, P_END};
static const pspec_t ps4_asprim[] = {{"geometryDescriptors", 'o'}, {"motionStartBorderMode", 'u'}, {"motionEndBorderMode", 'u'},
    {"motionStartTime", 'f'}, {"motionEndTime", 'f', 0, 1.0}, {"motionKeyframeCount", 'u', 1}, P_END};
static const pspec_t ps4_asinst[] = {{"instanceDescriptorBuffer", 'r'}, {"instanceDescriptorStride", 'u', 64}, {"instanceCount", 'u'},
    {"instanceDescriptorType", 'u'}, {"motionTransformBuffer", 'r'}, {"motionTransformCount", 'u'},
    {"instanceTransformationMatrixLayout", 'u'}, {"motionTransformType", 'u'}, {"motionTransformStride", 'u'}, P_END};
static const pspec_t ps4_asiinst[] = {{"instanceDescriptorBuffer", 'r'}, {"instanceDescriptorStride", 'u', 64}, {"maxInstanceCount", 'u'},
    {"instanceCountBuffer", 'r'}, {"instanceDescriptorType", 'u'}, {"motionTransformBuffer", 'r'}, {"maxMotionTransformCount", 'u'},
    {"motionTransformCountBuffer", 'r'}, {"instanceTransformationMatrixLayout", 'u'}, {"motionTransformType", 'u'},
    {"motionTransformStride", 'u'}, P_END};

/* Metal 3 */
/* MTLIOCommandQueueDescriptor: maxCommandsInFlight 0 = máximo do sistema (documentado); priority Normal, type Concurrent */
static const pspec_t ps_ioq[] = {{"maxCommandBufferCount", 'u', 64}, {"priority", 'u', 1}, {"type", 'u', 0}, {"maxCommandsInFlight", 'u'},
                                 {"scratchBufferAllocator", 'o'}, P_END};
static const pspec_t ps_rvpool[] = {{"resourceViewCount", 'u'}, {"label", 'o'}, P_END};
/* swizzle = MTLTextureSwizzleChannelsDefault (R=2, G=3, B=4, A=5 em bytes) */
static const pspec_t ps_texview[] = {{"pixelFormat", 'u'}, {"textureType", 'u', 2}, {"levelRange", 'r'}, {"sliceRange", 'r'},
                                     {"swizzle", 'u', 0x05040302}, {"minLOD", 'f'}, P_END};
static const pspec_t ps_rpfns[] = {{"vertexAdditionalBinaryFunctions", 'o'}, {"fragmentAdditionalBinaryFunctions", 'o'},
                                   {"tileAdditionalBinaryFunctions", 'o'}, P_END};
static const pspec_t ps_stlib[] = {{"functionGraphs", 'o'}, {"functions", 'o'}, {"binaryArchives", 'o'}, {"options", 'u'}, P_END};
static const pspec_t ps_stin[] = {{"argumentIndex", 'u'}, P_END};
static const pspec_t ps_stfn[] = {{"name", 'o'}, {"arguments", 'o'}, {"controlDependencies", 'o'}, P_END};
static const pspec_t ps_stgraph[] = {{"functionName", 'o'}, {"nodes", 'o'}, {"outputNode", 'o'}, {"attributes", 'o'}, P_END};
/* mapa lógico -> físico: valor guardado + 1 (0 = sem mapeamento, devolve o próprio índice) */
static const pspec_t ps_l2p[] = {{"_mosMap0", 'u'}, {"_mosMap1", 'u'}, {"_mosMap2", 'u'}, {"_mosMap3", 'u'},
                                 {"_mosMap4", 'u'}, {"_mosMap5", 'u'}, {"_mosMap6", 'u'}, {"_mosMap7", 'u'}, P_END};
static const char *const l2p_names[8] = {"_mosMap0", "_mosMap1", "_mosMap2", "_mosMap3", "_mosMap4", "_mosMap5", "_mosMap6", "_mosMap7"};
static const pspec_t ps_rssbatt[] = {{"sampleBuffer", 'o'}, {"startOfEncoderSampleIndex", 'u', DONTSAMPLE}, {"endOfEncoderSampleIndex", 'u', DONTSAMPLE}, P_END};
static const pspec_t ps_rspass[] = {{"sampleBufferAttachments", 'A', 0, 0, &MTLResourceStatePassSampleBufferAttachmentDescriptorArray_c}, P_END};
/* reflexão de tipos (MTLArgument.h) */
static const pspec_t ps_type[] = {{"dataType", 'u'}, P_END};
static const pspec_t ps_struct[] = {{"members", 'o'}, P_END};
#define ELEM_REFS {"_mosStruct", 'o'}, {"_mosArray", 'o'}, {"_mosTexture", 'o'}, {"_mosPointer", 'o'}, {"_mosTensor", 'o'}
static const pspec_t ps_member[] = {{"name", 'o'}, {"offset", 'u'}, {"dataType", 'u'}, {"argumentIndex", 'u'}, ELEM_REFS, P_END};
static const pspec_t ps_array[] = {{"elementType", 'u'}, {"arrayLength", 'u'}, {"stride", 'u'}, {"argumentIndexStride", 'u'}, ELEM_REFS, P_END};
static const pspec_t ps_pointer[] = {{"elementType", 'u'}, {"access", 'u'}, {"alignment", 'u'}, {"dataSize", 'u'},
                                     {"elementIsArgumentBuffer", 'b'}, ELEM_REFS, P_END};
#undef ELEM_REFS
static const pspec_t ps_texref[] = {{"textureDataType", 'u'}, {"textureType", 'u'}, {"access", 'u'}, {"isDepthTexture", 'b'}, P_END};
static const pspec_t ps_tensref[] = {{"tensorDataType", 'u'}, {"indexType", 'u'}, {"dimensions", 'o'}, {"auxiliaryPlanes", 'o'}, {"access", 'u'}, P_END};
static const pspec_t ps_auxtype[] = {{"dataType", 'u'}, {"blockFactors", 'o'}, {"planeType", 'u'}, P_END};
static const pspec_t ps_fconst[] = {{"name", 'o'}, {"type", 'u'}, {"index", 'u'}, {"required", 'b'}, P_END};
static const pspec_t ps_frefl[] = {{"bindings", 'o'}, {"userAnnotation", 'o'}, P_END};
/* tensores: padrões documentados no MTLTensor.h */
static const pspec_t ps_tdesc[] = {{"dimensions", 'o'}, {"strides", 'o'}, {"dataType", 'u', 3 /* Float32 */}, {"usage", 'u', 3 /* Compute|Render */},
                                   {"auxiliaryPlanes", 'o'}, {"resourceOptions", 'u'}, {"cpuCacheMode", 'u'}, {"storageMode", 'u'},
                                   {"hazardTrackingMode", 'u'}, P_END};
static const pspec_t ps_auxdesc[] = {{"dataType", 'u', 145 /* MetalFloat8UE8M0 */}, {"blockFactors", 'o'}, P_END};
/* MTLTensorPlaneType: Data = 0, Scales = 1 */
static const pspec_t ps_auxmap[] = {{"_mosPlane0", 'o'}, {"_mosPlane1", 'o'}, P_END};
static const pspec_t ps_tbufs[] = {{"_mosBuffer0", 'o'}, {"_mosBuffer1", 'o'}, {"_mosOffset0", 'u'}, {"_mosOffset1", 'u'}, P_END};
static const pspec_t ps_shtex[] = {{"device", 'o'}, {"label", 'o'}, P_END};

/* ================================================================ MTL4 */
static void commit_add_handler(id self, SEL c, void *blk) {
    (void)c;
    if (!blk) return;
    id arr = MSG0(id, self, "_mosFeedbackHandlers");
    id b = (id)_Block_copy(blk);
    cx_arr_add(arr, b);
    objc_release(b);
}
static void ml_set_dims(id self, SEL c, id dims, i64 idx) {
    (void)c;
    if (idx < 0 || idx >= 31) return;
    set_copy(self, ml_names[idx], dims);
}
static void ml_set_dims_range(id self, SEL c, id arr, u64 loc, u64 len) {
    for (u64 i = 0; i < len; i++) {
        id d = MSG(id, arr, "objectAtIndex:", i);
        if (d == MSG0(id, (id)cx_class_named("NSNull"), "null")) d = 0;
        ml_set_dims(self, c, d, (i64)(loc + i));
    }
}
static id ml_dims(id self, SEL c, i64 idx) {
    (void)c;
    if (idx < 0 || idx >= 31) return 0;
    return (id)mtl_dget(self, ml_names[idx]);
}
static id refl_bindings(id self, SEL c) {
    (void)c;
    id b = (id)mtl_dget(self, "bindings");
    return b ? b : objc_autorelease(cx_arr_new(cx_class_named("NSArray")));
}
/* MTLSamplePosition = {float x, y}; até 16 posições, guardadas num NSData */
static void rp4_set_spos(id self, SEL c, const float *pos, u64 n) {
    (void)c;
    if (n > 16) n = 16;
    id d = pos && n ? MSG(id, (id)cx_class_named("NSData"), "dataWithBytes:length:", pos, n * 8) : 0;
    mtl_dseto(self, "_mosSamplePositions", d);
}
static u64 rp4_get_spos(id self, SEL c, float *pos, u64 n) {
    (void)c;
    id d = (id)mtl_dget(self, "_mosSamplePositions");
    u64 have = d ? MSG0(u64, d, "length") / 8 : 0;
    if (pos && have) {
        const float *src = MSG0(const float *, d, "bytes");
        for (u64 i = 0; i < have && i < n; i++) { pos[2 * i] = src[2 * i]; pos[2 * i + 1] = src[2 * i + 1]; }
    }
    return have;
}

/* ================================================================ function stitching */
static id st_in_init(id self, SEL c, u64 idx) {
    (void)c;
    self = MSG0(id, self, "init");
    if (self) MSG(void, self, "setArgumentIndex:", idx);
    return self;
}
static id st_fn_init(id self, SEL c, id name, id args, id deps) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    set_copy(self, "name", name);
    set_copy(self, "arguments", args);
    set_copy(self, "controlDependencies", deps);
    return self;
}
static id st_graph_init(id self, SEL c, id fname, id nodes, id out, id attrs) {
    (void)c;
    self = MSG0(id, self, "init");
    if (!self) return 0;
    set_copy(self, "functionName", fname);
    set_copy(self, "nodes", nodes);
    mtl_dseto(self, "outputNode", out);
    set_copy(self, "attributes", attrs);
    return self;
}
/* propriedades nonnull: array vazio quando não definidas */
static id empty_arr(void) { return objc_autorelease(cx_arr_new(cx_class_named("NSArray"))); }
static id st_fn_args(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "arguments"); return v ? v : empty_arr(); }
static id st_fn_deps(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "controlDependencies"); return v ? v : empty_arr(); }
static id st_g_nodes(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "nodes"); return v ? v : empty_arr(); }
static id st_g_attrs(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "attributes"); return v ? v : empty_arr(); }
static id st_lib_graphs(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "functionGraphs"); return v ? v : empty_arr(); }
static id st_lib_fns(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "functions"); return v ? v : empty_arr(); }
static id st_lib_archives(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "binaryArchives"); return v ? v : empty_arr(); }

/* ================================================================ MTLLogicalToPhysicalColorAttachmentMap */
static void l2p_set(id self, SEL c, u64 phys, u64 logical) {
    (void)c;
    if (logical >= 8) return;
    double v;
    u64 u = phys + 1;
    memcpy(&v, &u, 8);
    mtl_dsetv(self, l2p_names[logical], &v, 1);
}
static u64 l2p_get(id self, SEL c, u64 logical) {
    (void)c;
    if (logical >= 8) return logical;
    u64 v = mtl_dget(self, l2p_names[logical]);
    return v ? v - 1 : logical;
}

/* ================================================================ rasterization rate */
/* MTLRasterizationRateSampleArray: vista sobre o armazenamento float de um layer (horizontal ou vertical) */
typedef struct { cx_class_t *isa; id owner; float *p; u64 n; } rrsa_t;
typedef struct {
    cx_class_t *isa;
    mtl_size_t count, max;
    float *h, *v;
    id harr, varr;
} rrld_t;
static id rrsa_new(id owner, float *p, u64 n) {
    rrsa_t *a = (rrsa_t *)cx_alloc_instance(&MTLRasterizationRateSampleArray_c);
    a->owner = owner;                       /* fraco: o layer é dono do array */
    a->p = p;
    a->n = n;
    return (id)a;
}
static id rrsa_get(id self, SEL c, u64 i) {
    (void)c;
    rrsa_t *a = (rrsa_t *)self;
    if (i >= a->n || !a->p) return 0;
    return MSG(id, (id)cx_class_named("NSNumber"), "numberWithDouble:", (double)a->p[i]);
}
static void rrsa_set(id self, SEL c, id num, u64 i) {
    (void)c;
    rrsa_t *a = (rrsa_t *)self;
    if (i >= a->n || !a->p || !num) return;
    double v = MSG0(double, num, "doubleValue");
    /* a taxa é uma fração do pixel: [0, 1] */
    a->p[i] = v < 0 ? 0.0f : v > 1 ? 1.0f : (float)v;
}
static void rrld_alloc(rrld_t *l, mtl_size_t n) {
    if (l->harr) { objc_release(l->harr); l->harr = 0; }
    if (l->varr) { objc_release(l->varr); l->varr = 0; }
    free(l->h);
    free(l->v);
    l->count = n;
    l->max = n;
    l->h = n.w ? malloc(n.w * sizeof(float)) : 0;
    l->v = n.h ? malloc(n.h * sizeof(float)) : 0;
    for (u64 i = 0; i < n.w && l->h; i++) l->h[i] = 1.0f;
    for (u64 i = 0; i < n.h && l->v; i++) l->v[i] = 1.0f;
    l->harr = rrsa_new((id)l, l->h, l->h ? n.w : 0);
    l->varr = rrsa_new((id)l, l->v, l->v ? n.h : 0);
}
static id rrld_init(id self, SEL c) {
    (void)c;
    mtl_size_t z = {0, 0, 0};
    rrld_alloc((rrld_t *)self, z);
    return self;
}
static id rrld_init_count(id self, SEL c, mtl_size_t n) { (void)c; rrld_alloc((rrld_t *)self, n); return self; }
static id rrld_init_hv(id self, SEL c, mtl_size_t n, const float *h, const float *v) {
    (void)c;
    rrld_t *l = (rrld_t *)self;
    rrld_alloc(l, n);
    if (h && l->h) memcpy(l->h, h, n.w * sizeof(float));
    if (v && l->v) memcpy(l->v, v, n.h * sizeof(float));
    return self;
}
static mtl_size_t rrld_count(id self, SEL c) { (void)c; return ((rrld_t *)self)->count; }
static mtl_size_t rrld_max(id self, SEL c) { (void)c; return ((rrld_t *)self)->max; }
/* sampleCount pode diminuir até maxSampleCount (o armazenamento não muda) */
static void rrld_set_count(id self, SEL c, mtl_size_t n) {
    (void)c;
    rrld_t *l = (rrld_t *)self;
    if (n.w > l->max.w || n.h > l->max.h) return;
    l->count = n;
}
static float *rrld_hs(id self, SEL c) { (void)c; return ((rrld_t *)self)->h; }
static float *rrld_vs(id self, SEL c) { (void)c; return ((rrld_t *)self)->v; }
static id rrld_harr(id self, SEL c) { (void)c; return ((rrld_t *)self)->harr; }
static id rrld_varr(id self, SEL c) { (void)c; return ((rrld_t *)self)->varr; }
static id rrld_copy(id self, SEL c) {
    (void)c;
    rrld_t *l = (rrld_t *)self;
    rrld_t *n = (rrld_t *)cx_alloc_instance(self->isa);
    rrld_init_hv((id)n, c, l->max, l->h, l->v);
    n->count = l->count;
    return (id)n;
}
static id rrld_copyz(id self, SEL c, void *z) { (void)z; return rrld_copy(self, c); }
static void rrld_dealloc(id self, SEL c) {
    rrld_t *l = (rrld_t *)self;
    if (l->harr) objc_release(l->harr);
    if (l->varr) objc_release(l->varr);
    free(l->h);
    free(l->v);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (sup) ((void (*)(id, SEL))sup)(self, c);
}
/* MTLRasterizationRateMapDescriptor: layers (MTLRasterizationRateLayerArray, metal.c), screenSize e layerCount */
static id rrm_layer_at(id self, SEL c, u64 i) { (void)c; return MSG(id, MSG0(id, self, "layers"), "objectAtIndexedSubscript:", i); }
static void rrm_set_layer(id self, SEL c, id l, u64 i) { (void)c; MSG(void, MSG0(id, self, "layers"), "setObject:atIndexedSubscript:", l, i); }
static u64 rrm_layer_count(id self, SEL c) {
    (void)c;
    xdarr_t *a = (xdarr_t *)MSG0(id, self, "layers");
    u64 n = 0;
    for (u64 i = 0; a && i < 32; i++) if (a->it[i]) n = i + 1;
    return n;
}
static id rrm_with_size(id cls, SEL c, mtl_size_t sz) {
    (void)c;
    id d = d_new_ar(cls, 0);
    double v[3];
    memcpy(v, &sz, sizeof v);
    mtl_dsetv(d, "screenSize", v, 3);
    return d;
}
static id rrm_with_size_layer(id cls, SEL c, mtl_size_t sz, id layer) {
    id d = rrm_with_size(cls, c, sz);
    if (layer) rrm_set_layer(d, 0, layer, 0);
    return d;
}
static id rrm_with_size_layers(id cls, SEL c, mtl_size_t sz, u64 n, const id *layers) {
    id d = rrm_with_size(cls, c, sz);
    for (u64 i = 0; layers && i < n; i++) rrm_set_layer(d, 0, layers[i], i);
    return d;
}

/* ================================================================ reflexão de tipos */
static u64 ty_struct(id s, SEL c) { (void)s; (void)c; return 1; }      /* MTLDataTypeStruct */
static u64 ty_array(id s, SEL c) { (void)s; (void)c; return 2; }       /* MTLDataTypeArray */
static u64 ty_texture(id s, SEL c) { (void)s; (void)c; return 58; }    /* MTLDataTypeTexture */
static u64 ty_pointer(id s, SEL c) { (void)s; (void)c; return 60; }    /* MTLDataTypePointer */
static u64 ty_tensor(id s, SEL c) { (void)s; (void)c; return 140; }    /* MTLDataTypeTensor */
static id st_members(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "members"); return v ? v : empty_arr(); }
static id st_member_by_name(id self, SEL c, id name) {
    (void)c;
    id arr = (id)mtl_dget(self, "members");
    if (!arr || !name) return 0;
    u64 n = MSG0(u64, arr, "count");
    for (u64 i = 0; i < n; i++) {
        id m = MSG(id, arr, "objectAtIndex:", i);
        id mn = MSG0(id, m, "name");
        if (mn && MSG(BOOL, mn, "isEqualToString:", name)) return m;
    }
    return 0;
}
/* elementStructType/structType...: o tipo do elemento (ou do membro) guardado na criação da reflexão */
static id ref_struct(id s, SEL c) { (void)c; return (id)mtl_dget(s, "_mosStruct"); }
static id ref_array(id s, SEL c) { (void)c; return (id)mtl_dget(s, "_mosArray"); }
static id ref_texture(id s, SEL c) { (void)c; return (id)mtl_dget(s, "_mosTexture"); }
static id ref_pointer(id s, SEL c) { (void)c; return (id)mtl_dget(s, "_mosPointer"); }
static id ref_tensor(id s, SEL c) { (void)c; return (id)mtl_dget(s, "_mosTensor"); }
static id tensref_planes(id self, SEL c) { (void)c; id v = (id)mtl_dget(self, "auxiliaryPlanes"); return v ? v : empty_arr(); }

/* ================================================================ tensores */
#define MTL_TENSOR_MAX_RANK 16
typedef struct { cx_class_t *isa; u64 rank; i64 v[MTL_TENSOR_MAX_RANK]; } textents_t;
static id te_make(u64 rank, const i64 *vals) {
    textents_t *e = (textents_t *)cx_alloc_instance(&MTLTensorExtents_c);
    e->rank = rank;
    for (u64 i = 0; i < rank; i++) e->v[i] = vals ? vals[i] : 0;
    return (id)e;
}
/* rank acima de MTL_TENSOR_MAX_RANK: nil (documentado) */
static id te_init(id self, SEL c, u64 rank, const i64 *vals) {
    (void)c;
    textents_t *e = (textents_t *)self;
    if (rank > MTL_TENSOR_MAX_RANK) { objc_release(self); return 0; }
    e->rank = rank;
    for (u64 i = 0; i < rank; i++) e->v[i] = vals ? vals[i] : 0;
    return self;
}
static id te_init0(id self, SEL c) { (void)c; ((textents_t *)self)->rank = 0; return self; }
static u64 te_rank(id self, SEL c) { (void)c; return ((textents_t *)self)->rank; }
/* índice fora do rank: -1 (documentado) */
static i64 te_at(id self, SEL c, u64 i) { (void)c; textents_t *e = (textents_t *)self; return i < e->rank ? e->v[i] : -1; }
static id te_copy(id self, SEL c) { (void)c; textents_t *e = (textents_t *)self; return te_make(e->rank, e->v); }
static id te_copyz(id self, SEL c, void *z) { (void)z; return te_copy(self, c); }
static BOOL te_equal(id self, SEL c, id o) {
    (void)c;
    if (o == self) return YES;
    if (!o || !cx_is_subclass(o->isa, &MTLTensorExtents_c)) return NO;
    textents_t *a = (textents_t *)self, *b = (textents_t *)o;
    if (a->rank != b->rank) return NO;
    for (u64 i = 0; i < a->rank; i++) if (a->v[i] != b->v[i]) return NO;
    return YES;
}
static u64 te_hash(id self, SEL c) {
    (void)c;
    textents_t *e = (textents_t *)self;
    u64 h = 1469598103934665603ull ^ e->rank;
    for (u64 i = 0; i < e->rank; i++) h = (h ^ (u64)e->v[i]) * 1099511628211ull;
    return h;
}
static id te_desc(id self, SEL c) {
    (void)c;
    textents_t *e = (textents_t *)self;
    char b[400];
    int n = snprintf(b, sizeof b, "<MTLTensorExtents rank=%llu: [", (unsigned long long)e->rank);
    for (u64 i = 0; i < e->rank && n < (int)sizeof b - 32; i++) n += snprintf(b + n, sizeof b - (u64)n, i ? ", %lld" : "%lld", (long long)e->v[i]);
    snprintf(b + n, sizeof b - (u64)n, "]>");
    return objc_autorelease(cx_str(b));
}
/* dimensions: padrão = rank 1 com tamanho 1 (MTLTensor.h); dimensions/strides/blockFactors são "copy" */
static id td_dims(id self, SEL c) {
    (void)c;
    id v = (id)mtl_dget(self, "dimensions");
    if (!v) {
        i64 one = 1;
        v = te_make(1, &one);
        mtl_dseto(self, "dimensions", v);
        objc_release(v);
    }
    return v;
}
static void td_set_dims(id self, SEL c, id v) { (void)c; set_copy(self, "dimensions", v); }
static void td_set_strides(id self, SEL c, id v) { (void)c; set_copy(self, "strides", v); }
/* blockFactors do plano auxiliar: padrão 1D com largura 32 */
static id aux_blocks(id self, SEL c) {
    (void)c;
    id v = (id)mtl_dget(self, "blockFactors");
    if (!v) {
        i64 w = 32;
        v = te_make(1, &w);
        mtl_dseto(self, "blockFactors", v);
        objc_release(v);
    }
    return v;
}
static void aux_set_blocks(id self, SEL c, id v) { (void)c; set_copy(self, "blockFactors", v); }
static void auxmap_set(id self, SEL c, id d, i64 plane) {
    (void)c;
    if (plane == 0) set_copy(self, "_mosPlane0", d);
    else if (plane == 1) set_copy(self, "_mosPlane1", d);
}
static id auxmap_get(id self, SEL c, i64 plane) {
    (void)c;
    return plane == 0 ? (id)mtl_dget(self, "_mosPlane0") : plane == 1 ? (id)mtl_dget(self, "_mosPlane1") : 0;
}
static void tbuf_set(id self, SEL c, id buf, u64 off, i64 plane) {
    (void)c;
    if (plane != 0 && plane != 1) return;
    mtl_dseto(self, plane ? "_mosBuffer1" : "_mosBuffer0", buf);
    double v;
    memcpy(&v, &off, 8);
    mtl_dsetv(self, plane ? "_mosOffset1" : "_mosOffset0", &v, 1);
}
static id tbuf_get(id self, SEL c, i64 plane) {
    (void)c;
    return plane == 0 ? (id)mtl_dget(self, "_mosBuffer0") : plane == 1 ? (id)mtl_dget(self, "_mosBuffer1") : 0;
}
static u64 tbuf_off(id self, SEL c, i64 plane) {
    (void)c;
    return plane == 0 ? mtl_dget(self, "_mosOffset0") : plane == 1 ? mtl_dget(self, "_mosOffset1") : 0;
}
/* descritor válido: rank 1..16, extents > 0, strides (se houver) com o mesmo rank e o primeiro igual a 1 */
static int tensor_desc_ok(id d) {
    if (!d) return 0;
    textents_t *e = (textents_t *)MSG0(id, d, "dimensions");
    if (!e || e->rank == 0 || e->rank > MTL_TENSOR_MAX_RANK) return 0;
    for (u64 i = 0; i < e->rank; i++) if (e->v[i] <= 0) return 0;
    textents_t *s = (textents_t *)mtl_dget(d, "strides");
    if (s && (s->rank != e->rank || s->v[0] != 1)) return 0;
    return mtl_dget(d, "dataType") != 0;
}

/* ================================================================ métodos do device sem suporte */
static id dv_unsupported_err(id *err, const char *what) {
    char b[160];
    snprintf(b, sizeof b, "%s não existe no Metal por software do mOS", what);
    set_err(err, mk_err(MTLDeviceErrorDomain, 1 /* MTLDeviceErrorNotSupported */, b));
    return 0;
}
static id dv_new_tensor(id s, SEL c, id desc, id *err) {
    (void)s; (void)c;
    if (!tensor_desc_ok(desc)) { set_err(err, mk_err(MTLTensorDomain, 2 /* MTLTensorErrorInvalidDescriptor */, "descritor de tensor inválido")); return 0; }
    return dv_unsupported_err(err, "MTLTensor");
}
static id dv_new_stitched(id s, SEL c, id desc, id *err) { (void)s; (void)c; (void)desc; return dv_unsupported_err(err, "function stitching"); }
static void dv_new_stitched_blk(id s, SEL c, id desc, void *blk) {
    (void)s; (void)c; (void)desc;
    if (!blk) return;
    id e = 0;
    dv_unsupported_err(&e, "function stitching");
    struct { void *isa; int fl, rs; void (*inv)(void *, id, id); } *b = blk;
    b->inv(blk, 0, e);
}
static id dv_new_ioq(id s, SEL c, id desc, id *err) { (void)s; (void)c; (void)desc; return dv_unsupported_err(err, "MTLIOCommandQueue"); }
static id dv_new_ioh(id s, SEL c, id url, id *err) { (void)s; (void)c; (void)url; return dv_unsupported_err(err, "MTLIOFileHandle"); }
static id dv_new_ioh_m(id s, SEL c, id url, i64 m, id *err) { (void)m; return dv_new_ioh(s, c, url, err); }
static id dv_new_pool(id s, SEL c, id desc, id *err) { (void)s; (void)c; (void)desc; return dv_unsupported_err(err, "MTLResourceViewPool"); }
static id dv_new_mtl4(id s, SEL c, id desc, id *err) { (void)s; (void)c; (void)desc; return dv_unsupported_err(err, "Metal 4 (MTLGPUFamilyMetal4)"); }
static id dv_nil(id s, SEL c) { (void)s; (void)c; return 0; }
static void dv_add(cx_class_t *dev, const char *sel, void *imp) { if (!cx_responds(dev, sel_registerName(sel))) cx_add_method(dev, sel, imp); }

/* ================================================================ MTLIO compression */
/* compression_algorithm do libcompression (compression.c, no mesmo ELF) */
size_t compression_encode_buffer(u8 *dst, size_t dn, const u8 *src, size_t sn, void *scratch, int alg);
typedef struct {
    FILE_ *f;
    u32 method, alg;
    u64 chunk;
    u8 *pend;                 /* bytes do bloco em andamento */
    u64 npend;
    u64 total;
    u8 *data;                 /* blocos já comprimidos */
    u64 ndata, capdata;
    u64 *sizes;               /* tamanho de cada bloco gravado (bit 63: guardado sem compressão) */
    u64 nchunks, capchunks;
    int failed;
} mio_ctx_t;
static int mio_alg(i64 m) {
    switch (m) {
    case 0: return 0x205;     /* MTLIOCompressionMethodZlib -> COMPRESSION_ZLIB (deflate cru) */
    case 1: return 0x801;     /* LZFSE */
    case 2: return 0x100;     /* LZ4 */
    case 3: return 0x306;     /* LZMA */
    default: return 0;        /* LZBitmap (4) não tem codec no mOS */
    }
}
size_t MTLIOCompressionContextDefaultChunkSize(void) { return 64 * 1024; }
void *MTLIOCreateCompressionContext(const char *path, i64 type, size_t chunk) {
    int alg = mio_alg(type);
    if (!path || !alg) return 0;
    if (!chunk) chunk = MTLIOCompressionContextDefaultChunkSize();
    FILE_ *f = fopen(path, "wb");
    if (!f) return 0;
    mio_ctx_t *x = calloc(1, sizeof *x);
    if (!x) { fclose(f); return 0; }
    x->f = f;
    x->method = (u32)type;
    x->alg = (u32)alg;
    x->chunk = chunk;
    x->pend = malloc(chunk);
    if (!x->pend) { fclose(f); free(x); return 0; }
    return x;
}
static int mio_grow(void **p, u64 *cap, u64 need, u64 elem) {
    if (need <= *cap) return 1;
    u64 n = *cap ? *cap * 2 : 64;
    while (n < need) n *= 2;
    void *q = realloc(*p, n * elem);
    if (!q) return 0;
    *p = q;
    *cap = n;
    return 1;
}
static void mio_emit(mio_ctx_t *x) {
    if (!x->npend || x->failed) return;
    u64 cap = x->npend + x->npend / 2 + 1024;
    if (!mio_grow((void **)&x->data, &x->capdata, x->ndata + cap, 1) ||
        !mio_grow((void **)&x->sizes, &x->capchunks, x->nchunks + 1, sizeof(u64))) { x->failed = 1; return; }
    size_t n = compression_encode_buffer(x->data + x->ndata, (size_t)cap, x->pend, (size_t)x->npend, 0, (int)x->alg);
    u64 sz;
    if (n == 0 || n >= x->npend) {
        /* não comprimiu (ou o codec recusou): o bloco vai cru, marcado no bit 63 */
        memcpy(x->data + x->ndata, x->pend, x->npend);
        sz = x->npend | (1ull << 63);
        n = x->npend;
    } else sz = n;
    x->ndata += n;
    x->sizes[x->nchunks++] = sz;
    x->npend = 0;
}
void MTLIOCompressionContextAppendData(void *ctx, const void *data, size_t size) {
    mio_ctx_t *x = ctx;
    if (!x || !data) return;
    const u8 *p = data;
    x->total += size;
    while (size) {
        u64 room = x->chunk - x->npend, n = size < room ? size : room;
        memcpy(x->pend + x->npend, p, n);
        x->npend += n;
        p += n;
        size -= n;
        if (x->npend == x->chunk) mio_emit(x);
    }
}
/* Arquivo (little-endian): "MOSMTLIO" | u32 versão (1) | u32 MTLIOCompressionMethod | u64 tamanho do bloco |
 * u64 tamanho descomprimido | u64 nº de blocos | u64 tamanho de cada bloco (bit 63 = cru) | blocos em sequência. */
i64 MTLIOFlushAndDestroyCompressionContext(void *ctx) {
    mio_ctx_t *x = ctx;
    if (!x) return 1;
    mio_emit(x);
    int ok = !x->failed;
    if (ok) {
        u8 hdr[40];
        memcpy(hdr, "MOSMTLIO", 8);
        u32 ver = 1;
        memcpy(hdr + 8, &ver, 4);
        memcpy(hdr + 12, &x->method, 4);
        memcpy(hdr + 16, &x->chunk, 8);
        memcpy(hdr + 24, &x->total, 8);
        memcpy(hdr + 32, &x->nchunks, 8);
        ok = fwrite(hdr, 1, sizeof hdr, x->f) == sizeof hdr;
        if (ok && x->nchunks) ok = fwrite(x->sizes, sizeof(u64), (size_t)x->nchunks, x->f) == x->nchunks;
        if (ok && x->ndata) ok = fwrite(x->data, 1, (size_t)x->ndata, x->f) == x->ndata;
    }
    if (fclose(x->f) != 0) ok = 0;
    free(x->pend);
    free(x->data);
    free(x->sizes);
    free(x);
    return ok ? 0 /* MTLIOCompressionStatusComplete */ : 1 /* MTLIOCompressionStatusError */;
}

/* ================================================================ registro */
void mtl_api_extra_register(cx_class_t *dev) {
    cx_class_t *ob = cx_class_named("NSObject");
    /* MTL4: funções e ligação */
    DESC(MTL4FunctionDescriptor, ps_none);
    DSUB(MTL4LibraryFunctionDescriptor, ps4_libfn, MTL4FunctionDescriptor);
    DSUB(MTL4SpecializedFunctionDescriptor, ps4_specfn, MTL4FunctionDescriptor);
    DSUB(MTL4StitchedFunctionDescriptor, ps4_stitchfn, MTL4FunctionDescriptor);
    DESC(MTL4BinaryFunctionDescriptor, ps4_binfn);
    DESC(MTL4LibraryDescriptor, ps4_libdesc);
    DESC(MTL4StaticLinkingDescriptor, ps4_static);
    DESC(MTL4PipelineStageDynamicLinkingDescriptor, ps4_stagelink);
    DESC(MTL4RenderPipelineDynamicLinkingDescriptor, ps4_rplink);
    /* MTL4: pipelines */
    DESC(MTL4PipelineOptions, ps4_popts);
    DESC(MTL4PipelineDescriptor, ps4_pipe);
    DSUB(MTL4ComputePipelineDescriptor, ps4_cpipe, MTL4PipelineDescriptor);
    DESC(MTL4RenderPipelineColorAttachmentDescriptor, ps4_rpca);
    mtl_def_darr(&MTL4RenderPipelineColorAttachmentDescriptorArray_c, &MTL4RenderPipelineColorAttachmentDescriptorArray_m,
                 "MTL4RenderPipelineColorAttachmentDescriptorArray", &MTL4RenderPipelineColorAttachmentDescriptor_c);
    M(MTL4RenderPipelineColorAttachmentDescriptorArray, "reset", darr_reset);
    DSUB(MTL4RenderPipelineDescriptor, ps4_rpipe, MTL4PipelineDescriptor);
    DSUB(MTL4MeshRenderPipelineDescriptor, ps4_mesh, MTL4PipelineDescriptor);
    DSUB(MTL4TileRenderPipelineDescriptor, ps4_tile, MTL4PipelineDescriptor);
    DSUB(MTL4MachineLearningPipelineDescriptor, ps4_ml, MTL4PipelineDescriptor);
    M(MTL4MachineLearningPipelineDescriptor, "setInputDimensions:atBufferIndex:", ml_set_dims);
    M(MTL4MachineLearningPipelineDescriptor, "setInputDimensions:withRange:", ml_set_dims_range);
    M(MTL4MachineLearningPipelineDescriptor, "inputDimensionsAtBufferIndex:", ml_dims);
    DESC(MTL4MachineLearningPipelineReflection, ps4_mlrefl);
    M(MTL4MachineLearningPipelineReflection, "bindings", refl_bindings);
    DESC(MTL4RenderPipelineBinaryFunctionsDescriptor, ps4_binfns);
    DESC(MTL4RenderPassDescriptor, ps4_rpass);
    M(MTL4RenderPassDescriptor, "setSamplePositions:count:", rp4_set_spos);
    M(MTL4RenderPassDescriptor, "getSamplePositions:count:", rp4_get_spos);
    /* MTL4: filas, compilador, contadores */
    DESC(MTL4ArgumentTableDescriptor, ps4_argtab);
    DESC(MTL4CommandAllocatorDescriptor, ps4_label);
    DESC(MTL4CommandBufferOptions, ps4_cbopts);
    ps4_commit[0].cls = cx_class_named("NSMutableArray");
    DESC(MTL4CommitOptions, ps4_commit);
    M(MTL4CommitOptions, "addFeedbackHandler:", commit_add_handler);
    DESC(MTL4CommandQueueDescriptor, ps4_queue);
    DESC(MTL4CompilerDescriptor, ps4_compiler);
    DESC(MTL4CompilerTaskOptions, ps4_ctopts);
    DESC(MTL4CounterHeapDescriptor, ps4_cheap);
    DESC(MTL4PipelineDataSetSerializerDescriptor, ps4_pdss);
    /* MTL4: acceleration structures */
    DSUB(MTL4AccelerationStructureDescriptor, ps_none, MTLAccelerationStructureDescriptor);
    DESC(MTL4AccelerationStructureGeometryDescriptor, ps4_asgeom);
#define GSUB(N, ps) DSUB(N, ps, MTL4AccelerationStructureGeometryDescriptor); CM(N, "descriptor", d_new_ar)
    GSUB(MTL4AccelerationStructureTriangleGeometryDescriptor, ps4_astri);
    GSUB(MTL4AccelerationStructureBoundingBoxGeometryDescriptor, ps4_asbox);
    GSUB(MTL4AccelerationStructureMotionTriangleGeometryDescriptor, ps4_asmtri);
    GSUB(MTL4AccelerationStructureMotionBoundingBoxGeometryDescriptor, ps4_asmbox);
    GSUB(MTL4AccelerationStructureCurveGeometryDescriptor, ps4_ascurve);
    GSUB(MTL4AccelerationStructureMotionCurveGeometryDescriptor, ps4_asmcurve);
#undef GSUB
    DSUB(MTL4PrimitiveAccelerationStructureDescriptor, ps4_asprim, MTL4AccelerationStructureDescriptor);
    CM(MTL4PrimitiveAccelerationStructureDescriptor, "descriptor", d_new_ar);
    DSUB(MTL4InstanceAccelerationStructureDescriptor, ps4_asinst, MTL4AccelerationStructureDescriptor);
    CM(MTL4InstanceAccelerationStructureDescriptor, "descriptor", d_new_ar);
    DSUB(MTL4IndirectInstanceAccelerationStructureDescriptor, ps4_asiinst, MTL4AccelerationStructureDescriptor);
    CM(MTL4IndirectInstanceAccelerationStructureDescriptor, "descriptor", d_new_ar);

    /* Metal 3: descritores */
    DESC(MTLIOCommandQueueDescriptor, ps_ioq);
    DESC(MTLResourceViewPoolDescriptor, ps_rvpool);
    DESC(MTLTextureViewDescriptor, ps_texview);
    DESC(MTLRenderPipelineFunctionsDescriptor, ps_rpfns);
    DESC(MTLStitchedLibraryDescriptor, ps_stlib);
    M(MTLStitchedLibraryDescriptor, "functionGraphs", st_lib_graphs);
    M(MTLStitchedLibraryDescriptor, "functions", st_lib_fns);
    M(MTLStitchedLibraryDescriptor, "binaryArchives", st_lib_archives);
    DESC(MTLFunctionStitchingAttributeAlwaysInline, ps_none);
    DESC(MTLFunctionStitchingInputNode, ps_stin);
    M(MTLFunctionStitchingInputNode, "initWithArgumentIndex:", st_in_init);
    DESC(MTLFunctionStitchingFunctionNode, ps_stfn);
    M(MTLFunctionStitchingFunctionNode, "initWithName:arguments:controlDependencies:", st_fn_init);
    M(MTLFunctionStitchingFunctionNode, "arguments", st_fn_args);
    M(MTLFunctionStitchingFunctionNode, "controlDependencies", st_fn_deps);
    DESC(MTLFunctionStitchingGraph, ps_stgraph);
    M(MTLFunctionStitchingGraph, "initWithFunctionName:nodes:outputNode:attributes:", st_graph_init);
    M(MTLFunctionStitchingGraph, "nodes", st_g_nodes);
    M(MTLFunctionStitchingGraph, "attributes", st_g_attrs);
    DESC(MTLLogicalToPhysicalColorAttachmentMap, ps_l2p);
    M(MTLLogicalToPhysicalColorAttachmentMap, "setPhysicalIndex:forLogicalIndex:", l2p_set);
    M(MTLLogicalToPhysicalColorAttachmentMap, "getPhysicalIndexForLogicalIndex:", l2p_get);
    DESC(MTLResourceStatePassSampleBufferAttachmentDescriptor, ps_rssbatt);
    mtl_def_darr(&MTLResourceStatePassSampleBufferAttachmentDescriptorArray_c, &MTLResourceStatePassSampleBufferAttachmentDescriptorArray_m,
                 "MTLResourceStatePassSampleBufferAttachmentDescriptorArray", &MTLResourceStatePassSampleBufferAttachmentDescriptor_c);
    DESC(MTLResourceStatePassDescriptor, ps_rspass);
    CM(MTLResourceStatePassDescriptor, "resourceStatePassDescriptor", d_new_ar);

    /* rasterization rate */
    cx_define_class(&MTLRasterizationRateSampleArray_c, &MTLRasterizationRateSampleArray_m, "MTLRasterizationRateSampleArray", ob,
                    (u32)(sizeof(rrsa_t) - 8));
    M(MTLRasterizationRateSampleArray, "objectAtIndexedSubscript:", rrsa_get);
    M(MTLRasterizationRateSampleArray, "setObject:atIndexedSubscript:", rrsa_set);
    cx_define_class(&MTLRasterizationRateLayerDescriptor_c, &MTLRasterizationRateLayerDescriptor_m, "MTLRasterizationRateLayerDescriptor", ob,
                    (u32)(sizeof(rrld_t) - 8));
    M(MTLRasterizationRateLayerDescriptor, "init", rrld_init);
    M(MTLRasterizationRateLayerDescriptor, "initWithSampleCount:", rrld_init_count);
    M(MTLRasterizationRateLayerDescriptor, "initWithSampleCount:horizontal:vertical:", rrld_init_hv);
    M(MTLRasterizationRateLayerDescriptor, "sampleCount", rrld_count);
    M(MTLRasterizationRateLayerDescriptor, "setSampleCount:", rrld_set_count);
    M(MTLRasterizationRateLayerDescriptor, "maxSampleCount", rrld_max);
    M(MTLRasterizationRateLayerDescriptor, "horizontalSampleStorage", rrld_hs);
    M(MTLRasterizationRateLayerDescriptor, "verticalSampleStorage", rrld_vs);
    M(MTLRasterizationRateLayerDescriptor, "horizontal", rrld_harr);
    M(MTLRasterizationRateLayerDescriptor, "vertical", rrld_varr);
    M(MTLRasterizationRateLayerDescriptor, "copy", rrld_copy);
    M(MTLRasterizationRateLayerDescriptor, "copyWithZone:", rrld_copyz);
    M(MTLRasterizationRateLayerDescriptor, "dealloc", rrld_dealloc);
    /* sem elemento: um índice nunca definido devolve nil, como no macOS */
    mtl_def_darr(&MTLRasterizationRateLayerArray_c, &MTLRasterizationRateLayerArray_m, "MTLRasterizationRateLayerArray", 0);
    cx_add_method(&MTLRasterizationRateMapDescriptor_c, "layerAtIndex:", (void *)rrm_layer_at);
    cx_add_method(&MTLRasterizationRateMapDescriptor_c, "setLayer:atIndex:", (void *)rrm_set_layer);
    cx_add_method(&MTLRasterizationRateMapDescriptor_c, "layerCount", (void *)rrm_layer_count);
    cx_add_cmethod(&MTLRasterizationRateMapDescriptor_c, "rasterizationRateMapDescriptorWithScreenSize:", (void *)rrm_with_size);
    cx_add_cmethod(&MTLRasterizationRateMapDescriptor_c, "rasterizationRateMapDescriptorWithScreenSize:layer:", (void *)rrm_with_size_layer);
    cx_add_cmethod(&MTLRasterizationRateMapDescriptor_c, "rasterizationRateMapDescriptorWithScreenSize:layerCount:layers:", (void *)rrm_with_size_layers);

    /* reflexão de tipos */
    DESC(MTLType, ps_type);
    DSUB(MTLStructType, ps_struct, MTLType);
    M(MTLStructType, "dataType", ty_struct);
    M(MTLStructType, "members", st_members);
    M(MTLStructType, "memberByName:", st_member_by_name);
    DSUB(MTLArrayType, ps_array, MTLType);
    M(MTLArrayType, "dataType", ty_array);
    M(MTLArrayType, "elementStructType", ref_struct); M(MTLArrayType, "elementArrayType", ref_array);
    M(MTLArrayType, "elementTextureReferenceType", ref_texture); M(MTLArrayType, "elementPointerType", ref_pointer);
    M(MTLArrayType, "elementTensorReferenceType", ref_tensor);
    DSUB(MTLPointerType, ps_pointer, MTLType);
    M(MTLPointerType, "dataType", ty_pointer);
    M(MTLPointerType, "elementStructType", ref_struct); M(MTLPointerType, "elementArrayType", ref_array);
    DSUB(MTLTextureReferenceType, ps_texref, MTLType);
    M(MTLTextureReferenceType, "dataType", ty_texture);
    DSUB(MTLTensorReferenceType, ps_tensref, MTLType);
    M(MTLTensorReferenceType, "dataType", ty_tensor);
    M(MTLTensorReferenceType, "auxiliaryPlanes", tensref_planes);
    DESC(MTLStructMember, ps_member);
    M(MTLStructMember, "structType", ref_struct); M(MTLStructMember, "arrayType", ref_array);
    M(MTLStructMember, "textureReferenceType", ref_texture); M(MTLStructMember, "pointerType", ref_pointer);
    M(MTLStructMember, "tensorReferenceType", ref_tensor);
    DESC(MTLTensorAuxiliaryPlaneType, ps_auxtype);
    DESC(MTLFunctionConstant, ps_fconst);
    DESC(MTLFunctionReflection, ps_frefl);
    M(MTLFunctionReflection, "bindings", refl_bindings);

    /* tensores */
    cx_define_class(&MTLTensorExtents_c, &MTLTensorExtents_m, "MTLTensorExtents", ob, (u32)(sizeof(textents_t) - 8));
    M(MTLTensorExtents, "init", te_init0);
    M(MTLTensorExtents, "initWithRank:values:", te_init);
    M(MTLTensorExtents, "rank", te_rank);
    M(MTLTensorExtents, "extentAtDimensionIndex:", te_at);
    M(MTLTensorExtents, "copy", te_copy);
    M(MTLTensorExtents, "copyWithZone:", te_copyz);
    M(MTLTensorExtents, "isEqual:", te_equal);
    M(MTLTensorExtents, "hash", te_hash);
    M(MTLTensorExtents, "description", te_desc);
    DESC(MTLTensorDescriptor, ps_tdesc);
    M(MTLTensorDescriptor, "dimensions", td_dims);
    M(MTLTensorDescriptor, "setDimensions:", td_set_dims);
    M(MTLTensorDescriptor, "setStrides:", td_set_strides);
    DESC(MTLTensorAuxiliaryPlaneDescriptor, ps_auxdesc);
    M(MTLTensorAuxiliaryPlaneDescriptor, "blockFactors", aux_blocks);
    M(MTLTensorAuxiliaryPlaneDescriptor, "setBlockFactors:", aux_set_blocks);
    DESC(MTLTensorAuxiliaryPlaneDescriptorMap, ps_auxmap);
    M(MTLTensorAuxiliaryPlaneDescriptorMap, "setDescriptor:forPlane:", auxmap_set);
    M(MTLTensorAuxiliaryPlaneDescriptorMap, "descriptorForPlane:", auxmap_get);
    DESC(MTLTensorBufferAttachments, ps_tbufs);
    M(MTLTensorBufferAttachments, "setBuffer:offset:forPlane:", tbuf_set);
    M(MTLTensorBufferAttachments, "bufferForPlane:", tbuf_get);
    M(MTLTensorBufferAttachments, "offsetForPlane:", tbuf_off);
    DESC(MTLSharedTextureHandle, ps_shtex);

    /* NSProcessInfo (NSDeviceCertification) */
    cx_class_t *pi = cx_class_named("NSProcessInfo");
    if (pi) {
        if (!cx_responds(pi, sel_registerName("isDeviceCertifiedFor:"))) cx_add_method(pi, "isDeviceCertifiedFor:", (void *)pi_certified);
        if (!cx_responds(pi, sel_registerName("hasPerformanceProfile:"))) cx_add_method(pi, "hasPerformanceProfile:", (void *)pi_has_profile);
    }

    /* device: o que o Metal por software não cria */
    if (dev) {
        dv_add(dev, "newTensorWithDescriptor:error:", (void *)dv_new_tensor);
        dv_add(dev, "newLibraryWithStitchedDescriptor:error:", (void *)dv_new_stitched);
        dv_add(dev, "newLibraryWithStitchedDescriptor:completionHandler:", (void *)dv_new_stitched_blk);
        dv_add(dev, "newIOCommandQueueWithDescriptor:error:", (void *)dv_new_ioq);
        dv_add(dev, "newIOHandleWithURL:error:", (void *)dv_new_ioh);
        dv_add(dev, "newIOFileHandleWithURL:error:", (void *)dv_new_ioh);
        dv_add(dev, "newIOHandleWithURL:compressionMethod:error:", (void *)dv_new_ioh_m);
        dv_add(dev, "newIOFileHandleWithURL:compressionMethod:error:", (void *)dv_new_ioh_m);
        dv_add(dev, "newTextureViewPoolWithDescriptor:error:", (void *)dv_new_pool);
        dv_add(dev, "newMTL4CommandQueue", (void *)dv_nil);
        dv_add(dev, "newMTL4CommandQueueWithDescriptor:error:", (void *)dv_new_mtl4);
        dv_add(dev, "newCommandAllocator", (void *)dv_nil);
        dv_add(dev, "newCommandAllocatorWithDescriptor:error:", (void *)dv_new_mtl4);
        dv_add(dev, "newCommandBuffer", (void *)dv_nil);
        dv_add(dev, "newCompilerWithDescriptor:error:", (void *)dv_new_mtl4);
        dv_add(dev, "newArgumentTableWithDescriptor:error:", (void *)dv_new_mtl4);
        dv_add(dev, "newCounterHeapWithDescriptor:error:", (void *)dv_new_mtl4);
        dv_add(dev, "newPipelineDataSetSerializerWithDescriptor:", (void *)dv_nil);
    }
}

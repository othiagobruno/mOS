/*
 * mOS — terceira parte do módulo clang subjacente do overlay Swift do Accelerate (onda 12): o BNNS. Tipos, enums e
 * estruturas com os nomes e o layout do SDK (bnns_constants.h, bnns_structures.h, os tipos do bnns_graph.h), sem as
 * macros de disponibilidade e sem os comentários, e os protótipos só das funções que o libSystem do mOS exporta
 * (bnns_matmul.c e bnns_onda12_*.c). Do grafo ficam só os tipos e as opções de compilação.
 */
#pragma once
#include "Accelerate_mos.h"
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>

#pragma clang assume_nonnull begin

#define BNNS_ENUM(_name, _type, ...) typedef enum : _type { __VA_ARGS__ } _name
#define BNNS_MAX_TENSOR_DIMENSION 8

BNNS_ENUM(BNNSDataType, uint32_t,
  BNNSDataTypeFloatBit          = 0x10000,
  BNNSDataTypeFloat16           = BNNSDataTypeFloatBit | 16,
  BNNSDataTypeFloat32           = BNNSDataTypeFloatBit | 32,
  BNNSDataTypeBFloat16          = BNNSDataTypeFloatBit | 0x8000 | 16,
  BNNSDataTypeIntBit            = 0x20000,
  BNNSDataTypeInt1              = BNNSDataTypeIntBit | 1,
  BNNSDataTypeInt2              = BNNSDataTypeIntBit | 2,
  BNNSDataTypeInt4              = BNNSDataTypeIntBit | 4,
  BNNSDataTypeInt8              = BNNSDataTypeIntBit | 8,
  BNNSDataTypeInt16             = BNNSDataTypeIntBit | 16,
  BNNSDataTypeInt32             = BNNSDataTypeIntBit | 32,
  BNNSDataTypeInt64             = BNNSDataTypeIntBit | 64,
  BNNSDataTypeUIntBit           = 0x40000,
  BNNSDataTypeUInt1             = BNNSDataTypeUIntBit | 1,
  BNNSDataTypeUInt2             = BNNSDataTypeUIntBit | 2,
  BNNSDataTypeUInt3             = BNNSDataTypeUIntBit | 3,
  BNNSDataTypeUInt4             = BNNSDataTypeUIntBit | 4,
  BNNSDataTypeUInt6             = BNNSDataTypeUIntBit | 6,
  BNNSDataTypeUInt8             = BNNSDataTypeUIntBit | 8,
  BNNSDataTypeUInt16            = BNNSDataTypeUIntBit | 16,
  BNNSDataTypeUInt32            = BNNSDataTypeUIntBit | 32,
  BNNSDataTypeUInt64            = BNNSDataTypeUIntBit | 64,
  BNNSDataTypeIndexedBit        = 0x80000,
  BNNSDataTypeIndexed1          = BNNSDataTypeIndexedBit | 1,
  BNNSDataTypeIndexed2          = BNNSDataTypeIndexedBit | 2,
  BNNSDataTypeIndexed4          = BNNSDataTypeIndexedBit | 4,
  BNNSDataTypeIndexed8          = BNNSDataTypeIndexedBit | 8,
  BNNSDataTypeMiscellaneousBit  = 0x100000,
  BNNSDataTypeBoolean           = BNNSDataTypeMiscellaneousBit | 8,
);
BNNS_ENUM(BNNSPoolingFunction, uint32_t,
  BNNSPoolingFunctionMax                         = 0,
  BNNSPoolingFunctionAverageCountIncludePadding  = 1,
  BNNSPoolingFunctionAverageCountExcludePadding  = 2,
  BNNSPoolingFunctionUnMax                       = 3,
  BNNSPoolingFunctionL2Norm                      = 4,
  BNNSPoolingFunctionAverage   = BNNSPoolingFunctionAverageCountIncludePadding,
);
BNNS_ENUM(BNNSActivationFunction, uint32_t,
  BNNSActivationFunctionIdentity                          =  0,
  BNNSActivationFunctionRectifiedLinear                   =  1,
  BNNSActivationFunctionLeakyRectifiedLinear              =  2,
  BNNSActivationFunctionSigmoid                           =  3,
  BNNSActivationFunctionTanh                              =  4,
  BNNSActivationFunctionScaledTanh                        =  5,
  BNNSActivationFunctionAbs                               =  6,
  BNNSActivationFunctionLinear                            =  7,
  BNNSActivationFunctionClamp                             =  8,
  BNNSActivationFunctionIntegerLinearSaturate             =  9,
  BNNSActivationFunctionIntegerLinearSaturatePerChannel   = 10,
  BNNSActivationFunctionSoftmax                           = 11,
  BNNSActivationFunctionGELUApproximation                 = 12,
  BNNSActivationFunctionGumbel                            = 13,
  BNNSActivationFunctionGumbelMax                         = 14,
  BNNSActivationFunctionHardSigmoid                       = 15,
  BNNSActivationFunctionSoftplus                          = 16,
  BNNSActivationFunctionSoftsign                          = 17,
  BNNSActivationFunctionELU                               = 18,
  BNNSActivationFunctionClampedLeakyRectifiedLinear       = 19,
  BNNSActivationFunctionLinearWithBias                    = 20,
  BNNSActivationFunctionLogSoftmax                        = 21,
  BNNSActivationFunctionLogSigmoid                        = 22,
  BNNSActivationFunctionSELU                              = 23,
  BNNSActivationFunctionCELU                              = 24,
  BNNSActivationFunctionHardShrink                        = 25,
  BNNSActivationFunctionSoftShrink                        = 26,
  BNNSActivationFunctionTanhShrink                        = 27,
  BNNSActivationFunctionThreshold                         = 28,
  BNNSActivationFunctionPReLUPerChannel                   = 29,
  BNNSActivationFunctionGELUApproximation2                = 30,
  BNNSActivationFunctionHardSwish                         = BNNSActivationFunctionGELUApproximation2,
  BNNSActivationFunctionSiLU                              = 31,
  BNNSActivationFunctionReLU6                             = 32,
  BNNSActivationFunctionErf                               = 33,
  BNNSActivationFunctionGELU                              = 34,
  BNNSActivationFunctionGELUApproximationSigmoid          = 35,
);
BNNS_ENUM(BNNSFlags, uint32_t,
          BNNSFlagsUseClientPtr   = 0x0001,
          );
BNNS_ENUM(BNNSLossFunction, uint32_t,
          BNNSLossFunctionSoftmaxCrossEntropy       =  1,
          BNNSLossFunctionSigmoidCrossEntropy       =  2,
          BNNSLossFunctionMeanSquareError           =  3,
          BNNSLossFunctionHuber                     =  4,
          BNNSLossFunctionYolo                      =  5,
          BNNSLossFunctionLog                       =  6,
          BNNSLossFunctionCosineDistance            =  7,
          BNNSLossFunctionHinge                     =  8,
          BNNSLossFunctionMeanAbsoluteError         =  9,
          BNNSLossFunctionCategoricalCrossEntropy   = 10,
          );
BNNS_ENUM(BNNSLossReductionFunction, uint32_t,
          BNNSLossReductionNone                = 0,
          BNNSLossReductionSum                 = 1,
          BNNSLossReductionWeightedMean        = 2,
          BNNSLossReductionMean                = 3,
          BNNSLossReductionNonZeroWeightMean   = 4,
          );
BNNS_ENUM(BNNSArithmeticFunction, uint32_t,
          BNNSArithmeticAdd                    =  0,
          BNNSArithmeticSubtract               =  1,
          BNNSArithmeticMultiply               =  2,
          BNNSArithmeticDivide                 =  3,
          BNNSArithmeticSquareRoot             =  4,
          BNNSArithmeticReciprocalSquareRoot   =  5,
          BNNSArithmeticCeil                   =  6,
          BNNSArithmeticFloor                  =  7,
          BNNSArithmeticRound                  =  8,
          BNNSArithmeticSin                    =  9,
          BNNSArithmeticCos                    = 10,
          BNNSArithmeticTan                    = 11,
          BNNSArithmeticAsin                   = 12,
          BNNSArithmeticAcos                   = 13,
          BNNSArithmeticAtan                   = 14,
          BNNSArithmeticSinh                   = 15,
          BNNSArithmeticCosh                   = 16,
          BNNSArithmeticTanh                   = 17,
          BNNSArithmeticAsinh                  = 18,
          BNNSArithmeticAcosh                  = 19,
          BNNSArithmeticAtanh                  = 20,
          BNNSArithmeticPow                    = 21,
          BNNSArithmeticExp                    = 22,
          BNNSArithmeticExp2                   = 23,
          BNNSArithmeticLog                    = 24,
          BNNSArithmeticLog2                   = 25,
          BNNSArithmeticMultiplyNoNaN          = 26,
          BNNSArithmeticDivideNoNaN            = 27,
          BNNSArithmeticMultiplyAdd            = 28,
          BNNSArithmeticMinimum                = 29,
          BNNSArithmeticMaximum                = 30,
          BNNSArithmeticSelect                 = 31,
          BNNSArithmeticAbs                    = 32,
          BNNSArithmeticSign                   = 33,
          BNNSArithmeticNegate                 = 34,
          BNNSArithmeticReciprocal             = 35,
          BNNSArithmeticSquare                 = 36,
          BNNSArithmeticFloorDivide            = 37,
          BNNSArithmeticTruncDivide            = 38,
          BNNSArithmeticTruncRemainder         = 39,
          BNNSArithmeticErf                    = 40,
          );
BNNS_ENUM(BNNSDescriptorType, uint32_t,
          BNNSConstant    = 0,
          BNNSSample      = 1,
          BNNSParameter   = 2
          );
BNNS_ENUM(BNNSOptimizerFunction, uint32_t,
          BNNSOptimizerFunctionSGDMomentum   = 1,
          BNNSOptimizerFunctionAdam          = 2,
          BNNSOptimizerFunctionRMSProp       = 3,
          BNNSOptimizerFunctionAdamW         = 4,
          BNNSOptimizerFunctionAdamAMSGrad   = 5,
          BNNSOptimizerFunctionAdamWAMSGrad  = 6,
          BNNSOptimizerFunctionSGDMomentumWithClipping   = 7,
          BNNSOptimizerFunctionAdamWithClipping          = 8,
          BNNSOptimizerFunctionRMSPropWithClipping       = 9,
          BNNSOptimizerFunctionAdamWWithClipping         = 10,
          BNNSOptimizerFunctionAdamAMSGradWithClipping   = 11,
          BNNSOptimizerFunctionAdamWAMSGradWithClipping  = 12,
          );
BNNS_ENUM(BNNSOptimizerRegularizationFunction, uint32_t,
          BNNSOptimizerRegularizationNone   = 0,
          BNNSOptimizerRegularizationL1     = 1,
          BNNSOptimizerRegularizationL2     = 2,
          );
BNNS_ENUM(BNNSOptimizerSGDMomentumVariant, uint32_t,
          BNNSSGDMomentumVariant0   = 0,
          BNNSSGDMomentumVariant1   = 1,
          BNNSSGDMomentumVariant2   = 2,
          );
BNNS_ENUM(BNNSOptimizerClippingFunction, uint32_t,
          BNNSOptimizerClippingNone          = 0,
          BNNSOptimizerClippingByValue       = 1,
          BNNSOptimizerClippingByNorm        = 2,
          BNNSOptimizerClippingByGlobalNorm  = 3,
          );
BNNS_ENUM(BNNSNormType, uint32_t,
          BNNSL2Norm         = 1,
);
BNNS_ENUM(BNNSFilterType, uint32_t,
          BNNSConvolution             = 0,
          BNNSFullyConnected          = 1,
          BNNSBatchNorm               = 2,
          BNNSInstanceNorm            = 3,
          BNNSLayerNorm               = 4,
          BNNSGroupNorm               = 5,
          BNNSTransposedConvolution   = 6,
          BNNSQuantization            = 7,
          BNNSArithmetic              = 8,
          );
BNNS_ENUM(BNNSReduceFunction, uint32_t,
          BNNSReduceFunctionMax           = 0,
          BNNSReduceFunctionMin           = 1,
          BNNSReduceFunctionArgMax        = 2,
          BNNSReduceFunctionArgMin        = 3,
          BNNSReduceFunctionMean          = 4,
          BNNSReduceFunctionMeanNonZero   = 5,
          BNNSReduceFunctionSum           = 6,
          BNNSReduceFunctionSumSquare     = 7,
          BNNSReduceFunctionSumLog        = 8,
          BNNSReduceFunctionL1Norm        = 9,
          BNNSReduceFunctionLogicalOr     = 10,
          BNNSReduceFunctionLogicalAnd    = 11,
          BNNSReduceFunctionL2Norm        = 12,
          BNNSReduceFunctionLogSumExp     = 13,
          BNNSReduceFunctionProduct       = 14,
          BNNSReduceFunctionNone          = 15,
          BNNSReduceFunctionLogSum        = 16,
          BNNSReduceFunctionAny            = BNNSReduceFunctionLogicalOr,
          BNNSReduceFunctionAll            = BNNSReduceFunctionLogicalAnd,
          );
BNNS_ENUM(BNNSLayerFlags, uint32_t,
          BNNSLayerFlagsLSTMBidirectional        = 0x0001,
          BNNSLayerFlagsLSTMDefaultActivations   = 0x0002,
          );
BNNS_ENUM(BNNSDataLayout, uint32_t,
  BNNSDataLayoutVector                          = 0x10000,
  BNNSDataLayout1DLastMajor                     = 0x18000,
  BNNSDataLayout1DFirstMajor                    = 0x18001,
  BNNSDataLayoutRowMajorMatrix                  = 0x20000,
  BNNSDataLayoutColumnMajorMatrix               = 0x20001,
  BNNSDataLayout2DLastMajor                     = 0x28000,
  BNNSDataLayout2DFirstMajor                    = 0x28001,
  BNNSDataLayoutFullyConnectedSparse            = 0x21001,
  BNNSDataLayoutImageCHW                        = 0x30000,
  BNNSDataLayoutSNE                             = 0x30001,
  BNNSDataLayoutNSE                             = 0x30002,
  BNNSDataLayoutMHA_DHK                         = 0x30003,
  BNNSDataLayout3DLastMajor                     = 0x38000,
  BNNSDataLayout3DFirstMajor                    = 0x38001,
  BNNSDataLayoutConvolutionWeightsOIHW          = 0x40000,
  BNNSDataLayoutConvolutionWeightsOIHrWr        = 0x40001,
  BNNSDataLayoutConvolutionWeightsIOHrWr        = 0x40002,
  BNNSDataLayoutConvolutionWeightsOIHW_Pack32   = 0x40010,
  BNNSDataLayout4DLastMajor                     = 0x48000,
  BNNSDataLayout4DFirstMajor                    = 0x48001,
  BNNSDataLayout5DLastMajor                     = 0x58000,
  BNNSDataLayout5DFirstMajor                    = 0x58001,
  BNNSDataLayout6DLastMajor                     = 0x68000,
  BNNSDataLayout6DFirstMajor                    = 0x68001,
  BNNSDataLayout7DLastMajor                     = 0x78000,
  BNNSDataLayout7DFirstMajor                    = 0x78001,
  BNNSDataLayout8DLastMajor                     = 0x88000,
  BNNSDataLayout8DFirstMajor                    = 0x88001,
);
BNNS_ENUM(BNNSInterpolationMethod, uint32_t,
          BNNSInterpolationMethodNearest   = 0,
          BNNSInterpolationMethodLinear    = 1,
          );
BNNS_ENUM(BNNSLinearSamplingMode, uint32_t,
          BNNSLinearSamplingDefault              = 0,
          BNNSLinearSamplingAlignCorners         = 1,
          BNNSLinearSamplingUnalignCorners       = 2,
          BNNSLinearSamplingStrictAlignCorners   = 3,
          BNNSLinearSamplingOffsetCorners        = 4,
          );
BNNS_ENUM(BNNSBoxCoordinateMode, uint32_t,
          BNNSCornersHeightFirst           = 0,
          BNNSCornersWidthFirst            = 1,
          BNNSCenterSizeHeightFirst        = 2,
          BNNSCenterSizeWidthFirst         = 3,
          );
BNNS_ENUM(BNNSPaddingMode, uint32_t,
    BNNSPaddingModeConstant    = 0,
    BNNSPaddingModeReflect     = 1,
    BNNSPaddingModeSymmetric   = 2,
);
BNNS_ENUM(BNNSRelationalOperator, uint32_t,
    BNNSRelationalOperatorEqual          =  0,
    BNNSRelationalOperatorLess           =  1,
    BNNSRelationalOperatorLessEqual      =  2,
    BNNSRelationalOperatorGreater        =  3,
    BNNSRelationalOperatorGreaterEqual   =  4,
    BNNSRelationalOperatorNotEqual       =  5,
    BNNSRelationalOperatorLogicalAND     =  6,
    BNNSRelationalOperatorLogicalOR      =  7,
    BNNSRelationalOperatorLogicalNOT     =  8,
    BNNSRelationalOperatorLogicalNAND    =  9,
    BNNSRelationalOperatorLogicalNOR     = 10,
    BNNSRelationalOperatorLogicalXOR     = 11,
);
BNNS_ENUM(BNNSPointerSpecifier, uint32_t,
          BNNSPointerSpecifierAlpha   = 0,
          BNNSPointerSpecifierBeta    = 1
          );
BNNS_ENUM(BNNSNDArrayFlags, uint32_t,
          BNNSNDArrayFlagBackpropSet           = 0,
          BNNSNDArrayFlagBackpropAccumulate    = 1,
          );
BNNS_ENUM(BNNSEmbeddingFlags, uint32_t,
          BNNSEmbeddingFlagScaleGradientByFrequency      = 1,
          );
BNNS_ENUM(BNNSQuantizerFunction, uint32_t,
          BNNSQuantizerFunctionQuantize                = 0,
          BNNSQuantizerFunctionDequantize              = 1
          );
BNNS_ENUM(BNNSRandomGeneratorMethod, uint32_t,
          BNNSRandomGeneratorMethodAES_CTR       = 0,
);
BNNS_ENUM(BNNSSparsityType, uint32_t,
          BNNSSparsityTypeUnstructured  = 0x0,
);
BNNS_ENUM(BNNSTargetSystem, uint32_t,
          BNNSTargetSystemGeneric       = 0,
);
BNNS_ENUM(BNNSShuffleType, uint32_t,
          BNNSShuffleTypePixelShuffleNCHW      = 0,
          BNNSShuffleTypePixelUnshuffleNCHW    = 1,
          BNNSShuffleTypeDepthToSpaceNCHW      = 2,
          BNNSShuffleTypeSpaceToDepthNCHW      = 3,
);
typedef int (*BNNSAlloc)(void * _Nullable * _Nullable memptr, size_t alignment, size_t size);
typedef void (*BNNSFree)(void * _Null_unspecified ptr);
typedef struct {
  BNNSActivationFunction function;
  float alpha;
  float beta;
  int32_t iscale;
  int32_t ioffset;
  int32_t ishift;
  const int32_t * _Nullable iscale_per_channel;
  const int32_t * _Nullable ioffset_per_channel;
  const int32_t * _Nullable ishift_per_channel;
} BNNSActivation;
typedef struct {
  BNNSNDArrayFlags flags;
  BNNSDataLayout layout;
  size_t size[BNNS_MAX_TENSOR_DIMENSION];
  size_t stride[BNNS_MAX_TENSOR_DIMENSION];
  void * _Nullable data;
  BNNSDataType data_type;
  void * _Nullable table_data;
  BNNSDataType table_data_type;
  float data_scale;
  float data_bias;
} BNNSNDArrayDescriptor;
typedef struct {
  BNNSDataType data_type;
  uint8_t rank;
  ssize_t shape[BNNS_MAX_TENSOR_DIMENSION];
  ssize_t stride[BNNS_MAX_TENSOR_DIMENSION];
  void * _Nullable data;
  size_t data_size_in_bytes;
  char const * _Nullable name;
} BNNSTensor;
typedef struct {
  BNNSNDArrayDescriptor iw_desc[2];
  BNNSNDArrayDescriptor hw_desc;
  BNNSNDArrayDescriptor cw_desc;
  BNNSNDArrayDescriptor b_desc;
  BNNSActivation activation;
} BNNSLSTMGateDescriptor
;
typedef struct {
  BNNSNDArrayDescriptor data_desc;
  BNNSNDArrayDescriptor hidden_desc;
  BNNSNDArrayDescriptor cell_state_desc;
} BNNSLSTMDataDescriptor
;
typedef struct {
  BNNSNDArrayDescriptor in;
  BNNSDescriptorType in_type;
  BNNSNDArrayDescriptor out;
  BNNSDescriptorType out_type;
} BNNSArithmeticUnary
;
typedef struct {
  BNNSNDArrayDescriptor in1;
  BNNSDescriptorType in1_type;
  BNNSNDArrayDescriptor in2;
  BNNSDescriptorType in2_type;
  BNNSNDArrayDescriptor out;
  BNNSDescriptorType out_type;
} BNNSArithmeticBinary
;
typedef struct {
  BNNSNDArrayDescriptor in1;
  BNNSDescriptorType in1_type;
  BNNSNDArrayDescriptor in2;
  BNNSDescriptorType in2_type;
  BNNSNDArrayDescriptor in3;
  BNNSDescriptorType in3_type;
  BNNSNDArrayDescriptor out;
  BNNSDescriptorType out_type;
} BNNSArithmeticTernary
;
typedef struct {
  BNNSNDArrayDescriptor target_desc;
  BNNSNDArrayDescriptor weights;
  BNNSNDArrayDescriptor bias;
} BNNSMHAProjectionParameters;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor w_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor bias;
  BNNSActivation activation;
  size_t x_stride;
  size_t y_stride;
  size_t x_dilation_stride;
  size_t y_dilation_stride;
  size_t x_padding;
  size_t y_padding;
  size_t groups;
  size_t pad[4];
} BNNSLayerParametersConvolution
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor w_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor bias;
  BNNSActivation activation;
} BNNSLayerParametersFullyConnected
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor bias;
  BNNSActivation activation;
  BNNSPoolingFunction pooling_function;
  size_t k_width;
  size_t k_height;
  size_t x_stride;
  size_t y_stride;
  size_t x_dilation_stride;
  size_t y_dilation_stride;
  size_t x_padding;
  size_t y_padding;
  size_t pad[4];
} BNNSLayerParametersPooling
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSActivation activation;
  uint32_t axis_flags;
} BNNSLayerParametersActivation
;
typedef struct {
  BNNSLossFunction function;
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSLossReductionFunction reduction;
} BNNSLayerParametersLossBase
;
typedef struct {
    BNNSLossFunction function;
    BNNSNDArrayDescriptor i_desc;
    BNNSNDArrayDescriptor o_desc;
    BNNSLossReductionFunction reduction;
    float label_smooth;
} BNNSLayerParametersLossSoftmaxCrossEntropy
;
typedef struct {
    BNNSLossFunction function;
    BNNSNDArrayDescriptor i_desc;
    BNNSNDArrayDescriptor o_desc;
    BNNSLossReductionFunction reduction;
    float label_smooth;
} BNNSLayerParametersLossSigmoidCrossEntropy
;
typedef struct {
    BNNSLossFunction function;
    BNNSNDArrayDescriptor i_desc;
    BNNSNDArrayDescriptor o_desc;
    BNNSLossReductionFunction reduction;
    float huber_delta;
} BNNSLayerParametersLossHuber
;
typedef struct {
    BNNSLossFunction function;
    BNNSNDArrayDescriptor i_desc;
    BNNSNDArrayDescriptor o_desc;
    BNNSLossReductionFunction reduction;
    float huber_delta;
    size_t number_of_grid_columns;
    size_t number_of_grid_rows;
    size_t number_of_anchor_boxes;
    size_t anchor_box_size;
    bool rescore;
    float scale_xy;
    float scale_wh;
    float scale_object;
    float scale_no_object;
    float scale_classification;
    float object_minimum_iou;
    float no_object_maximum_iou;
    float* anchors_data;
} BNNSLayerParametersLossYolo
;
typedef struct {
  float learning_rate;
  float momentum;
  float gradient_scale;
  float regularization_scale;
  bool clip_gradients;
  float clip_gradients_min;
  float clip_gradients_max;
  bool nesterov;
  BNNSOptimizerRegularizationFunction regularization_func;
  BNNSOptimizerSGDMomentumVariant sgd_momentum_variant;
} BNNSOptimizerSGDMomentumFields
;
typedef struct {
  float learning_rate;
  float momentum;
  float gradient_scale;
  float regularization_scale;
  bool nesterov;
  BNNSOptimizerRegularizationFunction regularization_func;
  BNNSOptimizerSGDMomentumVariant sgd_momentum_variant;
  BNNSOptimizerClippingFunction clipping_func;
  float clip_gradients_min;
  float clip_gradients_max;
  float clip_gradients_max_norm;
  float clip_gradients_use_norm;
} BNNSOptimizerSGDMomentumWithClippingFields
;
typedef struct {
  float learning_rate;
  float beta1;
  float beta2;
  float time_step;
  float epsilon;
  float gradient_scale;
  float regularization_scale;
  bool clip_gradients;
  float clip_gradients_min;
  float clip_gradients_max;
  BNNSOptimizerRegularizationFunction regularization_func;
} BNNSOptimizerAdamFields
;
typedef struct {
  float learning_rate;
  float beta1;
  float beta2;
  float time_step;
  float epsilon;
  float gradient_scale;
  float regularization_scale;
  BNNSOptimizerRegularizationFunction regularization_func;
  BNNSOptimizerClippingFunction clipping_func;
  float clip_gradients_min;
  float clip_gradients_max;
  float clip_gradients_max_norm;
  float clip_gradients_use_norm;
} BNNSOptimizerAdamWithClippingFields
;
typedef struct {
  float learning_rate;
  float alpha;
  float epsilon;
  bool centered;
  float momentum;
  float gradient_scale;
  float regularization_scale;
  bool clip_gradients;
  float clip_gradients_min;
  float clip_gradients_max;
  BNNSOptimizerRegularizationFunction regularization_func;
} BNNSOptimizerRMSPropFields
;
typedef struct {
  float learning_rate;
  float alpha;
  float epsilon;
  bool centered;
  float momentum;
  float gradient_scale;
  float regularization_scale;
  BNNSOptimizerRegularizationFunction regularization_func;
  BNNSOptimizerClippingFunction clipping_func;
  float clip_gradients_min;
  float clip_gradients_max;
  float clip_gradients_max_norm;
  float clip_gradients_use_norm;
} BNNSOptimizerRMSPropWithClippingFields
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor beta_desc;
  BNNSNDArrayDescriptor gamma_desc;
  BNNSNDArrayDescriptor moving_mean_desc;
  BNNSNDArrayDescriptor moving_variance_desc;
  float momentum;
  float epsilon;
  BNNSActivation activation;
  size_t num_groups;
  size_t normalization_axis;
} BNNSLayerParametersNormalization
;
typedef struct {
  BNNSNDArrayDescriptor  i_desc;
  BNNSNDArrayDescriptor  o_desc;
  float                  rate;
  uint32_t               seed;
  uint8_t                control;
} BNNSLayerParametersDropout
;
typedef struct  {
  size_t input_size;
  size_t hidden_size;
  size_t batch_size;
  size_t num_layers;
  size_t seq_len;
  float  dropout;
  uint32_t lstm_flags;
  BNNSNDArrayDescriptor sequence_descriptor;
  BNNSLSTMDataDescriptor input_descriptor;
  BNNSLSTMDataDescriptor output_descriptor;
  BNNSLSTMGateDescriptor input_gate;
  BNNSLSTMGateDescriptor forget_gate;
  BNNSLSTMGateDescriptor candidate_gate;
  BNNSLSTMGateDescriptor output_gate;
  BNNSActivation hidden_activation;
} BNNSLayerParametersLSTM
;
typedef struct {
  BNNSArithmeticFunction arithmetic_function;
  void* _Nonnull arithmetic_function_fields;
  BNNSActivation activation;
} BNNSLayerParametersArithmetic
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  size_t permutation[BNNS_MAX_TENSOR_DIMENSION];
} BNNSLayerParametersPermute
;
typedef struct {
  const char *operation;
  float alpha;
  float beta;
  BNNSNDArrayDescriptor iA_desc;
  BNNSNDArrayDescriptor iB_desc;
  BNNSNDArrayDescriptor o_desc;
} BNNSLayerParametersTensorContraction
;
typedef struct {
  float alpha;
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
} BNNSLayerParametersGram
;
typedef struct {
  BNNSInterpolationMethod method;
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  bool align_corners;
} BNNSLayerParametersResize
;
typedef struct {
  bool normalized_coordinates;
  float spatial_scale;
  float extrapolation_value;
  BNNSLinearSamplingMode sampling_mode;
  BNNSBoxCoordinateMode box_coordinate_mode;
  BNNSInterpolationMethod method;
} BNNSLayerParametersCropResize
;
typedef struct {
  float alpha;
  float beta;
  bool transA;
  bool transB;
  bool quadratic;
  bool a_is_weights;
  bool b_is_weights;
  BNNSNDArrayDescriptor iA_desc;
  BNNSNDArrayDescriptor iB_desc;
  BNNSNDArrayDescriptor o_desc;
} BNNSLayerParametersBroadcastMatMul
;
typedef struct {
  BNNSMHAProjectionParameters query;
  BNNSMHAProjectionParameters key;
  BNNSMHAProjectionParameters value;
  bool add_zero_attn;
  BNNSNDArrayDescriptor key_attn_bias;
  BNNSNDArrayDescriptor value_attn_bias;
  BNNSMHAProjectionParameters output;
  float dropout;
  uint32_t seed;
} BNNSLayerParametersMultiheadAttention
;
typedef struct {
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor w_desc;
  BNNSReduceFunction    reduce_func;
  float                 epsilon;
} BNNSLayerParametersReduction;
typedef struct {
    BNNSNDArrayDescriptor   i_desc;
    BNNSNDArrayDescriptor   o_desc;
    size_t                  padding_size[BNNS_MAX_TENSOR_DIMENSION][2];
    BNNSPaddingMode         padding_mode;
    uint32_t                padding_value;
} BNNSLayerParametersPadding
;
typedef struct {
  BNNSEmbeddingFlags    flags;
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor dictionary;
  size_t                padding_idx;
  float                 max_norm;
  float                 norm_type;
} BNNSLayerParametersEmbedding
;
typedef struct {
  size_t axis_mask;
  BNNSQuantizerFunction function;
  BNNSNDArrayDescriptor i_desc;
  BNNSNDArrayDescriptor o_desc;
  BNNSNDArrayDescriptor scale;
  BNNSNDArrayDescriptor bias;
} BNNSLayerParametersQuantization
;
typedef struct {
  uint64_t flags;
  uint32_t sparsity_ratio[2];
  BNNSSparsityType sparsity_type;
  BNNSTargetSystem target_system;
} BNNSSparsityParameters
;
typedef struct {
  size_t width;
  size_t height;
  size_t channels;
  size_t row_stride;
  size_t image_stride;
  BNNSDataType data_type;
  float        data_scale;
  float        data_bias;
} BNNSImageStackDescriptor
;
typedef struct {
  size_t size;
  BNNSDataType data_type;
  float        data_scale;
  float        data_bias;
} BNNSVectorDescriptor
;
typedef struct {
  const void * _Nullable  data;
  BNNSDataType            data_type;
  float                   data_scale;
  float                   data_bias;
  const float * _Nullable data_table;
} BNNSLayerData
;
typedef struct  {
  size_t x_stride;
  size_t y_stride;
  size_t x_padding;
  size_t y_padding;
  size_t k_width;
  size_t k_height;
  size_t in_channels;
  size_t out_channels;
  BNNSLayerData weights;
  BNNSLayerData bias;
  BNNSActivation activation;
} BNNSConvolutionLayerParameters
;
typedef struct  {
  size_t in_size;
  size_t out_size;
  BNNSLayerData weights;
  BNNSLayerData bias;
  BNNSActivation activation;
} BNNSFullyConnectedLayerParameters
;
typedef struct  {
  size_t x_stride;
  size_t y_stride;
  size_t x_padding;
  size_t y_padding;
  size_t k_width;
  size_t k_height;
  size_t in_channels;
  size_t out_channels;
  BNNSPoolingFunction pooling_function;
  BNNSLayerData bias;
  BNNSActivation activation;
} BNNSPoolingLayerParameters
;
typedef struct {
  uint32_t flags;
  size_t n_threads;
  BNNSAlloc _Nullable alloc_memory;
  BNNSFree _Nullable free_memory;
} BNNSFilterParameters;
typedef struct {
  void *_Nullable data;
  size_t size;
} bnns_graph_t
;
typedef struct {
  void *_Nullable data;
  size_t size;
} bnns_graph_context_t
;
typedef struct {
  void *_Nullable data;
  size_t size;
} bnns_graph_compile_options_t
;
typedef struct {
  size_t rank;
  uint64_t *_Nullable shape;
} bnns_graph_shape_t
;
typedef int (*bnns_graph_realloc_fn_t)(void *_Nullable user_memory_context,
                                       size_t user_memory_context_size,
                                       void *_Nullable *_Nonnull memptr,
                                       size_t alignment,
                                       size_t size)
;
typedef void (*bnns_graph_free_all_fn_t)(void *_Nullable user_memory_context, size_t user_memory_context_size)
;
BNNS_ENUM(BNNSGraphMessageLevel, uint32_t,
  BNNSGraphMessageLevelInfo
 = 1,
  BNNSGraphMessageLevelUnsupported
 = 2,
  BNNSGraphMessageLevelWarning
 = 4,
  BNNSGraphMessageLevelError
 = 8,
);
typedef struct {
  size_t size;
  void *_Nullable data;
} bnns_user_message_data_t
;
typedef void (*bnns_graph_execute_message_fn_t)(BNNSGraphMessageLevel msg_level,
                                                char const *_Nonnull error_msg,
                                                char const *_Nullable op_info,
                                                bnns_user_message_data_t * _Nullable additional_logging_arguments)
;
typedef void (*bnns_graph_compile_message_fn_t)(BNNSGraphMessageLevel msg_level,
                                                char const *_Nonnull error_msg,
                                                char const *_Nullable source_location,
                                                bnns_user_message_data_t * _Nullable additional_logging_arguments)
;
BNNS_ENUM(BNNSGraphOptimizationPreference, uint32_t,
  BNNSGraphOptimizationPreferencePerformance  = 0,
  BNNSGraphOptimizationPreferenceIRSize       = 1,
);
BNNS_ENUM( BNNSGraphArgumentIntent, uint32_t,
  BNNSGraphArgumentIntentIn      = 1,
  BNNSGraphArgumentIntentOut     = 2,
  BNNSGraphArgumentIntentInOut   = BNNSGraphArgumentIntentIn | BNNSGraphArgumentIntentOut,
);
BNNS_ENUM(BNNSGraphArgumentType, uint32_t,
  BNNSGraphArgumentTypePointer  = 0,
  BNNSGraphArgumentTypeTensor   = 2,
);
typedef struct {
  union {
    BNNSTensor *_Nullable tensor;
    BNNSNDArrayDescriptor *_Nullable descriptor;
    void *_Nullable data_ptr;
  };
  size_t data_ptr_size;
} bnns_graph_argument_t;
bnns_graph_compile_options_t BNNSGraphCompileOptionsMakeDefault(void)
;
void BNNSGraphCompileOptionsDestroy(bnns_graph_compile_options_t options)
;
void BNNSGraphCompileOptionsSetTargetSingleThread(bnns_graph_compile_options_t options,
                                                  bool value)
;
bool BNNSGraphCompileOptionsGetTargetSingleThread(const bnns_graph_compile_options_t options)
;
void BNNSGraphCompileOptionsSetGenerateDebugInfo(bnns_graph_compile_options_t options,
                                                 bool value)
;
bool BNNSGraphCompileOptionsGetGenerateDebugInfo(const bnns_graph_compile_options_t options)
;
void BNNSGraphCompileOptionsSetOptimizationPreference(bnns_graph_compile_options_t options,
                                                      BNNSGraphOptimizationPreference preference)
;
BNNSGraphOptimizationPreference BNNSGraphCompileOptionsGetOptimizationPreference(bnns_graph_compile_options_t options)
;
void BNNSGraphCompileOptionsSetMessageLogCallback(bnns_graph_compile_options_t options,
                                                  bnns_graph_compile_message_fn_t log_callback,
                                                  bnns_user_message_data_t * _Nullable additional_logging_arguments)
;
void BNNSGraphCompileOptionsSetMessageLogMask(bnns_graph_compile_options_t options,
                                              uint32_t log_level_mask)
;
void BNNSGraphCompileOptionsSetOutputPath(bnns_graph_compile_options_t options, char const *_Nullable path)
;
char const* _Nullable BNNSGraphCompileOptionsGetOutputPath(bnns_graph_compile_options_t options)
;
void BNNSGraphCompileOptionsSetOutputFD(bnns_graph_compile_options_t options, int fd)
;
int BNNSGraphCompileOptionsGetOutputFD(bnns_graph_compile_options_t options)
;
typedef void * _Nullable BNNSFilter
;
BNNSFilter BNNSFilterCreateLayerConvolution(const BNNSLayerParametersConvolution * layer_params,
                                            const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerTransposedConvolution(const BNNSLayerParametersConvolution * layer_params,
                                                      const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerFullyConnected(const BNNSLayerParametersFullyConnected * layer_params,
                                               const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerPooling(const BNNSLayerParametersPooling * layer_params,
                                        const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerActivation(const BNNSLayerParametersActivation * layer_params,
                                           const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerLoss(const void * _Nonnull layer_params,
                                     const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerNormalization(BNNSFilterType normType,
                                              const BNNSLayerParametersNormalization * layer_params,
                                              const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerArithmetic(const BNNSLayerParametersArithmetic * layer_params,
                                           const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerPermute(const BNNSLayerParametersPermute * layer_params,
                                        const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerDropout(const BNNSLayerParametersDropout * layer_params,
                                        const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter _Nullable BNNSFilterCreateLayerPadding(const BNNSLayerParametersPadding * layer_params,
                                        const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerBroadcastMatMul(const BNNSLayerParametersBroadcastMatMul *layer_params,
                                                const BNNSFilterParameters  * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerTensorContraction(const BNNSLayerParametersTensorContraction *layer_params,
                                                  const BNNSFilterParameters  * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerGram(const BNNSLayerParametersGram *layer_params,
                                     const BNNSFilterParameters  * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerResize(const BNNSLayerParametersResize *layer_params,
                                       const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerReduction(const BNNSLayerParametersReduction * layer_params,
                                          const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateFusedLayer(const size_t number_of_fused_filters,
                                      const BNNSFilterType * filter_type,
                                      const void *_Nonnull *_Nonnull layer_params,
                                      const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateLayerEmbedding(const BNNSLayerParametersEmbedding * layer_params,
                                          const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSFilterApply(BNNSFilter filter, const void * in, void * out)
;
int BNNSFilterApplyBatch(BNNSFilter filter,
                         size_t batch_size,
                         const void * in,
                         size_t in_stride,
                         void * out,
                         size_t out_stride)
;
int BNNSPoolingFilterApplyBatch(BNNSFilter filter, size_t batch_size,
                                const void * _Nonnull in, size_t in_stride,
                                void * _Nonnull out, size_t out_stride,
                                size_t * _Nullable indices, size_t idx_stride)
;
int BNNSPoolingFilterApplyBatchEx(BNNSFilter filter, size_t batch_size,
                                  const void * _Nonnull in, size_t in_stride,
                                  void * _Nonnull out, size_t out_stride,
                                  const BNNSDataType indices_data_type, void * _Nullable indices, size_t idx_stride)
;
int BNNSFilterApplyTwoInput(BNNSFilter filter,
                            const void * inA,
                            const void * inB,
                            void * out)
;
int BNNSFilterApplyTwoInputBatch(BNNSFilter filter,
                                 size_t batch_size,
                                 const void * inA,
                                 size_t inA_stride,
                                 const void * inB,
                                 size_t inB_stride,
                                 void * out,
                                 size_t out_stride)
;
int BNNSNormalizationFilterApplyBatch(BNNSFilter filter,
                                      size_t batch_size,
                                      const void * in,
                                      size_t in_stride,
                                      void * out,
                                      size_t out_stride,
                                      bool training)
;
int BNNSFusedFilterApplyBatch(BNNSFilter filter,
                              size_t batch_size,
                              const void * in,
                              size_t in_stride,
                              void * out,
                              size_t out_stride,
                              bool training)
;
int BNNSFusedFilterApplyMultiInputBatch(BNNSFilter filter,
                                        size_t batch_size,
                                        size_t number_of_inputs,
                                        const void * _Nonnull * _Nonnull in,
                                        const size_t *_Nonnull in_stride,
                                        void * _Nonnull out,
                                        size_t out_stride,
                                        bool training)
;
int BNNSArithmeticFilterApplyBatch(BNNSFilter filter,
                                   size_t batch_size,
                                   size_t number_of_inputs,
                                   const void *_Nonnull *_Nonnull in,
                                   const size_t * in_stride,
                                   void * out,
                                   size_t out_stride)
;
int BNNSDirectApplyQuantizer(const BNNSLayerParametersQuantization * layer_params,
                             const BNNSFilterParameters * _Nullable filter_params,
                             size_t batch_size,
                             size_t input_stride,
                             size_t output_stride)
;
void BNNSFilterDestroy(BNNSFilter filter)
;
int BNNSOptimizerStep(BNNSOptimizerFunction function, const void *OptimizerAlgFields,
                      size_t number_of_parameters,
                      BNNSNDArrayDescriptor *_Nonnull *_Nonnull parameters,
                      const BNNSNDArrayDescriptor *_Nonnull *_Nonnull gradients,
                      BNNSNDArrayDescriptor * _Nullable * _Nullable accumulators,
                      const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSClipByValue(BNNSNDArrayDescriptor * _Nonnull dest,
                    const BNNSNDArrayDescriptor * _Nonnull src,
                    float min_val, float max_val)
;
int BNNSClipByNorm(BNNSNDArrayDescriptor * _Nonnull dest,
                   const BNNSNDArrayDescriptor * _Nonnull src,
                   float max_norm,
                   uint32_t axis_flags)
;
int BNNSClipByGlobalNorm(BNNSNDArrayDescriptor * _Nonnull * _Nonnull dest,
                         const BNNSNDArrayDescriptor * _Nonnull * _Nonnull src,
                         size_t count,
                         float max_norm,
                         float use_norm)
;
int BNNSComputeNorm(BNNSNDArrayDescriptor * _Nonnull dest,
                    const BNNSNDArrayDescriptor * _Nonnull src,
                    BNNSNormType norm_type,
                    uint32_t axis_flags)
;
int BNNSComputeNormBackward(const void * _Nonnull in,
                            BNNSNDArrayDescriptor * _Nonnull in_delta,
                            const void * _Nonnull out,
                            const BNNSNDArrayDescriptor * _Nonnull out_delta,
                            BNNSNormType norm_type,
                            uint32_t axis_flags)
;
int BNNSFilterApplyBackwardBatch(BNNSFilter filter,
                                 size_t batch_size,
                                 const void * _Nullable in,
                                 size_t in_stride,
                                 BNNSNDArrayDescriptor * _Nullable in_delta,
                                 size_t in_delta_stride,
                                 const void * _Nullable out,
                                 size_t out_stride,
                                 const BNNSNDArrayDescriptor * out_delta,
                                 size_t out_delta_stride,
                                 BNNSNDArrayDescriptor * _Nullable weights_delta,
                                 BNNSNDArrayDescriptor * _Nullable bias_delta)
;
int BNNSPoolingFilterApplyBackwardBatch(BNNSFilter filter,
                                        size_t batch_size,
                                        const void * _Nullable in,
                                        size_t in_stride,
                                        BNNSNDArrayDescriptor * _Nullable in_delta,
                                        size_t in_delta_stride,
                                        const void * _Nullable out,
                                        size_t out_stride,
                                        BNNSNDArrayDescriptor * _Nonnull out_delta,
                                        size_t out_delta_stride,
                                        BNNSNDArrayDescriptor * _Nullable bias_delta,
                                        const size_t * _Nullable indices,
                                        size_t idx_stride)
;
int BNNSPoolingFilterApplyBackwardBatchEx(BNNSFilter filter,
                                          size_t batch_size,
                                          const void * _Nullable in,
                                          size_t in_stride,
                                          BNNSNDArrayDescriptor * _Nullable in_delta,
                                          size_t in_delta_stride,
                                          const void * _Nullable out,
                                          size_t out_stride,
                                          BNNSNDArrayDescriptor * _Nonnull out_delta,
                                          size_t out_delta_stride,
                                          BNNSNDArrayDescriptor * _Nullable bias_delta,
                                          const BNNSDataType indices_data_type,
                                          const void * _Nullable indices,
                                          size_t idx_stride)
;
int BNNSFilterApplyBackwardTwoInputBatch(BNNSFilter filter,
                                         size_t batch_size,
                                         const void * _Nullable inA,
                                         size_t inA_stride,
                                         BNNSNDArrayDescriptor * _Nullable inA_delta,
                                         size_t inA_delta_stride,
                                         const void * _Nullable inB,
                                         size_t inB_stride,
                                         BNNSNDArrayDescriptor * _Nullable inB_delta,
                                         size_t inB_delta_stride,
                                         const void * _Nullable out,
                                         size_t out_stride,
                                         const BNNSNDArrayDescriptor * out_delta,
                                         size_t out_delta_stride,
                                         BNNSNDArrayDescriptor * _Nullable weights_delta,
                                         BNNSNDArrayDescriptor * _Nullable bias_delta)
;
int BNNSNormalizationFilterApplyBackwardBatch(BNNSFilter filter,
                                              size_t batch_size,
                                              BNNSNDArrayDescriptor * _Nullable in_delta,
                                              size_t in_delta_stride,
                                              const void * _Nullable out,
                                              size_t out_stride,
                                              BNNSNDArrayDescriptor * out_delta,
                                              size_t out_delta_stride,
                                              BNNSNDArrayDescriptor * _Nullable beta_delta,
                                              BNNSNDArrayDescriptor * _Nullable gamma_delta)
;
int BNNSFusedFilterApplyBackwardBatch(BNNSFilter filter,
                                      size_t batch_size,
                                      const void * _Nullable in,
                                      size_t in_stride,
                                      BNNSNDArrayDescriptor * _Nullable in_delta,
                                      size_t in_delta_stride,
                                      const void * _Nullable out,
                                      size_t out_stride,
                                      BNNSNDArrayDescriptor * out_delta,
                                      size_t out_delta_stride,
                                      BNNSNDArrayDescriptor * _Nullable * _Nullable delta_parameters)
;
int BNNSFusedFilterApplyBackwardMultiInputBatch(BNNSFilter filter,
                                                size_t batch_size,
                                                size_t number_of_inputs,
                                                const void * _Nullable * _Nullable in,
                                                const size_t * _Nullable in_stride,
                                                BNNSNDArrayDescriptor * _Nonnull * _Nonnull in_delta,
                                                const size_t * _Nonnull in_delta_stride,
                                                const void * _Nullable out,
                                                const size_t out_stride,
                                                BNNSNDArrayDescriptor * _Nonnull out_delta,
                                                size_t out_delta_stride,
                                                BNNSNDArrayDescriptor * _Nullable * _Nullable delta_parameters)
;
int BNNSArithmeticFilterApplyBackwardBatch(BNNSFilter filter,
                                           size_t batch_size,
                                           size_t number_of_inputs,
                                           const void * _Nullable * _Nullable in,
                                           const size_t * _Nullable in_stride,
                                           BNNSNDArrayDescriptor *_Nonnull *_Nonnull in_delta,
                                           const size_t * in_delta_stride,
                                           const void * _Nullable out,
                                           const size_t out_stride,
                                           BNNSNDArrayDescriptor * out_delta,
                                           const size_t out_delta_stride)
;
int BNNSPermuteFilterApplyBackwardBatch(BNNSFilter filter,
                                        size_t batch_size,
                                        BNNSNDArrayDescriptor * in_delta,
                                        size_t in_delta_stride,
                                        const BNNSNDArrayDescriptor * out_delta,
                                        size_t out_delta_stride)
;
int BNNSLossFilterApplyBatch(BNNSFilter filter,
                             size_t batch_size,
                             const void * in,
                             size_t in_stride,
                             const void * labels,
                             size_t labels_stride,
                             const void * _Nullable weights,
                             size_t weights_size,
                             void * out,
                             BNNSNDArrayDescriptor * _Nullable in_delta,
                             size_t in_delta_stride)
;
int BNNSLossFilterApplyBackwardBatch(BNNSFilter filter,
                                     size_t batch_size,
                                     const void * in,
                                     size_t in_stride,
                                     BNNSNDArrayDescriptor * in_delta,
                                     size_t in_delta_stride,
                                     const void * labels,
                                     size_t labels_stride,
                                     const void * _Nullable weights,
                                     size_t weights_size,
                                     const BNNSNDArrayDescriptor * out_delta,
                                     size_t out_delta_stride)
;
int BNNSDirectApplyActivationBatch(const BNNSLayerParametersActivation * layer_params,
                                   const BNNSFilterParameters * _Nullable filter_params,
                                   size_t batch_size,
                                   size_t in_stride,
                                   size_t out_stride)
;
int BNNSCopy(BNNSNDArrayDescriptor * dest,
             BNNSNDArrayDescriptor const * src,
             const BNNSFilterParameters * _Nullable filter_params)
;
ssize_t BNNSMatMulWorkspaceSize(const bool transA,
                                const bool transB,
                                const float alpha,
                                const BNNSNDArrayDescriptor * inputA,
                                const BNNSNDArrayDescriptor * inputB,
                                const BNNSNDArrayDescriptor * output,
                                const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSMatMul(const bool transA,
               const bool transB,
               const float alpha,
               const BNNSNDArrayDescriptor * inputA,
               const BNNSNDArrayDescriptor * inputB,
               const BNNSNDArrayDescriptor * output,
               void * _Nullable workspace,
               const BNNSFilterParameters * _Nullable filter_params)
;
void BNNSDirectApplyBroadcastMatMul(const bool transA,
                                    const bool transB,
                                    const float alpha,
                                    const BNNSNDArrayDescriptor * inputA,
                                    const BNNSNDArrayDescriptor * inputB,
                                    const BNNSNDArrayDescriptor * output,
                                    const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSTranspose(BNNSNDArrayDescriptor *dest,
                  const BNNSNDArrayDescriptor *src,
                  size_t axis0, size_t axis1,
                  const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSDirectApplyReduction(const BNNSLayerParametersReduction * layer_params,
                             const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSCompareTensor(const BNNSNDArrayDescriptor * in0, const BNNSNDArrayDescriptor * in1, BNNSRelationalOperator op, BNNSNDArrayDescriptor * out)
;
int BNNSTile(const BNNSNDArrayDescriptor *_Nonnull input,
             BNNSNDArrayDescriptor *_Nonnull output,
             const BNNSFilterParameters *_Nullable filter_params)
;
int BNNSDirectApplyTopK(size_t K, size_t axis, size_t batch_size,
                        const BNNSNDArrayDescriptor *input, size_t input_batch_stride,
                        BNNSNDArrayDescriptor *best_values, size_t best_values_batch_stride,
                        BNNSNDArrayDescriptor *_Nullable best_indices, size_t best_indices_batch_stride,
                        const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSDirectApplyInTopK(size_t K, size_t axis, size_t batch_size,
                          const BNNSNDArrayDescriptor *input, size_t input_batch_stride,
                          const BNNSNDArrayDescriptor *test_indices, size_t test_indices_batch_stride,
                          BNNSNDArrayDescriptor *output, size_t output_batch_stride,
                          const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSGather(size_t axis,
               const BNNSNDArrayDescriptor *input,
               const BNNSNDArrayDescriptor *indices,
               BNNSNDArrayDescriptor *output,
               const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSScatter(size_t axis,
                BNNSReduceFunction op,
                const BNNSNDArrayDescriptor *input,
                const BNNSNDArrayDescriptor *indices,
                BNNSNDArrayDescriptor *output,
                const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSGatherND(const BNNSNDArrayDescriptor *input,
                 const BNNSNDArrayDescriptor *indices,
                 BNNSNDArrayDescriptor *output,
                 const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSScatterND(BNNSReduceFunction op,
                  const BNNSNDArrayDescriptor *input,
                  const BNNSNDArrayDescriptor *indices,
                  BNNSNDArrayDescriptor *output,
                  const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSShuffle(const BNNSShuffleType type,
                const BNNSNDArrayDescriptor *input,
                BNNSNDArrayDescriptor *output,
                const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSBandPart(const int num_lower,
                 const int num_upper,
                 const BNNSNDArrayDescriptor *input,
                 BNNSNDArrayDescriptor *output,
                 const BNNSFilterParameters * _Nullable filter_params)
;
int BNNSTileBackward(BNNSNDArrayDescriptor *_Nonnull in_delta,
                     const BNNSNDArrayDescriptor *_Nonnull out_delta,
                     const BNNSFilterParameters *_Nullable filter_params)
;
BNNSNDArrayDescriptor BNNSGetPointer(BNNSFilter filter, BNNSPointerSpecifier target)
;
size_t BNNSNDArrayGetDataSize(const BNNSNDArrayDescriptor *_Nonnull array)
;
size_t BNNSTensorGetAllocationSize(const BNNSTensor *_Nonnull tensor)
;
size_t BNNSDataLayoutGetRank(BNNSDataLayout layout)
;
typedef void * _Nullable BNNSRandomGenerator;
BNNSRandomGenerator BNNSCreateRandomGenerator(BNNSRandomGeneratorMethod method, const BNNSFilterParameters * _Nullable filter_params)
;
BNNSRandomGenerator BNNSCreateRandomGeneratorWithSeed(BNNSRandomGeneratorMethod method, uint64_t seed, const BNNSFilterParameters * _Nullable filter_params)
;
void BNNSDestroyRandomGenerator(BNNSRandomGenerator generator)
;
size_t BNNSRandomGeneratorStateSize(BNNSRandomGenerator generator)
;
int BNNSRandomGeneratorGetState(BNNSRandomGenerator generator, size_t state_size, void* state)
;
int BNNSRandomGeneratorSetState(BNNSRandomGenerator generator, size_t state_size, void* state)
;
int BNNSRandomFillUniformFloat(BNNSRandomGenerator generator, BNNSNDArrayDescriptor *desc, float a, float b)
;
int BNNSRandomFillUniformInt(BNNSRandomGenerator generator, BNNSNDArrayDescriptor *desc, int64_t a, int64_t b)
;
int BNNSRandomFillNormalFloat(BNNSRandomGenerator generator, BNNSNDArrayDescriptor *desc, float mean, float stddev)
;
int BNNSRandomFillCategoricalFloat(BNNSRandomGenerator generator,
                                   const BNNSNDArrayDescriptor *desc,
                                   const BNNSNDArrayDescriptor *probabilities,
                                   bool log_probabilities)
;
typedef void * _Nullable BNNSNearestNeighbors;
BNNSNearestNeighbors BNNSCreateNearestNeighbors(const unsigned int max_n_samples,
                                                const unsigned int n_features,
                                                const unsigned int n_neighbors,
                                                const BNNSDataType data_type,
                                                const BNNSFilterParameters * _Nullable filter_params)
;
void BNNSDestroyNearestNeighbors(BNNSNearestNeighbors knn)
;
int BNNSNearestNeighborsLoad(BNNSNearestNeighbors knn,
                             const unsigned int n_new_samples,
                             const void* data_ptr)
;
int BNNSNearestNeighborsGetInfo(const BNNSNearestNeighbors knn,
                                const int sample_number,
                                int * _Nullable indices,
                                void * _Nullable distances)
;
BNNSFilter BNNSFilterCreateConvolutionLayer(const BNNSImageStackDescriptor * in_desc,
                                            const BNNSImageStackDescriptor * out_desc,
                                            const BNNSConvolutionLayerParameters * layer_params,
                                            const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateFullyConnectedLayer(const BNNSVectorDescriptor * in_desc,
                                               const BNNSVectorDescriptor * out_desc,
                                               const BNNSFullyConnectedLayerParameters * layer_params,
                                               const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreatePoolingLayer(const BNNSImageStackDescriptor * in_desc,
                                        const BNNSImageStackDescriptor * out_desc,
                                        const BNNSPoolingLayerParameters * layer_params,
                                        const BNNSFilterParameters * _Nullable filter_params)
;
BNNSFilter BNNSFilterCreateVectorActivationLayer(const BNNSVectorDescriptor * in_desc,
                                                 const BNNSVectorDescriptor * out_desc,
                                                 const BNNSActivation * activation,
                                                 const BNNSFilterParameters * _Nullable filter_params)
;

#undef BNNS_ENUM
#pragma clang assume_nonnull end

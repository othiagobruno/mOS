/*
 * mOS — tipos do Spatial (Structures.h, StructuresFloat.h, SpatialEnumerations.h e os SPEulerAngles do SDK) para o
 * overlay Swift (userland/sdk/swift-objc/Spatial). Os layouts, os nomes C e os swift_name são os do MacOSX.sdk: o
 * Swift mangla os tipos pelo nome C (So9SPPoint3Da...) e os apps passam esses valores por valor ao overlay.
 *
 * As funções C do SDK (SPPoint3DMake, SPRect3DUnion...) são static inline nos headers da Apple: os apps já as têm
 * compiladas dentro deles. Aqui não há nenhuma; a matemática está nos arquivos *Onda7*.swift.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <simd/simd.h>

#define MOS_SP_SWIFT_NAME(_name) __attribute__((swift_name(#_name)))
#define MOS_SP_REFINED __attribute__((swift_private))

/* ---- enumerações (SpatialEnumerations.h) */

typedef enum : uint32_t {
    SPEulerPitchYawRoll MOS_SP_REFINED = 0x0001,
    SPEulerXYZ MOS_SP_REFINED = 0x0001,
    SPEulerZXY MOS_SP_REFINED = 0x0002,
} SPEulerAngleOrder
MOS_SP_REFINED;

typedef enum : uint32_t {
    SPAxisX MOS_SP_REFINED = 0x0001,
    SPAxisY MOS_SP_REFINED = 0x0002,
    SPAxisZ MOS_SP_REFINED = 0x0004
}
SPAxis
MOS_SP_SWIFT_NAME(Axis3D);

/* ---- precisão dupla (Structures.h) */

typedef struct {
    double radians;
} SPAngle
MOS_SP_SWIFT_NAME(Angle2D);

typedef
union {
    struct {
        MOS_SP_REFINED
        double x;
        MOS_SP_REFINED
        double y;
        MOS_SP_REFINED
        double z;
    };
    simd_double3 vector;
} SPRotationAxis3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(RotationAxis3D);

typedef
union {
    struct {
        simd_double4 vector;
    };
    simd_quatd quaternion;
} SPRotation3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Rotation3D);

typedef
union {
    struct {
        double x;
        double y;
        double z;
#if !defined __swift__
        double _padding;
#endif
    };
    simd_double3 vector;
} SPPoint3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Point3D);

typedef
union {
    struct {
        double x;
        double y;
        double z;
#if !defined __swift__
        double _padding;
#endif
    };
    simd_double3 vector;
} SPVector3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Vector3D);

typedef
union {
    struct {
        double width;
        double height;
        double depth;
#if !defined __swift__
        double _padding;
#endif
    };
    simd_double3 vector;
} SPSize3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Size3D);

typedef struct {
    SPPoint3D origin;
    SPSize3D size;
} SPRect3D
MOS_SP_SWIFT_NAME(Rect3D);

typedef struct {
    SPPoint3D origin;
    SPVector3D direction;
} SPRay3D
MOS_SP_SWIFT_NAME(Ray3D);

typedef struct {
    SPPoint3D position;
    SPRotation3D rotation;
} SPPose3D
MOS_SP_SWIFT_NAME(Pose3D);

typedef struct {
    SPPoint3D position;
    SPRotation3D rotation;
    double scale;
} SPScaledPose3D
MOS_SP_SWIFT_NAME(ScaledPose3D);

typedef struct {
    simd_double4x3 matrix;
} SPAffineTransform3D
MOS_SP_SWIFT_NAME(AffineTransform3D);

typedef struct {
    simd_double4x4 matrix;
} SPProjectiveTransform3D
MOS_SP_SWIFT_NAME(ProjectiveTransform3D);

typedef
union {
    struct {
        double radius;
        SPAngle inclination;
        SPAngle azimuth;
        double _padding;
    };
    simd_double3 vector;
} SPSphericalCoordinates3D
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(SphericalCoordinates3D);

typedef struct {
    simd_double3 angles;
    SPEulerAngleOrder order;
} SPEulerAngles
MOS_SP_SWIFT_NAME(EulerAngles);

/* ---- precisão simples (StructuresFloat.h) */

typedef struct {
    float radians;
} SPAngleFloat
MOS_SP_SWIFT_NAME(Angle2DFloat);

typedef
union {
    struct {
        MOS_SP_REFINED
        float x;
        MOS_SP_REFINED
        float y;
        MOS_SP_REFINED
        float z;
    };
    simd_float3 vector;
} SPRotationAxis3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(RotationAxis3DFloat);

typedef
union {
    struct {
        simd_float4 vector;
    };
    simd_quatf quaternion;
} SPRotation3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Rotation3DFloat);

typedef
union {
    struct {
        float x;
        float y;
        float z;
        float _padding
        MOS_SP_REFINED;
    };
    simd_float3 vector;
} SPPoint3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Point3DFloat);

typedef
union {
    struct {
        float x;
        float y;
        float z;
        float _padding
        MOS_SP_REFINED;
    };
    simd_float3 vector;
} SPVector3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Vector3DFloat);

typedef
union {
    struct {
        float width;
        float height;
        float depth;
        float _padding
        MOS_SP_REFINED;
    };
    simd_float3 vector;
} SPSize3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(Size3DFloat);

typedef struct {
    SPPoint3DFloat origin;
    SPSize3DFloat size;
} SPRect3DFloat
MOS_SP_SWIFT_NAME(Rect3DFloat);

typedef struct {
    SPPoint3DFloat origin;
    SPVector3DFloat direction;
} SPRay3DFloat
MOS_SP_SWIFT_NAME(Ray3DFloat);

typedef struct {
    SPPoint3DFloat position;
    SPRotation3DFloat rotation;
} SPPose3DFloat
MOS_SP_SWIFT_NAME(Pose3DFloat);

typedef struct {
    SPPoint3DFloat position;
    SPRotation3DFloat rotation;
    float scale;
} SPScaledPose3DFloat
MOS_SP_SWIFT_NAME(ScaledPose3DFloat);

typedef struct {
    simd_float4x3 matrix;
} SPAffineTransform3DFloat
MOS_SP_SWIFT_NAME(AffineTransform3DFloat);

typedef struct {
    simd_float4x4 matrix;
} SPProjectiveTransform3DFloat
MOS_SP_SWIFT_NAME(ProjectiveTransform3DFloat);

typedef
union {
    struct {
        float radius;
        SPAngleFloat inclination;
        SPAngleFloat azimuth;
        float _padding;
    };
    simd_float3 vector;
} SPSphericalCoordinates3DFloat
__attribute__((__aligned__(16)))
MOS_SP_SWIFT_NAME(SphericalCoordinates3DFloat);

typedef struct {
    simd_float3 angles;
    SPEulerAngleOrder order;
} SPEulerAnglesFloat
MOS_SP_SWIFT_NAME(EulerAnglesFloat);

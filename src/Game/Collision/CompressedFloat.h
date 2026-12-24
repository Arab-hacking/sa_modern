#pragma once

#include "../Core/dma.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"

typedef int16 CompressedFloat;
typedef int8 CompressedFloat8;

// the compressed floats' units: a normal's 1/4096 and a CompressedFloat8 translation's 1/8. Real names unknown: Android
// has them as literals
#define COMPRESSED_NORMAL_SCALE 4096.0f  // real name unknown
#define COMPRESSED_TRANSLATION8_SCALE 8.0f  // real name unknown

struct CompressedVector
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
};

struct CompressedQuat
{
    CompressedFloat x;
    CompressedFloat y;
    CompressedFloat z;
    CompressedFloat w;
};

// PC's collision-vector block comes ahead of the normal floats, unlike Android's header: cl lays out an object's inline
// copies and their constants in the order they're defined, and ColTriangle.obj has CompressTranslationFloat (411580)
// and DecompressTranslationVector (411590) ahead of CompressNormalFloat and DecompressNormalFloat (4115e0, 4115f0),
// and their constants in that order too: 128.0f, 4096.0f, 1/4096.0f (858bf4-858bfc)

// Collision vectors, and a triangle plane's offset, are floats, as Android's are. PC had 16 bits for each, 1/128 to a
// unit, so nothing further than 256 m from its model's origin could be hit. .cls files can have models that go further,
// and the offset of a slope or a wall passes 256 m sooner than its vertices do. A col file still has the 16 bits
// (FileCollisionVector), and CFileLoader makes floats of them
typedef CVector CollisionVector;
typedef float CollisionFloat;

#define COL_FILE_VECTOR_SCALE 128.0f  // real name unknown: a col file's vertices' units, 1/128

// a vertex in a col file, 6 bytes. Real name unknown
typedef CompressedVector FileCollisionVector;

// inline copies, as Android has them
inline void CompressTranslationVector(CollisionVector &cv, const CVector &v)
{
    cv = v;
}

inline void DecompressTranslationVector(CVector &v, const CollisionVector &cv)
{
    v = cv;
}

inline void DecompressFileCollisionVector(CollisionVector &v, const FileCollisionVector &cv)
{
    v.x = cv.x / COL_FILE_VECTOR_SCALE;
    v.y = cv.y / COL_FILE_VECTOR_SCALE;
    v.z = cv.z / COL_FILE_VECTOR_SCALE;
}

inline CompressedFloat CompressNormalFloat(const float f)
{
    // the ports (#4427, ubG): PC's __ftol2 keeps the low bits of its 64-bit integer, so a value past the 16 (or 8)
    // bits wraps (dma.h's ClFtol). Clang 21-23 vectorise these conversions with saturating packs (cvttps2dq,
    // packssdw) on i386 and x86-64: an animation quaternion's component of -14.9 (-61030 at 1/4096, seen by UBSan in
    // CompressQuaternion) was -32768 where PC's is 4506
    return (CompressedFloat)ClFtol(f * COMPRESSED_NORMAL_SCALE);
}

// The parentheses (this header's style) give CCollision::SphereCastVersusVsPoly and CGlass::CarWindscreenShatters
// the original's scheduling through CColTrianglePlane::GetNormal (#2213, #2214)
inline float DecompressNormalFloat(const CompressedFloat i)
{
    return (i / COMPRESSED_NORMAL_SCALE);
}

// The quaternion pair is defined here, after the normal floats it's made of, as libGTASA's DWARF has it
// (CompressedFloat.h:104, :112; Quaternion.h, for QuaternionData, is among its includes). AnimBlendNode.obj then has
// their copies ahead of DecompressAnimTranslationFloat/Vector, as the original's (4cfa30-4cfb10)
inline void CompressQuaternion(CompressedQuat &cq, const QuaternionData &q)
{
    cq.x = CompressNormalFloat(q.v[0]);
    cq.y = CompressNormalFloat(q.v[1]);
    cq.z = CompressNormalFloat(q.v[2]);
    cq.w = CompressNormalFloat(q.v[3]);
}

inline void DecompressQuaternion(QuaternionData &q, const CompressedQuat &cq)
{
    q.v[0] = DecompressNormalFloat(cq.x);
    q.v[1] = DecompressNormalFloat(cq.y);
    q.v[2] = DecompressNormalFloat(cq.z);
    q.v[3] = DecompressNormalFloat(cq.w);
}

inline CompressedFloat8 CompressTranslationFloat8(const float f)
{
    // the ports (#4427, ubG): PC's low bits, as CompressNormalFloat
    return (CompressedFloat8)ClFtol(f * COMPRESSED_TRANSLATION8_SCALE);
}

// The parentheses bring the CustomCarEnvMapPipeline draft CalculateEnvMapTransScale closer (#1706): re-tested 2026-11-13, it's 33
// instructions off with them and 41 without, and no matched function needs either form
inline float DecompressTranslationFloat8(const CompressedFloat8 i)
{
    return (i / COMPRESSED_TRANSLATION8_SCALE);
}

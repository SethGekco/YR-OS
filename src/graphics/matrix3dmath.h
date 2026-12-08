#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"

// Matrix3D's own operations from the executable. They are members in YRpp;
// graphics/matrix3d.h is shared, so they are free functions here. Every
// product and sum runs on the x87 stack in the original (53-bit, round
// toward zero) and is stored as a float once per element; the FPU::Chop_*
// helpers stand in for each operation, in the original's order of the
// terms, which differs between rows and functions.

// Sets `matrix` to the identity transform.
void Matrix3D_MakeIdentity(Matrix3D * matrix);

// matrix = other (the copy constructor: twelve dword copies).
void Matrix3D_Assign(Matrix3D * matrix, Matrix3D const * other);

// (?) matrix = other, answering `matrix`: a second twelve-dword copy of
// the executable (MotLib::ReadFile copies each transform it reads with
// it); named by behavior.
Matrix3D * Matrix3D_OperatorAssign(Matrix3D * matrix, Matrix3D const * other);
// (?) The same copy as a __fastcall (0x5AFC00: `matrix` in ECX, `other` in
// EDX, twelve dwords by rep movs), answering `matrix`. No caller in the
// executable. Named by behavior.
Matrix3D * Matrix3D_Copy(Matrix3D * matrix, Matrix3D const * other);

// Moves the origin by (x, y, z) in the matrix's own axes: adds the rotated
// offset to the translation column.
void Matrix3D_Translate(Matrix3D * matrix, float x, float y, float z);

// The same for a vector, applied one axis at a time (each partial sum is
// stored as a float before the next axis is added; the last row's sum also
// stays on the x87 from one axis to the next).
void Matrix3D_TranslateVector(Matrix3D * matrix, Vector3D<float> const * offset);
void Matrix3D_TranslateX(Matrix3D * matrix, float x);
void Matrix3D_TranslateY(Matrix3D * matrix, float y);
void Matrix3D_TranslateZ(Matrix3D * matrix, float z);

// Scales the rotation part (not the translation).
void Matrix3D_Scale(Matrix3D * matrix, float factor);
void Matrix3D_ScaleX(Matrix3D * matrix, float factor);
void Matrix3D_ScaleY(Matrix3D * matrix, float factor);
void Matrix3D_ScaleZ(Matrix3D * matrix, float factor);

// Post-multiplies by a rotation about the matrix's own X or Y axis, given
// as sine and cosine.
void Matrix3D_RotateX(Matrix3D * matrix, float sine, float cosine);
void Matrix3D_RotateY(Matrix3D * matrix, float sine, float cosine);

// result = rotation part of matrix * vector (no translation), answering
// `result`. YRpp's __RotateVector. Computed into locals first, so `result`
// may be `vector`.
Vector3D<float> * Matrix3D_RotateVector(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector);

// result = matrix * vector (rotation, then translation), answering
// `result` (mov eax, ecx at 0x5AFB94). Into locals first as well.
Vector3D<float> * Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector);

// result = a * b, the transform that applies b first and then a. Computed
// into a temporary, so `result` may be `a` or `b`.
void Matrix3D_MatrixMultiply(Matrix3D * result, Matrix3D const * a, Matrix3D const * b);

// result = the inverse of a rigid transform: the rotation transposed and
// the translation turned around by it. Through a temporary as well.
void Matrix3D_TransposeMatrix(Matrix3D * result, Matrix3D const * source);

// The twelve-value constructor: row by row.
void Matrix3D_Set(Matrix3D * matrix,
	float m00, float m01, float m02, float m03,
	float m10, float m11, float m12, float m13,
	float m20, float m21, float m22, float m23);

// The column constructor: the three axes and the position.
void Matrix3D_SetColumns(Matrix3D * matrix, Vector3D<float> const * x, Vector3D<float> const * y,
	Vector3D<float> const * z, Vector3D<float> const * position);

// Matrix3D(float, float): the identity rotated by `z` about Z, then `x`
// about X, then back by -z about Z.
void Matrix3D_MakeZXZ(Matrix3D * matrix, float z, float x);

// Matrix3D(Vector3D<float> *, float): a rotation of `angle` about `axis`
// (unit length expected), with no translation.
void Matrix3D_MakeAxisRotation(Matrix3D * matrix, Vector3D<float> const * axis, float angle);

// Scales each column of the rotation part by its own factor.
void Matrix3D_Scale(Matrix3D * matrix, float x, float y, float z);

// Shears: adds multiples of two columns to the third.
void Matrix3D_ShearYZ(Matrix3D * matrix, float y, float z);
void Matrix3D_ShearXY(Matrix3D * matrix, float x, float y);
void Matrix3D_ShearXZ(Matrix3D * matrix, float x, float z);

// Pre-multiplies by a rotation about a world axis (acts on the rows,
// translation included).
void Matrix3D_PreRotateX(Matrix3D * matrix, float angle);
void Matrix3D_PreRotateY(Matrix3D * matrix, float angle);
void Matrix3D_PreRotateZ(Matrix3D * matrix, float angle);

// Post-multiplies by a rotation about the matrix's own axis, given as an
// angle (through the game's sine and cosine tables) or as sine and cosine.
void Matrix3D_RotateX(Matrix3D * matrix, float angle);
void Matrix3D_RotateY(Matrix3D * matrix, float angle);
void Matrix3D_RotateZ(Matrix3D * matrix, float angle);
void Matrix3D_RotateZ(Matrix3D * matrix, float sine, float cosine);

// The translation, read through MatrixApply of the zero vector.
float Matrix3D_GetXVal(Matrix3D const * matrix);
float Matrix3D_GetYVal(Matrix3D const * matrix);
float Matrix3D_GetZVal(Matrix3D const * matrix);

// The angle of a transformed unit axis (translation included): Y axis in
// the Y-Z plane, Z axis in the Z-X plane, X axis in the X-Y plane, through
// the game's atan2.
double Matrix3D_GetXRotation(Matrix3D const * matrix);
double Matrix3D_GetYRotation(Matrix3D const * matrix);
double Matrix3D_GetZRotation(Matrix3D const * matrix);

// LookAt2: the transform at `from` whose Z column points at `to`, rolled by
// `roll`; the other two columns come from the yaw and pitch of that
// direction.
void Matrix3D_LookAt2(Matrix3D * matrix, Vector3D<float> const * from, Vector3D<float> const * to, float roll);

// LookAt1: the transform at `from` whose Z column points at `to`, built as
// the identity moved to `from`, turned about Y by the direction's heading
// in the X-Z plane, about X by its climb in Y, and about Z by `roll`. A
// direction of no length (or with no X-Z part) leaves the matching turn
// out.
void Matrix3D_LookAt1(Matrix3D * matrix, Vector3D<float> const * from, Vector3D<float> const * to, float roll);

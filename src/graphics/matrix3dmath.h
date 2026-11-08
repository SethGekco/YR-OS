#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"

// Matrix3D's own operations from the executable. They are members in YRpp;
// graphics/matrix3d.h is shared, so they are free functions here. Every
// product and sum runs on the x87 stack in the original and is stored once
// per element; long double stands in for that, and the original's order of
// the terms is kept where it differs between rows.

// Sets `matrix` to the identity transform.
void Matrix3D_MakeIdentity(Matrix3D * matrix);

// matrix = other (the copy constructor: twelve dword copies).
void Matrix3D_Assign(Matrix3D * matrix, Matrix3D const * other);

// Moves the origin by (x, y, z) in the matrix's own axes: adds the rotated
// offset to the translation column.
void Matrix3D_Translate(Matrix3D * matrix, float x, float y, float z);

// The same for a vector, applied one axis at a time (each partial sum is
// stored as a float before the next axis is added).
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

// result = rotation part of matrix * vector (no translation). YRpp's
// __RotateVector.
void Matrix3D_RotateVector(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector);

// result = matrix * vector (rotation, then translation). The original
// returns nothing; YRpp declares it returning `result`.
void Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector);

// result = a * b, the transform that applies b first and then a. Computed
// into a temporary, so `result` may be `a` or `b`.
void Matrix3D_MatrixMultiply(Matrix3D * result, Matrix3D const * a, Matrix3D const * b);

// result = the inverse of a rigid transform: the rotation transposed and
// the translation turned around by it. Through a temporary as well.
void Matrix3D_TransposeMatrix(Matrix3D * result, Matrix3D const * source);

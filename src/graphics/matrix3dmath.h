#pragma once

#include "core/basicstructures.h"
#include "graphics/matrix3d.h"

// Matrix3D's own operations from the executable. They are members in YRpp;
// graphics/matrix3d.h is shared, so they are free functions here.

// Sets `matrix` to the identity transform.
void Matrix3D_MakeIdentity(Matrix3D * matrix);

// result = matrix * vector (rotation, then translation). The original
// returns nothing; YRpp declares it returning `result`.
void Matrix3D_MatrixApply(Vector3D<float> * result, Matrix3D const * matrix, Vector3D<float> const * vector);

#include "bounce/bounceclass.h"

#include "graphics/matrix3d.h"
#include "runtime/fpu.h"

// gamemd 0x4399A0 BounceClass::GetCoords(CoordStruct*)
CoordStruct * BounceClass::GetCoords(CoordStruct * result) const
{
	// From the disassembly (the pseudocode shows three bare _ftol calls):
	// each float through _ftol.
	int const x = FPU::Ftol(static_cast<double>(Coords.X));
	int const y = FPU::Ftol(static_cast<double>(Coords.Y));
	int const z = FPU::Ftol(static_cast<double>(Coords.Z));
	result->X = x;
	result->Y = y;
	result->Z = z;
	return result;
}

// gamemd 0x4399E0 BounceClass::GetDrawingMatrix(Matrix3D*)
Matrix3D * BounceClass::GetDrawingMatrix(Matrix3D * result) const
{
	// Built into a stack matrix and copied out, 12 words.
	Matrix3D matrix;
	Matrix3D::FromQuaternion(&matrix, &CurrentAngle);
	*result = matrix;
	return result;
}

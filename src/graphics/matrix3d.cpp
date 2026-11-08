#include "graphics/matrix3d.h"

Matrix3D VoxelRampMatrix[21] = {};

// gamemd 0x7559B0 CopyVoxelRampMatrix(Matrix3D * out, int ramp)
// (?) named by behavior, see the header
void CopyVoxelRampMatrix(Matrix3D * out, int ramp)
{
	// Twelve dword copies from the table entry; no bound on `ramp`.
	*out = VoxelRampMatrix[ramp];
}

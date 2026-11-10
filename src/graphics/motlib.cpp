#include "graphics/motlib.h"

#include "graphics/matrix3d.h"

// gamemd 0x5BD5A0 MotLib::~MotLib()
MotLib::~MotLib()
{
	if (Matrixes != nullptr) {
		::operator delete(Matrixes);
	}
	Matrixes = nullptr;
}

// gamemd 0x5BD730 MotLib::Scale(float)
void MotLib::Scale(float scale)
{
	// Unsigned counters; the layer count is read again for every element.
	for (unsigned frame = 0; frame < FrameCount; ++frame) {
		for (unsigned layer = 0; layer < LayerCount; ++layer) {
			Matrix3D & matrix = Matrixes[LayerCount * frame + layer];
			// One x87 multiply of two floats stored as a float each: the
			// same as a float multiply.
			matrix.row[0][3] = scale * matrix.row[0][3];
			matrix.row[1][3] = scale * matrix.row[1][3];
			matrix.row[2][3] = scale * matrix.row[2][3];
		}
	}
}

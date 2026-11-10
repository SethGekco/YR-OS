#pragma once

struct Matrix3D;

// The motion data of a voxel (.hva; YRpp FileFormats/HVA.h): one transform
// per section and frame, 0x10 bytes. Converted from gamemd 0x5BD5A0 /
// 0x5BD730; the constructor and ReadFile (0x5BD570, 0x5BD5C0) read a file
// and are later conversions.
class MotLib
{
public:
	MotLib() = default; // the loading path (0x5BD570) is not converted

	// Frees the transforms.
	~MotLib();

	// Multiplies the translation column of every transform by `scale`.
	void Scale(float scale);

	bool LoadedFailed = false;     // +0x00
	unsigned LayerCount = 0;       // +0x04
	unsigned FrameCount = 0;       // +0x08
	Matrix3D * Matrixes = nullptr; // +0x0C  FrameCount rows of LayerCount transforms
};

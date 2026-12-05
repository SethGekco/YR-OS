#pragma once

class CCFileClass;
struct Matrix3D;

// The motion data of a voxel (.hva; YRpp FileFormats/HVA.h): one transform
// per section and frame, 0x30 bytes each.
class MotLib
{
public:
	// An empty block (0x5BD560: the four fields zeroed, `this` answered; no
	// caller in the executable, which always reads a file).
	MotLib();

	// Reads `file` (ReadFile); LoadedFailed when that fails.
	explicit MotLib(CCFileClass * file);

	// Frees the transforms.
	~MotLib();

	// Reads the motion file: a 0x18-byte header (the name, then the frame
	// count at +0x10 and the section count at +0x14), the section names
	// (0x10 bytes each, skipped), then FrameCount rows of LayerCount
	// transforms. The old transforms are freed first. False when the file
	// does not open (it is not closed then), when the block cannot be
	// had, or when a transform comes short (the transforms are freed);
	// the file is closed otherwise.
	bool ReadFile(CCFileClass * file);

	// Multiplies the translation column of every transform by `scale`.
	void Scale(float scale);

	// (?) The transforms freed and the pointer emptied, as the destructor
	// does (0x5BD7C0; nothing in the executable calls it). Named by
	// behavior.
	void Free_Transforms();

	bool LoadedFailed = false;     // +0x00
	unsigned LayerCount = 0;       // +0x04
	unsigned FrameCount = 0;       // +0x08
	Matrix3D * Matrixes = nullptr; // +0x0C  FrameCount rows of LayerCount transforms
};

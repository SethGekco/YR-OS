#include "graphics/motlib.h"

#include "file/ccfileclass.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"

#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x5BD560 MotLib::MotLib()
MotLib::MotLib()
{
	// LoadedFailed, LayerCount, FrameCount and Matrixes zeroed (the member
	// initializers).
}

// gamemd 0x5BD570 MotLib::MotLib(CCFileClass *)
MotLib::MotLib(CCFileClass * file)
{
	// The four fields are zeroed first (the member initializers).
	if (!ReadFile(file)) {
		LoadedFailed = true;
	}
}

// gamemd 0x5BD5C0 MotLib::ReadFile(CCFileClass *)
bool MotLib::ReadFile(CCFileClass * file)
{
	if (Matrixes != nullptr) {
		::operator delete(Matrixes);
	}
	Matrixes = nullptr;
	if (!file->Open(FileAccessMode::Read)) { // slot +0x1C
		return false;
	}
	// The header's read is not checked: a short file leaves the original's
	// stack bytes in the counts; they are zero here.
	unsigned char header[0x18] = {};
	file->ReadBytes(header, 0x18); // slot +0x24
	auto const word = [&header](int offset) {
		return static_cast<unsigned>(header[offset]) | static_cast<unsigned>(header[offset + 1]) << 8
			| static_cast<unsigned>(header[offset + 2]) << 16 | static_cast<unsigned>(header[offset + 3]) << 24;
	};
	LayerCount = word(0x14);
	FrameCount = word(0x10);
	// (The transforms are freed once more here: there are none.)
	// operator new(FrameCount * LayerCount * 0x30) in 32 bits. A product
	// that wraps would give a block too small for the loop below; it is
	// refused here as a failed allocation.
	std::uint64_t const bytes = static_cast<std::uint64_t>(FrameCount) * LayerCount * 0x30u;
	if (bytes <= 0xFFFFFFFFu) {
		Matrixes = static_cast<Matrix3D *>(::operator new(static_cast<std::size_t>(bytes), std::nothrow));
	}
	if (Matrixes == nullptr) {
		file->Close(); // slot +0x34
		return false;
	}
	// The section names are skipped.
	file->Seek(static_cast<int>(LayerCount << 4), FileSeekMode::Current); // slot +0x28
	for (unsigned frame = 0; frame < FrameCount; ++frame) {
		for (unsigned layer = 0; layer < LayerCount; ++layer) {
			Matrix3D read;
			if (file->ReadBytes(&read, 0x30) != 0x30) {
				file->Close();
				if (Matrixes != nullptr) {
					::operator delete(Matrixes);
				}
				Matrixes = nullptr;
				return false;
			}
			// Copied into a temporary (0x5AE5E0), then twelve dwords into
			// the block.
			Matrix3D copy;
			Matrix3D_OperatorAssign(&copy, &read);
			std::memcpy(&Matrixes[LayerCount * frame + layer], &copy, sizeof(Matrix3D));
		}
	}
	file->Close();
	return true;
}

// gamemd 0x5BD5A0 MotLib::~MotLib()
MotLib::~MotLib()
{
	if (Matrixes != nullptr) {
		::operator delete(Matrixes);
	}
	Matrixes = nullptr;
}

// gamemd 0x5BD7C0 MotLib::Free_Transforms() (?)
void MotLib::Free_Transforms()
{
	if (Matrixes != nullptr) { // +0x0C
		::operator delete(Matrixes); // 0x7C8B3D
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

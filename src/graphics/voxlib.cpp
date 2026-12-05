#include "graphics/voxlib.h"

#include "file/ccfileclass.h"
#include "graphics/matrix3dmath.h"
#include "graphics/motlib.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxelpalette.h"

#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x756570 VoxLib::GetDataSize() const (?)
unsigned VoxLib::GetDataSize() const
{
	return CountHeaders * 12 + CountTailers * 0xA4 + TotalSize + 0x1C; // +0x04, +0x08, +0x0C
}

// gamemd 0x7564E0 VoxLib::GetSectionMiddle(Vector3D<float> *, int, int) const (?)
Vector3D<float> * VoxLib::GetSectionMiddle(Vector3D<float> * out, int headerIndex, int offset) const
{
	VoxelSectionTailer const & tailer = TailerData[HeaderData[headerIndex].limb_number + offset]; // +0x10, +0x14
	// Each sum rounded to a float (the first on the x87 before the
	// halving, which is exact either way), then halved (0.5, 0x7E5168).
	out->X = (tailer.Bounds[4].X + tailer.Bounds[2].X) * 0.5f; // +0x70, +0x58
	out->Y = (tailer.Bounds[4].Y + tailer.Bounds[2].Y) * 0.5f;
	out->Z = (tailer.Bounds[4].Z + tailer.Bounds[2].Z) * 0.5f;
	return out;
}

// gamemd 0x7564B0 VoxLib::leaSectionTailer(int headerIndex, int offset) const
VoxelSectionTailer * VoxLib::leaSectionTailer(int headerIndex, int offset) const
{
	// Plain address arithmetic in the original: TailerData + (limb + offset) * 0xA4.
	return TailerData + (HeaderData[headerIndex].limb_number + offset);
}

// gamemd 0x7564A0 VoxLib::leaSectionHeader(int)
VoxelSectionHeader * VoxLib::leaSectionHeader(int index) const
{
	// HeaderData + index * 0xC in the original.
	return HeaderData + index;
}

// gamemd 0x755D10 VoxLib::~VoxLib()
VoxLib::~VoxLib()
{
	if (HeaderData != nullptr) {
		::operator delete(HeaderData);
	}
	HeaderData = nullptr;
	if (TailerData != nullptr) {
		::operator delete(TailerData);
	}
	TailerData = nullptr;
	if (BodyData != nullptr) {
		::operator delete(BodyData);
	}
	BodyData = nullptr;
}

// gamemd 0x5F61A0 VoxelStruct::Release() (?)
void VoxelStruct::Release()
{
	// The body's pointer is cleared whether or not there was one; the
	// motion data's as well.
	if (VXL != nullptr) {
		delete VXL; // 0x755D10, then the block
	}
	VXL = nullptr;
	if (HVA != nullptr) {
		delete HVA; // 0x5BD5A0, then the block
	}
	HVA = nullptr;
}

// gamemd 0x755D60 VoxLib::Clear() (?)
void VoxLib::Clear()
{
	// The destructor's body once more; nothing calls it (ReadFile has its
	// own copy inline).
	if (HeaderData != nullptr) {
		::operator delete(HeaderData);
	}
	HeaderData = nullptr;
	if (TailerData != nullptr) {
		::operator delete(TailerData);
	}
	TailerData = nullptr;
	if (BodyData != nullptr) {
		::operator delete(BodyData);
	}
	BodyData = nullptr;
}

// gamemd 0x755CB0 VoxLib::VoxLib() (?)
VoxLib::VoxLib()
	: Initialized(false), CountHeaders(0), CountTailers(0), TotalSize(0), HeaderData(nullptr), TailerData(nullptr),
	  BodyData(nullptr)
{
}

// gamemd 0x755CD0 VoxLib::VoxLib(CCFileClass *, bool)
VoxLib::VoxLib(CCFileClass * file, bool readPalette)
	: Initialized(false), CountHeaders(0), CountTailers(0), TotalSize(0), HeaderData(nullptr), TailerData(nullptr),
	  BodyData(nullptr)
{
	if (!ReadFile(file, readPalette)) {
		Initialized = true;
	}
}

namespace {

// A float loaded and stored by the FPU (flds / fstps): the same value, a
// signaling NaN made quiet.
float ThroughFpu(float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0) {
		bits |= 0x00400000u;
		std::memcpy(&value, &bits, sizeof bits);
	}
	return value;
}

std::uint32_t Word(unsigned char const * bytes, int offset)
{
	return static_cast<std::uint32_t>(bytes[offset]) | static_cast<std::uint32_t>(bytes[offset + 1]) << 8
		| static_cast<std::uint32_t>(bytes[offset + 2]) << 16 | static_cast<std::uint32_t>(bytes[offset + 3]) << 24;
}

float FloatAt(unsigned char const * bytes, int offset)
{
	float value;
	std::memcpy(&value, bytes + offset, sizeof value);
	return value;
}

// operator new(count * size) in 32 bits; a product that wraps would give a
// block too small for the reads into it, refused here as a failed
// allocation.
void * Allocate(std::uint64_t count, std::uint64_t size)
{
	std::uint64_t const bytes = count * size;
	if (bytes > 0xFFFFFFFFu) {
		return nullptr;
	}
	return ::operator new(static_cast<std::size_t>(bytes), std::nothrow);
}

} // namespace

// gamemd 0x755DB0 VoxLib::ReadFile(CCFileClass *, bool)
bool VoxLib::ReadFile(CCFileClass * file, bool readPalette)
{
	Clear();
	if (!file->Open(FileAccessMode::Read)) { // slot +0x1C
		return false;
	}
	// Not checked: a short file leaves the original's stack bytes in the
	// counts; they are zero here. +0x10 the palette count.
	unsigned char header[0x20] = {};
	file->ReadBytes(header, 0x20); // slot +0x24
	unsigned const paletteCount = Word(header, 0x10);
	CountHeaders = Word(header, 0x14);
	CountTailers = Word(header, 0x18);
	TotalSize = Word(header, 0x1C);
	HeaderData = static_cast<VoxelSectionHeader *>(Allocate(CountHeaders, sizeof(VoxelSectionHeader)));
	// The tailers' bounds are constructed one by one (0x4068F0 with
	// 0x754900); nothing is set.
	TailerData = static_cast<VoxelSectionTailer *>(Allocate(CountTailers, sizeof(VoxelSectionTailer)));
	if (TailerData != nullptr) {
		for (unsigned i = 0; i < CountTailers; ++i) {
			new (TailerData + i) VoxelSectionTailer;
		}
	}
	BodyData = static_cast<unsigned char *>(Allocate(TotalSize, 1));
	if (HeaderData == nullptr || TailerData == nullptr || BodyData == nullptr) {
		Clear();
		file->Close(); // slot +0x34
		return false;
	}

	if (readPalette) {
		VoxelPalette palette(&VoxelDraw::Palette[0][0], &VoxelDraw::Remap[0][0]);
		unsigned char first = 0;
		unsigned char last = 0;
		if (file->ReadBytes(&first, 1) != 1 || file->ReadBytes(&last, 1) != 1) {
			file->Close();
			Clear();
			return false;
		}
		palette.First = first;
		palette.Last = last;
		// A byte at a time, none checked.
		for (int color = 0; color < 256; ++color) {
			for (int component = 0; component < 3; ++component) {
				file->ReadBytes(&VoxelDraw::Palette[color][component], 1);
			}
		}
		// The other palettes are skipped 768 bytes each, without their
		// two range bytes (the branch below skips 770).
		if (paletteCount > 1) {
			file->Seek(static_cast<int>(paletteCount * 0x300u - 0x300u), FileSeekMode::Current); // slot +0x28
		}
		palette.BuildRemap(nullptr, 0);
	} else {
		file->Seek(static_cast<int>(paletteCount * 0x302u), FileSeekMode::Current);
	}

	for (unsigned i = 0; i < CountHeaders; ++i) {
		unsigned char record[0x1C];
		if (file->ReadBytes(record, 0x1C) != 0x1C) {
			Clear();
			file->Close();
			return false;
		}
		// +0x00 the section's name, skipped.
		HeaderData[i].limb_number = static_cast<int>(Word(record, 0x10));
		HeaderData[i].unk1 = static_cast<int>(Word(record, 0x14));
		HeaderData[i].unk2 = static_cast<char>(record[0x18]);
	}

	if (static_cast<unsigned>(file->ReadBytes(BodyData, static_cast<int>(TotalSize))) != TotalSize) {
		Clear();
		file->Close();
		return false;
	}

	for (unsigned i = 0; i < CountTailers; ++i) {
		unsigned char record[0x5C];
		if (file->ReadBytes(record, 0x5C) != 0x5C) {
			Clear();
			file->Close();
			return false;
		}
		VoxelSectionTailer & tailer = TailerData[i];
		tailer.size_X = static_cast<char>(record[0x58]);
		tailer.size_Y = static_cast<char>(record[0x59]);
		tailer.size_Z = static_cast<char>(record[0x5A]);
		tailer.NormalsMode = static_cast<char>(record[0x5B]);
		tailer.HVAMultiplier = ThroughFpu(FloatAt(record, 0x0C));
		// Copied into a temporary (0x5AE5E0), then twelve dwords.
		Matrix3D read;
		std::memcpy(&read, record + 0x10, sizeof read);
		Matrix3D copy;
		Matrix3D_OperatorAssign(&copy, &read);
		std::memcpy(&tailer.TransformationMatrix, &copy, sizeof copy);
		// The eight corners of the box from the minimum (+0x40) to the
		// maximum (+0x4C): the far side (z0) first.
		float const x0 = ThroughFpu(FloatAt(record, 0x40));
		float const y0 = ThroughFpu(FloatAt(record, 0x44));
		float const z0 = ThroughFpu(FloatAt(record, 0x48));
		float const x1 = ThroughFpu(FloatAt(record, 0x4C));
		float const y1 = ThroughFpu(FloatAt(record, 0x50));
		float const z1 = ThroughFpu(FloatAt(record, 0x54));
		tailer.Bounds[0] = Vector3D<float>{x1, y1, z0};
		tailer.Bounds[1] = Vector3D<float>{x1, y0, z0};
		tailer.Bounds[2] = Vector3D<float>{x0, y0, z0};
		tailer.Bounds[3] = Vector3D<float>{x0, y1, z0};
		tailer.Bounds[4] = Vector3D<float>{x1, y1, z1};
		tailer.Bounds[5] = Vector3D<float>{x1, y0, z1};
		tailer.Bounds[6] = Vector3D<float>{x0, y0, z1};
		tailer.Bounds[7] = Vector3D<float>{x0, y1, z1};
		// The original adds BodyData to the three, making them pointers.
		tailer.span_start_off = static_cast<int>(Word(record, 0x00));
		tailer.span_end_off = static_cast<int>(Word(record, 0x04));
		tailer.span_data_off = static_cast<int>(Word(record, 0x08));
	}
	file->Close();
	return true;
}

// gamemd 0x756BB0 VoxLib::CenterBounds() (?)
void VoxLib::CenterBounds()
{
	// The halves are exact (an integer up to 255 times 0.5, 0x7E5168).
	for (unsigned i = 0; i < CountTailers; ++i) { // +0x08, unsigned
		VoxelSectionTailer & tailer = TailerData[i]; // +0x14, 0xA4 bytes each
		float const x = static_cast<float>(static_cast<unsigned char>(tailer.size_X)) * 0.5f;
		float const y = static_cast<float>(static_cast<unsigned char>(tailer.size_Y)) * 0.5f;
		float const z = static_cast<float>(static_cast<unsigned char>(tailer.size_Z)) * 0.5f;
		float const corners[8][3] = {
			{x, y, -z}, {x, -y, -z}, {-x, -y, -z}, {-x, y, -z},
			{x, y, z}, {x, -y, z}, {-x, -y, z}, {-x, y, z},
		};
		for (int corner = 0; corner < 8; ++corner) {
			tailer.Bounds[corner].X = corners[corner][0]; // +0x40 + 12 a corner
			tailer.Bounds[corner].Y = corners[corner][1];
			tailer.Bounds[corner].Z = corners[corner][2];
		}
	}
}

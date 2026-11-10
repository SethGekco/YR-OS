#include "graphics/voxlib.h"

#include "graphics/motlib.h"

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

#include "graphics/voxlib.h"

// gamemd 0x7564B0 VoxLib::leaSectionTailer(int headerIndex, int offset) const
VoxelSectionTailer * VoxLib::leaSectionTailer(int headerIndex, int offset) const
{
	// Plain address arithmetic in the original: TailerData + (limb + offset) * 0xA4.
	return TailerData + (HeaderData[headerIndex].limb_number + offset);
}

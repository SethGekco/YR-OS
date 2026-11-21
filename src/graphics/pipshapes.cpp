#include "graphics/pipshapes.h"

#include <new>

namespace FileSystem {

SHPStruct * PIPBRD_SHP = nullptr;   // 0xAC1478
SHPStruct * PIPS_SHP = nullptr;     // 0xAC147C
SHPStruct * PIPS2_SHP = nullptr;    // 0xAC1480
SHPStruct * TALKBUBL_SHP = nullptr; // 0xAC1484
bool PIPBRD_SHP_Allocated = false;   // 0xAC1488
bool PIPS_SHP_Allocated = false;     // 0xAC1489
bool PIPS2_SHP_Allocated = false;    // 0xAC148A
bool TALKBUBL_SHP_Allocated = false; // 0xAC148B

namespace {

// One shape of Free_Pip_Shapes (the same code four times in the
// executable). The original deletes the shape as an array (delete[]) of
// 0x24-byte SHPStructs: the dword before the block is taken for their
// count, 0x69E500 runs on each from the last, and the block four bytes
// early is freed. ReadWholeFile made it with a plain operator new (no
// count before it), so that reads the heap's own header and frees a
// pointer the heap never gave out (Game::ShutDown has the same delete[]
// of the mouse shape). Replaced by its observable intent: the block is
// freed. The pointer is left as it is, as in the original.
void Free_Shape(SHPStruct * shape, bool & allocated)
{
	if (!allocated) {
		return;
	}
	if (shape != nullptr) {
		::operator delete(shape); // 0x7C8B3D
	}
	allocated = false;
}

} // namespace

// gamemd 0x5F77F0 FileSystem::Free_Pip_Shapes() (?)
void Free_Pip_Shapes()
{
	Free_Shape(PIPBRD_SHP, PIPBRD_SHP_Allocated);     // 0xAC1478, 0xAC1488
	Free_Shape(PIPS_SHP, PIPS_SHP_Allocated);         // 0xAC147C, 0xAC1489
	Free_Shape(PIPS2_SHP, PIPS2_SHP_Allocated);       // 0xAC1480, 0xAC148A
	Free_Shape(TALKBUBL_SHP, TALKBUBL_SHP_Allocated); // 0xAC1484, 0xAC148B
}

} // namespace FileSystem

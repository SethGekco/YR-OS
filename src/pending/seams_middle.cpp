#include "pending/seams_middle.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x4265B0 Direction_Between(CoordStruct const &, CoordStruct const &) (?)
DirStruct * Direction_Between(DirStruct * result, CoordStruct const * from, CoordStruct const * to)
{
	return Pending::Call<DirStruct *>(0x4265B0, result, from, to);
}

// pending 0x6B0880 sub_6B0880(InfantryClass *, CellClass *) (?)
bool SlaveManagerClass_sub_6B0880(SlaveManagerClass * self, InfantryClass * slave, CellClass * cell)
{
	return Pending::Call<bool>(0x6B0880, self, slave, cell);
}

// pending 0x481A00 CellClass::CollectCrate(FootClass *)
bool CellClass_CollectCrate(CellClass * self, FootClass * foot)
{
	return Pending::Call<bool>(0x481A00, self, foot);
}

} // namespace Seam

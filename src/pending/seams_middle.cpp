#include "pending/seams_middle.h"

#include "spawn/slavemanagerclass.h"

#include "runtime/pending.h"

namespace Seam {

// Converted in wave 14a (::Direction_Between, 0x4265B0, runtime/
// structures.cpp): a plain forwarder now, kept for its caller in the fly
// locomotor.
DirStruct * Direction_Between(DirStruct * result, CoordStruct const * from, CoordStruct const * to)
{
	return ::Direction_Between(result, *from, *to);
}

// Converted in wave 14a (SlaveManagerClass::IsHomeCell, 0x6B0880): a plain
// forwarder now, kept for its caller in the walk locomotor.
bool SlaveManagerClass_sub_6B0880(SlaveManagerClass * self, InfantryClass * slave, CellClass * cell)
{
	return self->IsHomeCell(slave, cell);
}

// pending 0x481A00 CellClass::CollectCrate(FootClass *)
bool CellClass_CollectCrate(CellClass * self, FootClass * foot)
{
	return Pending::Call<bool>(0x481A00, self, foot);
}

} // namespace Seam

// The network pass's forwarding seams (pending/seams_net.h).

#include "pending/seams_net.h"

#include "ini/cciniclass.h"
#include "runtime/pending.h"

// pending 0x637550 FUN_00637550()
void Seam::Planning_Unknown637550()
{
	Pending::Call<void>(0x637550);
}

// 0x474430 CCINIClass::WriteCCFile, converted: the real call (its answer
// dropped, as the callers drop it).
void Seam::CCINIClass_WriteCCFile(CCINIClass * self, FileClass * file, bool digest)
{
	self->WriteCCFile(file, digest);
}

// pending 0x5BB6E0 FUN_005BB6E0(int)
void Seam::ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index)
{
	Pending::Call<void>(0x5BB6E0, self, index);
}

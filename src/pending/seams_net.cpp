// The network pass's forwarding seams (pending/seams_net.h).

#include "pending/seams_net.h"

#include "ini/cciniclass.h"
#include "runtime/pending.h"

// pending 0x5BB6E0 FUN_005BB6E0(int)
void Seam::ModemRegistryEntry_Construct(ModemRegistryEntry * self, int index)
{
	Pending::Call<void>(0x5BB6E0, self, index);
}

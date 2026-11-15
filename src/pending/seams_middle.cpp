// The middle range's forwarding seams (pending/seams_middle.h).

#include "pending/seams_middle.h"

#include "runtime/pending.h"

// 0x4116A0, not in the ledger (no marker)
unsigned Seam::Audio_Unknown4116A0(VQAHandle * handle)
{
	return Pending::Call<unsigned>(0x4116A0, handle);
}

// 0x411820, not in the ledger (no marker)
int Seam::Audio_Unknown411820(VQAHandle * handle, int command, void * data, int size)
{
	return Pending::Call<int>(0x411820, handle, command, data, size);
}

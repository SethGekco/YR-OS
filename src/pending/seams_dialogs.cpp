// The dialog pass's forwarding seams (pending/seams_dialogs.h).
#include "pending/seams_dialogs.h"

#include "runtime/pending.h"

// pending 0x7A2730 WOL_Request_Accept() (?)
void Seam::WOL_Request_Accept()
{
	return Pending::Call<void>(0x7A2730);
}

// pending 0x7A2800 WOL_Rows_In_Use(int, bool, bool) (?)
bool Seam::WOL_Rows_In_Use(int start, bool ignoreComputers, bool ignoreObservers)
{
	return Pending::Call<bool>(0x7A2800, start, ignoreComputers, ignoreObservers);
}

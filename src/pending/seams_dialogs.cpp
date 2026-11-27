// The dialog pass's forwarding seams (pending/seams_dialogs.h).
#include "pending/seams_dialogs.h"

#include "wol/setupprocs.h"

// Converted in wave 23b (wol/setupprocs.cpp): the forwarder calls it; its
// callers in the lobby code (another range's files) still name it.
void Seam::WOL_Request_Accept()
{
	WOL::Request_Accept(); // 0x7A2730
}

// Converted in wave 23b (wol/setupprocs.cpp), as above.
bool Seam::WOL_Rows_In_Use(int start, bool ignoreComputers, bool ignoreObservers)
{
	return WOL::Rows_In_Use(start, ignoreComputers, ignoreObservers); // 0x7A2800
}

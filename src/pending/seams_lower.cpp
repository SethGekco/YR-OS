#include "pending/seams_lower.h"

#include "runtime/pending.h"

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a.)

// (0x500300 HouseClass::Nearest_Enemy_Unit had a forwarder here; converted
// in wave 21a.)

// (0x623CD0 had a forwarder here; converted in wave 22a.)

// (0x6B0DB0 had a forwarder here; converted in wave 22a.)

// (0x5D0470, 0x5D0580 and 0x5D0590, MenuSound's constructor, destructor
// and play, had forwarders here; converted in wave 22b by the middle range,
// the graphic menu items call them directly.)

// pending 0x622610 Mouse_Release_Hold() (?)
int Seam::Mouse_Release_Hold()
{
	return Pending::Call<int>(0x622610);
}

// pending 0x4E1FE0 GameControls_Procedure(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t Seam::GameControls_Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return Pending::Call<std::intptr_t>(0x4E1FE0, dialog, message, wParam, lParam);
}

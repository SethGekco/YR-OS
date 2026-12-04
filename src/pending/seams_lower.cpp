#include "pending/seams_lower.h"

#include "runtime/pending.h"
#include "ui/gamecontrolsdialog.h"

// (0x7B84D0 WWMouseClass::UpdateActive had a forwarder here; converted in
// wave 20a.)

// (0x500300 HouseClass::Nearest_Enemy_Unit had a forwarder here; converted
// in wave 21a.)

// (0x623CD0 had a forwarder here; converted in wave 22a.)

// (0x6B0DB0 had a forwarder here; converted in wave 22a.)

// (0x5D0470, 0x5D0580 and 0x5D0590, MenuSound's constructor, destructor
// and play, had forwarders here; converted in wave 22b by the middle range,
// the graphic menu items call them directly.)

// (0x622610 Mouse_Release_Hold had a forwarder here; converted in wave
// 23a.)

// (0x4E1FE0, the "Game Controls" dialog's procedure, had a pending
// forwarder here; converted in wave 23a by the dialogs pass as
// GameControlsDialog::Procedure. The forwarder now makes the real call:
// GameControlsDialog::Run still hands this address to BeginDialog.)
std::intptr_t Seam::GameControls_Procedure(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	return GameControlsDialog::Procedure(dialog, message, wParam, lParam); // 0x4E1FE0
}

// (0x55CFD0, the end of a round handled, had a forwarder here; converted
// in wave 24a as Game::Handle_End, game/mainloop.h; Main_Game calls it.)

// (0x72DFB0, the dialog frame's art reloaded, had a forwarder here;
// converted in wave 23b.)

// pending 0x4B56E0 SliderClass::operator=(SliderClass &)
void Seam::SliderClass_Assign(SliderClass & self, SliderClass & other)
{
	Pending::Call<void>(0x4B56E0, &self, &other);
}

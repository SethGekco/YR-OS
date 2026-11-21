// The online dialogs' controls (wol/dialogcontrols.h), wave 20a (WOL pass).

#include "wol/dialogcontrols.h"

#include "session/wol.h"

// gamemd 0x7A2E70 SimpleWonlineDialogControl::~SimpleWonlineDialogControl() (deleting)
SimpleWonlineDialogControl::~SimpleWonlineDialogControl() = default; // the vtable 0x7F7624, then ~SimpleDialogControl 0x624130

// gamemd 0x77D200 SimpleWonlineDialogControl::ShouldStop() (?)
bool SimpleWonlineDialogControl::ShouldStop()
{
	return WOL::Pump(); // jmp 0x77F900; `this` not read
}

// gamemd 0x7AC610 WonlineStringDialogControl::WonlineStringDialogControl()
WonlineStringDialogControl::WonlineStringDialogControl() = default; // 0x624110, the vtable 0x7F7624; Wstring() 0x7B4620; the vtable 0x7F7874

// gamemd 0x7AC5D0 WonlineStringDialogControl::~WonlineStringDialogControl() (deleting)
WonlineStringDialogControl::~WonlineStringDialogControl() = default; // ~Wstring 0x7B46F0 on +0x0C

// gamemd 0x7AC630 CreateGameDialogControl::~CreateGameDialogControl() (deleting)
CreateGameDialogControl::~CreateGameDialogControl() = default; // the same body (the vtable 0x7F7874 written first)

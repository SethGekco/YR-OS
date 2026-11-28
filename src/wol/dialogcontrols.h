#pragma once

// The online dialogs' controls (wave 20a, WOL pass): the DialogControls
// the internet dialogs run with (RTTI names; their constructors are inline
// in the dialogs' code, not converted, except WonlineStringDialogControl's
// and, wave 24w, SimpleWonlineDialogControl's unused out-of-line copy).
// Slots 1 to 3 are OwnerDraw::SimpleDialogControl's (0x624140, 0x6241C0,
// 0x6241D0); slot 4 of all three is the jump 0x77D200 to WOL::Pump.
#include "runtime/wstring.h"
#include "ui/simpledialogcontrol.h"

// SimpleWonlineDialogControl (vtable 0x7F7624, 12 bytes).
class SimpleWonlineDialogControl : public OwnerDraw::SimpleDialogControl
{
public:
	// The base's (0x624110: no result, not done), then the vtable
	// 0x7F7624. Inline in the dialogs' code; the out-of-line copy
	// 0x77D1D0 is never called.
	SimpleWonlineDialogControl();

	// Slot 0 (the deleting destructor): nothing of its own.
	~SimpleWonlineDialogControl() override;

	// Slot 4 (?): the online code pumped (WOL::Pump), its answer (false).
	bool ShouldStop() override;
};

// WonlineStringDialogControl (vtable 0x7F7874, 0x10 bytes): with a string.
class WonlineStringDialogControl : public SimpleWonlineDialogControl
{
public:
	// The base's, then an empty (null) string.
	WonlineStringDialogControl();

	// Slot 0 (the deleting destructor): the string destroyed, then the
	// base's (SimpleWonlineDialogControl's, inline).
	~WonlineStringDialogControl() override;

	// (?) A string the control keeps for its dialog (its users are not
	// converted). Named by behavior.
	Wstring Text; // +0x0C
};

// CreateGameDialogControl (vtable 0x7F788C, 0x14 bytes): the game
// creation dialog's (WOL::Create_Game_Proc 0x78DB70 sets the four bytes
// from its buttons, WOL::Create_Game 0x789B60 reads them; wave 23b).
class CreateGameDialogControl : public WonlineStringDialogControl
{
public:
	CreateGameDialogControl() = default;

	// Slot 0 (the deleting destructor): as WonlineStringDialogControl's.
	~CreateGameDialogControl() override;

	unsigned char unknown_10 = 0;      // +0x10 (?) the tournament game asked for (button 0x629)
	unsigned char unknown_11 = 0;      // +0x11 (?) the game's flag 0x100 (button 0x66C; a squad game)
	unsigned char LimitResolution = 0; // +0x12 (?) the screen limited (button 0x71E)
	unsigned char Observe = 0;         // +0x13 (?) the host observes (button 0x71F)
};

#pragma once

// The online dialogs' controls (wave 20a, WOL pass): the DialogControls
// the internet dialogs run with (RTTI names; their constructors are inline
// in the dialogs' code, not converted, except WonlineStringDialogControl's).
// Slots 1 to 3 are OwnerDraw::SimpleDialogControl's (0x624140, 0x6241C0,
// 0x6241D0); slot 4 of all three is the jump 0x77D200 to WOL::Pump.
#include "runtime/wstring.h"
#include "ui/simpledialogcontrol.h"

// SimpleWonlineDialogControl (vtable 0x7F7624, 12 bytes).
class SimpleWonlineDialogControl : public OwnerDraw::SimpleDialogControl
{
public:
	SimpleWonlineDialogControl() = default;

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

// CreateGameDialogControl (vtable 0x7F788C, 0x10 bytes): the game
// creation dialog's; nothing of its own.
class CreateGameDialogControl : public WonlineStringDialogControl
{
public:
	CreateGameDialogControl() = default;

	// Slot 0 (the deleting destructor): as WonlineStringDialogControl's.
	~CreateGameDialogControl() override;
};

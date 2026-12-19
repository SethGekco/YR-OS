#pragma once

// The tour's faction choice dialog's control (wave 24w).

#include "platform/systemcall.h"
#include "core/basicstructures.h"
#include "ui/simpledialogcontrol.h"

#include <cstdint>

class Surface;

namespace WorldDominationTour
{

// (?) The control of the tour's faction choice dialog (RTTI
// WorldDominationTour::FactionSelectDialogControl, vtable 0x7F791C, five
// slots: slot 0 the deleting destructor 0x7B0440, slots 1 to 4
// OwnerDraw::SimpleDialogControl's, ShouldStop included; 0x20 bytes: the
// tour screen keeps one at 0x9C of its frame, its next local at 0xBC).
// Named by behavior.
class FactionSelectDialogControl : public OwnerDraw::SimpleDialogControl
{
public:
	// The fields zeroed, the vtable stored and the three pictures read
	// (Read_PCX_File of "WDTFSBSm.pcx", then, each while its field is
	// still null, "WDTFSAsm.pcx" and "WDTFSSsm.pcx"); the shown picture
	// the first.
	FactionSelectDialogControl();

	// Not a game function: no pictures (the tests' form; the files are
	// not read).
	struct NoPictures
	{
	};
	explicit FactionSelectDialogControl(NoPictures) {}

	// The vtable store, the three pictures deleted (slot 0 with 1, each
	// when not null, +0x10 first), then SimpleDialogControl's destructor
	// (0x624130). 0x7B0440 is the deleting form; the plain one, 0x7AF500,
	// has the same body without the delete (its marker is on this
	// definition too).
	~FactionSelectDialogControl() override;

	FactionSelectDialogControl(FactionSelectDialogControl const &) = delete;
	FactionSelectDialogControl & operator=(FactionSelectDialogControl const &) = delete;

	// (?) The mouse at `point` (dialog coordinates) over the map
	// (0x7AF540, a __thiscall; ret 8): nothing once the control is done
	// (its IsDone slot). Otherwise the faction under the point: 2 (the
	// Allies' picture) inside x 16 to 363 and y 20 to 135, x 130 to 299
	// and y 100 to 215, or x 175 to 244 and y 216 to 261; else 3 (the
	// Soviets') inside x 252 to 465 and y 180 to 381 or x 212 to 495 and y
	// 262 to 421 (each bound inclusive); else 0. The shown picture follows
	// (the first, unknown_14 or unknown_18), and when the faction changed
	// it is kept and the dialog invalidated (InvalidateRect, no erase).
	// Named by behavior.
	void Hover(void * dialog, Point2D const * point);

	// (?) The shown picture painted (0x7AF640, a __thiscall; ret 4, the
	// argument not read; no caller: Faction_Select_Proc's WM_PAINT holds
	// the same steps in line): with DSurface::Alternate and a shown
	// picture (unknown_1C), the picture's rectangle (its GetRect) filled
	// with 0 on Alternate and the picture copied there (CopyFromPart, not
	// transparent, the fifth argument true). Wave 26 (w26b14); named by
	// behavior.
	void Paint_Picture(void * dialog);

	// (?) The faction under the mouse (0 none, 2 the Allies, 3 the
	// Soviets): the tour screen's choice once the dialog ends.
	int unknown_0C = 0;             // +0x0C
	// (?) The dialog's pictures (Read_PCX_File; owned): the plain map,
	// the Allies' and the Soviets'.
	Surface * unknown_10 = nullptr; // +0x10
	Surface * unknown_14 = nullptr; // +0x14
	Surface * unknown_18 = nullptr; // +0x18
	// (?) The picture shown (one of the three; not owned).
	Surface * unknown_1C = nullptr; // +0x1C
};

// (?) The faction choice dialog's procedure (0x7AF6C0, a __stdcall
// DLGPROC; in the ledger since wave 26): WM_INITDIALOG keeps the control (the init
// block's +4) in DWL_USER; UI::StandardWndProc next, its answer when not
// 0; the control then read back from DWL_USER. WM_PAINT: the owner-draw
// paint, and with DSurface::Alternate and a shown picture the picture's
// rectangle filled black and the picture copied there; the pending
// fade-out, the window validated, 1. WM_ERASEBKGND 1. WM_DRAWITEM
// OwnerDraw::DrawItem, 1. WM_NCHITTEST (0x84): Hover with the point of
// lParam's words (0). WM_COMMAND of 0x686 (back): the control ended with
// -1 (0). WM_LBUTTONUP with a faction under the mouse: the control ended
// with 1 (0). 0x4E9 (a tooltip's text) for this dialog: the text of
// WDT:FactionSelectAlliesToolTip (faction 2), WDT:FactionSelectSovietToolTip
// (3) or WDT:FactionSelectToolTip (WorldDom.cpp, lines 0xB0, 0xB3, 0xB6)
// assigned to the request (0). Everything else 0. Named by behavior.
std::intptr_t OPENYR_CALLBACK Faction_Select_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace WorldDominationTour

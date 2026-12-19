// The tour's faction choice dialog's control (wol/wdtfaction.h), wave 24w.

#include "platform/systemcall.h"
#include "wol/wdtfaction.h"

#include "file/ccfileclass.h"
#include "graphics/readpcx.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

// gamemd 0x7B0490 WorldDominationTour::FactionSelectDialogControl::FactionSelectDialogControl()
WorldDominationTour::FactionSelectDialogControl::FactionSelectDialogControl()
{
	// SimpleDialogControl's constructor (0x624110), the fields zeroed,
	// then the vtable store (0x7F791C).
	{
		CCFileClass file("WDTFSBSm.pcx"); // 0x84D854; 0x4739F0
		unknown_10 = Read_PCX_File(&file, nullptr, nullptr, 0); // 0x630310
	} // ~Buffer 0x43AE50, ~BufferIOFileClass 0x431B80
	if (unknown_14 == nullptr) { // always (just zeroed)
		CCFileClass file("WDTFSAsm.pcx"); // 0x84D844
		unknown_14 = Read_PCX_File(&file, nullptr, nullptr, 0);
	}
	if (unknown_18 == nullptr) {
		CCFileClass file("WDTFSSsm.pcx"); // 0x84D834
		unknown_18 = Read_PCX_File(&file, nullptr, nullptr, 0);
	}
	unknown_1C = unknown_10; // +0x1C
}

// gamemd 0x7AF500 WorldDominationTour::FactionSelectDialogControl::~FactionSelectDialogControl()
// gamemd 0x7B0440 WorldDominationTour::FactionSelectDialogControl::~FactionSelectDialogControl() (deleting)
WorldDominationTour::FactionSelectDialogControl::~FactionSelectDialogControl()
{
	// The vtable store (0x7F791C).
	delete unknown_10; // slot 0 with 1
	delete unknown_14;
	delete unknown_18;
	// Then SimpleDialogControl's destructor (0x624130).
}

// gamemd 0x7AF540 WorldDominationTour::FactionSelectDialogControl::Hover(HWND, Point2D const *) (?)
void WorldDominationTour::FactionSelectDialogControl::Hover(void * dialog, Point2D const * point)
{
	if (IsDone()) { // slot 2
		return;
	}
	int faction = 0;
	unknown_1C = unknown_10;
	int const x = point->X;
	int const y = point->Y;
	bool const allies = (x >= 0x10 && x <= 0x16B && y >= 0x14 && y <= 0x87)
		|| (x >= 0x82 && x <= 299 && y >= 100 && y <= 0xD7)
		|| (x >= 0xAF && x <= 0xF4 && y >= 0xD8 && y <= 0x105);
	if (allies) {
		faction = 2;
		unknown_1C = unknown_14;
	} else if ((x > 0xFB && x < 0x1D2 && y > 0xB3 && y < 0x17E) || (x > 0xD3 && x < 0x1F0 && y > 0x105 && y < 0x1A6)) {
		faction = 3;
		unknown_1C = unknown_18;
	}
	if (unknown_0C != faction) {
		unknown_0C = faction;
		Platform::Invalidate_Rect(dialog, nullptr, 0); // 0x7E149C
	}
}

// gamemd 0x7AF640 WorldDominationTour::FactionSelectDialogControl::Paint_Picture(HWND) (?)
void WorldDominationTour::FactionSelectDialogControl::Paint_Picture(void * dialog)
{
	(void)dialog; // the stack argument (ret 4) is not read
	Surface * const surface = DSurface::Alternate; // 0x887310
	if (surface != nullptr && unknown_1C != nullptr) {
		RectangleStruct scratch;
		RectangleStruct const rect = *unknown_1C->GetRect(&scratch); // slot +0x78
		surface->FillRect(rect, 0); // slot +0x14
		surface->CopyFromPart(&rect, unknown_1C, &rect, false, true); // slot +0x08
	}
}

// gamemd 0x7AF6C0 WorldDominationTour::Faction_Select_Proc(HWND, UINT, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK WorldDominationTour::Faction_Select_Proc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	if (message == 0x110 && lParam != 0) { // WM_INITDIALOG: the init data's +4 (UI::BeginDialog)
		std::intptr_t const control = *reinterpret_cast<std::intptr_t const *>(lParam + 4);
		Platform::Set_Window_Long(dialog, 8, control); // 0x7E1470; DWL_USER
	}
	if (std::intptr_t const answer = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return answer;
	}
	auto * const control = reinterpret_cast<FactionSelectDialogControl *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
	switch (message) {
	case 0xF: { // WM_PAINT
		OwnerDraw::Paint(dialog); // 0x621E90
		Surface * const surface = DSurface::Alternate; // 0x887310
		if (surface != nullptr && control->unknown_1C != nullptr) {
			RectangleStruct scratch;
			RectangleStruct const rect = *control->unknown_1C->GetRect(&scratch); // slot +0x78
			surface->FillRect(rect, 0); // slot +0x14
			surface->CopyFromPart(&rect, control->unknown_1C, &rect, false, true); // slot +0x08
		}
		OwnerDraw::RunPendingFadeOut(dialog); // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	}

	case 0x14: // WM_ERASEBKGND
		return 1;

	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;

	case 0x84: { // WM_NCHITTEST
		Point2D const point{static_cast<int>(lParam & 0xFFFF), static_cast<int>((lParam >> 16) & 0xFFFF)};
		control->Hover(dialog, &point); // 0x7AF540
		return 0;
	}

	case 0x111: // WM_COMMAND
		if ((wParam & 0xFFFF) == 0x686) { // the back button (cmpw)
			control->End(dialog, -1); // slot 1
		}
		return 0;

	case 0x202: // WM_LBUTTONUP
		if (control->unknown_0C != 0) {
			control->End(dialog, 1); // slot 1
		}
		return 0;

	case 0x4E9: { // a tooltip's text asked for (OwnerDraw::TooltipTextRequest)
		auto * const request = reinterpret_cast<OwnerDraw::TooltipTextRequest *>(lParam);
		if (request->Control != dialog) {
			return 0;
		}
		char const * label = "WDT:FactionSelectToolTip"; // 0x833CEC
		int line = 0xB6;
		if (control->unknown_0C == 2) {
			label = "WDT:FactionSelectAlliesToolTip"; // 0x84D7D8
			line = 0xB0;
		} else if (control->unknown_0C == 3) {
			label = "WDT:FactionSelectSovietToolTip"; // 0x84D7F8
			line = 0xB3;
		}
		WideWstring const text(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\WorldDom.cpp", line)); // 0x84D818; 0x734E60; 0x7B66D0
		request->Text = text; // 0x7B68E0
		return 0;
	}

	default:
		return 0;
	}
}

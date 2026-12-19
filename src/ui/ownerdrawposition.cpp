// The owner-drawn dialogs laid out again for a new screen size (wave 16a):
// Game::ChangeVideoMode hands each dialog on the stack to
// UpdateControlPosition with the size it was laid out for. Its callback and
// the pieces the callback places controls with since wave 17a (shell
// pass).
#include "platform/systemcall.h"
#include "ui/ownerdraw.h"

#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "library/alpha3.h"
#include "library/gamma2campaign.h"
#include "library/library.h"
#include "platform/dialogcontrol.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

void * OwnerDraw::PositionedDialog = nullptr; // 0xAC48A8

namespace OwnerDraw {

SHPStruct * SideButtonShape = nullptr;              // 0xB0F9EC
RectangleStruct * InGameButtonSlotRect = nullptr;   // 0xB0FC48
RectangleStruct * InGameSideBottomRect = nullptr;   // 0xB0FC4C
RectangleStruct * InGameSideBaseRect = nullptr;     // 0xB0FC50

} // namespace OwnerDraw

namespace {

template<int N>
bool IsOneOf(int value, int const (&set)[N])
{
	for (int entry : set) {
		if (value == entry) {
			return true;
		}
	}
	return false;
}

// The DialogID of `dialog` in Dialogs, 0 when it is not there (the bucket
// walk is inline in the executable).
int DialogIdOf(void * dialog)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(dialog);
	return element != nullptr ? element->DialogID : 0; // +0x6C
}

bool InGame()
{
	return SessionClass::Instance.IsInGameFrameActive(); // 0xA8B238; 0x69BBE0
}

// The margin of an 800 by 600 frame along a parent `extent` wide or high:
// (extent - frame) / 2 divided toward zero (cdq, sub, sar), 0 when
// negative. `frame` is the constant at 0x7F5BE4 (800) or 0x7F5BF0 (600).
int Margin(int extent, int frame)
{
	int const margin = (extent - frame) / 2;
	return margin < 0 ? 0 : margin;
}

// The width a side-column control keeps from the frame's right end: its
// element's ExtraWidth (+0xDC) when it is in Dialogs with a nonzero one,
// otherwise (0xA8 - its width) / 2 (centred in the 0xA8-pixel column).
int ColumnInset(void * control, int width)
{
	OwnerDrawDialogElement const * const element = OwnerDraw::Dialogs.Find(control); // inline
	if (element != nullptr && element->ExtraWidth() != 0) {
		return element->ExtraWidth();
	}
	return (0xA8 - width) / 2;
}

// The dialogs NudgeControl moves 0x694 on (with IsListedDialogID2's).
int const NudgedDialogs[] = {
	0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129,
	0xBC6, 0xD7, 0x108, 0xBC, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103,
};
// Of those, the ones whose 0x694 goes seven pixels down and grows one...
int const SevenDownDialogs[] = {
	0x10C, 0x94, 0xA3, 0x73, 0xD8, 0xBBB, 0xF5, 0x105, 0xE2, 0xD5, 0x2B5, 0xB7, 0x2B4, 0xBC7, 0x101, 0x129,
	0xBC6, 0xD7, 0x108, 0xBD, 0xBB, 0xB5, 0xBBA, 0xFF, 0x6B, 0x100, 0x102, 0xB8, 0xD6, 0x103,
};
// ...unless they are one of these, which go one pixel down (as 0xBC).
int const OneDownDialogs[] = {0xBC, 0xBD, 0x102, 0xC2, 0xC9, 0xBC6, 0x105, 0x6B, 0x113};

int const ListedDialogs2[] = {
	0x125, 0xE7, 0x116, 0xC2, 0xC9, 0x11D, 0x11C, 0x114, 0x2BC, 0x113, 0x109, 0x10F, 0x117, 0xE6, 0xF3, 0xF4,
	0x10E, 0x112,
};

// The dialogs whose every control CenterControlInGame places.
int const CenteredDialogs[] = {0xB7, 0x2B4, 0xBBB, 0xF5, 0x2B5, 0xB8, 0xA3, 0xB6, 0x10C, 0x73, 0xFF, 0xEA};

} // namespace

// gamemd 0x60C4A0 OwnerDraw::UpdateControlPosition(HWND, OwnerDrawLayoutSize *)
void OwnerDraw::UpdateControlPosition(void * window, OwnerDrawLayoutSize * baseSize)
{
	Platform::Move_Window(window, 0, 0, Drawing::RenderWidth, Drawing::RenderHeight, 0); // 0x7E1398; 0x8A00A4, 0x8A00A8
	PositionedDialog = window; // 0xAC48A8
	// The answer is not read.
	Platform::Enum_Child_Windows(window, &UpdateControlPositionProc, reinterpret_cast<std::intptr_t>(baseSize)); // 0x7E14E4; 0x60C0C0
}

// gamemd 0x60B880 OwnerDraw::IsCenteredDialogControl(HWND, HWND) (?)
bool OwnerDraw::IsCenteredDialogControl(void * dialog, void * control)
{
	int const dialogID = DialogIdOf(dialog); // inline: 0xAC1B00, its hash 0xAC1B18
	Platform::Get_Dialog_Control_Id(control); // GetDlgCtrlID 0x7E13B4; the answer is not read
	return IsOneOf(dialogID, CenteredDialogs);
}

// gamemd 0x60C0C0 OwnerDraw::UpdateControlPositionProc(HWND, LPARAM) (?)
int OPENYR_CALLBACK OwnerDraw::UpdateControlPositionProc(void * control, std::intptr_t baseSize)
{
	OwnerDrawLayoutSize * const base = reinterpret_cast<OwnerDrawLayoutSize *>(baseSize);
	void * const parent = Platform::Get_Parent(control); // 0x7E14EC
	if (parent != PositionedDialog) { // 0xAC48A8
		return 1;
	}
	RectangleStruct place{0, 0, 0, 0};
	if (GetFixedControlRect(parent, control, &place)) {
		PlaceControlAt(control, &place);
		NudgeControl(control);
		return 1;
	}
	// An owner-drawn button (BS_OWNERDRAW: the style's low byte masked
	// with 0xB is 0xB) of control type 0. When it is one but
	// IsLayoutButtonA says no, IsLayoutButtonA is asked again.
	auto ownerDrawnButton = [control](bool inline_lookup) {
		if ((Platform::Get_Window_Long(control, -16) & 0xB) != 0xB) { // GWL_STYLE; 0x7E1474
			return false;
		}
		OwnerDrawDialogElement * element = nullptr;
		if (inline_lookup) {
			element = Dialogs.Find(control); // inline with 0x625070
		} else {
			Dialogs.FindValue(control, &element); // 0x624760
		}
		return element != nullptr && element->ControlType == 0; // +0x68
	};
	if (ownerDrawnButton(true) && IsLayoutButtonA(parent, control)) {
		PlaceSideButton(control, base);
		NudgeControl(control);
		return 1;
	}
	if (IsLayoutButtonA(parent, control)) {
		PlaceSideColumnControl(control, base);
		NudgeControl(control);
		return 1;
	}
	// (The executable stores the element FindValue answers in the slot of
	// its `baseSize` argument, which is not read after this.)
	if (ownerDrawnButton(false) && IsLayoutButtonB(parent, control)) {
		PlaceBottomSideButton(control);
		NudgeControl(control);
		return 1;
	}
	if (IsLayoutButtonB(parent, control)) {
		PlaceSideBottomControl(control);
		NudgeControl(control);
		return 1;
	}
	int const listedID = DialogIdOf(parent); // inline
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	if (IsListedDialogID(listedID) && id == 0x695) {
		PlaceBottomLeftControl(control);
		NudgeControl(control);
		return 1;
	}
	OwnerDrawDialogElement * dialogElement = nullptr;
	Dialogs.FindValue(parent, &dialogElement); // 0x624760
	int const dialogID = dialogElement != nullptr ? dialogElement->DialogID : 0;
	int const lowID = Platform::Get_Dialog_Control_Id(control); // asked whatever the dialog
	if (dialogID == 0xE2 && lowID == 0x71D) {
		PlaceSideBottomControlLow(control);
		NudgeControl(control);
		return 1;
	}
	if (IsCenteredDialogControl(parent, control)) { // 0x60B880 inline
		CenterControlInGame(control);
		NudgeControl(control);
		return 1;
	}
	// Otherwise the control is put where it is, measured from its parent's
	// window rectangle (its window rectangle, not its client area).
	LTRBStruct area{};
	Platform::Get_Window_Rect(Platform::Get_Parent(control), &area); // 0x7E13BC
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	Platform::Move_Window(control, own.Left - area.Left, own.Top - area.Top, own.Right - own.Left,
		own.Bottom - own.Top, 0); // 0x7E1398
	NudgeControl(control);
	return 1;
}

// gamemd 0x608500 OwnerDraw::GetFixedControlRect(HWND, HWND, RectangleStruct *) (?)
bool OwnerDraw::GetFixedControlRect(void * dialog, void * control, RectangleStruct * rect)
{
	OwnerDrawDialogElement * element = nullptr;
	Dialogs.FindValue(dialog, &element); // 0x624760
	int const dialogID = element != nullptr ? element->DialogID : 0; // +0x6C
	int const id = Platform::Get_Dialog_Control_Id(control); // 0x7E13B4
	int const width = Drawing::RenderWidth; // 0x8A00A4
	// Each place is built in a 16-byte block (operator new 0x7C8E17),
	// copied into `rect` and freed (0x7C8B3D); a failed allocation answers
	// false with `rect` untouched. Here the place is stored directly (the
	// allocation does not fail).
	auto place = [rect](int x, int y, int w, int h) {
		*rect = RectangleStruct{x, y, w, h};
		return true;
	};
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 (1.06): the campaign menu's buttons moved, its
		// third button placed.
		if (Library::Alpha3::Campaign_Control_Rect(dialogID, id, width, rect)) {
			return true;
		}
		// Gamma2 campaign buttons and list (0.2): the buttons, their
		// labels and the summary placed.
		if (Library::Gamma2::Campaign_Control_Rect(dialogID, id, width, rect)) {
			return true;
		}
	}
	if (dialogID == 0x94) {
		if (width < 800) { // the constant at 0x7F5BE4
			return false;
		}
		switch (id) {
		case 0x6EA: return place(0x8D, 0x3A, 0x15C, 0x88);
		case 0x6EC: return place(0x8D, 0x16C, 0x15C, 0x88);
		case 0x50F: return place(0xB1, 0x109, 0x110, 0x16);
		case 0x71E: return place(0xB1, 0x123, 0x8D, 0x14);
		case 0x670: return place(0x135, 0x123, 0x8D, 0x14);
		case 0x7A7: return place(10, 0xC6, 0x262, 0x14);
		case 0x7A8: return place(10, 0x1F9, 0x262, 0x14);
		default: return false;
		}
	}
	if (dialogID == 0x103 || dialogID == 0xBC7) {
		if (id != 0x72B) {
			return false;
		}
		// The player's side (0 Allied) and a screen at least 800 wide.
		int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230, +0x34B8
		int const x = width >= 800 ? 0x68 : 0x18;
		if (side == 0) {
			return place(x, 0x8E, 0x1A8, 0xDC);
		}
		return place(x - 1, 0x82, 0x1A8, 0xE6);
	}
	if (dialogID != 0xBC && dialogID != 0xBD && dialogID != 0xC2 && dialogID != 0xC9) {
		return false;
	}
	// The four dialogs place five controls at a render width of exactly
	// 640 (small) or 800 or 1024 (large) only.
	bool const small = width == 0x280;
	bool const large = width == 800 || width == 0x400;
	switch (id) {
	case 0x72F:
		if (small) {
			return place(0x34, 0x4E, 0x18C, 0x8F);
		}
		return large && place(0x3C, 0x62, 0x21C, 0x8F);
	case 0x732: {
		// Quirk: 0xC2 swaps the two heights (0x16 small, 0x15 large).
		bool const swapped = dialogID == 0xC2;
		if (small) {
			return place(0x6E, 0xD7, 0x10A, swapped ? 0x16 : 0x15);
		}
		return large && place(0xB4, 0xD7, 0x10A, swapped ? 0x15 : 0x16);
	}
	case 0x78E:
		if (small) {
			return place(0x50, 0xBE, 0x4B, 0x14);
		}
		return large && place(0xAA, 0xBE, 0x4B, 0x14);
	case 0x78D:
		if (small) {
			return place(0xE4, 0xBE, 0x4B, 0x14);
		}
		return large && place(0x127, 0xBE, 0x4B, 0x14);
	case 0x78C:
		if (small) {
			return place(0x15A, 0xBE, 0x4B, 0x14);
		}
		return large && place(0x1AE, 0xBE, 0x4B, 0x14);
	default:
		return false;
	}
}

// gamemd 0x60AF50 OwnerDraw::PlaceControlAt(HWND, RectangleStruct const *) (?)
void OwnerDraw::PlaceControlAt(void * control, RectangleStruct const * rect)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	int const dx = inGame ? 0 : Margin(area.Right - area.Left, 800);
	int const dy = inGame ? 0 : Margin(area.Bottom - area.Top, 600);
	Platform::Move_Window(control, rect->X + dx, rect->Y + dy, rect->Width, rect->Height, 0);
	Platform::Invalidate_Rect(control, nullptr, 0); // 0x7E149C
}

// gamemd 0x60B000 OwnerDraw::PlaceSideButton(HWND, OwnerDrawLayoutSize *) (?)
void OwnerDraw::PlaceSideButton(void * control, OwnerDrawLayoutSize * baseSize)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int x;
	int y;
	int width;
	int height;
	if (!inGame) {
		int const dx = Margin(area.Right - area.Left, 800);
		int const shift = Margin(area.Bottom - area.Top, 600) - Margin(baseSize->Height, 600); // +0x04
		width = SmallButtonAnimShape->Width;   // 0xB0FAC4, +0x02
		height = SmallButtonAnimShape->Height; // +0x04
		x = area.Right - dx - area.Left - 0x9C;
		// The row of the button background nearest to the control's top
		// (shifted), measured from the background's top; a tie goes down.
		int const rowHeight = ButtonBackgroundRect->Height; // 0xB0FC24, +0x0C
		int const top = ButtonBackgroundRect->Y;            // +0x04
		int const offset = own.Top - top - area.Top + shift;
		int row = offset / rowHeight; // idiv
		int const below = rowHeight - offset + rowHeight * row;
		int const above = offset - rowHeight * row;
		if ((above < 0 ? -above : above) >= (below < 0 ? -below : below)) {
			++row;
		}
		y = rowHeight * row + top;
	} else {
		width = SideButtonShape->Width;   // 0xB0F9EC
		height = SideButtonShape->Height;
		x = area.Right - area.Left - 0x93;
		// Both rectangles are asked again. The control's middle less 0xC6
		// counted in rows of 0x2C pixels (divided toward zero), a side
		// button's height each, below the first slot.
		LTRBStruct parentArea{};
		Platform::Get_Window_Rect(Platform::Get_Parent(control), &parentArea);
		LTRBStruct again{};
		Platform::Get_Window_Rect(control, &again);
		int const top = again.Top - parentArea.Top;
		int const bottom = again.Bottom - parentArea.Top;
		int const slot = ((bottom - top) / 2 - 0xC6 + top) / 0x2C;
		y = slot * height + InGameButtonSlotRect->Y; // 0xB0FC48
	}
	Platform::Move_Window(control, x, y, width, height, 0);
}

// gamemd 0x60B1D0 OwnerDraw::PlaceSideColumnControl(HWND, OwnerDrawLayoutSize *) (?)
void OwnerDraw::PlaceSideColumnControl(void * control, OwnerDrawLayoutSize * baseSize)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int const dx = inGame ? 0 : Margin(area.Right - area.Left, 800);
	int const shift = inGame ? 0 : Margin(area.Bottom - area.Top, 600) - Margin(baseSize->Height, 600);
	int const width = own.Right - own.Left;
	int const height = own.Bottom - own.Top;
	int const inset = ColumnInset(control, width);
	Platform::Move_Window(control, area.Right - inset - width - dx - area.Left, own.Top - area.Top + shift, width,
		height, 0);
}

// gamemd 0x60B350 OwnerDraw::PlaceBottomSideButton(HWND) (?)
void OwnerDraw::PlaceBottomSideButton(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own); // not read
	int x;
	int y;
	int width;
	int height;
	if (!inGame) {
		width = SmallButtonAnimShape->Width;
		height = SmallButtonAnimShape->Height;
		x = area.Right - Margin(area.Right - area.Left, 800) - area.Left - 0x9C;
		// The last whole button-background row above the side bottom.
		int const rowHeight = ButtonBackgroundRect->Height;
		int const top = ButtonBackgroundRect->Y;
		y = ((SideBottomRect->Y - top) / rowHeight - 1) * rowHeight + top; // 0xB0FC28
	} else {
		height = SideButtonShape->Height;
		width = SideButtonShape->Width;
		x = area.Right - area.Left - 0x93;
		y = InGameSideBottomRect->Y - height; // 0xB0FC4C
	}
	Platform::Move_Window(control, x, y, width, height, 0);
}

// gamemd 0x60B420 OwnerDraw::PlaceSideBottomControl(HWND) (?)
void OwnerDraw::PlaceSideBottomControl(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct client{};
	Platform::Get_Client_Rect(parent, &client); // 0x7E14C4
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int const dx = inGame ? 0 : Margin(client.Right - client.Left, 800);
	int const width = own.Right - own.Left;
	int const inset = ColumnInset(control, width);
	int const base = inGame ? InGameSideBaseRect->Y : SideBottomRect->Y; // 0xB0FC50, 0xB0FC28
	int const height = own.Bottom - own.Top;
	Platform::Move_Window(control, client.Right - inset - width - dx - client.Left, base - height, width, height, 0);
}

// gamemd 0x60B550 OwnerDraw::PlaceBottomLeftControl(HWND) (?)
void OwnerDraw::PlaceBottomLeftControl(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct client{};
	Platform::Get_Client_Rect(parent, &client);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int const dx = inGame ? 0 : Margin(client.Right - client.Left, 800);
	int const dy = inGame ? 0 : Margin(client.Bottom - client.Top, 600);
	int const height = own.Bottom - own.Top;
	Platform::Move_Window(control, dx + 10 + client.Left, client.Bottom - height - dy - 1, own.Right - own.Left,
		height, 0);
}

// gamemd 0x60B610 OwnerDraw::PlaceSideBottomControlLow(HWND) (?)
void OwnerDraw::PlaceSideBottomControlLow(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	bool const inGame = InGame();
	LTRBStruct client{};
	Platform::Get_Client_Rect(parent, &client);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int const dx = inGame ? 0 : Margin(client.Right - client.Left, 800);
	int const width = own.Right - own.Left;
	int const inset = ColumnInset(control, width);
	RectangleStruct const * const base = inGame ? InGameSideBaseRect : SideBottomRect;
	int const height = own.Bottom - own.Top;
	Platform::Move_Window(control, client.Right - inset - width - dx - client.Left, base->Height + base->Y - height,
		width, height, 0);
}

// gamemd 0x60B7A0 OwnerDraw::CenterControlInGame(HWND) (?)
void OwnerDraw::CenterControlInGame(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	if (!InGame()) {
		return;
	}
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	// Quirk: a parent narrower (lower) than the frame gives a negative
	// margin, which is kept; exactly 800 (600) and more give the usual one.
	int const width = area.Right - area.Left;
	int dx = 0;
	if (width > 800) {
		dx = Margin(width, 800);
	} else if (width < 800) {
		dx = (width - 800) / 2;
	}
	int const height = area.Bottom - area.Top;
	int dy = 0;
	if (height > 600) {
		dy = Margin(height, 600);
	} else if (height < 600) {
		dy = (height - 600) / 2;
	}
	// Quirk: the control's own window rectangle (screen coordinates), not
	// one measured from its parent, is moved.
	int x = own.Left + dx;
	int y = own.Top + dy;
	if (x < 0) {
		x = 0;
	}
	if (y < 0) {
		y = 0;
	}
	Platform::Move_Window(control, x, y, own.Right - own.Left, own.Bottom - own.Top, 0);
}

// gamemd 0x60B950 OwnerDraw::NudgeControl(HWND) (?)
void OwnerDraw::NudgeControl(void * control)
{
	void * const parent = Platform::Get_Parent(control);
	LTRBStruct area{};
	Platform::Get_Window_Rect(parent, &area);
	LTRBStruct own{};
	Platform::Get_Window_Rect(control, &own);
	int const width = own.Right - own.Left;
	int const x = own.Left - area.Left;
	int const height = own.Bottom - own.Top;
	int const y = own.Top - area.Top;
	int const dialogID = DialogIdOf(parent); // inline
	int const id = Platform::Get_Dialog_Control_Id(control);
	int newX = x;
	int newY = y;
	int newWidth = width;
	int newHeight = height;
	if ((IsOneOf(dialogID, NudgedDialogs) || IsListedDialogID2(dialogID)) && id == 0x694) {
		if (dialogID == 0xBC || IsOneOf(dialogID, SevenDownDialogs)) {
			if (dialogID == 0xBC || IsOneOf(dialogID, OneDownDialogs)) {
				if (InGame()) {
					return;
				}
				newY = y + 1;
			} else {
				if (InGame()) {
					return;
				}
				newY = y + 7;
				newHeight = height + 1;
			}
		} else {
			// IsListedDialogID2's dialogs: two pixels down, except these.
			if (dialogID == 0xC2 || dialogID == 0xC9 || dialogID == 0x113) {
				return;
			}
			newY = y + 2;
		}
	} else if (dialogID == 0x102) {
		if (id == 0x50C) {
			newY = y - 1;
		} else if (id == 0x54E || id == 0x693 || id == 0x696 || id == 0x69A) {
			newX = x - 1;
		} else if (id == 0x6A0) {
			newX = x + 1;
			newWidth = width + 1;
		} else {
			return;
		}
	} else if (dialogID == 0xBB) {
		if (id != 0x540) {
			return;
		}
		newWidth = width - 1;
	} else if (dialogID == 0xBC || dialogID == 0xBD) {
		if (id == 0x53F) {
			newWidth = width + 1;
		} else if (id == 0x54F || id == 0x402) {
			newY = y - 1;
		} else if (id == 0x54E || id == 1000 || id == 0x54D || id == 0x69A) {
			newX = x - 1;
		} else {
			return;
		}
	} else if (dialogID == 0x103) {
		bool const listed = id == 0x6F3 || id == 0x6F4 || id == 0x69F || id == 0x6F6 || id == 0x6EF || id == 0x6F1
			|| id == 0x6F0 || id == 0x6F2;
		if (!listed || Drawing::RenderWidth < 800) {
			return;
		}
		newY = y - 0x32;
	} else if (dialogID == 0x108) {
		if (id == 0x793 || id == 0x794 || id == 0x792 || id == 0x795) {
			newY = y + 1;
		}
		if (id == 0x797 || id == 0x796 || id == 0x798) {
			newY = newY + 2;
		}
		if (id == 0x790 || id == 0x791 || id == 0x78F || (id >= 0x792 && id <= 0x798)) {
			newX = x + 1;
		}
	} else if (dialogID == 0x113) {
		if (id == 0x768) {
			newX = x + 1;
		} else if (id == 0x53F) {
			newWidth = width - 1;
		} else {
			return;
		}
	} else if (dialogID == 0x10E) {
		if (id != 0x79F) {
			return;
		}
		newX = x + 1;
	} else {
		// 0xBC7 and every other dialog.
		return;
	}
	// The executable compares X, then Y, then the size, and moves on the
	// first that changed.
	if (newX == x && newY == y && newWidth == width && newHeight == height) {
		return;
	}
	Platform::Move_Window(control, newX, newY, newWidth, newHeight, 0);
}

// gamemd 0x602AE0 OwnerDraw::IsListedDialogID2(int) (?)
bool OwnerDraw::IsListedDialogID2(int dialogID)
{
	return IsOneOf(dialogID, ListedDialogs2);
}

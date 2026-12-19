// The owner-drawn push button's window procedure (wave 26, w26c08;
// ui/ownerdraw.h).
//
// The executable's body runs from 0x612B70 to 0x6137A7; after its last
// `ret` come a `nop`, the jump table of the messages 6 to 0x21 (0x6137A8:
// three cases, 0x613630 answer 0, 0x612D60 WM_PAINT, 0x613776 the control's
// own procedure) and its byte index (0x6137B4: 0 for 6, 8 and 0x21, 1 for
// 0xF, 2 for the rest), to 0x6137D0. The strings it loads are its pieces'
// names (0x83587C, 0x83588C, 0x83589C).

#include "platform/systemcall.h"
#include "library/gamma2uicolors.h"
#include "library/library.h"
#include "ui/ownerdraw.h"
#include "audio/vocclass.h"
#include "drawing/shapedraw.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/dialogshims.h"
#include "ui/pcx.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>

char OwnerDraw::ButtonSliceVariant = 'u'; // 0x833684 (.data)

ColorStruct OwnerDraw::ButtonDisabledColor = {
	InitialValues::g_b0fa94, InitialValues::g_b0fa95, InitialValues::g_b0fa96}; // 0xB0FA94
ColorStruct OwnerDraw::ButtonDisabledSide0Color = {InitialValues::OwnerDraw_ButtonDisabledSide0Red,
	InitialValues::OwnerDraw_ButtonDisabledSide0GreenBlue, InitialValues::g_b0f9fe}; // 0xB0F9FC
ColorStruct OwnerDraw::ButtonDisabledSide1Color = {InitialValues::OwnerDraw_ButtonDisabledSide1Red,
	InitialValues::OwnerDraw_ButtonDisabledSide1GreenBlue, InitialValues::g_b0fb16}; // 0xB0FB14
ColorStruct OwnerDraw::ButtonDisabledSideOtherColor = {InitialValues::OwnerDraw_ButtonDisabledSideOtherRed,
	InitialValues::OwnerDraw_ButtonDisabledSideOtherGreenBlue, InitialValues::g_b0fb1b}; // 0xB0FB19

namespace {

// The button's fields in its element (YRpp ButtonData; DrawItemState, +0xE8,
// has its own accessor).
int const ButtonLook = 0xB0;            // (?) the int at +0xB0 (a dialog's LayoutBand): 0 PCX pieces, 1 to 3 a shape
int const ButtonTimerActive = 0xC4;     // YRpp TimerActive: one byte, the flash's timer runs
int const ButtonAlternateFrame = 0xC5;  // YRpp AlternateFrame: one byte, the flash's other look shown

// The PCX pieces by the art's height (the three arrays the body fills on
// its stack): 24 or 30 rows, the left piece 7 columns and the right 10.
int const PieceHeights[2] = {0x18, 0x1E};
int const LeftWidths[2] = {7, 7};
int const RightWidths[2] = {10, 10};

// The window procedure `window` had before the owner-draw code subclassed
// it (DialogProcs, inline: 0xAC1B48, hash 0xAC1B60); 0 without one.
std::uintptr_t OldProcedure(void * window)
{
	std::uintptr_t const * const found = OwnerDraw::DialogProcs.Find(window);
	return found != nullptr ? *found : 0;
}

// A piece's name (sprintf 0x7C8EF4 into a 0x28-byte buffer on the stack):
// "b", the letter, 'e', then `kind`, the height and ".pcx".
void PieceName(char (&name)[0x28], char const * format, char letter, int height)
{
	std::snprintf(name, sizeof name, format, static_cast<int>(static_cast<signed char>(letter)), 0x65, height);
}

} // namespace

// gamemd 0x612B70 OwnerDraw::OwnerDrawButtonHandler(HWND, UINT, WPARAM, LPARAM)
std::intptr_t OPENYR_CALLBACK OwnerDraw::OwnerDrawButtonHandlerProc(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	std::uintptr_t const procedure = OldProcedure(window);
	// The display and client rectangles, each zeroed before it is asked
	// for. The display rectangle as a box: its corner, width and height.
	LTRBStruct display{};
	UI::GetDisplayRect(window, &display); // 0x775690
	RectangleStruct box{display.Left, display.Top, display.Right - display.Left, display.Bottom - display.Top};
	LTRBStruct client{};
	Platform::Get_Client_Rect(window, &client); // 0x7E14C4
	OwnerDrawDialogElement * element = Dialogs.Find(window); // inline, hash 0xAC1B18
	if (element == nullptr) {
		return Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
	}
	int const state = element->DrawItemState(); // +0xE8
	auto const style = static_cast<unsigned>(Platform::Get_Window_Long(window, -16)); // GWL_STYLE; 0x7E1474

	switch (message) {
	case 0x6:  // WM_ACTIVATE
	case 0x8:  // WM_KILLFOCUS
	case 0x21: // WM_MOUSEACTIVATE
		return 0;
	case 0x113: // WM_TIMER: the flash's other look on or off, redrawn
		element->SetByte(ButtonAlternateFrame, element->Byte(ButtonAlternateFrame) == 0 ? 1 : 0);
		Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
		break;
	case 0x201: // WM_LBUTTONDOWN
	case 0x203: // WM_LBUTTONDBLCLK
		if (element->SkipDraw()) { // +0xBC
			return 0;
		}
		VocClass::PlayGlobal(RulesClass::Instance->GUIMainButtonSound, 0x2000, 1.0f, nullptr); // 0x750920; 0x8871E0 +0x188
		break;
	case 0x4DC: { // WW_BUTTON_SETANIMATED
		// The element looked up again (inline); the one found above when
		// this finds none (it always finds it).
		if (OwnerDrawDialogElement * const again = Dialogs.Find(window)) {
			element = again;
		}
		if (static_cast<std::int32_t>(lParam) == 1) {
			if (element->Byte(ButtonTimerActive) == 0) {
				element->SetByte(ButtonTimerActive, 1);
				Platform::Timer_Set(window, 0, 1000); // SetTimer 0x7E1494
			}
		} else if (element->Byte(ButtonTimerActive) != 0) {
			element->SetByte(ButtonTimerActive, 0);
			element->SetByte(ButtonAlternateFrame, 0);
			Platform::Timer_Kill(window, 0); // KillTimer 0x7E148C
			Platform::Invalidate_Rect(window, nullptr, 1); // 0x7E149C
		}
		break;
	}
	case 0xF: { // WM_PAINT
		if (element->SkipDraw()) { // +0xBC
			Platform::Validate_Rect(window, nullptr); // 0x7E1478
			return 0;
		}
		// A copy of the box the shape's corner and the dimming read (the
		// PCX pieces move the box itself); the text's colour.
		RectangleStruct const whole = box;
		unsigned color = PrimaryTextColor; // 0xAC18A4
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 [UISettings] Color.Button.Text= (Ares 0.2).
			color = Library::Gamma2::Ui_Color(Library::Gamma2::Ui_Button, color);
		}
		bool const pressed = (state & 1) != 0; // ODS_SELECTED
		bool const disabled = (style & 0x8000000u) != 0; // WS_DISABLED
		if (element->CacheSurface == nullptr) { // +0x10
			// operator new(0x20) and the BSurface constructor inline; the
			// executable keeps a failed allocation's null and calls
			// through it.
			Surface * const picture = new BSurface(client.Right + 1, client.Bottom + 1);
			element->CacheSurface = picture;
			++CacheSurfaceCount; // 0xAC48B4
			RectangleStruct const all{0, 0, client.Right + 1, client.Bottom + 1};
			RectangleStruct const under{display.Left, display.Top, client.Right + 1, client.Bottom + 1};
			picture->CopyFromPart(&all, DSurface::Alternate, &under, false, true); // slot 2; 0x887310
		}
		int const look = element->Word(ButtonLook);
		if (look != 0) {
			// A frame of a shape: pressed, the flash's other look, plain.
			bool const alternate = element->Byte(ButtonAlternateFrame) != 0;
			ConvertClass * convert = nullptr;
			SHPStruct * shape = nullptr;
			int frame = 0;
			if (look == 1) {
				convert = GetSmallButtonAnimConvert(); // 0x72E2C0
				shape = SmallButtonAnimShape;          // 0xB0FAC4
				frame = pressed ? 4 : (alternate ? 3 : 2);
			} else if (look == 2) {
				convert = GetSideButtonConvert(); // 0x72F4B0
				shape = SideButtonShape;          // 0xB0F9EC
				frame = pressed ? 1 : (alternate ? 2 : 0);
			} else if (look == 3) {
				convert = GetCloseButtonConvert(); // 0x72B050
				shape = MainButtonShape;           // 0xB0FACC
				frame = pressed ? 1 : (alternate ? 2 : 0);
			}
			if (disabled) {
				// The text in the disabled colour: in the game's frame the
				// player's side's, outside it ButtonDisabledColor; packed
				// for the display and back to a PALETTERGB COLORREF
				// (ColorRefToPixel and PixelToColorRef, in line).
				ColorStruct const * shade = &ButtonDisabledColor; // 0xB0FA94
				if (SessionClass::Instance.IsInGameFrameActive()) { // 0xA8B238; 0x69BBE0
					int const side = ScenarioClass::Instance->PlayerSideIndex; // 0xA8B230; +0x34B8
					if (side == 0) {
						shade = &ButtonDisabledSide0Color; // 0xB0F9FC
					} else if (side == 1) {
						shade = &ButtonDisabledSide1Color; // 0xB0FB14
					} else {
						shade = &ButtonDisabledSideOtherColor; // 0xB0FB19
					}
				}
				unsigned const pixel = ColorRefToPixel(static_cast<unsigned>(shade->R)
					| static_cast<unsigned>(shade->G) << 8 | static_cast<unsigned>(shade->B) << 16);
				color = PixelToColorRef(static_cast<unsigned short>(pixel));
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 [UISettings] Color.Button.Disabled= (Ares 0.2).
					color = Library::Gamma2::Ui_Button_Disabled(color);
				}
			}
			Point2D const from{whole.X, whole.Y};
			Point2D corner{};
			CopyPoint(&corner, &from); // 0x72A9C0
			RectangleStruct bounds{};
			DSurface::Alternate->GetRect(&bounds); // slot 30
			if (convert != nullptr && shape != nullptr) {
				CC_Draw_Shape(DSurface::Alternate, convert, shape, frame, &corner, &bounds, 0x400, nullptr, 0, 0, 1000, 0,
					nullptr, 0, 0, 0); // 0x4AED70
			}
		} else if (element->ControlImage != nullptr) { // +0x14
			// The control's image over the box (the pressed image, +0x18,
			// when pressed and set).
			Surface * image = element->ControlImage;
			if (pressed && element->Value018 != 0) {
				image = reinterpret_cast<Surface *>(element->Value018); // +0x18, YRpp StateImageSurface
			}
			RectangleStruct const all{0, 0, box.Width, box.Height};
			DSurface::Alternate->CopyFromPart(&whole, image, &all, false, true); // slot 2
		} else {
			// Three PCX pieces, 'd' pressed and 'u' up; a disabled button
			// is drawn up. A click when one goes down after the last button
			// drawn was up.
			char letter = pressed ? 'd' : 'u';
			if (disabled) {
				letter = 'u';
			} else if (letter == 'd' && ButtonSliceVariant == 'u') { // 0x833684
				VocClass::PlayGlobal(RulesClass::Instance->GenericClick, 0x2000, 1.0f, nullptr); // 0x750920; +0x70C
			}
			ButtonSliceVariant = letter;
			// The art's height: the first of 24 and 30, the second when the
			// box is at least 30 high.
			int index = 0;
			for (int i = 0; i < 2; ++i) {
				if (PieceHeights[i] > box.Height && i != 0) {
					break;
				}
				index = i;
			}
			int const height = PieceHeights[index];
			int const leftWidth = LeftWidths[index];
			int const rightWidth = RightWidths[index];
			if (element->CacheSurface != nullptr) {
				// The picture of the screen under the button put back.
				RectangleStruct const onScreen{display.Left, display.Top, client.Right + 1, client.Bottom + 1};
				RectangleStruct const all{0, 0, client.Right + 1, client.Bottom + 1};
				DSurface::Alternate->CopyFromPart(&onScreen, element->CacheSurface, &all, false, true); // slot 2
				Platform::Invalidate_Rect(window, nullptr, 0); // 0x7E149C
			}
			// Centred (the half rounded toward zero), 2 lower pressed.
			box.Y += (box.Height - height) / 2;
			if (pressed) {
				box.Y += 2;
			}
			bool skipMissing = false;
			if constexpr (Fixes::Enabled) {
				// FIX ButtonNoPicture: the executable asks a missing piece
				// (PCX::GetSurface's null) its height, a fault; this leaves
				// that piece out (the box keeps its height for the text).
				skipMissing = true;
			}
			char name[0x28];
			PieceName(name, "b%c%c_li%d.pcx", letter, height); // 0x83589C
			BSurface * const left = PCX::Instance.GetSurface(name, nullptr); // 0xAC4848; 0x6BA140
			if (left != nullptr || !skipMissing) {
				// Quirk kept: the box takes the left piece's height, which
				// the text's box then uses; the piece is copied at the art's
				// height.
				box.Height = left->GetHeight(); // slot 32
				RectangleStruct const place{box.X, box.Y, leftWidth, height};
				RectangleStruct const all{0, 0, leftWidth, height};
				DSurface::Alternate->CopyFromPart(&place, left, &all, false, true); // slot 2
			}
			PieceName(name, "b%c%c_mi%d.pcx", letter, height); // 0x83588C
			BSurface * const middle = PCX::Instance.GetSurface(name, nullptr);
			if (middle != nullptr || !skipMissing) {
				// Quirk kept: tiled from the left piece's end over the width
				// less the right piece's only (3 columns under the right
				// piece).
				RectangleStruct const tile{box.X + leftWidth, box.Y, box.Width - rightWidth, middle->GetHeight()};
				PCX::Instance.TileToSurface(&tile, DSurface::Alternate, middle, 0, 0); // 0x6BA3E0
			}
			PieceName(name, "b%c%c_ri%d.pcx", letter, height); // 0x83587C
			BSurface * const right = PCX::Instance.GetSurface(name, nullptr);
			if (right != nullptr || !skipMissing) {
				int const rightHeight = right->GetHeight();
				RectangleStruct const place{box.X + box.Width - rightWidth, box.Y, rightWidth, rightHeight};
				RectangleStruct const all{0, 0, rightWidth, rightHeight};
				DSurface::Alternate->CopyFromPart(&place, right, &all, false, true); // slot 2
			}
		}
		if (element->ControlImage == nullptr && element->TextBuffer != nullptr) { // +0x14, +0x28
			// The client rectangle is asked again and not read.
			LTRBStruct unused{};
			Platform::Get_Client_Rect(window, &unused); // 0x7E14C4
			LTRBStruct area{box.X, box.Y + 1, box.Width + box.X - 2, box.Height + box.Y};
			if (pressed) {
				area.Left += 2;
				area.Top += 4;
			}
			DrawWideText(DSurface::Alternate, element->TextBuffer, &area, element->Font, color, 5, 0xC, 0, 0, 0); // 0x621040; +0x64
		}
		if (element->Word(ButtonLook) == 0 && disabled) {
			BlendRect(&whole, DSurface::Alternate, 0, 0x80); // 0x621B80
		}
		Platform::Validate_Rect(window, nullptr); // 0x7E1478
		return 0;
	}
	default:
		break;
	}
	return Platform::Call_Window_Proc(procedure, window, message, wParam, lParam); // 0x7E1488
}

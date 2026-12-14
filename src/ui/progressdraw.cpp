#include "ui/progressscreenclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "platform/window.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "ui/gdlgsupp.h"
#include "ui/loadprogressmanager.h"
#include "ui/ownerdraw.h"
#include "ui/pcx.h"
#include "ui/shapebuttonclass.h"
#include "ui/ui.h"

// The loading screen's drawing (wave 17b): the players' bars, flags and
// names, and the progress that redraws them.

namespace {

// The empty wide string at 0x887734.
WideChar const EmptyName[1] = {0};

// The width of fifteen 'W' (the first character of 0x8258C0 through the
// conversion ring, one call each) in `font`.
int FifteenW(BitFont * font)
{
	WideChar line[16];
	for (int i = 0; i < 15; ++i) {
		line[i] = *CharToWideRing("W"); // 0x735120
	}
	line[15] = 0;
	return font->GetTextWidth(line, 0); // 0x433ED0
}

// Whether two doubles compare equal as fcomp tests it (C3): unordered
// counts as equal.
bool SameValue(double left, double right)
{
	return !(left < right) && !(left > right);
}

} // namespace

// gamemd 0x642E00 ProgressScreenClass::GetFrameSize(int *, int *) const (?)
void ProgressScreenClass::GetFrameSize(int * width, int * height) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // 0x69E7E0, unchecked
	*width = frame.Width + 6;
	*height = frame.Height + 6;
}

// gamemd 0x642E40 ProgressScreenClass::GetIconSize(int *, int *) const (?)
void ProgressScreenClass::GetIconSize(int * width, int * height) const
{
	Surface * const icon = GDlgSupp::SideIcon(0); // 0x4E3560
	if (icon == nullptr) {
		*width = 0;
		*height = 0;
		return;
	}
	*width = icon->GetWidth();   // slot 31
	*height = icon->GetHeight(); // slot 32
}

// gamemd 0x642E80 ProgressScreenClass::GetTextSize(int *, int *) (?)
void ProgressScreenClass::GetTextSize(int * width, int * height)
{
	// A __fastcall: `width` in ECX, `height` in EDX.
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	*width = FifteenW(font);
	*height = font->LineHeight; // +0x1C
}

// gamemd 0x642EF0 ProgressScreenClass::GetRowSize(int *, int *, int, bool) const (?)
void ProgressScreenClass::GetRowSize(int * width, int * height, int rows, bool withIcon) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // unchecked
	int const frameHeight = frame.Height + 6;
	int iconWidth = 0;
	int iconHeight = 0;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0);
		if (icon != nullptr) {
			iconWidth = icon->GetWidth();
			iconHeight = icon->GetHeight();
		}
	}
	BitFont * const font = Drawing::GetFont();
	int const text = FifteenW(font);
	int const line = font->LineHeight;
	*width = text + iconWidth + 0x1A + frame.Width;
	int tall = iconHeight;
	if (frameHeight > tall) {
		tall = frameHeight;
	}
	*height = tall;
	if (tall <= line) {
		tall = line;
	}
	*height = tall;
	*width += 10;
	*height = tall + 4;
	if (rows > 1) {
		*height = (tall + 4) * rows;
	}
}

// gamemd 0x642FF0 ProgressScreenClass::GetRowTop(int, int, bool) const (?)
// (?) no caller in the executable.
int ProgressScreenClass::GetRowTop(int top, int row, bool withIcon) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // unchecked
	int const frameHeight = frame.Height + 6;
	int iconHeight = 0;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0);
		if (icon != nullptr) {
			icon->GetWidth(); // the answer is not used
			iconHeight = icon->GetHeight();
		}
	}
	BitFont * const font = Drawing::GetFont();
	FifteenW(font); // the width is not used
	int const line = font->LineHeight; // +0x1C
	int tall = iconHeight;
	if (frameHeight > tall) {
		tall = frameHeight;
	}
	if (tall <= line) {
		tall = line;
	}
	// imul and add, wrapping.
	return static_cast<int>(static_cast<unsigned>(tall + 4) * static_cast<unsigned>(row) + static_cast<unsigned>(top));
}

// gamemd 0x6430C0 ProgressScreenClass::GetFrameTop(bool) const (?)
int ProgressScreenClass::GetFrameTop(bool withIcon) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // 0x69E7E0, unchecked
	int const frameHeight = frame.Height + 6;
	int iconHeight = 0;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0); // 0x4E3560
		if (icon != nullptr) {
			icon->GetWidth(); // slot 0x7C, the answer is not used
			iconHeight = icon->GetHeight(); // slot 0x80
		}
	}
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	FifteenW(font); // the width is not used
	int tall = frameHeight;
	if (tall <= iconHeight) {
		tall = iconHeight;
	}
	if (tall <= font->LineHeight) { // +0x1C
		tall = font->LineHeight;
	}
	someSHP->GetFrameBounds(&frame, 0); // asked again
	return (tall - frame.Height - 2) / 2;
}

// gamemd 0x6431C0 ProgressScreenClass::GetIconTop(bool) const (?)
// gamemd 0x643230 ProgressScreenClass::GetIconTop(bool) const (?) (no function starts there: part of 0x6431C0)
int ProgressScreenClass::GetIconTop(bool withIcon) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // unchecked
	int const frameHeight = frame.Height + 6;
	int iconHeight = 0;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0);
		if (icon != nullptr) {
			icon->GetWidth(); // the answer is not used
			iconHeight = icon->GetHeight();
		}
	}
	BitFont * const font = Drawing::GetFont();
	FifteenW(font); // the width is not used
	int tall = iconHeight;
	if (tall < frameHeight) {
		tall = frameHeight;
	}
	if (tall <= font->LineHeight) {
		tall = font->LineHeight;
	}
	// The flag asked again, whatever `withIcon`.
	Surface * const icon = GDlgSupp::SideIcon(0);
	if (icon == nullptr) {
		return (tall + 4) / 2;
	}
	icon->GetWidth(); // the answer is not used
	return (tall + 4 - icon->GetHeight()) / 2;
}

// gamemd 0x6432C0 ProgressScreenClass::GetTextTop(bool) const (?)
// gamemd 0x6433A0 ProgressScreenClass::GetTextTop(bool) const (?) (no function starts there: part of 0x6432C0)
int ProgressScreenClass::GetTextTop(bool withIcon) const
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // unchecked
	int const frameHeight = frame.Height + 6;
	int iconHeight = 0;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0);
		if (icon != nullptr) {
			icon->GetWidth(); // the answer is not used
			iconHeight = icon->GetHeight();
		}
	}
	BitFont * const font = Drawing::GetFont();
	FifteenW(font); // the width is not used
	int tall = frameHeight;
	if (tall <= iconHeight) {
		tall = iconHeight;
	}
	if (tall <= font->LineHeight) {
		tall = font->LineHeight;
	}
	// The font and its fifteen 'W' asked again.
	BitFont * const again = Drawing::GetFont();
	FifteenW(again);
	return (tall + 4 - again->LineHeight) / 2;
}

// gamemd 0x6435B0 ProgressScreenClass::DrawFlag(int, int, BSurface *) (?)
void ProgressScreenClass::DrawFlag(int x, int y, Surface * flag)
{
	Surface * const first = GDlgSupp::SideIcon(0); // 0x4E3560
	int width = 0;
	int height = 0;
	if (first != nullptr) {
		width = first->GetWidth();
		height = first->GetHeight();
	}
	RectangleStruct place{x, y, width, height};
	// Magenta packed in line (sar and shl, the counts masked to five bits).
	unsigned const magenta = ((0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)) // 0x8A0DDC, 0x8A0DD8
		| ((0u >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))                  // 0x8A0DE4, 0x8A0DE0
		| ((0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));                  // 0x8A0DD4, 0x8A0DD0
	if (DSurface::Hidden != nullptr && !static_cast<DSurface *>(DSurface::Hidden)->IsSurfaceLost()) { // 0x88730C; 0x4BAFE0
		PCX::Instance.BlitToSurface(&place, DSurface::Hidden, flag, static_cast<unsigned short>(magenta)); // 0xAC4848; 0x6BA580
	}
}

// gamemd 0x643400 ProgressScreenClass::DrawBar(int, int, double, Surface *, ColorScheme *) (?)
void ProgressScreenClass::DrawBar(int x, int y, double share, Surface * surface, ColorScheme * scheme)
{
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0); // unchecked
	RectangleStruct outline{x + 3, y + 3, frame.Width, frame.Height};
	OwnerDraw::InsetRect(&outline, -3); // 0x72A9E0: grown by 3
	ConvertClass * drawer;
	if (scheme == nullptr) {
		scheme = ColorScheme::Find("DarkRed", 1); // 0x836ED8; 0x68CA50
		drawer = ShapeButtonClass::PalettePal;  // 0x87F6C4
	} else {
		drawer = scheme->LightConvert; // +0x30C
	}
	if (field_74 != 0) {
		drawer = reinterpret_cast<ConvertClass *>(field_74);
	}
	if (field_71 != 0) {
		// The outline in the scheme's colour, packed with the display's
		// shifts (the counts mod 32).
		// FIX ProgressBarNoScheme: the executable reads the scheme's colour
		// (+0x308) unchecked, through null when there is no "DarkRed"; this
		// draws no outline then.
		if (!Fixes::Enabled || scheme != nullptr) {
			HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
			ColorStruct rgb;
			hsv.ToRgb(&rgb); // 0x517440
			unsigned const color = ((static_cast<unsigned>(rgb.B) >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
				| ((static_cast<unsigned>(rgb.G) >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
				| ((static_cast<unsigned>(rgb.R) >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
			surface->DrawRect(&outline, color); // slot 22
		}
	}
	// The frame drawn from the bar's corner, clipped to the share of its
	// width (fild; fmul; _ftol).
	RectangleStruct const bar{x + 3, y + 3, FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(frame.Width), share)),
		frame.Height};
	Point2D const where{0, 0};
	CC_Draw_Shape(surface, drawer, someSHP, 0, &where, &bar, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
}

// gamemd 0x643670 ProgressScreenClass::DrawName(int, int, WideChar const *, ColorScheme *, int) (?)
void ProgressScreenClass::DrawName(int x, int y, WideChar const * name, ColorScheme * scheme, int width)
{
	BitFont * const font = Drawing::GetFont();
	int across = FifteenW(font);
	if (width != -1) {
		across = width;
	}
	RectangleStruct const clip{0, 0, x + across, y + font->LineHeight};
	Point2D const at{x, y};
	Point2D result;
	// The name is the format (a '%' in it is read as one, as in the
	// original).
	Fancy_Text_Print_Wide(&result, name, DSurface::Hidden, &clip, &at, scheme, nullptr, 0x19); // 0x4A61C0; 0x88730C
}

// gamemd 0x643720 ProgressScreenClass::DrawPlayer(ColorScheme *, WideChar const *, Point2D const *, int, bool) (?)
void ProgressScreenClass::DrawPlayer(ColorScheme * scheme, WideChar const * name, Point2D const * origin, int player,
	bool withIcon)
{
	// GetPlayerShare in line (the index unchecked).
	double const share = player < static_cast<signed char>(TotalPlayers)
		? FPU::Chop_Divide(PlayerProgresses[player], MainProgress)
		: MainProgress;
	int width = 0;
	int height = 0;
	GetRowSize(&width, &height, 1, withIcon); // 0x642EF0
	int const rowY = height * player + origin->Y;

	// The width the name gets: the row's, the frame, the flag and the line
	// (field_78 instead when set).
	RectangleStruct frame;
	someSHP->GetFrameBounds(&frame, 0);
	int iconWidth = 0;
	int iconHeight = 0;
	if (withIcon) {
		GetIconSize(&iconWidth, &iconHeight); // 0x642E40
	}
	int textWidth = 0;
	int lineHeight = 0;
	GetTextSize(&textWidth, &lineHeight); // 0x642E80
	int rowWidth = textWidth + iconWidth + frame.Width + 0x1A + 10;
	if (field_78 != -1) {
		rowWidth = field_78;
	}

	// The bar, centred down the row.
	someSHP->GetFrameBounds(&frame, 0);
	int cellWidth = 0;
	int cellHeight = 0;
	GetRowSize(&cellWidth, &cellHeight, 1, withIcon);
	int frameWidth = 0;
	int frameHeight = 0;
	GetFrameSize(&frameWidth, &frameHeight); // 0x642E00
	int const barX = origin->X + 5;
	int const barY = (cellHeight - frameHeight) / 2 + rowY; // toward zero
	int const flagX = origin->X + frame.Width + 0x15;
	int flagY = origin->Y;
	if (withIcon) {
		GetRowSize(&cellWidth, &cellHeight, 1, withIcon);
		GetIconSize(&iconWidth, &iconHeight);
		flagY = (cellHeight - iconHeight) / 2 + rowY;
	}
	int nameX = flagX;
	GetRowSize(&cellWidth, &cellHeight, 1, withIcon);
	GetTextSize(&textWidth, &lineHeight);
	int const nameOffset = (cellHeight - lineHeight) / 2;
	if (withIcon) {
		Surface * const icon = GDlgSupp::SideIcon(0);
		int flagWidth = 0;
		if (icon != nullptr) {
			flagWidth = icon->GetWidth();
			icon->GetHeight(); // asked, not used
		}
		nameX = flagWidth + 10 + flagX;
	}
	int const nameY = nameOffset + rowY;

	DrawBar(barX, barY, share, DSurface::Hidden, scheme); // 0x643400; 0x88730C

	if (withIcon) {
		// The node's country's flag; an observer's in a LAN or Internet
		// game (the country asked all the same). The index is unchecked.
		NodeNameType * const node = NodeNameType::Array.Items[player]; // 0xA8DA78
		int side = node->GetCountry(); // 0x696F10
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238
		if ((mode == 3 || mode == 4) && NodeNameType::Array.Items[player]->SpectatorFlag == 0xFFFFFFFFu) { // +0x6B
			side = -3;
		}
		Surface * const flag = GDlgSupp::SideIcon(side);
		if (flag != nullptr) {
			// The size of side 0's flag, not this one's.
			Surface * const first = GDlgSupp::SideIcon(0);
			int flagWidth = 0;
			int flagHeight = 0;
			if (first != nullptr) {
				flagWidth = first->GetWidth();
				flagHeight = first->GetHeight();
			}
			RectangleStruct place{flagX, flagY, flagWidth, flagHeight}; // 0x42E410
			unsigned const magenta = Drawing::RGB_To_Int(0xFF, 0, 0xFF); // 0x4355D0
			if (DSurface::Hidden != nullptr && !static_cast<DSurface *>(DSurface::Hidden)->IsSurfaceLost()) { // 0x4BAFE0
				PCX::Instance.BlitToSurface(&place, DSurface::Hidden, flag, static_cast<unsigned short>(magenta)); // 0x6BA580
			}
		}
	}

	DrawName(nameX, nameY, name, scheme, origin->X - nameX - 3 + rowWidth); // 0x643670
}

// gamemd 0x643AE0 ProgressScreenClass::Draw(int, int) (?)
void ProgressScreenClass::Draw(int x, int y)
{
	if (!field_60 || someSHP == nullptr) {
		return;
	}
	if (hWnd != nullptr) {
		void * const control = Platform::Get_Dialog_Item(hWnd, 0x639); // 0x7E14A8
		LTRBStruct rect; // what the stack held
		if constexpr (Fixes::Enabled) {
			// FIX ProgressDrawRectUnset: the executable reads its stack
			// (garbage C++ cannot reproduce) when GetWindowRect fails; this
			// makes the rectangle zero.
			rect = LTRBStruct{};
		}
		UI::GetDisplayRect(control, &rect); // 0x775690
		// GetPlayerShare(0) in line.
		double const share = static_cast<signed char>(TotalPlayers) > 0
			? FPU::Chop_Divide(PlayerProgresses[0], MainProgress)
			: MainProgress;
		DrawBar(rect.Left, rect.Top, share, DSurface::Alternate, nullptr); // 0x887310
		return;
	}
	Point2D at{x, y};
	if (x == -1 && y == -1) {
		at = Point2D{field_68, field_6C};
	}
	WideChar const * name = static_cast<WideChar const *>(PlayerStartSpot); // +0x50
	if (TotalPlayers == 1) {
		ColorScheme * scheme;
		if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
			if (name == nullptr) {
				name = EmptyName; // 0x887734
			}
			// GetSideScheme in line.
			scheme = ColorScheme::Find(PlayerSide == 0 ? "AlliedLoad" : "SovietLoad", 1); // 0x836EC0, 0x836EB4
			if constexpr (Library::Points) {
				// LIBRARY Alpha1 ThirdLoad: Yuri's side's own text colour.
				if (ColorScheme * const third = Library::Alpha1::Third_Load_Scheme(PlayerSide)) {
					scheme = third;
				}
				// Alpha2 FourthLoad (1.05): the fourth side's.
				if (ColorScheme * const fourth = Library::Alpha2::Fourth_Load_Scheme(PlayerSide)) {
					scheme = fourth;
				}
				// Gamma2 load screen colours (Ares 0.2): the campaign's.
				if (ColorScheme * const campaign = Library::Gamma1::Campaign_Load_Scheme()) {
					scheme = campaign;
				}
			}
		} else {
			if (name == nullptr) {
				name = NodeNameType::Array.Items[0]->Name; // 0xA8DA78; +0x00
			}
			scheme = GetPlayerScheme(0); // 0x642BB0
		}
		DrawPlayer(scheme, name, &at, 0, field_70 != 0); // 0x643720
	} else {
		// The count read back (signed) each turn.
		for (int i = 0; i < static_cast<signed char>(TotalPlayers); ++i) {
			ColorScheme * const scheme = GetPlayerScheme(i);
			DrawPlayer(scheme, NodeNameType::Array.Items[i]->Name, &at, i, field_70 != 0);
		}
	}
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
}

// gamemd 0x643C50 ProgressScreenClass::SetPlayerProgress(int, double, int, int)
void ProgressScreenClass::SetPlayerProgress(int player, double percent, int x, int y)
{
	// The mean percentage before (GetMeanShare in line, times 100, _ftol).
	int percents[2];
	percents[0] = FPU::Ftol(FPU::Chop_Multiply(GetMeanShare(), 100.0)); // 0x7E2AC0; 0x7C5F00
	double const before = PlayerProgresses[player];
	double const now = FPU::Chop_Multiply(FPU::Chop_Multiply(MainProgress, 0.01), percent); // 0x7E3808
	PlayerProgresses[player] = now;
	if (now > MainProgress) {
		PlayerProgresses[player] = MainProgress;
	}
	if (SameValue(before, PlayerProgresses[player])) {
		return;
	}
	percents[1] = FPU::Ftol(FPU::Chop_Multiply(GetMeanShare(), 100.0));
	if (LoadManager != nullptr && field_60) {
		// The second argument is the address of the two percentages, which
		// slot 0 does not read; 0 here.
		LoadManager->Receive_Notice(0x11AE, 0); // slot 0
	}
	(void)percents;
	if (hWnd != nullptr) {
		Platform::Send_Message(hWnd, 0xF, 0, 0); // WM_PAINT; 0x7E14A4
		return;
	}
	Draw(x, y); // 0x643AE0
}

// gamemd 0x643D60 ProgressScreenClass::AddPlayerProgress(int, double, int, int) (?)
// (?) no caller in the executable.
void ProgressScreenClass::AddPlayerProgress(int player, double percent, int x, int y)
{
	// The mean percentage before (GetMeanShare in line, times 100, _ftol).
	int percents[2];
	percents[0] = FPU::Ftol(FPU::Chop_Multiply(GetMeanShare(), 100.0)); // 0x7E2AC0; 0x7C5F00
	double const before = PlayerProgresses[player];
	double const now = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(MainProgress, 0.01), percent), before); // 0x7E3808
	PlayerProgresses[player] = now;
	if (now > MainProgress) {
		PlayerProgresses[player] = MainProgress;
	}
	if (!SameValue(before, PlayerProgresses[player])) {
		if (hWnd != nullptr) {
			Platform::Send_Message(hWnd, 0xF, 0, 0); // WM_PAINT; 0x7E14A4
		} else {
			Draw(x, y); // 0x643AE0
		}
	}
	percents[1] = FPU::Ftol(FPU::Chop_Multiply(GetMeanShare(), 100.0));
	if (LoadManager != nullptr) {
		// The second argument is the address of the two percentages, which
		// slot 0 does not read; 0 here.
		LoadManager->Receive_Notice(0x11AE, 0); // slot 0
	}
	(void)percents;
}

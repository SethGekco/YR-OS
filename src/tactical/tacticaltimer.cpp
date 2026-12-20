#include "tactical/tacticalclass.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "platform/wprintf.h"

#include <cstdarg>
#include <cstddef>
#include <string>

namespace {

// swprintf (0x7CA564) into a 256-character buffer of the original's
// stack; unbounded there, cut at 255 characters here.
void Format(WideChar (&out)[256], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 256, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x6D4B50 TacticalClass::DrawTimer(int, ColorScheme *, int, wchar_t *, unsigned long long *, bool *)
void TacticalClass::DrawTimer(int index, ColorScheme * scheme, int seconds, WideChar const * text,
	unsigned long long * blinkTimer, bool * blinkState)
{
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	// The original measures with the font unchecked; without one nothing
	// is done here.
	if (font == nullptr) {
		return;
	}
	int const hours = seconds / 60 / 60;
	int const minutes = seconds / 60 % 60;
	int const secs = seconds % 60;

	// The original also formats the label and the time into one buffer
	// ("%s  %d:%02d:%02d" or "%s  %02d:%02d") that it never reads; that
	// is left out here.
	WideChar label[256];
	WideChar time[256];
	if (hours != 0) {
		Format(label, u"%s  ", text);                          // 0x842ACC
		Format(time, u"%d:%02d:%02d", hours, minutes, secs);  // 0x842AB0
	} else {
		Format(label, u"%s  ", text);                          // 0x842ACC
		Format(time, u"%02d:%02d", minutes, secs);            // 0x842A80
	}
	// LIBRARY Delta6 SuperWeaponTimer.Percentage=, ShowTimer.Percentage=
	// (Phobos 0.5): a superweapon's charge in percent in place of the time
	// ("%%" twice over: the text is formatted again when it is printed).
	// It is measured as it is printed, with one '%'.
	WideChar printed[256];
	bool const percent = Library::Points && Library::Delta6::Timer_Percent_Now() >= 0;
	if (percent) {
		Format(time, u"%d%%%%", Library::Delta6::Timer_Percent_Now());
		Format(printed, u"%d%%", Library::Delta6::Timer_Percent_Now());
	}
	int width = 0;
	font->GetTextDimension(percent ? printed : time, &width, nullptr, DSurface::ViewBounds.Width); // 0x886FA8

	ColorScheme * timeScheme = scheme;
	if (seconds == 0 && blinkTimer != nullptr && blinkState != nullptr) {
		if (Game::AudioGetTime() >= *blinkTimer) {
			*blinkTimer = Game::AudioGetTime() + 1000;
			*blinkState = !*blinkState;
		}
		if (*blinkState) {
			// Items[5] read unchecked in the original; a shorter list keeps
			// the scheme here.
			if (ColorScheme::Array.Count > 5) {
				// LIBRARY Delta4 TimerBlinkColorScheme= (Phobos 0.4).
				timeScheme = Library::Points ? Library::Delta4::Timer_Blink(ColorScheme::Array.Items[5])
											 : ColorScheme::Array.Items[5]; // 0xB054D4 + 0x14
			}
		}
	}

	Surface * const surface = DSurface::Composite; // 0x88731C
	// Called through unchecked in the original.
	if (surface == nullptr) {
		return;
	}
	int const top = DSurface::ViewBounds.Height - (font->LineHeight + 2) * (index + 1); // 0x886FAC, +0x1C
	// The two buffers are handed on as formats (a '%' in the label is
	// formatted a second time, with no arguments, as in the original).
	Point2D where;
	RectangleStruct whole;
	Point2D const labelAt{DSurface::ViewBounds.Width - width - 3, top};
	Fancy_Text_Print_Wide(&where, label, surface, surface->GetRect(&whole), &labelAt, scheme, nullptr, 0x4618);
	Point2D const timeAt{DSurface::ViewBounds.Width - 3, top};
	Fancy_Text_Print_Wide(&where, time, surface, surface->GetRect(&whole), &timeAt, timeScheme, nullptr, 0x4618);
}

SHPStruct * FileSystem::GRFXTXT_SHP = nullptr;        // 0xA8F794
ConvertClass * FileSystem::GRFXTXT_Convert = nullptr; // 0xA8F798

// gamemd 0x6D4E20 TacticalClass::DrawScreenText(wchar_t const *) (?)
void TacticalClass::DrawScreenText(WideChar const * text)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	auto const length = [](WideChar const * from) { // wcslen (0x7CA405)
		return std::char_traits<WideChar>::length(from);
	};
	if ((text == nullptr || length(text) == 0) && EndGameGraphicsFrame == -1) { // +0xA4
		return;
	}
	if (!DSurface::Composite->IsDSurface()) { // 0x88731C; slot 33
		return;
	}
	int const frame = EndGameGraphicsFrame;
	// LIBRARY Gamma6 [Side] GraphicalText.Image=, .Palette= (Ares 0.7).
	SHPStruct * const shape
		= Library::Points ? Library::Gamma6::Text_Shape(FileSystem::GRFXTXT_SHP) : FileSystem::GRFXTXT_SHP;
	ConvertClass * const convert
		= Library::Points ? Library::Gamma6::Text_Convert(FileSystem::GRFXTXT_Convert) : FileSystem::GRFXTXT_Convert;
	if (frame != -1 && convert != nullptr && shape != nullptr && frame < shape->Frames) { // +0x06
		Point2D const where{(DSurface::ViewBounds.Width - shape->Width) / 2,   // 0x886FA8; +0x02
			(DSurface::ViewBounds.Height - shape->Height) / 2};               // 0x886FAC; +0x04
		CC_Draw_Shape(DSurface::Composite, convert, shape, frame, &where, &DSurface::ViewBounds,
			0, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0); // 0x4AED70
		return;
	}
	if (text == nullptr || length(text) == 0) {
		return;
	}
	RectangleStruct const view = DSurface::ViewBounds; // 0x886FA0
	// White in the display's packing (RGB_To_Int(255, 255, 255) in line).
	unsigned const white = (0xFFu >> (Drawing::BlueShiftRight & 0x1F)) << (Drawing::BlueShiftLeft & 0x1F)
		| (0xFFu >> (Drawing::GreenShiftRight & 0x1F)) << (Drawing::GreenShiftLeft & 0x1F)
		| (0xFFu >> (Drawing::RedShiftRight & 0x1F)) << (Drawing::RedShiftLeft & 0x1F);
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height, view.Width); // 0x433CF0
	int const x = (view.Width - width) / 2 + view.X;
	int const y = (view.Height - height) / 2 + view.Y;
	LTRBStruct const bounds{view.X, view.Y, view.X + view.Width, view.Y + view.Height};
	font->SetField41(true);                                   // 0x433C90
	font->SetBounds(&bounds);                                 // 0x433CA0
	font->SetColor(static_cast<unsigned short>(white));      // 0x433C70
	BitText::Instance.Print(font, DSurface::Composite, text, x, y, 0, 0); // 0x89C4B8; 0x434B90
}

// gamemd 0x6DC4C0 Point2D::operator-=(Point2D const &) (?)
Point2D & operator-=(Point2D & left, Point2D const & right)
{
	left.X -= right.X;
	left.Y -= right.Y;
	return left; // mov eax, ecx
}

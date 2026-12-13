#include "ui/progressscreenclass.h"

#include "bitfont/bitfont.h"
#include "color/colorscheme.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "text/convert.h"
#include "ui/loadprogressmanager.h"
#include "ui/gdlgsupp.h"
#include "ui/titlepicture.h"

// gamemd 0x642980 ProgressScreenClass::Instance initializer (?)
// gamemd 0x6429A0 ProgressScreenClass::Instance exit routine (?)
// The constructor, then the exit-time destructor 0x6429A0 (the destructor
// inlined on the instance) registered with atexit.
ProgressScreenClass ProgressScreenClass::Instance; // 0xAC4F58

// gamemd 0x6429E0 ProgressScreenClass::ProgressScreenClass() (?)
ProgressScreenClass::ProgressScreenClass()
{
	MainProgress = 0.0;      // +0x48 (both words)
	PlayerStartSpot = nullptr; // +0x50
	someSHP = nullptr;       // +0x54
	field_58 = false;
	field_5C = nullptr;
	field_60 = false;
	TotalPlayers = 0;        // +0x61
	field_62 = 0;
	hWnd = nullptr;          // +0x64
	field_68 = 0;
	field_6C = 0;
	field_78 = -1;
	PlayerSide = -1;         // +0x80
	field_70 = 0;
	field_7C = 0;
	// The vtable, then the sixteen words of the eight progresses (rep stosd).
	for (double & progress : PlayerProgresses) {
		progress = 0.0;
	}
}

// gamemd 0x642A30 ProgressScreenClass::~ProgressScreenClass() (?)
ProgressScreenClass::~ProgressScreenClass()
{
	if (field_58) { // +0x58
		::operator delete(someSHP);
		field_58 = false;
	}
	someSHP = nullptr;
}

// gamemd 0x643E80 ProgressScreenClass::Attach_Sink(INoticeSink *) (?)
void ProgressScreenClass::Attach_Sink(INoticeSink * sink)
{
	LoadManager = static_cast<LoadProgressManager *>(sink); // +0x04
}

// gamemd 0x642A60 ProgressScreenClass::Start(double, char, HWND) (?)
void ProgressScreenClass::Start(double total, char players, void * window)
{
	MainProgress = total; // +0x48
	TotalPlayers = players; // +0x61
	// The count is read back (signed) on each turn.
	for (int i = 0; i < static_cast<signed char>(TotalPlayers); ++i) {
		PlayerProgresses[i] = 0.0;
	}
	field_60 = true;
	if (window == nullptr) {
		// No window: the hidden surface is cleared and hWnd kept.
		DSurface::Hidden->Fill(0); // 0x88730C, slot 6
	} else {
		hWnd = window; // +0x64
	}
	PlayerStartSpot = nullptr; // +0x50
	field_7C = -1;
}

// gamemd 0x642AD0 ProgressScreenClass::Stop() (?)
void ProgressScreenClass::Stop()
{
	field_60 = false;
}

// gamemd 0x642AE0 ProgressScreenClass::FreeShape() (?)
void ProgressScreenClass::FreeShape()
{
	if (field_58) {
		::operator delete(someSHP); // +0x54
		field_58 = false;
	}
	someSHP = nullptr;
}

// gamemd 0x642B10 ProgressScreenClass::SetSide(int side)
void ProgressScreenClass::SetSide(int side)
{
	PlayerSide = side;
}

// gamemd 0x642B20 ProgressScreenClass::GetSide() const
int ProgressScreenClass::GetSide() const
{
	return PlayerSide;
}

// gamemd 0x642B30 ProgressScreenClass::GetSideScheme() const (?)
ColorScheme * ProgressScreenClass::GetSideScheme() const
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 ThirdLoad: Yuri's side's own text colour.
		if (ColorScheme * const third = Library::Alpha1::Third_Load_Scheme(PlayerSide)) {
			return third;
		}
		// Alpha2 FourthLoad (1.05): the fourth side's.
		if (ColorScheme * const fourth = Library::Alpha2::Fourth_Load_Scheme(PlayerSide)) {
			return fourth;
		}
		// Gamma1 LoadScreenText.Color= (Ares 0.1): any side's own.
		if (ColorScheme * const own = Library::Gamma1::Load_Scheme(PlayerSide)) {
			return own;
		}
	}
	return ColorScheme::Find(PlayerSide == 0 ? "AlliedLoad" : "SovietLoad", 1); // 0x836EC0, 0x836EB4
}

// gamemd 0x642B60 ProgressScreenClass::GetLocalScheme() const (?)
ColorScheme * ProgressScreenClass::GetLocalScheme() const
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if ((mode == 3 || mode == 4) && NodeNameType::Array.Items[0]->SpectatorFlag == 0xFFFFFFFFu) { // 0xA8DA78; +0x6B
		return ColorScheme::Find("LightGrey", 1); // 0x836ECC
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 ThirdLoad: Yuri's side's own text colour.
		if (ColorScheme * const third = Library::Alpha1::Third_Load_Scheme(PlayerSide)) {
			return third;
		}
		// Alpha2 FourthLoad (1.05): the fourth side's.
		if (ColorScheme * const fourth = Library::Alpha2::Fourth_Load_Scheme(PlayerSide)) {
			return fourth;
		}
		// Gamma1 LoadScreenText.Color= (Ares 0.1): any side's own.
		if (ColorScheme * const own = Library::Gamma1::Load_Scheme(PlayerSide)) {
			return own;
		}
	}
	return ColorScheme::Find(PlayerSide == 0 ? "AlliedLoad" : "SovietLoad", 1);
}

// gamemd 0x642BB0 ProgressScreenClass::GetPlayerScheme(int) const (?)
ColorScheme * ProgressScreenClass::GetPlayerScheme(int player) const
{
	int const mode = SessionClass::Instance.GameMode;
	if ((mode == 3 || mode == 4) && NodeNameType::Array.Items[player]->SpectatorFlag == 0xFFFFFFFFu) {
		return ColorScheme::Array.Items[PlayerColorToColorScheme(-2)]; // 0x69A310; 0xB054D4
	}
	if (player < 0 || player >= 8) {
		return nullptr;
	}
	int const color = NodeNameType::Array.Items[player]->GetColor(); // 0x696F20
	return ColorScheme::Array.Items[PlayerColorToColorScheme(color)];
}

// gamemd 0x642C20 ProgressScreenClass::LoadShape(char const *, char const *, int)
void ProgressScreenClass::LoadShape(char const * shapeName, char const * backgroundName, std::intptr_t value)
{
	if (shapeName == nullptr) {
		return;
	}
	// FreeShape in line, behind a test of the pointer.
	if (someSHP != nullptr) {
		if (field_58) {
			::operator delete(someSHP); // 0x7C8B3D
			field_58 = false;
		}
		someSHP = nullptr;
	}
	someSHP = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(shapeName, field_58)); // 0x4A38D0
	if (someSHP == nullptr) {
		return;
	}
	if (backgroundName != nullptr) {
		field_5C = backgroundName;
		Load_Title_Picture(backgroundName, false); // 0x52FF90
	}
	field_74 = value;
}

// gamemd 0x642C80 ProgressScreenClass::SetLayout(int, int, void *, char, char) (?)
void ProgressScreenClass::SetLayout(int x, int y, void * startSpot, char withIcons, char flag71)
{
	if (x == -1 && y == -1) {
		int const players = static_cast<signed char>(TotalPlayers); // movsx
		// The shape is not checked: the callers load it first.
		RectangleStruct frame;
		someSHP->GetFrameBounds(&frame, 0); // 0x69E7E0
		int const frameHeight = frame.Height + 6;
		int iconWidth = 0;
		int iconHeight = 0;
		if (withIcons != 0) {
			Surface * const icon = GDlgSupp::SideIcon(0); // 0x4E3560
			if (icon != nullptr) {
				iconWidth = icon->GetWidth();   // slot 31
				iconHeight = icon->GetHeight(); // slot 32
			}
		}
		BitFont * const font = Drawing::GetFont(); // 0x4A60D0 (ECX 0x46 is not read)
		// Fifteen of the first character of "W" (0x8258C0) through the
		// conversion ring, one call each.
		WideChar line[16];
		for (int i = 0; i < 15; ++i) {
			line[i] = *CharToWideRing("W"); // 0x735120
		}
		line[15] = 0;
		int const width = font->GetTextWidth(line, 0) + iconWidth + frame.Width + 0x1A + 0x0A; // 0x433ED0
		int height = iconHeight;
		if (frameHeight > height) {
			height = frameHeight;
		}
		if (height <= font->LineHeight) { // +0x1C
			height = font->LineHeight;
		}
		height += 4;
		if (players > 1) {
			height = players * height;
		}
		RectangleStruct view;
		TacticalClass::ViewBounds(&view); // 0x72AD20
		field_68 = (view.Width - width) / 2;   // cdq / sub / sar: toward zero
		field_6C = (view.Height - height) / 2;
	} else {
		field_68 = x;
		field_6C = y;
	}
	PlayerStartSpot = startSpot; // +0x50
	field_70 = withIcons;
	field_71 = flag71;
}

// gamemd 0x642DF0 ProgressScreenClass::SetField78(int) (?)
void ProgressScreenClass::SetField78(int value)
{
	field_78 = value;
}

// gamemd 0x643E60 ProgressScreenClass::HasWindow() const (?)
bool ProgressScreenClass::HasWindow() const
{
	return hWnd != nullptr;
}

// gamemd 0x643E70 ProgressScreenClass::ClearWindow() (?)
void ProgressScreenClass::ClearWindow()
{
	hWnd = nullptr;
}

// gamemd 0x643E90 ProgressScreenClass::GetPlayerShare(int) const (?)
double ProgressScreenClass::GetPlayerShare(int player) const
{
	// movsx: a count above 127 reads negative and no player is below it.
	if (player < static_cast<signed char>(TotalPlayers)) {
		return FPU::Chop_Divide(PlayerProgresses[player], MainProgress);
	}
	return MainProgress;
}

// gamemd 0x6433D0 ProgressScreenClass::GetMeanShare() const (?)
double ProgressScreenClass::GetMeanShare() const
{
	int const count = static_cast<signed char>(TotalPlayers);
	double sum = 0.0; // 0x7E2800
	for (int i = 0; i < count; ++i) {
		sum = FPU::Chop_Add(sum, PlayerProgresses[i]);
	}
	// fidiv by the count, then fdiv by the whole.
	return FPU::Chop_Divide(FPU::Chop_Divide(sum, static_cast<double>(count)), MainProgress);
}

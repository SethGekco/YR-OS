#include "ui/progressscreenclass.h"

#include "color/colorscheme.h"
#include "convert/colorscheme.h"
#include "graphics/surface.h"
#include "runtime/fpu.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

// gamemd 0x642980 ProgressScreenClass::Instance initializer (?)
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
	field_5C = 0;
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

// gamemd 0x643E80 ProgressScreenClass::SetLoadManager(LoadProgressManager *) (?)
void ProgressScreenClass::SetLoadManager(LoadProgressManager * manager)
{
	LoadManager = manager; // +0x04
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
	return ColorScheme::Find(PlayerSide == 0 ? "AlliedLoad" : "SovietLoad", 1); // 0x836EC0, 0x836EB4
}

// gamemd 0x642B60 ProgressScreenClass::GetLocalScheme() const (?)
ColorScheme * ProgressScreenClass::GetLocalScheme() const
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if ((mode == 3 || mode == 4) && NodeNameType::Array.Items[0]->SpectatorFlag == 0xFFFFFFFFu) { // 0xA8DA78; +0x6B
		return ColorScheme::Find("LightGrey", 1); // 0x836ECC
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

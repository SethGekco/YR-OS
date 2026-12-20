#include "display/displayclass.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "library/library.h"
#include "library/performancegpu.h"
#include "map/mouseclass.h"
#include "platform/sleep.h"
#include "platform/windowops.h"
#include "runtime/fpu.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <bit>
#include <cstdint>

GadgetClass * DisplayClass::Buttons = nullptr; // 0xA8EF54

#include "display/displaytacticalclass.h"

// gamemd 0x4A8930 DisplayClass::Init_IO()
void DisplayClass::Init_IO()
{
	GScreenInitIO(); // 0x4F42E0
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	DisplayTacticalClass::Instance.LinkClass::Zap(); // 0x5565F0 on 0x8A06F8
	AddButton(&DisplayTacticalClass::Instance);       // slot 12 (+0x30)
}

// gamemd 0x4F43F0 GScreenClass::IsButtonListed(GadgetClass *) (?)
bool DisplayClass::IsButtonListed(GadgetClass * gadget)
{
	return gadget->HeadOfList() == Buttons; // slot 6
}

// gamemd 0x4F4410 GScreenClass::AddButton(GadgetClass *)
bool DisplayClass::AddButton(GadgetClass * gadget)
{
	if (IsButtonListed(gadget)) { // slot 11, called through the vtable
		return false;
	}
	if (Buttons != nullptr) {
		gadget->AddTail(*Buttons); // slot 4; its result is dropped
		return true;
	}
	Buttons = gadget;
	return true;
}

// gamemd 0x4F4450 GScreenClass::RemoveButton(GadgetClass *)
bool DisplayClass::RemoveButton(GadgetClass * gadget)
{
	if (!IsButtonListed(gadget)) {
		return false;
	}
	Buttons = static_cast<GadgetClass *>(gadget->Remove()); // slot 9
	return true;
}

bool & DisplayClass::KeepBottomStrip = MouseClass::Instance.unknown_byte_5546; // 0x884D2E, +0x5546
RectangleStruct * DisplayClass::BottomStripRect = nullptr; // 0xB0FC58

// gamemd 0x4F4780 GScreenClass::UpdatePrimarySurface(bool, Surface *, RectangleStruct *)
void DisplayClass::UpdatePrimarySurface(bool mouseCaptured, Surface * surface, RectangleStruct * rect)
{
	RectangleStruct whole;
	if (rect == nullptr) {
		rect = surface->GetRect(&whole); // slot 30
	}
	LTRBStruct client;
	if (Platform::Get_Client_Rect(Game::hWnd, &client) == 0) { // 0xB73550; 0x7E14C4
		return;
	}
	Point2D corner{client.Left, client.Top};
	if (Platform::Client_To_Screen(Game::hWnd, &corner) == 0) { // 0x7E14B8
		return;
	}

	// Where on the screen: the client corner, the surface's size.
	int const height = surface->GetHeight(); // slot 32
	int const width = surface->GetWidth();   // slot 31
	RectangleStruct screen{corner.X, corner.Y, width, height};
	int const shakeX = MapClass::Instance.ScreenShakeX; // 0x87F7EC
	int const shakeY = MapClass::Instance.ScreenShakeY; // 0x87F7F0
	// A shake to the right or down moves the picture and shortens it; one
	// to the left or up only shortens it (the source moves instead).
	if (shakeX > 0) {
		screen.X += shakeX;
		screen.Width -= shakeX;
	} else if (shakeX < 0) {
		screen.Width += shakeX;
	}
	if (shakeY > 0) {
		screen.Y = corner.Y + shakeY;
		screen.Height -= shakeY;
	} else if (shakeY < 0) {
		screen.Height += shakeY;
	}
	if (!GameOptionsClass::Instance.SidebarMode && !Unsorted::ArmageddonMode) { // 0xA8EB7C (+0x1C); 0xA8ED6B
		// The window's room beside the picture, up to the sidebar surface's
		// width (asked again for the answer, as the executable does).
		int const room = DSurface::WindowBounds.Width - screen.Width; // 0x886FB8
		int shift = DSurface::Sidebar->GetWidth() < room ? DSurface::Sidebar->GetWidth() : room; // 0x887300
		if (shift < 1) {
			shift = 0;
		}
		screen.X += shift;
	}

	// What of the surface: `rect`, no larger than the screen's part; for a
	// zoomed view the middle 1/zoom of the surface (x87 doubles, chopped).
	RectangleStruct source = *rect;
	TacticalClass const * const tactical = TacticalClass::Instance; // 0x887324
	if (tactical == nullptr || std::bit_cast<std::uint64_t>(tactical->ZoomInFactor) == 0x3FF0000000000000ull) { // +0xC0 (its bits against 1.0)
		if (source.Width >= screen.Width) {
			source.Width = screen.Width;
		}
		if (source.Height >= screen.Height) {
			source.Height = screen.Height;
		}
	} else {
		double const across = static_cast<double>(surface->GetWidth());
		double const down = static_cast<double>(surface->GetHeight());
		double const zoomedAcross = FPU::Chop_Divide(across, tactical->ZoomInFactor);
		int const left = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(across, zoomedAcross), 0.5)); // 0x7E1738
		double const zoomedDown = FPU::Chop_Divide(down, tactical->ZoomInFactor);
		int const top = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(down, zoomedDown), 0.5));
		source = RectangleStruct{left, top, FPU::Ftol(zoomedAcross), FPU::Ftol(zoomedDown)};
	}
	if (shakeY < 0) {
		source.Y -= shakeY;
	}
	if (shakeX < 0) {
		source.X -= shakeX;
	}

	if (Unsorted::TacticalActive) { // 0xA8E378
		bool const tip = ToolTipManager::GameInstance != nullptr && ToolTipManager::GameInstance->IsToolTipShowing(); // 0x887368; 0x724C00
		if (!KeepBottomStrip && shakeY == 0 && !tip) {
			screen.Height -= BottomStripRect->Height; // +0xC
			source.Height -= BottomStripRect->Height;
		}
	}

	// The strips the shake uncovers are filled black.
	Surface * const primary = DSurface::Primary; // 0x887308
	if (shakeX != 0) {
		RectangleStruct gap;
		gap.Y = corner.Y;
		gap.Width = shakeX < 0 ? -shakeX : shakeX;
		gap.Height = surface->GetHeight() - BottomStripRect->Height;
		gap.X = shakeX < 0 ? screen.X + screen.Width : screen.X - shakeX;
		RectangleStruct all;
		primary->FillRectEx(*primary->GetRect(&all), gap, 0); // slot 30; slot 4
	}
	if (shakeY != 0) {
		RectangleStruct gap;
		gap.X = corner.X;
		gap.Width = surface->GetWidth();
		gap.Height = shakeY < 0 ? -shakeY : shakeY;
		gap.Y = shakeY < 0 ? screen.Y + screen.Height : screen.Y - shakeY;
		RectangleStruct all;
		primary->FillRectEx(*primary->GetRect(&all), gap, 0);
	}

	if (mouseCaptured && WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->func_3C(surface, false); // slot 15
	}
	primary->CopyFromPart(&screen, surface, &source, false, Unsorted::WSDialogCount == 0); // slot 2; 0xA8ED8C
	if constexpr (Library::Points) {
		// LIBRARY Performance (YR OS's own) LaserGlow=: the beams' glow
		// goes to the screen with the picture (the stand-in's surfaces
		// are copied by hand here, not by its Blt).
		Library::Performance::Laser_Shown(surface, source, screen);
	}
	if (mouseCaptured && WWMouseClass::Instance != nullptr) {
		Platform::Sleep_For(50); // 0x7E11F0
		WWMouseClass::Instance->func_40(surface, false); // slot 16
	}
}

// gamemd 0x4F45B0 GScreenClass::vt_entry_44()
void DisplayClass::vt_entry_44()
{
	if (!ChronoScreenEffect::DrawingSnapshot) { // 0xA9FA94
		UpdatePrimarySurface(false, DSurface::Composite, nullptr); // 0x88731C
		ChronoScreenEffect::DrawingSnapshot = false;
	}
}

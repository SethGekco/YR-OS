// The loading screen's manager (wave 17a, shell pass): the instance's
// making and freeing, the layout, the archives and palettes, and the text
// helpers the drawing code (0x552D60, not converted) calls.
#include "ui/loadprogressmanager.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/ownerdraw.h"

#include <new>

LoadProgressManager * LoadProgressManager::Instance = nullptr; // 0xABC9BC

namespace {

bool InCampaign()
{
	return SessionClass::Instance.GameMode == 0; // 0xA8B238
}

// The frame's size: 640 by 480 at a width of 640, else 800 by 600 (the
// constants at 0x7F5BE0, 0x7F5BE4, 0x7F5BEC and 0x7F5BF0).
int FrameWidth()
{
	return Drawing::RenderWidth == 640 ? 640 : 800; // 0x8A00A4
}

int FrameHeight()
{
	return Drawing::RenderWidth == 640 ? 480 : 600;
}

// The bytes of `pixel` (its low word) as the display packs a component:
// shifted right by `down`, then left by `up` within a byte (counts taken
// modulo 32, as the shift instructions take them).
unsigned Component(unsigned pixel, int down, int up)
{
	unsigned const word = (pixel & 0xFFFFu) >> (static_cast<unsigned>(down) & 31u);
	return (word << (static_cast<unsigned>(up) & 31u)) & 0xFFu;
}

} // namespace

// The function at 0x552AD0 is not in the ledger's function list; it is
// converted here from the disassembly (the constructor; Make_Instance has
// it inline) without a marker.
LoadProgressManager::LoadProgressManager() = default;

// gamemd 0x552A40 LoadProgressManager::LoadProgressManager()
void LoadProgressManager::Make_Instance()
{
	if (Instance != nullptr) {
		return;
	}
	// operator new(0x64) (0x7C8E17), then the constructor's body inline.
	Instance = GameNew<LoadProgressManager>();
}

// gamemd 0x552AA0 LoadProgressManager::~LoadProgressManager()
void LoadProgressManager::Delete_Instance()
{
	// The destructor (0x554370), then YRMemory::Deallocate (0x7C8B3D).
	delete Instance;
	Instance = nullptr;
}

// The function at 0x554370 is in the ledger's function list as
// FUN_00554370; it is the destructor's body (Delete_Instance calls it).
// gamemd 0x554370 LoadProgressManager::~LoadProgressManager() (?)
LoadProgressManager::~LoadProgressManager()
{
	if (TitleBarSHP_loaded && TitleBarSHP != nullptr) { // +0x50, +0x44
		::operator delete(TitleBarSHP); // 0x7C8B3D
	}
	TitleBarSHP = nullptr;
	if (LoadScreenSHP_loaded && LoadScreenSHP != nullptr) { // +0x51, +0x48
		::operator delete(LoadScreenSHP);
	}
	LoadScreenSHP = nullptr;
	if (LoadBarSHP_loaded && LoadBarSHP != nullptr) { // +0x52, +0x4C
		::operator delete(LoadBarSHP);
	}
	LoadBarSHP = nullptr;
	OwnerDraw::ReleaseLoadScreenPalettes();       // 0x72B460
	OwnerDraw::ReleaseLoadScreenPlayerPalettes(); // 0x72B870
	if (field_4 != nullptr) {
		delete field_4; // slot 0 with 1
		field_4 = nullptr;
	}
	if (field_8 != nullptr) {
		delete field_8;
		field_8 = nullptr;
	}
	if (ProgressSurface != nullptr) {
		delete ProgressSurface;
	}
	ProgressSurface = nullptr;
}

// The function at 0x554400 is not in the ledger's function list; it is
// converted here from the disassembly (slot 0 of vtable 0x7ECF64) without
// a marker.
bool LoadProgressManager::vt_entry_00(int message, int)
{
	if (message != 0x11AE) {
		return false;
	}
	if (ProgressSurface != nullptr) {
		DSurface::Hidden->CopyFromWhole(ProgressSurface, false, true); // 0x88730C; slot 1
	}
	return true;
}

// The function at 0x552B10 is in the ledger's function list as
// FUN_00552B10, as are the others of this file named by behavior.
// gamemd 0x552B10 LoadProgressManager::Layout() (?)
void LoadProgressManager::Layout()
{
	int const width = FrameWidth();
	if (InCampaign()) {
		int const middle = FrameHeight() - 0x50;
		int const x = (Drawing::RenderWidth - width) / 2;
		int const y = (Drawing::RenderHeight - middle - 0x50) / 2; // 0x8A00A8
		TitleBarRect = RectangleStruct{x, y, width, 0x28};
		LoadBarSHPRect = RectangleStruct{x, y + 0x28, width, middle};
		LoadScreenSHPRect = RectangleStruct{x, y + 0x28 + middle, width, 0x28};
		return;
	}
	int const height = FrameHeight();
	LoadBarSHPRect.Width = width;
	LoadBarSHPRect.Height = height;
	LoadBarSHPRect.Y = (Drawing::RenderHeight - height) / 2;
	LoadBarSHPRect.X = (Drawing::RenderWidth - width) / 2;
}

// gamemd 0x552BE0 LoadProgressManager::BarPosition(Point2D*) (?)
Point2D * LoadProgressManager::BarPosition(Point2D * result) const
{
	bool const narrow = Drawing::RenderWidth == 640; // against 0x7F5BE0
	if (InCampaign()) {
		result->X = LoadScreenSHPRect.X + (narrow ? 0x54 : 0xA4); // +0x2C
		result->Y = LoadScreenSHPRect.Y + 7;                      // +0x30
		return result;
	}
	Point2D corner;
	Point2D const frame{LoadBarSHPRect.X, LoadBarSHPRect.Y}; // +0x1C
	OwnerDraw::CopyPoint(&corner, &frame); // 0x72A9C0
	result->X = corner.X + (narrow ? 0xC : 0x10);
	result->Y = corner.Y + (narrow ? 0x100 : 0x141);
	return result;
}

// gamemd 0x552C90 LoadProgressManager::BarLimit() (?)
int LoadProgressManager::BarLimit() const
{
	if (InCampaign()) {
		return -1;
	}
	return Drawing::RenderWidth != 640 ? 0x196 : 0x146;
}

// gamemd 0x552CC0 LoadProgressManager::LoadArchives() (?)
void LoadProgressManager::LoadArchives()
{
	if (field_8 == nullptr) {
		Report_Video_Check(" loadmd.MIX"); // 0x8298D0; 0x4A4AC0
		// operator new(0x28), then the constructor (0x5B3C20).
		field_8 = GameNew<MixFileClass>("LOADMD.MIX", &MixFileClass::ArchiveKey); // 0x8298C4; 0x886980
		if (field_8 == nullptr) {
			return;
		}
	}
	if (field_4 == nullptr) {
		field_4 = GameNew<MixFileClass>("LOAD.MIX", &MixFileClass::ArchiveKey); // 0x8298B8
		if (field_4 == nullptr) {
			return;
		}
	}
	if (InCampaign()) {
		OwnerDraw::LoadLoadScreenPalettes(ScenarioClass::Instance->PlayerSideIndex); // 0xA8B230 +0x34B8; 0x72B3E0
		return;
	}
	int const country = NodeNameType::Array.Items[0]->GetCountry(); // 0xA8DA78; 0x696F10
	OwnerDraw::LoadLoadScreenPlayerPalette(country); // 0x72B530
}

// gamemd 0x554100 LoadProgressManager::CentrePoint(Point2D*) (?)
void LoadProgressManager::CentrePoint(Point2D * point)
{
	if (Drawing::RenderWidth < 800) { // against 0x7F5BE4
		return;
	}
	int const down = (Drawing::RenderHeight - 600) / 2; // 0x7F5BF0
	point->X += (Drawing::RenderWidth - 800) / 2;
	point->Y += down;
}

// gamemd 0x554150 LoadProgressManager::TextBoxRect(RectangleStruct*) (?)
RectangleStruct * LoadProgressManager::TextBoxRect(RectangleStruct * result)
{
	bool const narrow = Drawing::RenderWidth == 640;
	int x = narrow ? 0x10 : 0x14;
	int y = narrow ? 0xEB : 0x12C;
	if (Drawing::RenderWidth >= 800) {
		x += (Drawing::RenderWidth - 800) / 2;
		y += (Drawing::RenderHeight - 600) / 2;
	}
	*result = RectangleStruct{x, y, 200, 0x14};
	return result;
}

// gamemd 0x5541C0 LoadProgressManager::DrawTextBackdrop(wchar_t const*, Surface*, int, int, int, int, bool) (?)
void LoadProgressManager::DrawTextBackdrop(WideChar const * text, Surface * surface, int x, int y, int width, int align,
	bool fullWidth)
{
	int textWidth = 0;
	int textHeight = 0;
	BitFont::Instance->GetTextDimension(text, &textWidth, &textHeight, width); // 0x89C4D0; 0x433CF0
	if (fullWidth) {
		textWidth = width;
	}
	RectangleStruct box{x, y, textWidth, textHeight};
	if ((align & 1) != 0) {
		box.X = (width - textWidth) / 2 + x;
	} else if ((align & 2) != 0) {
		box.X = x - textWidth + width;
	}
	OwnerDraw::InsetRect(&box, -4); // 0x72A9E0
	OwnerDraw::BlendRect(&box, surface, 0, 0x9F); // 0x621B80
}

// gamemd 0x554280 LoadProgressManager::DrawText(wchar_t const*, Surface*, RectangleStruct const*, unsigned, int) (?)
void LoadProgressManager::DrawText(WideChar const * text, Surface * surface, RectangleStruct const * rect, unsigned pixel,
	int style)
{
	LTRBStruct box{rect->X, rect->Y, rect->X + rect->Width, rect->Y + rect->Height};
	unsigned const red = Component(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0, 0x8A0DD4
	unsigned const green = Component(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
	unsigned const blue = Component(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);    // 0x8A0DD8, 0x8A0DDC
	unsigned const color = (blue << 16) | (green << 8) | red;
	OwnerDraw::DrawWideText(surface, text, &box, BitFont::Instance, color, style, 0xC, 0, 0, 0); // 0x621040
}

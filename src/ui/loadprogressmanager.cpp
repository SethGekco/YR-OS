// The loading screen's manager (wave 17a, shell pass): the instance's
// making and freeing, the layout, the archives and palettes, and the text
// helpers; the drawing itself (wave 18a).
#include "ui/loadprogressmanager.h"

#include "bitfont/bitfont.h"
#include "convert/colorscheme.h"
#include "coopcamp/coopcampaignini.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "drawing/videomodeset.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha4.h"
#include "library/delta1.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "runtime/color.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/previewclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/progressscreenclass.h"

#include <cstdio>
#include <cstring>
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

char const * const SourceFile = "D:\\ra2mdpost\\LdPrgMgr.cpp"; // 0x829AC8

// The string table's text of `label` (StringTable::LoadString, 0x734E60,
// with this file's name and `line`).
WideChar const * Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, SourceFile, line);
}

// The scheme's colour (its BaseColor as hue, saturation and value,
// HsvColor::ToRgb 0x517440 on scheme + 0x308) packed for the display (in
// line). The executable reads through a null scheme (FIX
// LoadScreenSchemeNull, named in Draw: 0).
unsigned SchemePixel(ColorScheme const * scheme)
{
	if constexpr (Fixes::Enabled) {
		if (scheme == nullptr) { // FIX LoadScreenSchemeNull (named in Draw)
			return 0;
		}
	}
	HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B};
	ColorStruct rgb;
	hsv.ToRgb(&rgb);
	return Drawing::RGB_To_Int(rgb.R, rgb.G, rgb.B);
}

// Frame 0 of `shape` at `where` within `screen` (CC_Draw_Shape 0x4AED70:
// flag 0x400, brightness 1000, the rest 0). The executable faults on a
// null palette when the shape is there (FIX LoadScreenConvertNull, named
// in Draw: nothing drawn). A null shape draws nothing (CC_Draw_Shape's own
// test).
void DrawShape(Surface * surface, ConvertClass * convert, SHPStruct * shape, Point2D const & where,
	RectangleStruct const & screen)
{
	if constexpr (Fixes::Enabled) {
		if (convert == nullptr) { // FIX LoadScreenConvertNull (named in Draw)
			return;
		}
	}
	CC_Draw_Shape(surface, convert, shape, 0, &where, &screen, 0x400, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

// `text` copied into `buffer` of `size` characters (wcscpy, 0x7CA489),
// unbounded into the stack buffer (FIX LoadScreenTextBound, named in
// Draw: cut to fit); the executable's wcscpy faults on null (FIX
// LoadScreenTextNull: null copies empty).
void CopyText(WideChar * buffer, int size, WideChar const * text)
{
	int i = 0;
	if constexpr (Fixes::Enabled) {
		// FIX LoadScreenTextNull, LoadScreenTextBound (named in Draw).
		if (text != nullptr) {
			for (; i < size - 1 && text[i] != 0; ++i) {
				buffer[i] = text[i];
			}
		}
	} else {
		(void)size;
		for (; text[i] != 0; ++i) {
			buffer[i] = text[i];
		}
	}
	buffer[i] = 0;
}

// A 640 or 800 by 600 position on this screen (CentrePoint in line).
Point2D Centred(int x, int y)
{
	Point2D point{x, y};
	LoadProgressManager::CentrePoint(&point);
	return point;
}

// The observer test of LAN and Internet games, as the executable reads it
// each time (the first player's SpectatorFlag, +0x6B, -1).
bool IsObserver()
{
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	return (mode == 3 || mode == 4) && NodeNameType::Array.Items[0]->SpectatorFlag == 0xFFFFFFFFu; // 0xA8DA78
}

// Slot 2 of the game mode (0xA8B23C), false without one: a co-op campaign.
bool IsCoop()
{
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	return mode != nullptr && mode->vt_entry_08(); // slot 2
}

} // namespace

// The constructor (Make_Instance has it inline): the vtable, the fields
// from +0x04 on but the three rectangles (+0x0C to +0x3B) zeroed.
// gamemd 0x552AD0 LoadProgressManager::LoadProgressManager()
LoadProgressManager::LoadProgressManager()
{
	if constexpr (Fixes::Enabled) {
		// FIX LoadProgressRectsZeroed (named in Make_Instance).
		TitleBarRect = RectangleStruct{0, 0, 0, 0};
		LoadBarSHPRect = RectangleStruct{0, 0, 0, 0};
		LoadScreenSHPRect = RectangleStruct{0, 0, 0, 0};
	}
}

// gamemd 0x552A40 LoadProgressManager::LoadProgressManager()
void LoadProgressManager::Make_Instance()
{
	if (Instance != nullptr) {
		return;
	}
	// operator new(0x64) (0x7C8E17), then the constructor's body inline.
	// FIX LoadProgressRectsZeroed: the executable leaves the three
	// rectangles as the allocation had them (Layout sets them; garbage C++
	// cannot reproduce); this zeroes them (in the constructor).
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

// Slot 0 of vtable 0x7ECF64.
// gamemd 0x554400 LoadProgressManager::Receive_Notice(int, int)
bool LoadProgressManager::Receive_Notice(int message, int)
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

// gamemd 0x552D60 LoadProgressManager::Draw()
void LoadProgressManager::Draw()
{
	// FIX LoadScreenSchemeNull: the executable packs a null scheme's
	// colour by reading through it; this packs 0 (in SchemePixel).
	// FIX LoadScreenConvertNull: the executable faults drawing a shape
	// with a null palette; this draws nothing (in DrawShape).
	// FIX LoadScreenTextNull: the executable's wcscpy faults on a null
	// text (a briefing or unit name the table lacks); this copies an empty
	// one (in CopyText).
	// FIX LoadScreenTextBound: the executable's wcscpy copies a longer text
	// past the stack buffer; this cuts it to fit (in CopyText).
	bool const narrow = Drawing::RenderWidth == 640; // 0x8A00A4 against 0x7F5BE0
	// operator new(0x20) (0x7C8E17) and BSurface's constructor inline
	// (XSurface's, two bytes a pixel, a buffer of its own). Quirk kept: an
	// earlier surface is not freed.
	ProgressSurface = GameNew<BSurface>(Drawing::RenderWidth, Drawing::RenderHeight); // +0x60; 0x8A00A8
	if (ProgressSurface == nullptr) {
		return;
	}
	RectangleStruct const screen{0, 0, Drawing::RenderWidth, Drawing::RenderHeight};
	// The constant colour at 0xA83CD9 (black) packed in line.
	unsigned const black = Drawing::RGB_To_Int(InitialValues::g_a83cd9, InitialValues::g_a83cda, InitialValues::g_a83cdb);
	ProgressSurface->FillRectEx(screen, screen, black); // slot 4
	ScenarioClass & scenario = *ScenarioClass::Instance; // 0xA8B230

	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		char const * const background = narrow ? scenario.LS640BkgdName : scenario.LS800BkgdName; // +0x367C, +0x36BC
		if (background[0] == '\0') {
			return;
		}
		OwnerDraw::ReloadLoadScreenSidePalette(scenario.LS800BkgdPal); // +0x36FC; 0x72B390
		LoadMessage = nullptr; // +0x3C
		if (scenario.LSLoadMessage[0] != '\0') { // +0x362C
			LoadMessage = Text(scenario.LSLoadMessage, 0x297);
		}
		LoadBriefing = nullptr; // +0x40
		if (scenario.LSBrief[0] != '\0') { // +0x364B
			LoadBriefing = Text(scenario.LSBrief, 0x29B);
		}
		int const side = ProgressScreenClass::Instance.GetSide(); // 0xAC4F58; 0x642B20
		char const * const title = OwnerDraw::TitleBarShapeName(Drawing::RenderWidth, Drawing::RenderHeight, side); // 0x72B2F0
		char const * const splash = OwnerDraw::SplashBarShapeName(Drawing::RenderWidth, Drawing::RenderHeight, side); // 0x72B310
		// Quirk kept: shapes loaded by an earlier call are not freed.
		TitleBarSHP = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(title, TitleBarSHP_loaded)); // 0x4A38D0; +0x44, +0x50
		LoadBarSHP = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(splash, LoadBarSHP_loaded)); // +0x4C, +0x52
		// LIBRARY Delta3 (Phobos 0.3): a campaign's PCX background is no
		// shape; here and below.
		LoadScreenSHP = Library::Points && Library::Delta3::Campaign_PCX(background)
			? nullptr
			: static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(background, LoadScreenSHP_loaded)); // +0x48, +0x51
		ConvertClass * const screenConvert = OwnerDraw::GetLoadScreenConvert();   // 0x72B340
		ConvertClass * const sideConvert = OwnerDraw::GetLoadScreenSideConvert(); // 0x72B360
		ConvertClass * const splashConvert = OwnerDraw::GetSplashBarConvert();    // 0x72B380

		Point2D where{TitleBarRect.X, TitleBarRect.Y}; // +0x0C
		if (TitleBarSHP != nullptr) {
			DrawShape(ProgressSurface, screenConvert, TitleBarSHP, where, screen);
		} else {
			ProgressSurface->FillRectEx(screen, TitleBarRect, black);
		}
		// The X stays the title bar's.
		where.Y = LoadBarSHPRect.Y; // +0x20
		DrawShape(ProgressSurface, sideConvert, LoadScreenSHP, where, screen);
		if constexpr (Library::Points) {
			Library::Delta3::Draw_Campaign_Screen(ProgressSurface, LoadBarSHPRect, background);
		}
		where.Y = LoadScreenSHPRect.Y; // +0x30
		if (LoadBarSHP != nullptr) {
			DrawShape(ProgressSurface, splashConvert, LoadBarSHP, where, screen);
		} else {
			ProgressSurface->FillRectEx(screen, LoadScreenSHPRect, black);
		}

		Point2D const message{TitleBarRect.X + 10, TitleBarRect.Y + 10};
		ColorScheme * const scheme = ProgressScreenClass::Instance.GetSideScheme(); // 0x642B30
		if (LoadMessage != nullptr) {
			Point2D printed;
			// Quirk kept: the message is the format (a '%' in it reads
			// arguments that are not there).
			Fancy_Text_Print_Wide(&printed, LoadMessage, ProgressSurface, &screen, &message, scheme, nullptr, 0x19); // 0x4A61C0
		}
		if (LoadBriefing == nullptr) {
			return;
		}
		int const x = (narrow ? scenario.LS640BriefLocX : scenario.LS800BriefLocX) + LoadBarSHPRect.X; // +0x366C, +0x3674
		int const y = (narrow ? scenario.LS640BriefLocY : scenario.LS800BriefLocY) + LoadBarSHPRect.Y; // +0x3670, +0x3678
		// The copy's stack buffer runs to the end of the frame (0xFF0 bytes).
		WideChar briefing[0x7F8];
		CopyText(briefing, 0x7F8, LoadBriefing);
		unsigned const pixel = SchemePixel(scheme);
		// The text measured (GetTextDimension, 400 wide), the backdrop and
		// the text in line as DrawTextBackdrop and DrawText draw them (the
		// backdrop measures again).
		int width = 0;
		int height = 0;
		BitFont::Instance->GetTextDimension(briefing, &width, &height, 400); // 0x89C4D0; 0x433CF0
		DrawTextBackdrop(briefing, ProgressSurface, x, y, 400, 0, false);
		RectangleStruct const box{x, y, width, height};
		DrawText(briefing, ProgressSurface, &box, pixel, 0);
		return;
	}

	int const country = NodeNameType::Array.Items[0]->GetCountry(); // 0xA8DA78; 0x696F10
	// The background's name (a 0x20-byte stack buffer: a longer co-op
	// name runs into locals not built yet; here room for any).
	char name[0x104];
	if constexpr (Fixes::Enabled) {
		// FIX LoadScreenNameZeroed: for a country past the ten the
		// executable loads the name its stack buffer had (garbage C++
		// cannot reproduce); this starts it empty (nothing is loaded).
		name[0] = 0;
	}
	ConvertClass * convert = nullptr;
	bool custom = false;
	if (IsCoop()) {
		CoopCampaignINIClass::Entry * entry = nullptr;
		CoopCampaignINIClass::Instance.FindEntry(SessionClass::Instance.ScenarioFilename, &entry); // 0x89F518; 0xA8B8E0; 0x49E400
		bool have = true;
		if constexpr (Fixes::Enabled) {
			// FIX LoadScreenCoopEntryNull: the executable reads through the
			// null entry of a scenario the co-op list lacks; this gives the
			// plain background.
			have = entry != nullptr;
		}
		if (have && entry->LoadScreenPalette.Length() != 0 && entry->LoadScreen.Length() != 0) { // +0x48, +0x44; 0x7B54B0
			OwnerDraw::ReloadLoadScreenCustomPalette(entry->LoadScreenPalette.PeekBuffer()); // 0x7B5400; 0x72B820
			convert = OwnerDraw::GetLoadScreenCustomConvert(); // 0x72B520
			std::snprintf(name, sizeof name, "%s", entry->LoadScreen.PeekBuffer()); // strcpy in line
			custom = true;
		}
	}
	if (!custom) {
		char const * const size = narrow ? "640" : "800"; // 0x8297E0, 0x8297DC
		// The formats' table at 0x8297A8 (the countries' order of the
		// player palettes).
		static char const * const formats[10] = {
			"ls%sustates.shp", "ls%skorea.shp", "ls%sfrance.shp", "ls%sgermany.shp", "ls%sukingdom.shp",
			"ls%slibya.shp", "ls%siraq.shp", "ls%scuba.shp", "ls%srussia.shp", "ls%syuri.shp",
		};
		if (IsObserver()) {
			std::snprintf(name, sizeof name, "ls%sobs.shp", size); // 0x7C8EF4
		} else if (country >= 0 && country < 10) {
			std::snprintf(name, sizeof name, formats[country], size);
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): cn_ls.shp.
			if (!IsObserver() && country > 9 && Library::Alpha1::More_Countries()) {
				std::snprintf(name, sizeof name, "c%d_ls.shp", country);
			}
			// LIBRARY Gamma1 File.LoadScreen= (Ares 0.1): the country's own.
			if (!IsObserver()) {
				Library::Gamma1::Load_Screen(country, size, name, sizeof name);
			}
			// LIBRARY Delta3 (Phobos 0.3): an observer's LSxxxOBS.PCX.
			if (IsObserver()) {
				Library::Delta3::Observer_Screen(size, name, sizeof name);
			}
		}
		// Another country leaves the buffer as the stack had it (FIX
		// LoadScreenNameZeroed above).
		convert = OwnerDraw::GetLoadScreenPlayerConvert(); // 0x72B500
	}
	// LIBRARY Delta1 (Phobos 0.1): a PCX loading screen is no shape; here
	// and below.
	LoadScreenSHP = Library::Points && Library::Delta1::Is_PCX(name)
		? nullptr
		: static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, LoadScreenSHP_loaded)); // +0x48, +0x51

	// Quirk kept: the scenario file is read (digested, no comments) into
	// an INI that nothing reads. Both are destroyed at the end.
	CCINIClass ini;
	CCFileClass file(SessionClass::Instance.ScenarioFilename); // 0x4739F0
	ini.ReadCCFile(&file, true, false); // 0x4741F0
	// operator new(4) and the constructor (0x6406E0); the executable calls
	// the readers on the null of a failed allocation.
	PreviewClass * const preview = GameNew<PreviewClass>();
	bool const previewed = !Fixes::Enabled || preview != nullptr;
	if (previewed) {
		// FIX LoadScreenPreviewNull: the executable reads (and draws) the
		// preview through the null of a failed allocation; this reads and
		// draws none then.
		if (scenario.IsRandom) { // +0x34BD
			preview->ReadPCXPreview("RandMap.img"); // 0x829ABC; 0x641DB0
		} else {
			preview->ReadPreview(SessionClass::Instance.ScenarioFilename); // 0x641EE0
		}
	}
	Point2D corner;
	Point2D const frame{LoadBarSHPRect.X, LoadBarSHPRect.Y}; // +0x1C
	OwnerDraw::CopyPoint(&corner, &frame); // 0x72A9C0
	if (convert != nullptr && LoadScreenSHP != nullptr) {
		DrawShape(ProgressSurface, convert, LoadScreenSHP, corner, screen);
	}
	if constexpr (Library::Points) {
		Library::Delta1::Draw_Load_Screen(ProgressSurface, screen, name);
	}
	unsigned const pixel = SchemePixel(ProgressScreenClass::Instance.GetLocalScheme()); // 0x642B60
	if (previewed) { // FIX LoadScreenPreviewNull
		preview->DrawMap(*ProgressSurface); // 0x640A40
		delete preview; // 0x6406F0, 0x7C8B3D
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 DisableLoadScreenText (1.07): no texts.
		if (Library::Alpha4::Load_Screen_Text_Disabled()) {
			return;
		}
	}

	// The country's name, right-aligned in a box of 200 by 20.
	static char const * const names[10] = {
		"Name:Americans", "Name:Alliance", "Name:French", "Name:Germans", "Name:British", "Name:Africans",
		"Name:Arabs", "Name:Confederation", "Name:Russians", "Name:YuriCountry",
	};
	WideChar const * title = nullptr; // null for another country
	if (IsObserver()) {
		title = Text("Name:Observer", 0xB2);
	} else if (country >= 0 && country < 10) {
		title = Text(names[country], 0xB7 + country * 2);
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 NewPlayableCountries (1.02): Name:Countryn.
		if (!IsObserver() && country > 9 && Library::Alpha1::More_Countries()) {
			char label[32];
			std::snprintf(label, sizeof(label), "Name:Country%d", country);
			title = Text(label, 0);
		}
		// LIBRARY Gamma1 LoadScreenText.Name= (Ares 0.1).
		if (char const * const own = IsObserver() ? nullptr : Library::Gamma1::Load_Screen_Label(country, 0)) {
			title = Text(own, 0);
		}
	}
	Point2D const titleAt = Centred(narrow ? 0x181 : 0x21C, narrow ? 0x1B4 : 0x136);
	RectangleStruct const titleBox{titleAt.X, titleAt.Y, 0xC8, 0x14};
	Point2D place;
	Point2D const titleCorner{titleBox.X, titleBox.Y};
	OwnerDraw::CopyPoint(&place, &titleCorner);
	// In line as DrawTextBackdrop (align 2) and DrawText (style 2) do.
	bool blankTitle = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): a blank name is not darkened.
		blankTitle = Library::Gamma2::Blank_Text(title);
	}
	if (!blankTitle) {
		DrawTextBackdrop(title, ProgressSurface, place.X, place.Y, titleBox.Width, 2, false);
	}
	DrawText(title, ProgressSurface, &titleBox, pixel, 2);

	if (!IsObserver()) {
		// The country's unit name, upper-cased, in black (quirk kept:
		// black on the black fill), no backdrop.
		static char const * const units[10] = {
			"Name:Para", "Name:BEAGLE", "Name:GTGCAN", "Name:TNKD", "Name:SNIPE", "Name:DTRUCK", "Name:DESO",
			"Name:TERROR", "Name:TTNK", "Name:YURI",
		};
		WideChar const * unit = country >= 0 && country < 10 ? Text(units[country], 0xF7 + country * 2) : nullptr;
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): Name:CountrynSW.
			if (country > 9 && Library::Alpha1::More_Countries()) {
				char label[32];
				std::snprintf(label, sizeof(label), "Name:Country%dSW", country);
				unit = Text(label, 0);
			}
			// LIBRARY Gamma1 LoadScreenText.SpecialName= (Ares 0.1).
			if (char const * const own = Library::Gamma1::Load_Screen_Label(country, 1)) {
				unit = Text(own, 0);
			}
		}
		WideChar upper[0x80]; // 0x100 bytes on the stack
		CopyText(upper, 0x80, unit);
		for (WideChar * c = upper; *c != 0; ++c) {
			// 'a' .. 'z' and 0xE0 .. 0xFE (quirk kept: 0xF7 becomes 0xD7).
			if ((*c >= 0x61 && *c <= 0x7A) || (*c >= 0xE0 && *c <= 0xFE)) {
				*c = static_cast<WideChar>(*c - 0x20);
			}
		}
		Point2D const unitAt = Centred(narrow ? 0x10 : 0x14, narrow ? 0x48 : 0x5A);
		RectangleStruct const unitBox{unitAt.X, unitAt.Y, 0xC8, 0x14};
		DrawText(upper, ProgressSurface, &unitBox, black, 0); // in line

		// The country's briefing over the box's full width.
		static char const * const briefs[10] = {
			"LoadBrief:USA", "LoadBrief:Korea", "LoadBrief:French", "LoadBrief:Germans", "LoadBrief:British",
			"LoadBrief:Lybia", "LoadBrief:Iraq", "LoadBrief:Cuba", "LoadBrief:Russia", "LoadBrief:YuriCountry",
		};
		WideChar const * brief = country >= 0 && country < 10 ? Text(briefs[country], 0x12A + country * 2) : nullptr;
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewPlayableCountries (1.02): LoadBrief:Countryn.
			if (country > 9 && Library::Alpha1::More_Countries()) {
				char label[32];
				std::snprintf(label, sizeof(label), "LoadBrief:Country%d", country);
				brief = Text(label, 0);
			}
			// LIBRARY Gamma1 LoadScreenText.Brief= (Ares 0.1).
			if (char const * const own = Library::Gamma1::Load_Screen_Label(country, 2)) {
				brief = Text(own, 0);
			}
		}
		RectangleStruct briefBox;
		if (IsCoop()) {
			briefBox = narrow ? RectangleStruct{0x10, 0x7E, 0x13E, 0x68} : RectangleStruct{0x14, 0x17C, 0x18E, 0x82};
		} else {
			briefBox = narrow ? RectangleStruct{0x10, 0x7E, 0x13E, 0x68} : RectangleStruct{0x14, 0x9E, 0x18E, 0x82};
		}
		Point2D const briefAt = Centred(briefBox.X, briefBox.Y); // 0x554100 on the rectangle
		briefBox.X = briefAt.X;
		briefBox.Y = briefAt.Y;
		Point2D const briefCorner{briefBox.X, briefBox.Y};
		OwnerDraw::CopyPoint(&place, &briefCorner);
		// In line as DrawTextBackdrop (the full width; its rectangle made
		// by 0x42E410) and DrawText do.
		bool blankBrief = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (Ares 0.2): a blank briefing is not darkened.
			blankBrief = Library::Gamma2::Blank_Text(brief);
		}
		if (!blankBrief) {
			DrawTextBackdrop(brief, ProgressSurface, place.X, place.Y, briefBox.Width, 0, true);
		}
		DrawText(brief, ProgressSurface, &briefBox, pixel, 0); // 0x554280
	}

	WideChar const * const loading = Text("GUI:LoadingEx", 0x365); // 0x82686C
	RectangleStruct loadingBox;
	TextBoxRect(&loadingBox); // 0x554150
	Point2D const loadingCorner{loadingBox.X, loadingBox.Y};
	OwnerDraw::CopyPoint(&place, &loadingCorner);
	DrawTextBackdrop(loading, ProgressSurface, place.X, place.Y, loadingBox.Width, 0, false); // 0x5541C0
	DrawText(loading, ProgressSurface, &loadingBox, pixel, 0);
	// The file's and the INI's destructors (0x43AE50, 0x535A60, 0x5256F0).
}

// gamemd 0x554350 LoadProgressManager::CopyTo(Surface *) (?)
void LoadProgressManager::CopyTo(Surface * target)
{
	if (ProgressSurface != nullptr) { // +0x60
		target->CopyFromWhole(ProgressSurface, false, true); // slot 1
	}
}

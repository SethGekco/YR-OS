// What the radar shows (wave 18g): the kill board and the sidebar movies
// in its place, and the radar picture with its view box.

#include "radar/radarclass.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "sidebar/sidebarclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"

#include <cstdarg>
#include <cstring>

namespace {

// The source file the board names to the string table.
char const RadarSource[] = "D:\\ra2mdpost\\Radar.CPP"; // 0x839388

// The board's text buffer: 0x50 bytes of the original's stack (40
// characters, from +0x40 to the rectangles at +0x90).
constexpr int TextLength = 40;

// swprintf (0x7CA564) into the text buffer; unbounded in the original,
// where nothing the board formats comes near the end.
void Format(WideChar (&text)[TextLength], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(text, TextLength, format, args);
	va_end(args);
}

// Frame 0x20 of the radar's opening animation at the radar's corner
// (unknown_11E4, unknown_11EC) on the sidebar surface, within its whole
// rectangle: the radar's convert (0x72F510), no flags, brightness 1000
// (CC_Draw_Shape 0x4AED70). In line in all three callers.
void DrawRadarFrame(RadarClass const & radar)
{
	Surface * const sidebar = DSurface::Sidebar; // 0x887300
	ConvertClass * const convert = OwnerDraw::GetRadarConvert(); // 0x72F510
	Point2D const corner{radar.unknown_11E4, radar.unknown_11EC}; // +0x11E4, +0x11EC
	RectangleStruct bounds;
	sidebar->GetRect(&bounds); // slot 30
	CC_Draw_Shape(sidebar, convert, static_cast<SHPStruct *>(RadarClass::AnimationShape), 0x20, &corner, &bounds, // 0x4AED70; 0xB04A38
		0, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

// wcslen (0x7CA405).
int Length(WideChar const * text)
{
	int length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

} // namespace

// gamemd 0x653FA0 RadarClass::DrawKillBoard() (?)
// From the disassembly (the pseudocode loses the stack places).
void RadarClass::DrawKillBoard()
{
	if (!TabClass::Instance.IsSidebarActive) { // 0x884B8D, the map object's +0x53A5 read by its address
		return;
	}
	DrawRadarFrame(*this);

	Surface * const sidebar = DSurface::Sidebar; // 0x887300 (the original reads it before each use; nothing here changes it)
	RectangleStruct bounds;

	int y = unknown_11F4 + 2; // +0x11F4
	Point2D printed;
	Point2D at{unknown_11F0, y}; // +0x11F0
	ColorScheme * grey = ColorScheme::Find("Grey", 1); // 0x68CA50; 0x822728
	sidebar->GetRect(&bounds);
	Fancy_Text_Print_Wide(&printed, StringTable::LoadString("TXT_NAME_COLON", nullptr, RadarSource, 0x4F4), // 0x4A61C0; 0x734E60
		sidebar, &bounds, &at, grey, nullptr, 0x19);
	at = Point2D{unknown_11F8 + unknown_11F0 - 2, y}; // +0x11F8
	grey = ColorScheme::Find("Grey", 1);
	sidebar->GetRect(&bounds);
	Fancy_Text_Print_Wide(&printed, StringTable::LoadString("TXT_KILLS_COLON", nullptr, RadarSource, 0x4F6),
		sidebar, &bounds, &at, grey, nullptr, 0x219);

	// SIDEBAR.PAL's colour 14: a byte of an 8-bit palette, else a word.
	ConvertClass const * const palette = FileSystem::SIDEBAR_PAL; // 0x87F6CC
	unsigned color;
	if (palette->BytesPerPixel == 1) { // +0x04
		color = static_cast<unsigned char const *>(palette->PaletteData)[14]; // +0x174
	} else {
		unsigned short word;
		std::memcpy(&word, static_cast<unsigned char const *>(palette->PaletteData) + 14 * 2, sizeof word);
		color = word;
	}
	y += 7;
	Point2D const start{unknown_11F0, y};
	Point2D const end{unknown_11F0 + unknown_11F8 - 1, y};
	sidebar->DrawLine(&start, &end, color); // slot 12

	y += 4;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238, read on every pass
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || !house->Type->Multiplay) { // +0x34; +0x1A5
			continue;
		}
		ColorScheme * scheme;
		unsigned style;
		if (house->Defeated) { // +0x1F5
			scheme = ColorScheme::Find("Grey", 1);
			style = 0x19;
		} else {
			scheme = ColorScheme::Array.Items[house->ColorSchemeIndex]; // 0xB054D4; +0x16054
			style = 0x4019;
		}

		// The name, then handed to the printer as its format (quirk kept: a
		// '%' in it is read as a conversion).
		WideChar text[TextLength];
		text[0] = 0;
		Format(text, u"%s", house->UIName); // 0x8240B4; +0x1602A
		if (Length(text) == 0) {
			std::memcpy(text, u"________", sizeof(u"________")); // wcscpy 0x7CA489; 0x839354
		}
		if (Length(text) > 18) {
			text[18] = u'.';
			text[19] = 0;
		}
		at = Point2D{unknown_11F0, y};
		sidebar->GetRect(&bounds);
		Fancy_Text_Print_Wide(&printed, text, sidebar, &bounds, &at, scheme, nullptr, style);

		// What the house killed of the first twenty houses, units and
		// buildings together.
		int kills = 0;
		for (int j = 0; j < 20; ++j) {
			kills += house->KilledUnitsOfHouses[j] + house->KilledBuildingsOfHouses[j]; // +0x53E4, +0x5438
		}
		Format(text, u"%2d", kills); // 0x83934C
		at = Point2D{unknown_11F8 + unknown_11F0 - 2, y};
		RectangleStruct whole;
		sidebar->GetRect(&whole);
		Fancy_Text_Print_Wide(&printed, text, sidebar, &whole, &at, scheme, nullptr, style | 0x200);
		y += 9;
	}
}

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/fpscounter.h"
#include "movie/movie.h"
#include "movie/moviehandle.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"

namespace {

// The sidebar's width: read-only data at 0x7F5BF8.
constexpr int SidebarWidth = 0xA8;

// The whole radar to be drawn afresh: its corner, the sidebar's width and
// 0x6E high.
void RedrawWhole(RadarClass & radar)
{
	radar.unknown_rect_120C = RectangleStruct{radar.unknown_11E4, radar.unknown_11EC, SidebarWidth, 0x6E}; // +0x120C
}

} // namespace

// gamemd 0x6579E0 RadarClass::UpdateMovie() (?)
// From the disassembly (the pseudocode reads the sidebar's width as its
// initial value).
void RadarClass::UpdateMovie()
{
	DynamicVectorClass<MovieHandle *> & movies = Game::InGameMovies; // 0xB45B58
	bool more = movies.Count > 0; // 0xB45B68
	MovieHandle * movie = nullptr;
	bool pause = false;
	bool done = false;
	if (!unknown_bool_14BD && more) { // +0x14BD
		VoxClass::IsBusy(); // 0x7529E0, the answer not looked at
	}
	if (unknown_bool_14DA && !unknown_bool_14BD) { // +0x14DA
		DrawRadarFrame(*this);
		RedrawWhole(*this);
		// The debug-log line "Radar: Movie full redrawn" (0x4068E0) is not
		// kept.
	}

	if (more) {
		if (movies.Count <= 0 || movies.Items[0] == nullptr) { // the count read again
			done = true;
		} else {
			movie = movies.Items[0];
			if (movie->AdvanceFrame()) { // slot 1
				RedrawWhole(*this);
			}
			done = movie->FramesLeft(); // slot 5: played out
			pause = movie->State;       // +0x04
		}
		if (done) {
			if (movie != nullptr) {
				// FindItemIndex (slot 4 of the vector) and RemoveItem in
				// line, then the deleting destructor (slot 0).
				int index = movies.FindItemIndex(movie);
				if (index != -1 && index < movies.Count) {
					--movies.Count;
					for (; index < movies.Count; ++index) {
						movies.Items[index] = movies.Items[index + 1];
					}
				}
				delete movie;
			}
			more = movies.Count != 0;
			if (more) {
				// The next movie; "Radar: Next movie" (0x4068E0) is not kept.
				unknown_14C0.EndLooping(); // 0x406060 on +0x14C0
				unknown_14C0.SetEvent(VocClass::PlayGlobal(RulesClass::Instance->MovieOn, 0x2000, 1.0f, nullptr), nullptr); // +0x6F8; 0x750920, 0x4060F0
				unknown_14AC = 4;    // +0x14AC
				unknown_14FC = 0x19; // +0x14FC
			}
		}
	}

	unknown_bool_14D9 = false; // +0x14D9
	if (!more) {
		// No movie left; "Radar: Movie done" (0x4068E0) is not kept.
		unknown_14AC = 5;
		SetMode(unknown_14B4, false); // +0x14B4; 0x656CB0
		Game::ResumeAudioAfterMovie(); // 0x5BF530
		pause = false;
		unknown_14C0.EndLooping();
		unknown_14C0.SetEvent(VocClass::PlayGlobal(RulesClass::Instance->MovieOff, 0x2000, 1.0f, nullptr), nullptr); // +0x6FC
		Detail::SetMinFrameRate(static_cast<unsigned>(RulesClass::Instance->DetailMinFrameRateNormal)); // +0x0; 0x55AF40
		unknown_bool_14D9 = true;
	}
	unknown_bool_14BD = !done;
	if (unknown_bool_14BC != pause) { // +0x14BC
		if (pause) {
			ScenarioClass::PauseFor(0); // 0x684060
			unknown_bool_14BC = true;
			return;
		}
		ScenarioClass::EndPause(); // 0x684180
		unknown_bool_14BC = false;
	}
}

// The radar picture.

#include "beacon/beaconmanagerclass.h"
#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radareventclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "ui/ownerdraw.h"

#include <cstring>

namespace {

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

} // namespace

// gamemd 0x656EC0 RadarClass::DrawPicture() (?)
// From the disassembly (the pseudocode mistakes the rectangles for floats).
void RadarClass::DrawPicture()
{
	RectangleStruct const saved = unknown_rect_120C; // +0x120C
	bool const full = unknown_14B0 == 1 && unknown_14AC == 1; // +0x14B0, +0x14AC
	RectangleStruct const & picture = unknown_rect_149C; // +0x149C

	// The cell at the middle of the tactical view (halves toward zero).
	RectangleStruct const & view = DSurface::ViewBounds; // 0x886FA0
	Point2D const middle{view.Width / 2 + view.X, view.Height / 2 + view.Y};
	CellStruct found;
	CellStruct const * const at = TacticalClass::Instance->CoordsToCell(&found, &middle); // 0x887324; 0x6D6590
	CellStruct const cell = MapClass::Instance.GetCellAt(*at)->MapCoords; // 0x87F7E8, 0x5657A0; +0x24
	double const factor = RadarSizeFactor; // +0x1488
	int left = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(unknown_1490 - cell.Y + cell.X, factor), picture.X)); // 0x7C5F00
	int const top = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(cell.Y - unknown_1498 + cell.X, factor), picture.Y));
	if (left == picture.X - 1) {
		++left;
	}

	// The box's size and its corner, by 60 / factor across (kept on the
	// x87) and 30 / factor down (stored as a float).
	RectangleStruct & box = unknown_rect_14DC; // +0x14DC
	box = RectangleStruct{left, top, 1, 1};
	double const across = FPU::Chop_Divide(60.0, factor); // 0x7F046C
	box.Width = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Divide(view.Width * 2, across), 1.0)); // 0x7E2AC8
	float const down = FPU::Chop_To_Float(FPU::Chop_Divide(30.0, factor)); // 0x7F0468
	box.Height = FPU::Ftol(FPU::Chop_Divide(view.Height * 2, down));
	int const halfWidth = FPU::Ftol(FPU::Chop_Divide(view.Width, across));
	int const halfHeight = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(view.Height * 2, down), 0.5)); // 0x7E5168
	box.X -= halfWidth;
	box.Y -= halfHeight;
	if (box.X < picture.X) {
		box.X = picture.X;
	} else if (box.Width + box.X >= picture.Width + picture.X) {
		box.X = picture.Width - box.Width + picture.X - 1;
	}
	if (box.Y < picture.Y) {
		box.Y = picture.Y;
	} else if (box.Height + box.Y >= picture.Height + picture.Y) {
		box.Y = picture.Height - box.Height + picture.Y - 1;
	}
	RectangleStruct & drawn = unknown_rect_14EC; // +0x14EC
	if (unknown_bool_14DA) { // +0x14DA
		drawn = box;
	}

	if (unknown_bool_14D9 // +0x14D9
		|| !Same(drawn, box)
		|| !RadarEventClass::IsEmpty()            // 0x660530
		|| unknown_points_125C.Count > 0          // +0x126C
		|| unknown_cells_1224.Count > 0           // +0x1234
		|| BeaconManagerClass::Instance.IsRadarBeaconShown()) { // 0x89C3B0, 0x431800
		if (full) {
			unknown_bool_14D9 = false;
		}
		DrawQueuedCells(); // 0x655250

		// The old box's border is queued for a redraw, in the picture's
		// coordinates: its left and right columns row by row, then its top
		// and bottom rows (the sizes read on every pass).
		bool moved = false;
		if (!Same(drawn, box)) {
			for (int i = 0; i < drawn.Height; ++i) {
				Point2D point{drawn.X - picture.X, drawn.Y + i - picture.Y};
				RefreshCrd(&point); // 0x6562D0
				point = Point2D{drawn.Width + drawn.X - 1 - picture.X, drawn.Y + i - picture.Y};
				RefreshCrd(&point);
			}
			for (int i = 0; i < drawn.Width; ++i) {
				Point2D point{drawn.X + i - picture.X, drawn.Y - picture.Y};
				RefreshCrd(&point);
				point = Point2D{drawn.X + i - picture.X, drawn.Y + drawn.Height - 1 - picture.Y};
				RefreshCrd(&point);
			}
			moved = true;
		}

		// The part of the picture the cells drew: onto the radar's
		// surface, into the part redrawn on the screen, every pixel drawn
		// afresh (column by column, the bounds read on every pass), then
		// forgotten. The radar's surface (+0x121C) is read unchecked, as in
		// the original (a fault before the radar is set up).
		Surface * const surface = unknown_121C;
		// FIX RadarPictureNoSurface: the executable draws onto and asks the
		// radar's surface unchecked (a fault before the radar is set up);
		// this leaves the surface's uses out without one.
		bool const hasSurface = !Fixes::Enabled || surface != nullptr;
		RectangleStruct & cells = unknown_rect_1248; // +0x1248
		if (cells.Width > 0 && cells.Height > 0) {
			if (hasSurface) {
				surface->CopyFromPart(&cells, unknown_1220, &cells, false, true); // +0x1220; slot 2
			}
			RectangleStruct const onScreen{cells.X + picture.X, cells.Y + picture.Y, cells.Width, cells.Height};
			Drawing::Union(&unknown_rect_120C, unknown_rect_120C, onScreen); // in line in the original
			for (int x = cells.X; x < cells.X + cells.Width; ++x) {
				for (int y = cells.Y; y < cells.Height + cells.Y; ++y) {
					Point2D const point{x, y};
					RedrawPixel(&point); // 0x655C50
				}
			}
			cells = RectangleStruct{0, 0, 0, 0};
		}

		// The queued pixels from the last (the count read once), then the
		// queue emptied.
		for (int i = unknown_points_125C.Count - 1; i >= 0; --i) { // +0x126C
			RedrawPixel(&unknown_points_125C.Items[i]); // +0x1260
		}
		unknown_points_125C.Clear(); // slot 3 (+0x0C)
		RadarEventClass::DrawAll(); // 0x660000
		RectangleStruct whole{0, 0, 0, 0};
		if (hasSurface) { // FIX RadarPictureNoSurface
			surface->GetRect(&whole); // slot 30
		}
		BeaconManagerClass::Instance.DrawRadar(surface, whole); // 0x431700

		if (full) {
			Surface * const sidebar = DSurface::Sidebar; // 0x887300
			if (unknown_bool_14DA) {
				// (The original asks for the convert before it sets the
				// rectangle.)
				unknown_rect_120C = picture;
				DrawRadarFrame(*this);
			}
			RectangleStruct & dirty = unknown_rect_120C;
			if (dirty.Width > 0 && dirty.Height > 0 && hasSurface) { // FIX RadarPictureNoSurface
				RectangleStruct const from{dirty.X - picture.X, dirty.Y - picture.Y, dirty.Width, dirty.Height};
				sidebar->CopyFromPart(&dirty, surface, &from, false, true); // slot 2
			}
			sidebar->DrawRect(&box, unknown_1208); // slot 22; +0x1208
			RectangleStruct const frame{picture.X - 1, picture.Y - 1, picture.Width + 2, picture.Height + 2};
			sidebar->DrawRect(&frame, unknown_1208);
		}
		if (moved) {
			// Both in line in the original: the old box and the part
			// redrawn, then the new box and that.
			RectangleStruct both;
			Drawing::Union(&both, drawn, unknown_rect_120C);
			Drawing::Union(&unknown_rect_120C, box, both);
		}
		drawn = box;
		RadarEventClass::RemoveFinished(); // 0x6603B0
	}

	// The queued bits, one per pixel of the radar's surface (the height
	// asked first), cleared.
	if (unknown_1274 != nullptr && (!Fixes::Enabled || unknown_121C != nullptr)) { // +0x1274; FIX RadarPictureNoSurface
		int const height = unknown_121C->GetHeight(); // slot 32
		int const pixels = unknown_121C->GetWidth() * height; // slot 31
		std::size_t const bytes = static_cast<std::size_t>(((pixels + ((pixels >> 31) & 7)) >> 3) + 1);
		std::memset(unknown_1274, 0, bytes);
	}
	if (!full) {
		unknown_rect_120C = saved;
	}
}

#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/color.h"
#include "session/sessionclass.h"
#include "ui/gdlgsupp.h"

namespace {

// The diplomacy dialog's controls by row (0 to 7): the house's name, its
// kills, the alliance check box and the second check box (-1: none in
// row 0).
int const DiplomacyNameIds[8] = {0x411, 0x412, 0x413, 0x414, 0x415, 0x416, 0x417, 0x418}; // 0x8391FC
int const DiplomacyKillIds[8] = {0x419, 0x41A, 0x41B, 0x41C, 0x41D, 0x41E, 0x41F, 0x420}; // 0x83921C
int const DiplomacyAllyIds[8] = {-1, 0x6CF, 0x6D0, 0x6D1, 0x6D2, 0x6D3, 0x6D4, 0x6D5};    // 0x83923C
int const DiplomacyLeftIds[8] = {-1, 0x6D6, 0x6D7, 0x6D8, 0x6D9, 0x6E2, 0x6E3, 0x6E4};    // 0x83925C

// The text buffer: 100 characters of the original's stack.
constexpr int DiplomacyTextLength = 100;

// swprintf (0x7CA564) into the text buffer.
void DiplomacyFormat(WideChar (&text)[DiplomacyTextLength], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(text, DiplomacyTextLength, format, args);
	va_end(args);
}

// The owner-draw messages: 0x4B2 the text, 0x498 the colour.
void SetText(void * window, WideChar const * text)
{
	Platform::Send_Message(window, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
}

} // namespace

// gamemd 0x658330 RadarClass::Refresh_Diplomacy_Row(void *, int, HouseClass *) (?)
void RadarClass::Refresh_Diplomacy_Row(void * dialog, int row, HouseClass * house)
{
	int const nameId = DiplomacyNameIds[row];
	int const killId = DiplomacyKillIds[row];
	WideChar text[DiplomacyTextLength];
	text[0] = 0;
	if (house == nullptr || !house->Type->Multiplay) { // +0x34; +0x1A5
		SetText(Platform::Get_Dialog_Item(dialog, nameId), text); // 0x7E14A8
		SetText(Platform::Get_Dialog_Item(dialog, killId), text);
		return;
	}

	// wcscpy (0x7CA489): UIName holds 21 characters, the buffer 100.
	int length = 0;
	for (; length < DiplomacyTextLength - 1 && house->UIName[length] != 0; ++length) { // +0x1602A
		text[length] = house->UIName[length];
	}
	text[length] = 0;

	ColorScheme const * scheme;
	if (house == HouseClass::Observer) { // 0xAC1198
		scheme = ColorScheme::Find("LightGrey", 1); // 0x836ECC; 0x68CA50
	} else if (house->Defeated) { // +0x1F5
		scheme = ColorScheme::Find("Grey", 1); // 0x822728
	} else {
		scheme = ColorScheme::Array.Items[house->ColorSchemeIndex]; // 0xB054D4; +0x16054
	}
	// The executable reads the base colour through the scheme unchecked
	// (a fault when the rules have no such scheme); without one the
	// colour is black here.
	ColorStruct rgb{0, 0, 0};
	if (scheme != nullptr) {
		HsvColor const hsv{scheme->BaseColor.R, scheme->BaseColor.G, scheme->BaseColor.B}; // +0x308
		hsv.ToRgb(&rgb); // 0x517440
	}
	// A COLORREF: red in the low byte.
	std::intptr_t const colour = static_cast<std::intptr_t>(rgb.R) | static_cast<std::intptr_t>(rgb.G) << 8
		| static_cast<std::intptr_t>(rgb.B) << 16;

	void * name = Platform::Get_Dialog_Item(dialog, nameId);
	Platform::Send_Message(name, 0x498, 0, colour);
	SetText(name, text);

	// The flag: the picture of the house's country is asked for even for
	// the Observer, who shows the observer's.
	void * const flag = Platform::Get_Dialog_Item(dialog, GDlgSupp::ControlEId(row)); // 0x4E3320
	Surface * picture = GDlgSupp::SideIcon(house->Type->TypeIndex); // +0xB4; 0x4E3560
	if (house == HouseClass::Observer) {
		picture = GDlgSupp::SideIcon(-3);
	}
	OwnerDraw::SetStaticPCX(flag, picture); // 0x603D30

	if (DiplomacyAllyIds[row] != -1) {
		void * const ally = Platform::Get_Dialog_Item(dialog, DiplomacyAllyIds[row]);
		if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
			Platform::Enable_Window(ally, 0); // 0x7E14A0
		}
		if (house->Defeated) {
			Platform::Show_Window(ally, 0); // 0x7E1498; SW_HIDE
		} else {
			bool const allied = HouseClass::CurrentPlayer->IsAlliedWith(house); // 0xA83D4C; 0x4F9A50
			Platform::Send_Message(ally, 0xF1, allied ? 1 : 0, 0); // BM_SETCHECK
		}
		OwnerDraw::SendFlag4E6(ally, house->IsAlliedWith(HouseClass::CurrentPlayer)); // 0x603DD0
	}

	if (house->IsGiverUpper) { // +0x248
		Platform::Show_Window(Platform::Get_Dialog_Item(dialog, DiplomacyLeftIds[row]), 0);
	} else if (SessionClass::Instance.MultiplayerObserver != 0) {
		void * const left = Platform::Get_Dialog_Item(dialog, DiplomacyLeftIds[row]);
		Platform::Send_Message(left, 0xF1, 1, 0);
		Platform::Enable_Window(left, 0);
	}

	// The kills: units and buildings of the first 20 houses.
	int kills = 0;
	for (int i = 0; i < 20; ++i) {
		kills += house->KilledBuildingsOfHouses[i] + house->KilledUnitsOfHouses[i]; // +0x5438, +0x53E4
	}
	DiplomacyFormat(text, u"%d", kills); // 0x81B3D0
	void * const killed = Platform::Get_Dialog_Item(dialog, killId);
	Platform::Send_Message(killed, 0x498, 0, colour);
	SetText(killed, text);
}

// gamemd 0x658640 RadarClass::Refresh_Diplomacy_Dialog(void *) (?)
void RadarClass::Refresh_Diplomacy_Dialog(void * dialog)
{
	int const count = HouseClass::ArrayCount; // 0xA80238, read once
	int player = -1;
	for (int i = 0; i < count; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr) {
			continue;
		}
		if (house->IsControlledByCurrentPlayer()) { // 0x50B6F0
			player = i;
		} else if (house->Type->MultiplayPassive) { // +0x34; +0x1A6
			continue;
		}
		Refresh_Diplomacy_Row(dialog, i, house);
	}
	// Without a house of the player's the executable reads the list and
	// the row tables at index -1 (memory before them); here nothing more
	// is done then.
	if (player == -1) {
		return;
	}
	HouseClass * const first = HouseClass::ArrayItems[0];
	Refresh_Diplomacy_Row(dialog, 0, HouseClass::ArrayItems[player]);
	Refresh_Diplomacy_Row(dialog, player, first);
}

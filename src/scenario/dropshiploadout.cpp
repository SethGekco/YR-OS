// The dropship loadout screen (wave 20b, lower range), from the
// disassembly: the pseudocode loses most call arguments (the rectangles
// and points built on the stack, the __fastcall callees' registers).
//
// What the screen keeps, by its stack slot in the executable's frame (the
// offsets are esp-relative after the four register pushes):
//   0x2C buttons, 0x3C offset (the first type shown), 0x68 loaded (units
//   picked), 0xA4 money left, 0x120 the money shown, 0x70 types (the list
//   offered), 0xCC chosen (the picks in order), 0xB0 fades, 0x88
//   crossfades, 0x138 / 0x188 the light strips' frames and start times.

#include "scenario/dropshiploadout.h"

#include "abstract/abstractclass.h"
#include "bitfont/bitfont.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/dropshipstruct.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mix/mixfileclass.h"
#include "platform/time.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "scenario/buttonfadeeffect.h"
#include "scenario/crossdissolveeffect.h"
#include "scenario/scenarioclass.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"
#include "unittype/unittypeclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstring>

namespace {

char const DropshipFile[] = "D:\\ra2mdpost\\Dropship.cpp"; // 0x8204A8, only for the string table's report

// The light strips beside the four rows of cameos (the table at 0x820334).
char const * const LightNames[4] = {"DGREEN1.SHP", "DGREEN2.SHP", "DGREEN3.SHP", "DGREEN4.SHP"};

// The background by drop ship count: the table at 0x820324 indexed by the
// count (its entry 0 is the end of the string before it, not a name).
char const * const BackNames[4] = {nullptr, "DROP0001.SHP", "DROP0002.SHP", "DROP0003.SHP"};

// The rows of the picked units' slots (0x7E841C, 45 ints): five slots a
// drop ship, the rows for N ships at entries 5 * (row + 3N - 3); the
// entries between the sets are 0.
int const SlotY[45] = {69, 69, 119, 119, 119, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 69, 69, 119, 119, 119, 209, 209, 259, 259,
	259, 0, 0, 0, 0, 0, 39, 39, 89, 89, 89, 159, 159, 209, 209, 209, 279, 279, 329, 329, 329};

// The light strips' rows (0x7E84D0).
int const LightY[4] = {10, 60, 110, 160};

// The armor names by armor type: the pointer table at 0x7E5210 (MERGE: the
// INI readers and WarheadTypeClass keep the same table in
// ini/initypes.cpp and types/warheadtypeclass.cpp).
char const * const ArmorNames[11] = {
	"none", "flak", "plate", "light", "medium", "heavy", "wood", "steel", "concrete", "special_1", "special_2",
};

// swprintf (0x7CA564) into `out`; unbounded in the original, cut at the
// buffer's end here.
template <std::size_t N>
void Format(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

// A narrow string as the executable's swprintf reads it for %s, which
// takes a wide string: the bytes paired into characters, low byte first.
// Modelling: the copy ends with the narrow string (an odd length's last
// byte paired with its terminator); the executable reads pairs until it
// meets a zero pair, past the string into what follows it, which gives the
// same text when the bytes after the terminator are zero, as they are
// behind the executable's names (zero-filled arrays) and its armor names
// (4-aligned in .rdata, zero padding behind each); this build's layout
// puts other bytes there, so reading on would show text the game never
// shows.
template <std::size_t N>
void Narrow_As_Wide(WideChar (&out)[N], char const * text)
{
	std::size_t const length = std::strlen(text);
	std::size_t n = 0;
	for (std::size_t i = 0; i < length && n + 1 < N; i += 2) {
		unsigned const low = static_cast<unsigned char>(text[i]);
		unsigned const high = i + 1 < length ? static_cast<unsigned char>(text[i + 1]) : 0u;
		out[n++] = static_cast<WideChar>(low | (high << 8));
	}
	out[n] = 0;
}

// The AllowableUnits entry for `type` whose maximum is not -1, or -1
// (inlined at each use in the executable).
int Allowed_Index(TechnoTypeClass const * type)
{
	ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
	for (int k = 0; k < scenario->AllowableUnits.Count; ++k) {        // +0x34E4
		if (scenario->AllowableUnits.Items[k] == type                   // +0x34D8
			&& scenario->AllowableUnitMaximums.Items[k] != -1) {        // +0x34F4
			return k;
		}
	}
	return -1;
}

// Whether entry `k` (not -1) of the allowance has been picked as often as
// its maximum allows.
bool Is_Used_Up(int k)
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	return scenario->DropshipUnitCounts.Items[k] >= scenario->AllowableUnitMaximums.Items[k]; // +0x3510, +0x34F4
}

// A whole file read into a block of its own (CCFileClass, not the mix
// cache): GetFileSize, operator new of that size, ReadBytes of the size
// asked again. The header is read from a block of the file's size
// whatever it is: a missing file (size 0) leaves it outside the block.
SHPStruct * Read_Shape(CCFileClass & file)
{
	int const size = file.GetFileSize(); // 0x473C00
	if constexpr (Fixes::Enabled) {
		// FIX DropshipShapeHeaderFloor: the executable (Dropship_Loadout
		// 0x4B6C30) allocates the file's size, so a missing or short file
		// has its 8-byte shape header read from outside the block (heap
		// garbage, which C++ cannot reproduce); this makes the block at
		// least 8 bytes, zeroed (a missing file is a shape of 0 by 0 without
		// frames).
		std::size_t const bytes = size > 8 ? static_cast<std::size_t>(size) : 8u;
		unsigned char * const block = new unsigned char[bytes]();
		file.ReadBytes(block, file.GetFileSize()); // 0x473B10
		return reinterpret_cast<SHPStruct *>(block);
	}
	unsigned char * const block = new unsigned char[static_cast<std::size_t>(size)]; // operator new (0x7C8E17), not zeroed
	file.ReadBytes(block, file.GetFileSize()); // 0x473B10
	return reinterpret_cast<SHPStruct *>(block);
}

void Free_Shape(SHPStruct * shape)
{
	// FIX DropshipShapeFree: the executable (Dropship_Loadout 0x4B6C30)
	// frees these blocks as arrays of SHPStruct (delete[]: the count read
	// from the heap's word before the block, 0x69E500 run on that many
	// records from the block on, then the address 4 bytes before freed),
	// which they are not; C++ cannot reproduce that walk over the heap's
	// own words, so this frees the plain blocks, in both builds.
	delete[] reinterpret_cast<unsigned char *>(shape);
}

// A surface of one byte a pixel over frame 0 of `shape`, as the executable
// builds it in line (Surface::Surface 0x4AEC60 and Buffer::Buffer
// 0x43AD00 under vtable 0x7E2070): the shape's width and height, the
// frame's pixels as its buffer (not its own). The header is read
// unchecked (a null shape faults).
Surface * Shape_Surface(SHPStruct * shape)
{
	if constexpr (Fixes::Enabled) {
		// FIX DropshipNullShape: the executable (Dropship_Loadout 0x4B6C30)
		// reads the header of a null shape (Retrieve's answer for a missing
		// file, a type without a cameo) unchecked, a fault; this gives an
		// empty surface, and Width_Of, Height_Of and Frames_Of answer 0.
		if (shape == nullptr) {
			return new BSurface(0, 0, 1, nullptr);
		}
	}
	return new BSurface(shape->Width, shape->Height, 1, shape->GetPixels(0)); // +0x02, +0x04; 0x69E740
}

// A shape's width, height and frame count, read unchecked (FIX
// DropshipNullShape answers 0 for a null shape).
int Width_Of(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		if (shape == nullptr) { // FIX DropshipNullShape (as above)
			return 0;
		}
	}
	return shape->Width;
}
int Height_Of(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		if (shape == nullptr) { // FIX DropshipNullShape (as above)
			return 0;
		}
	}
	return shape->Height;
}
int Frames_Of(SHPStruct const * shape)
{
	if constexpr (Fixes::Enabled) {
		if (shape == nullptr) { // FIX DropshipNullShape (as above)
			return 0;
		}
	}
	return shape->Frames;
}

// The palette `name` into `palette` (memcpy of 0x300 bytes from the mix
// cache's copy, 0x7CA090), then every component times four (shl 2, each
// byte on its own). A missing file is copied from null, a shorter one
// past its block.
void Load_Palette(BytePalette & palette, char const * name)
{
	void const * const data = MixFileClass::Retrieve(name, false); // 0x5B40B0
	if constexpr (Fixes::Enabled) {
		// FIX DropshipPaletteMissing: the executable (Dropship_Loadout
		// 0x4B6C30) copies the 0x300 bytes from null for a missing palette
		// (a fault) and past the block of a shorter one; this leaves the
		// palette black, and a shorter one's missing entries black.
		palette = BytePalette{};
		if (data != nullptr) {
			CCFileClass file(name);
			int const size = file.GetFileSize();
			std::size_t const count = size < 0 ? 0u : size < 0x300 ? static_cast<std::size_t>(size) : 0x300u;
			std::memcpy(static_cast<void *>(&palette), data, count);
		}
	} else {
		std::memcpy(static_cast<void *>(&palette), data, 0x300); // 0x7CA090, unchecked
	}
	for (int i = 0; i < 256; ++i) {
		ColorStruct & color = palette.Entries[i];
		color.R = static_cast<unsigned char>(color.R << 2);
		color.G = static_cast<unsigned char>(color.G << 2);
		color.B = static_cast<unsigned char>(color.B << 2);
	}
}

bool Same_Rect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// Every draw of the screen goes through these with brightness 1000 and
// nothing else.
void Draw_Shape(ConvertClass * convert, SHPStruct * shape, int frame, RectangleStruct const & bounds)
{
	Point2D const origin{0, 0};
	CC_Draw_Shape(DSurface::Hidden, convert, shape, frame, &origin, &bounds, 0, nullptr, 0, 0, 1000, 0, nullptr, 0,
		0, 0); // 0x88730C; 0x4AED70
}

void Draw_Surface(ConvertClass * convert, Surface * source, RectangleStruct const & sourceRect,
	RectangleStruct const & clip, Blitter * blitter)
{
	Point2D const origin{0, 0};
	Drawing::DrawSurface(DSurface::Hidden, convert, source, &sourceRect, &origin, &clip, nullptr, blitter, 0, 0, 1000,
		0, 0); // 0x4AF2A0
}

} // namespace

WideChar Dropship_CounterText[40];  // 0x8A0870
WideChar Dropship_PreviousText[40]; // 0x8A08C0

// gamemd 0x4B9BD0 ColorStruct::ColorStruct() (?)
ColorStruct * Zero_Color(ColorStruct * color)
{
	color->R = 0;
	color->G = 0;
	color->B = 0;
	return color;
}

// gamemd 0x4B96A0 Dropship_DrawCounter(int, int, Surface *, Point2D *, wchar_t const *, bool, ConvertClass *, Blitter *) (?)
void Dropship_DrawCounter(int value, int previous, Surface * back, Point2D const * point, WideChar const * label,
	bool centered, ConvertClass * convert, Blitter * blitter)
{
	unsigned const style = centered ? 0x146u : 0x46u;
	BitFont * const font = Drawing::GetFont(); // 0x4A60D0
	Format(Dropship_CounterText, u"%s%d", label, value);     // 0x82052C
	Format(Dropship_PreviousText, u"%s%d", label, previous);

	// Where each text starts: centred on the point, or at it.
	int x = point->X;
	int previousX = point->X;
	if (centered) {
		x = point->X - font->GetTextWidth(Dropship_CounterText, 0) / 2;          // 0x433ED0
		previousX = point->X - font->GetTextWidth(Dropship_PreviousText, 0) / 2;
	}

	// The rectangle from the leftmost start, 110 wide (to the other start
	// plus 110 when the new text starts further right), then widened to
	// reach the previous text's start plus 111 (quirk kept: one more than
	// the 110 the first rule uses). The height stays 15 (the two texts
	// share the point's Y: the executable's taller-rectangle rule compares
	// the Y with itself).
	int width = 110;
	int left = x;
	if (x > previousX) {
		width = x - previousX + 110;
		left = previousX;
	}
	if (width + left < previousX + 110) {
		width = previousX - left + 111;
	}
	RectangleStruct const rect{left, point->Y, width, 15};

	// The same rectangle on the background surface, which is centred on
	// the hidden one (the halves rounded toward zero).
	Surface * const hidden = DSurface::Hidden; // 0x88730C
	RectangleStruct source = rect;
	source.X -= (hidden->GetWidth() - back->GetWidth()) / 2;    // slot 31
	source.Y -= (hidden->GetHeight() - back->GetHeight()) / 2;  // slot 32
	Draw_Surface(convert, back, source, rect, blitter);

	RectangleStruct bounds;
	Point2D printed;
	Fancy_Text_Print_Wide(&printed, Dropship_CounterText, hidden, hidden->GetRect(&bounds), point,
		ColorScheme::Find("Yellow", 1), nullptr, style); // 0x820524; 0x68CA50; 0x4A61C0
}

// gamemd 0x4B9890 Dropship_DrawUnitInfo(Surface *, ConvertClass *, TechnoTypeClass *, bool) (?)
void Dropship_DrawUnitInfo(Surface * back, ConvertClass * convert, TechnoTypeClass * type, bool available)
{
	Surface * const hidden = DSurface::Hidden; // 0x88730C
	int const top = (hidden->GetHeight() - back->GetHeight()) / 2;
	int const left = (hidden->GetWidth() - back->GetWidth()) / 2;

	// The box restored from the background (0x437F10, 0x45A130).
	RectangleStruct const source{0x1C2, 0x12C, 0xBE, 0x50};
	RectangleStruct const box(Point2D{0x1C2, 0x12C} + Point2D{left, top}, 0xBE, 0x50);
	Draw_Surface(convert, back, source, box, convert->SelectPlainBlitter(BlitterFlags::None)); // 0x490B90
	if (type == nullptr) {
		return;
	}

	// swprintf's %s takes a wide string; the narrow names are read as one
	// (see Narrow_As_Wide).
	WideChar text[64];
	WideChar name[64];
	Narrow_As_Wide(text, type->Name); // +0x64
	Format(name, u"Name: %s", text);  // 0x8205BC
	WideChar cost[64];
	if (available) {
		Format(cost, u"Cost: %d", type->GetCost()); // slot 43; 0x8205A8
	} else {
		Format(cost, u"Cost: N/A"); // 0x820594
	}
	WideChar armament[64];
	WeaponTypeClass * const weapon = type->GetWeapon(0)->WeaponType; // 0x7177C0, asked twice
	if (weapon != nullptr) {
		Narrow_As_Wide(text, weapon->Name);
		Format(armament, u"Armament: %s", text); // 0x820578
	} else {
		Format(armament, u"Armament: NONE"); // 0x820558
	}
	// The armor's name from the table, indexed unchecked.
	WideChar armor[64];
	if constexpr (Fixes::Enabled) {
		// FIX DropshipArmorName: the executable reads the name pointer of
		// an armor outside 0 to 10 past the table (0x7E5210: other data
		// read as a pointer); this reads it as no name.
		Narrow_As_Wide(text, type->Armor >= 0 && type->Armor < 11 ? ArmorNames[type->Armor] : ""); // +0x9C
	} else {
		Narrow_As_Wide(text, ArmorNames[type->Armor]); // +0x9C
	}
	Format(armor, u"Armor: %s", text);             // 0x820544

	ColorScheme * const scheme = ColorScheme::Find(available ? "Green" : "Red", 1); // 0x82053C, 0x820538
	WideChar const * const lines[4] = {name, armament, armor, cost};
	int const rows[4] = {0x12C, 0x13B, 0x14A, 0x159};
	for (int i = 0; i < 4; ++i) {
		Point2D const where{left + 0x1C2, top + rows[i]};
		RectangleStruct bounds;
		Point2D printed;
		Fancy_Text_Print_Wide(&printed, lines[i], hidden, hidden->GetRect(&bounds), &where, scheme, nullptr, 0x46);
	}
}

// The screen. Its timing is the system clock's (timeGetTime, read afresh
// at each use as the executable does): the cameos fade in 0.5 s, a cross
// dissolve takes about 1.1 s, a click blocks the next for 0.3 s, the light
// strips step every 100 ms, the LOADOUT title every 250 ms, the pilot
// every 150 ms, and the money counter moves every 50 ms.
//
// The executable reads the alpha buffer's bounds at the start unchecked,
// takes the background's name for any drop ship count from its table
// (outside 1 to 3 a word around it read as a name) and the slots' rows past
// theirs for more than three, and divides by the LOADOUT shape's frame
// count; FIX DropshipNoAlphaBuffer, DropshipCountBound and
// DropshipTitleNoFrames in the body guard them. Modelling: the
// allocations use plain new, which does not answer null (an exhausted
// heap ends the game with std::bad_alloc where the executable faults on
// the null object at its first store, or stores a null alpha buffer).
//
// gamemd 0x4B6C30 Dropship_Loadout() (?)
void Dropship_Loadout()
{
	int const dropships = ScenarioClass::Instance->StartingDropships; // 0xA8B230 +0x34D0
	HouseClass * const player = HouseClass::CurrentPlayer;             // 0xA83D4C
	int money = static_cast<int>(player->Available_Money());           // IHouse slot 6
	int shownMoney = 0;

	SHPStruct * lights[4];
	for (int i = 0; i < 4; ++i) {
		CCFileClass file(LightNames[i]); // 0x4739F0, destroyed in line
		lights[i] = Read_Shape(file);
	}
	SHPStruct * const loadout = static_cast<SHPStruct *>(MixFileClass::Retrieve("LOADOUT.SHP", false)); // 0x820518
	SHPStruct * const pilot = static_cast<SHPStruct *>(MixFileClass::Retrieve("PILOTLIT.SHP", false)); // 0x820508
	SHPStruct * const empty = static_cast<SHPStruct *>(MixFileClass::Retrieve("XXICON.SHP", false));   // 0x8204FC

	// The background: read whole like the light strips, its file kept open
	// to the end; a surface over its first frame.
	char const * backName = BackNames[dropships]; // 0x820324, unchecked
	if constexpr (Fixes::Enabled) {
		// FIX DropshipCountBound: the executable reads the background's
		// name pointer for a drop ship count outside 1 to 3 outside its
		// table (0x820324: the bytes of the string before it for 0, the
		// light strips' names after it), and the slots' rows for more than
		// three past theirs (0x7E841C); this reads no file then and puts
		// those rows at Y 0.
		backName = dropships >= 1 && dropships <= 3 ? BackNames[dropships] : "";
	}
	CCFileClass backFile(backName);
	SHPStruct * const back = Read_Shape(backFile);
	Surface * const backSurface = Shape_Surface(back); // [0x54]

	Surface * const hidden = DSurface::Hidden; // 0x88730C
	int const top = (hidden->GetHeight() - back->Height) / 2; // [0x28]
	int const left = (hidden->GetWidth() - back->Width) / 2;  // [0x58]

	// The drawers: DROPSHIP.PAL with 0x35 shades and with one, CAMEO.PAL
	// (into the same palette) with one; all over the primary surface.
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		Zero_Color(&palette.Entries[i]); // 0x4B9BD0
	}
	Load_Palette(palette, "DROPSHIP.PAL"); // 0x8204EC
	ConvertClass * const dropshipConvert
		= new ConvertClass(palette, FileSystem::TEMPERAT_PAL, DSurface::Primary, 0x35, false); // [0x34]; 0x885780
	ConvertClass * const plainConvert
		= new ConvertClass(palette, FileSystem::TEMPERAT_PAL, DSurface::Primary, 1, false); // [0xC8]
	Load_Palette(palette, "CAMEO.PAL"); // 0x8204E0
	ConvertClass * const cameoConvert
		= new ConvertClass(palette, FileSystem::TEMPERAT_PAL, DSurface::Primary, 1, false); // [0xF0]
	Blitter * const backBlitter = dropshipConvert->SelectPlainBlitter(BlitterFlags::None);  // [0xFC]
	Blitter * const cameoBlitter = cameoConvert->SelectPlainBlitter(BlitterFlags::bf_040);  // [0xF8]
	Blitter * const plainBlitter = plainConvert->SelectPlainBlitter(BlitterFlags::bf_040);  // [0x104]
	hidden->Fill(0); // slot 6

	// The types offered: the scenario's allowance (those of the player's
	// house that may be picked at all), else every infantry and vehicle
	// type the house could build at its tech level, civilians and types of
	// 10 or less excepted. The house's bit is its type's index (-1 when it
	// is not listed: bit 31, the shift count's low five bits).
	DynamicVectorClass<TechnoTypeClass *> types(0, nullptr); // [0x70]; 0x478790
	int houseIndex = -1;
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) { // 0xA83CA8
		if (HouseTypeClass::Array.Items[i] == player->Type) { // 0xA83C9C; +0x34
			houseIndex = i;
			break;
		}
	}
	unsigned const ownerBit = 1u << (static_cast<unsigned>(houseIndex) & 31u);
	ScenarioClass * const scenario = ScenarioClass::Instance;
	if (scenario->AllowableUnits.Count > 0) {
		for (int i = 0; i < scenario->AllowableUnits.Count; ++i) {
			TechnoTypeClass * const type = scenario->AllowableUnits.Items[i];
			if ((type->OwnerFlags & ownerBit) != 0 && scenario->AllowableUnitMaximums.Items[i] != 0) { // +0x6CC
				types.AddItem(type);
			}
		}
	} else {
		int const total = UnitTypeClass::Array.Count + InfantryTypeClass::Array.Count; // 0xA83CF0, 0xA8E358
		for (int i = 0; i < total; ++i) {
			int const infantry = InfantryTypeClass::Array.Count;
			TechnoTypeClass * const type = i < infantry ? static_cast<TechnoTypeClass *>(InfantryTypeClass::Array.Items[i])
				: static_cast<TechnoTypeClass *>(UnitTypeClass::Array.Items[i - infantry]);
			if (type->TechLevel > player->TechLevel) { // +0x634, +0x1D4
				continue;
			}
			if (type->WhatAmI() == AbstractType::InfantryType && type->Category == 1) { // slot 11; +0x3BC Civilian
				continue;
			}
			if (type->TechLevel == -1 || type->GetCost() <= 10 || (ownerBit & type->OwnerFlags) == 0) {
				continue;
			}
			types.AddItem(type);
		}
	}

	// The buttons: ids 1 to 8 the cameos (two columns of four), 9 and 10
	// the scroll arrows, 11 on the slots of the picked units (five a drop
	// ship); buttons[id - 1]. The first cameo heads the list.
	int const buttonCount = dropships * 5 + 10; // [0xA0]
	ShapeButtonClass ** const buttons = new ShapeButtonClass *[buttonCount]; // [0x2C]
	bool canScrollDown = types.Count > 8; // [0x32]
	bool canScrollUp = false;             // [0x33]
	int offset = 0;                       // [0x3C]
	unsigned id = 1;
	ShapeButtonClass * head = nullptr; // [0x6C]
	for (int i = 0; i < 8; ++i, ++id) {
		SHPStruct * const shape = i < types.Count ? types.Items[i]->GetCameo() : empty; // slot 38
		ShapeButtonClass * const button = new ShapeButtonClass(id, shape, left + (i % 2) * 68 + 0x1EB,
			top + (i / 2) * 50 + 0x19, 0, 0, true); // 0x69DD30
		button->Drawer = FileSystem::CAMEO_PAL; // +0x50; 0x87F6B0
		buttons[i] = button;
		if (i == 0) {
			head = button;
		} else {
			button->Add(*head); // slot 3
		}
	}
	for (int i = 0; i < 2; ++i, ++id) {
		ShapeButtonClass * const button = new ShapeButtonClass(id,
			static_cast<SHPStruct *>(MixFileClass::Retrieve(i == 0 ? "DROPUP.SHP" : "DROPDOWN.SHP", false)),
			left + (i == 0 ? 0x20F : 0x22D), top + 0xE5, 0, 0, false); // 0x8204D4, 0x8204C4
		button->Drawer = dropshipConvert;
		button->IsSticky = true; // +0x1D
		buttons[8 + i] = button;
		button->Add(*head);
	}
	for (int row = 0; row < dropships; ++row) {
		for (int column = 0; column < 5; ++column, ++id) {
			// The columns at 0, 66, 0, 66 and 132 (the column times 66,
			// less 132 from the third on).
			int const step = column * 66;
			int const x = left + 0x35 + (step < 132 ? step : step - 132);
			int const entry = 5 * (row + 3 * dropships - 3) + column;
			int y = top + SlotY[entry]; // 0x7E841C, unchecked
			if constexpr (Fixes::Enabled) {
				y = top + (entry >= 0 && entry < 45 ? SlotY[entry] : 0); // FIX DropshipCountBound (as above)
			}
			ShapeButtonClass * const button = new ShapeButtonClass(id, nullptr, x, y, 0, 0, false);
			button->Drawer = FileSystem::CAMEO_PAL;
			buttons[id - 1] = button;
			button->Add(*head);
		}
	}
	head->TurnOn(); // 0x723EA0

	bool redraw = true;        // [0x49]
	bool done = false;         // [0x4A]
	bool busy = false;         // [0x27]  a click less than 300 ms ago
	bool lightsForced = false; // [0x1F]  a pick this frame: the light strips redrawn
	int lightFrame[4] = {-1, -1, -1, -1};      // [0x138]
	unsigned lightStart[4] = {0, 0, 0, 0};     // [0x188]
	DynamicVectorClass<ButtonFadeEffect *> fades(0, nullptr); // [0xB0]; 0x4BA2F0
	unsigned const loadoutStart = Platform_TimeGetTime(); // [0x148]
	unsigned lastMoneyTick = loadoutStart;   // [0x100]
	unsigned lastClick = 0;                  // [0x128]
	unsigned pilotStart = 0;                 // [0x12C]
	int pilotFrame = -1;                     // [0x64]
	CDTimerClass pilotTimer;                 // [0xE4]  its Clock word is never set (no data)
	pilotTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	pilotTimer.TimeLeft = 5;
	unsigned loadoutFrame = 0;               // [0x10C]
	DynamicVectorClass<CrossDissolveEffect *> crossfades(0, nullptr); // [0x88]; 0x4BA340
	bool someoneFull = false;                // [0x4B]  set for good by the first pick that uses up a type
	TechnoTypeClass * lastInfo = nullptr;    // [0x134]
	int hoverSlot = -1;                      // [0xA8]
	int loaded = 0;                          // [0x68]
	DynamicVectorClass<TechnoTypeClass *> chosen(0, nullptr); // [0xCC]

	// The alpha buffer becomes the hidden surface's size for the screen.
	RectangleStruct saved{0, 0, 0, 0};
	if constexpr (Fixes::Enabled) {
		// FIX DropshipNoAlphaBuffer: the executable reads the bounds of a
		// missing alpha buffer (0x87E8A4 null) unchecked, a fault; this
		// saves an empty rectangle then.
		if (ABuffer::Instance != nullptr) {
			saved = ABuffer::Instance->Bounds;
		}
	} else {
		saved = ABuffer::Instance->Bounds; // +0x00, unchecked
	}
	WWMouseClass::Instance->HideCursor(); // 0x887640, slot 3
	if (ABuffer::Instance != nullptr) {   // 0x87E8A4
		ABuffer * const old = ABuffer::Instance;
		old->ReleaseSurface(); // 0x410E50, then the free
		delete old;
		ABuffer::Instance = nullptr;
	}
	int const hiddenHeight = hidden->GetHeight();
	int const hiddenWidth = hidden->GetWidth();
	ABuffer::Instance = new ABuffer(RectangleStruct{0, 0, hiddenWidth, hiddenHeight}); // operator new(0x30), 0x410CE0
	WWMouseClass::Instance->ShowCursor(); // slot 4
	DSurface::Temp = hidden;              // 0x887314
	InputManagerClass::Instance->DoSomething(); // 0x87F770; 0x54F720

	Point2D const counterPoint{left + 0x1F4, top + 0x181};

	do {
		bool drawn = false; // [0x17]

		// Everything drawn again on the first frame and when the dialog
		// frame asks for it (0x8A00A0, set by MSEngine::Redraw_All).
		bool full = redraw;
		if (MSEngine::RedrawPending) { // 0x8A00A0
			MSEngine::RedrawPending = false;
			full = true;
		}
		if (full) {
			redraw = false;
			drawn = true;
			Draw_Shape(dropshipConvert, back, 0, RectangleStruct{left, top, back->Width, back->Height});
			for (int i = 0; i < buttonCount; ++i) {
				int k = -1;
				if (offset + i < types.Count) {
					k = Allowed_Index(types.Items[offset + i]);
				}
				// Quirk kept: the rectangle is the button's corner moved by
				// the background's corner again.
				unsigned short const alpha = i < 8 && k != -1 && Is_Used_Up(k) ? 0x3F : 0x7F;
				ABuffer::Instance->FillRect(alpha,
					RectangleStruct{buttons[i]->X + left, buttons[i]->Y + top, 0x40, 0x30}); // 0x411310
				buttons[i]->Draw(false); // slot 27
			}
		}

		Game::CallBack(); // 0x48D080
		unsigned const key = head->Input(); // slot 10
		if (!busy && (key & 0x8000) != 0) {
			unsigned const clicked = key & ~0x8000u;
			lastClick = Platform_TimeGetTime();
			if (clicked <= 8 && loaded < dropships * 5) {
				// A cameo: the type goes into the next slot, unless the
				// money or its allowance does not allow it.
				int const index = static_cast<int>(clicked) + offset - 1; // [0x4C]
				if (index >= 0 && index < types.Count) {
					TechnoTypeClass * const type = types.Items[index];
					int const k = Allowed_Index(type);
					int const after = static_cast<int>(static_cast<unsigned>(money) - static_cast<unsigned>(type->GetCost()));
					if (after >= 0 && !(k != -1 && Is_Used_Up(k))) {
						ShapeButtonClass * const slot = buttons[loaded + 10];
						slot->SetShape(type->GetCameo(), 0, 0); // slot 34
						SHPStruct * const cameo = type->GetCameo();
						Surface * const picture = Shape_Surface(cameo);
						CrossDissolveEffect * const effect = new CrossDissolveEffect; // 0x4C
						effect->FromRect = RectangleStruct{slot->X - left, slot->Y - top, slot->Width, slot->Height};
						effect->ToRect = RectangleStruct{0, 0, Width_Of(cameo), Height_Of(cameo)};
						effect->DestRect = RectangleStruct{slot->X, slot->Y, slot->Width, slot->Height};
						effect->From = backSurface;
						effect->To = picture;
						effect->Step = 0;
						effect->StartTime = Platform_TimeGetTime();
						effect->FromBlitter = plainBlitter;
						effect->ToBlitter = cameoBlitter;
						effect->Done = false;
						crossfades.AddItem(effect);
						if (k != -1) {
							++scenario->DropshipUnitCounts.Items[k];
						}
						chosen.AddItem(type);
						++loaded;
						drawn = true;
						busy = true;

						// The row's light strip starts unless it runs.
						int const row = (static_cast<int>(clicked) - 1) / 2;
						if (lightFrame[row] == -1) {
							lightFrame[row] = 0;
							lightStart[row] = Platform_TimeGetTime();
						}
						lightsForced = true;

						// The cameo fades unless it fades already; it stays
						// dim when the pick used its type up.
						bool fading = false;
						for (int i = 0; i < fades.Count; ++i) {
							if (fades.Items[i]->Index == index) {
								fading = true;
								break;
							}
						}
						if (!fading) {
							ButtonFadeEffect * const fade = new ButtonFadeEffect; // 0x14
							fade->StartTime = Platform_TimeGetTime();
							fade->Index = index;
							fade->Alpha = 127.0f;
							fade->Direction = -1.0f;
							fade->StayDim = false;
							if (k != -1 && Is_Used_Up(k)) {
								someoneFull = true;
								fade->StayDim = true;
							}
							fades.AddItem(fade);
						}
						money -= type->GetCost();
					}
				}
			} else if (clicked == 9 || clicked == 10) {
				// An arrow: two cameos (one row) up or down.
				if (clicked == 9 ? canScrollUp : canScrollDown) {
					offset += clicked == 9 ? -2 : 2;
					for (int i = 0; i < 8; ++i) {
						int const j = offset + i;
						buttons[i]->SetShape(j < types.Count ? types.Items[j]->GetCameo() : empty, 0, 0);
						unsigned short alpha = 0x7F;
						if (j < types.Count) {
							int const k = Allowed_Index(types.Items[j]);
							if (k != -1 && Is_Used_Up(k)) {
								alpha = 0x3F;
							}
						}
						// Quirk kept: here the button's own corner (not
						// moved by the background's, as the full redraw
						// does).
						ABuffer::Instance->FillRect(alpha, RectangleStruct{buttons[i]->X, buttons[i]->Y, 0x40, 0x30});
						buttons[i]->Draw(true);
					}
					ShapeButtonClass * const arrow = buttons[clicked - 1];
					arrow->IsPressed = false; // +0x2C
					arrow->Draw(true);
					canScrollUp = offset != 0;
					drawn = true;
					canScrollDown = offset < types.Count - 8;
				}
			} else if (clicked >= 11 && static_cast<int>(clicked) < dropships * 5 + 11
				&& static_cast<int>(clicked) - 11 < chosen.Count) {
				// A slot: the unit goes back; the slots after it move up
				// one and the last one empties.
				int const picked = static_cast<int>(clicked) - 11;
				TechnoTypeClass * const type = chosen.Items[picked];
				int const k = Allowed_Index(type);
				if (k != -1) {
					if (Is_Used_Up(k)) {
						// Its cameo, dim, brightens again.
						for (int j = 0; j < types.Count; ++j) {
							if (types.Items[j] == type) {
								ButtonFadeEffect * const fade = new ButtonFadeEffect;
								fade->StartTime = Platform_TimeGetTime();
								fade->Index = j;
								fade->Alpha = 127.0f;
								fade->Direction = -1.0f;
								fade->StayDim = false;
								fade->Direction = 1.0f;
								fade->Alpha = 63.0f;
								fades.AddItem(fade);
								break;
							}
						}
					}
					--scenario->DropshipUnitCounts.Items[k];
				}
				money += type->GetCost();
				chosen.RemoveItem(picked);
				drawn = true;
				int const moves = loaded - picked - 1;
				for (int m = 0; m < moves; ++m) {
					ShapeButtonClass * const slot = buttons[clicked - 1 + m];
					ShapeButtonClass * const next = buttons[clicked + m];
					Surface * const before = Shape_Surface(slot->ShapeData); // +0x58
					slot->SetShape(next->ShapeData, 0, 0);
					Surface * const moved = Shape_Surface(slot->ShapeData);
					CrossDissolveEffect * const effect = new CrossDissolveEffect;
					effect->Step = 0;
					effect->FromRect = RectangleStruct{0, 0, slot->Width, slot->Height};
					effect->ToRect = RectangleStruct{0, 0, slot->Width, slot->Height};
					effect->DestRect = RectangleStruct{slot->X, slot->Y, slot->Width, slot->Height};
					effect->From = before;
					effect->To = moved;
					effect->StartTime = Platform_TimeGetTime();
					effect->FromBlitter = cameoBlitter;
					effect->ToBlitter = cameoBlitter;
					effect->Done = false;
					crossfades.AddItem(effect);
				}
				ShapeButtonClass * const last = buttons[loaded + 9];
				SHPStruct * const shape = last->ShapeData;
				Surface * const picture = Shape_Surface(shape);
				CrossDissolveEffect * const effect = new CrossDissolveEffect;
				effect->Step = 0;
				effect->FromRect = RectangleStruct{0, 0, Width_Of(shape), Height_Of(shape)};
				effect->ToRect = RectangleStruct{last->X - left, last->Y - top, last->Width, last->Height};
				effect->DestRect = RectangleStruct{last->X, last->Y, last->Width, last->Height};
				effect->From = picture;
				effect->To = backSurface;
				effect->StartTime = Platform_TimeGetTime();
				effect->FromBlitter = cameoBlitter;
				effect->ToBlitter = plainBlitter;
				effect->Done = false;
				crossfades.AddItem(effect);
				last->SetShape(nullptr, 0, 0);
				--loaded;
			}
		} else if (key == 0x20) {
			done = true; // space (also while busy)
		}

		// A held arrow that can scroll is drawn (pressed).
		ShapeButtonClass * const up = buttons[8];
		if (up->IsPressed && canScrollUp && !busy) {
			up->Draw(false);
			drawn = true;
		}
		ShapeButtonClass * const down = buttons[9];
		if (down->IsPressed && canScrollDown && !busy) {
			down->Draw(false);
			drawn = true;
		}

		// The light strips: a frame every 100 ms, then the background
		// again. Quirk kept: the frame drawn is the one before the step
		// (the strip shows frame 0 twice and never its new frame on the
		// step it reaches).
		for (int row = 0; row < 4; ++row) {
			int const frame = lightFrame[row];
			if (frame == -1) {
				continue;
			}
			int const step = static_cast<int>((Platform_TimeGetTime() - lightStart[row]) / 100u);
			if (step == frame && !lightsForced) {
				continue;
			}
			SHPStruct * const light = lights[row];
			int const x = left + 0x173;
			int const y = top + LightY[row];
			RectangleStruct const rect{x, y, light->Width, light->Height};
			if (step > light->Frames) {
				Draw_Surface(dropshipConvert, backSurface, RectangleStruct{x - left, y - top, light->Width, light->Height},
					rect, backBlitter);
				lightFrame[row] = -1;
			} else {
				Draw_Shape(dropshipConvert, light, frame, rect);
				lightFrame[row] = step;
			}
			drawn = true;
		}

		// The cameo fades, last first: the alpha down from 127 to 63 over
		// 0.45 s, then up again; when it changes it is filled under the
		// cameo (when shown; quirk kept: an index nine past the first shown
		// counts as shown, the fill lands below the cameos and the up arrow
		// is drawn) and the cameo drawn. At 127, or at 63 for one that
		// stays dim, the fade ends.
		for (int i = fades.Count - 1; i >= 0; --i) {
			ButtonFadeEffect * const fade = fades.Items[i];
			int alpha;
			if (fade->Direction < 0.0f) { // 0x7E1748
				unsigned const now = Platform_TimeGetTime();
				alpha = 127 - static_cast<int>((now * 10 - fade->StartTime * 10) / 70u);
				if (alpha < 63) {
					alpha = 63;
					fade->Direction = 1.0f;
					fade->StartTime = Platform_TimeGetTime();
				}
			} else {
				unsigned const now = Platform_TimeGetTime();
				alpha = static_cast<int>((now * 10 - fade->StartTime * 10) / 70u) + 63;
				if (alpha > 127) {
					alpha = 127;
				}
			}
			float const value = static_cast<float>(alpha); // fild, fst
			if (value == fade->Alpha) {
				continue;
			}
			fade->Alpha = value;
			if (fade->Index >= offset && fade->Index <= offset + 8) {
				int const shown = fade->Index - offset;
				ABuffer::Instance->FillRect(static_cast<unsigned short>(FPU::Ftol(fade->Alpha)),
					RectangleStruct{left + (shown % 2) * 68 + 0x1EB, top + (shown / 2) * 50 + 0x19, 0x40, 0x30});
				buttons[shown]->Draw(true);
				drawn = true;
			}
			if (fade->Alpha == 127.0f || (fade->StayDim && fade->Alpha == 63.0f)) {
				delete fade;
				fades.RemoveItem(i);
			}
		}

		// The cross dissolves, first first: the step from 0 to 255 over
		// about 1.1 s. An effect on the rectangle of an earlier one does
		// not draw its first picture, and draws again whenever an earlier
		// one has drawn.
		for (int i = 0; i < crossfades.Count; ++i) {
			CrossDissolveEffect * const effect = crossfades.Items[i];
			bool pending = false;
			bool drawFrom = true;
			for (int j = i - 1; j >= 0; --j) {
				CrossDissolveEffect const * const earlier = crossfades.Items[j];
				if (Same_Rect(earlier->DestRect, effect->DestRect)) {
					drawFrom = false;
					pending = pending || earlier->Done;
				}
			}
			unsigned step = (Platform_TimeGetTime() * 7 - effect->StartTime * 7) / 30u;
			if (step > 255) {
				step = 255;
			} else {
				// Quirk kept: asked again (so a step past 255 may stay
				// for a frame).
				step = (Platform_TimeGetTime() * 7 - effect->StartTime * 7) / 30u;
			}
			if (static_cast<int>(step) != effect->Step || pending) {
				effect->Step = static_cast<int>(step);
				if (drawFrom) {
					Draw_Surface(dropshipConvert, effect->From, effect->FromRect, effect->DestRect, effect->FromBlitter);
				}
				ABuffer::Instance->FillRect(static_cast<unsigned short>(effect->Step), effect->DestRect);
				Draw_Surface(cameoConvert, effect->To, effect->ToRect, effect->DestRect, effect->ToBlitter);
				effect->Done = true;
				drawn = true;
			}
			if (step == 255) {
				if (effect->From != backSurface && effect->From != nullptr) {
					delete effect->From; // slot 0
				}
				if (effect->To != backSurface && effect->To != nullptr) {
					delete effect->To;
				}
				delete effect;
				crossfades.RemoveItem(i);
				--i;
			}
		}

		busy = Platform_TimeGetTime() - lastClick < 300;

		// The LOADOUT title: a frame every 250 ms, round and round.
		int const titleFrames = Frames_Of(loadout);
		unsigned title = 0;
		if constexpr (Fixes::Enabled) {
			// FIX DropshipTitleNoFrames: the executable divides by the
			// LOADOUT shape's frame count (a divide fault for none); this
			// stays at frame 0 then.
			title = titleFrames != 0
				? (Platform_TimeGetTime() - loadoutStart) / 250u % static_cast<unsigned>(titleFrames) : 0u;
		} else {
			title = (Platform_TimeGetTime() - loadoutStart) / 250u % static_cast<unsigned>(titleFrames);
		}
		if (title != loadoutFrame) {
			loadoutFrame = title;
			Draw_Shape(dropshipConvert, loadout, static_cast<int>(title),
				RectangleStruct{left + 0x2D, top, Width_Of(loadout), Height_Of(loadout)});
			drawn = true;
		}

		// The money counter moves toward the money left every 50 ms, by
		// the root of the difference times the time since the last move
		// times 0.04 (all of the difference when that is less).
		unsigned const now = Platform_TimeGetTime();
		if (money != shownMoney) {
			unsigned const elapsed = now - lastMoneyTick;
			if (elapsed >= 50) {
				unsigned const delta = static_cast<unsigned>(money) - static_cast<unsigned>(shownMoney);
				int const difference = static_cast<int>(static_cast<int>(delta) < 0 ? 0u - delta : delta);
				double const differenceD = difference;
				double const elapsedD = static_cast<double>(elapsed); // fild QWORD of the zero-extended value
				// Computed twice in the executable, the same both times.
				double const rate = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::sqrt(differenceD), elapsedD), 0.04); // 0x7E8540
				int change = rate < differenceD ? FPU::Ftol(rate) : FPU::Ftol(differenceD); // 0x7C5F00
				if (money < shownMoney) {
					change = static_cast<int>(0u - static_cast<unsigned>(change));
				}
				int const previous = shownMoney;
				shownMoney = static_cast<int>(static_cast<unsigned>(shownMoney) + static_cast<unsigned>(change));
				Dropship_DrawCounter(shownMoney, previous, backSurface, &counterPoint,
					StringTable::LoadString("TXT_CREDITS_COLON", nullptr, DropshipFile, 0x369), false, dropshipConvert,
					backBlitter); // 0x820494; 0x734E60
				drawn = true;
				lastMoneyTick = now;
			}
		} else {
			lastMoneyTick = now;
		}

		// The pilot's light: by chance (2% every 5 ticks, 80 ms) it runs
		// its frames, 150 ms each, then the background again and a pause of
		// 60 ticks.
		RectangleStruct const pilotRect{left + 0x11C, top + 0x97, Width_Of(pilot), Height_Of(pilot)};
		if (pilotFrame >= 0) {
			int const frame = static_cast<int>((Platform_TimeGetTime() - pilotStart) / 150u);
			if (frame != pilotFrame) {
				if (frame < Frames_Of(pilot)) {
					pilotFrame = frame;
					Draw_Shape(dropshipConvert, pilot, frame, pilotRect);
				} else {
					Draw_Surface(dropshipConvert, backSurface,
						RectangleStruct{0x11C, 0x97, Width_Of(pilot), Height_Of(pilot)}, pilotRect, backBlitter);
					pilotFrame = -1;
					pilotTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
					pilotTimer.TimeLeft = 60;
				}
				drawn = true;
			}
		} else if (pilotTimer.GetSystemTimeLeft() == 0) {
			int const chance = scenario->Random.RandomRanged(0, 0x7FFFFFFE); // +0x218; 0x65C7E0
			if (FPU::Chop_Multiply(static_cast<double>(chance), 4.656612877414201e-10)
				< static_cast<double>(0.02f)) { // 0x7E3570, 0x7E840C
				pilotFrame = 0;
				pilotStart = Platform_TimeGetTime();
				Draw_Shape(dropshipConvert, pilot, 0, pilotRect);
				drawn = true;
			}
			pilotTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
			pilotTimer.TimeLeft = 5;
		}

		// The cameo under the mouse: its type's information, a frame round
		// it (green when it may be picked, red when its allowance is used
		// up), and the hidden surface shown when anything was drawn.
		Point2D mouse;
		WWMouseClass::Instance->GetCoords(&mouse); // slot 13
		TechnoTypeClass * hoverType = nullptr;
		int const previousSlot = hoverSlot;
		hoverSlot = -1;
		if (mouse.X >= left + 0x1EB && mouse.X < left + 0x1EB + 0x88 && mouse.Y >= top + 0x19
			&& mouse.Y < top + 0x19 + 0xC8) {
			int const column = (mouse.X - left - 0x1EB) / 68;
			int const row = (mouse.Y - top - 0x19) / 50;
			int const cellX = left + column * 68 + 0x1EB;
			int const cellY = top + row * 50 + 0x19;
			if (mouse.X >= cellX && mouse.X < cellX + 0x40 && mouse.Y >= cellY && mouse.Y < cellY + 0x30
				&& column + row * 2 + offset < types.Count) {
				hoverType = types.Items[column + row * 2 + offset];
				hoverSlot = column + row * 2;
			}
		}
		bool available = true;
		int const k = Allowed_Index(hoverType);
		if (k != -1) {
			available = !Is_Used_Up(k);
		}
		bool show = drawn;
		if (hoverType != lastInfo || someoneFull) {
			Dropship_DrawUnitInfo(backSurface, dropshipConvert, hoverType, available);
			lastInfo = hoverType;
			show = true;
		}
		lightsForced = false;
		if (show) {
			if (hoverSlot != previousSlot && previousSlot != -1) {
				buttons[previousSlot]->Draw(true);
			}
			if (hoverSlot != -1) {
				unsigned const color = available ? Drawing::RGB_To_Int(0, 0xFF, 0) : Drawing::RGB_To_Int(0xFF, 0, 0); // 0x8A0DD0..0x8A0DE4
				RectangleStruct const frame{left + (hoverSlot % 2) * 68 + 0x1EB, top + (hoverSlot / 2) * 50 + 0x19,
					0x40, 0x30};
				hidden->DrawRect(&frame, color); // slot 22
			}
			DisplayClass::UpdatePrimarySurface(true, hidden, nullptr); // 0x4F4780
		}
	} while (!done);

	// The picks into the drop ships, five a ship. Quirk kept: a type whose
	// allowance is used up is left out, and the picks counted it up
	// already (so the last allowed pick of a type is always dropped, and
	// the count counts it twice).
	for (int i = 0; i < chosen.Count; ++i) {
		TechnoTypeClass * const type = chosen.Items[i];
		DropshipStruct & ship = player->DropshipData[i / 5]; // +0x5670
		if (ship.Count >= 5) {                                  // +0x10
			continue;
		}
		int const k = Allowed_Index(type);
		if (k != -1 && Is_Used_Up(k)) {
			continue;
		}
		ship.Types[ship.Count] = type; // +0x14
		++ship.Count;
		ship.TotalCost += type->GetCost(); // +0x28
		if (k != -1) {
			++scenario->DropshipUnitCounts.Items[k];
		}
	}

	delete dropshipConvert; // slot 0, each tested for null
	delete cameoConvert;
	delete plainConvert;
	delete backSurface;
	Free_Shape(back);
	for (SHPStruct * light : lights) {
		Free_Shape(light);
	}
	for (int i = 0; i < buttonCount; ++i) {
		delete buttons[i];
	}
	delete[] buttons;

	// The alpha and depth buffers back to the size they had.
	WWMouseClass::Instance->HideCursor();
	if (ABuffer::Instance != nullptr) {
		ABuffer * const old = ABuffer::Instance;
		old->ReleaseSurface();
		delete old;
		ABuffer::Instance = nullptr;
	}
	ABuffer::Instance = new ABuffer(saved);
	if (ZBuffer::Instance != nullptr) { // 0x887644
		ZBuffer * const old = ZBuffer::Instance;
		old->ReleaseSurface(); // 0x7BCAE0, then the free
		delete old;
		ZBuffer::Instance = nullptr;
	}
	ZBuffer::Instance = new ZBuffer(saved); // operator new(0x30), 0x7BC970
	WWMouseClass::Instance->ShowCursor();
	// Quirk kept: the effects still running stay allocated (the vectors
	// free only their storage), as do their surfaces.
}

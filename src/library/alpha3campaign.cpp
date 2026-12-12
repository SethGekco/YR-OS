// Library Alpha 3 (RockPatch 1.06): the campaign menu's third button
// (3rdbutton.htm). Not a game function. See alpha3.h.

#include "library/alpha3.h"

#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "core/basicstructures.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/library.h"

#include <cstring>

namespace Library::Alpha3 {

namespace {

// [General] ThirdCampaignButton= (1.08, Adding_a_third_Campaign_Button.htm:
// "put ThirdCampaignButton=yes into the [General] section"; CE's
// [UISettings] ShowThirdButton=).
bool ThirdKey = false;

// 1.06 and 1.07 change the menu always (the help: "the buttons ... have
// been moved"); from 1.08 on only with the key.
bool Menu_On()
{
	int const series = Alpha_Series();
	return series >= 3 && (series < 5 || ThirdKey);
}

// The third button's art, loaded once a campaign menu asks for it (kept
// until Reset).
SHPStruct * ThirdShape = nullptr;
bool ThirdShapeAllocated = false;
BytePalette * ThirdPalette = nullptr;
ConvertClass * ThirdConvert = nullptr;
bool ThirdLoaded = false;

void Load_Third_Button()
{
	if (ThirdLoaded) {
		return;
	}
	ThirdLoaded = true;
	ThirdShape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx("THIRDBUTTON.SHP", ThirdShapeAllocated));
	if (ThirdShape != nullptr) {
		ConvertClass::CreateFromFile("THIRDBUTTON.PAL", ThirdPalette, ThirdConvert);
	}
}

// The menu's ids (game/selectgame.cpp).
int const CampaignDialog = 0x94;
int const AlliedButton = 0x6EA;
int const ThirdButton = 0x6EB;
int const SovietButton = 0x6EC;
int const AlliedLabel = 0x7A7;
int const SovietLabel = 0x7A8;
int const Slider = 0x50F;
int const DifficultyLabel = 0x71E;
int const HarderLabel = 0x670;

// The modelled layout: the three buttons one above the other (Allied,
// Soviet, the third), the Allied and Soviet labels under their buttons,
// the difficulty slider and its labels at the bottom. In dialog units for
// the template (a screen under 800 wide), in pixels for the fixed places
// gamemd gives the menu on a screen 800 wide or more
// (OwnerDraw::GetFixedControlRect).
struct Place
{
	int Id;
	short X;
	short Y;
	short Width;
	short Height;
};
Place const Layout[8] = {
	{AlliedButton, 125, 2, 174, 87},
	{AlliedLabel, 4, 90, 415, 13},
	{SovietButton, 125, 105, 173, 86},
	{SovietLabel, 3, 192, 420, 13},
	{ThirdButton, 125, 207, 174, 87},
	{Slider, 137, 300, 140, 14},
	{DifficultyLabel, 137, 316, 75, 12},
	{HarderLabel, 203, 316, 75, 12},
};
Place const Pixels[8] = {
	{AlliedButton, 0x8D, 10, 0x15C, 0x88},
	{AlliedLabel, 10, 148, 0x262, 0x14},
	{SovietButton, 0x8D, 175, 0x15C, 0x88},
	{SovietLabel, 10, 313, 0x262, 0x14},
	{ThirdButton, 0x8D, 340, 0x15C, 0x88},
	{Slider, 0xB1, 498, 0x110, 0x16},
	{DifficultyLabel, 0xB1, 524, 0x8D, 0x14},
	{HarderLabel, 0x135, 524, 0x8D, 0x14},
};

Place const * Find_Place(Place const (&table)[8], int id)
{
	for (Place const & place : table) {
		if (place.Id == id) {
			return &place;
		}
	}
	return nullptr;
}

Place const * Place_Of(int id)
{
	return Find_Place(Layout, id);
}

unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

unsigned Dword(unsigned char const * at)
{
	return Word(at) | Word(at + 2) << 16;
}

void Put_Word(unsigned char * at, unsigned value)
{
	at[0] = static_cast<unsigned char>(value);
	at[1] = static_cast<unsigned char>(value >> 8);
}

// The length in bytes of a template string or ordinal at `at` (sz_Or_Ord),
// or -1 past `end`.
int Field_Size(unsigned char const * at, unsigned char const * end)
{
	if (at + 2 > end) {
		return -1;
	}
	unsigned const first = Word(at);
	if (first == 0) {
		return 2;
	}
	if (first == 0xFFFF) {
		return at + 4 <= end ? 4 : -1;
	}
	unsigned char const * scan = at;
	while (scan + 2 <= end) {
		if (Word(scan) == 0) {
			return static_cast<int>(scan + 2 - at);
		}
		scan += 2;
	}
	return -1;
}

// The menu's template with the layout and the third button (DLGTEMPLATEEX).
unsigned char Built[0x1000];

} // namespace

void const * Dialog_Template(int id, void const * original)
{
	if (id != CampaignDialog || original == nullptr || !Menu_On()) {
		return nullptr;
	}
	Load_Third_Button();
	auto const * const source = static_cast<unsigned char const *>(original);
	// The template's size is not known here (a locked resource): the
	// parse stops at its own fields, read no farther than 4,096 bytes.
	unsigned const size = 0x1000;
	unsigned char const * const end = source + size;
	// DLGTEMPLATEEX: dlgVer 1, signature 0xFFFF, then helpID, exStyle,
	// style, cDlgItems (+0x10), x, y, cx, cy; menu, class, title; with
	// DS_SETFONT (0x40) the point size, weight, italic, charset, typeface.
	if (size < 0x1A || Word(source) != 1 || Word(source + 2) != 0xFFFF) {
		return nullptr;
	}
	unsigned const style = Dword(source + 0x0C);
	unsigned const count = Word(source + 0x10);
	unsigned char const * at = source + 0x1A;
	for (int field = 0; field < 3; ++field) {
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	if ((style & 0x40) != 0) {
		at += 6;
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	unsigned const header = static_cast<unsigned>(at - source);
	if (header > sizeof(Built)) {
		return nullptr;
	}
	std::memcpy(Built, source, header);
	unsigned out = header;
	unsigned char const * allied = nullptr;
	unsigned alliedSize = 0;
	bool soviet = false;
	for (unsigned item = 0; item < count; ++item) {
		// Each item DWORD-aligned: helpID, exStyle, style, x, y, cx, cy
		// (+0x0C), id (+0x14, a DWORD), class, title, the extra count and
		// its bytes.
		unsigned const offset = (static_cast<unsigned>(at - source) + 3) & ~3u;
		at = source + offset;
		if (at + 0x18 > end) {
			return nullptr;
		}
		unsigned char const * scan = at + 0x18;
		for (int field = 0; field < 2; ++field) {
			int const length = Field_Size(scan, end);
			if (length < 0) {
				return nullptr;
			}
			scan += length;
		}
		if (scan + 2 > end) {
			return nullptr;
		}
		scan += 2 + Word(scan);
		if (scan > end) {
			return nullptr;
		}
		unsigned const itemSize = static_cast<unsigned>(scan - at);
		out = (out + 3) & ~3u;
		if (out + itemSize > sizeof(Built)) {
			return nullptr;
		}
		std::memcpy(Built + out, at, itemSize);
		int const control = static_cast<int>(Dword(at + 0x14));
		if (Place const * const place = Place_Of(control)) {
			if (control == ThirdButton) {
				return nullptr; // a menu with its own third button: left as it is
			}
			Put_Word(Built + out + 0x0C, static_cast<unsigned short>(place->X));
			Put_Word(Built + out + 0x0E, static_cast<unsigned short>(place->Y));
			Put_Word(Built + out + 0x10, static_cast<unsigned short>(place->Width));
			Put_Word(Built + out + 0x12, static_cast<unsigned short>(place->Height));
		}
		if (control == AlliedButton) {
			allied = at;
			alliedSize = itemSize;
		}
		soviet = soviet || control == SovietButton;
		out += itemSize;
		at = scan;
	}
	if (allied == nullptr || !soviet) {
		return nullptr;
	}
	// The third button: the Allied button's item (its class and style),
	// placed, with the third id; only when its shape was found.
	unsigned added = 0;
	if (ThirdShape != nullptr) {
		out = (out + 3) & ~3u;
		if (out + alliedSize > sizeof(Built)) {
			return nullptr;
		}
		std::memcpy(Built + out, allied, alliedSize);
		Place const * const place = Place_Of(ThirdButton);
		Put_Word(Built + out + 0x0C, static_cast<unsigned short>(place->X));
		Put_Word(Built + out + 0x0E, static_cast<unsigned short>(place->Y));
		Put_Word(Built + out + 0x10, static_cast<unsigned short>(place->Width));
		Put_Word(Built + out + 0x12, static_cast<unsigned short>(place->Height));
		Put_Word(Built + out + 0x14, static_cast<unsigned>(ThirdButton));
		Put_Word(Built + out + 0x16, 0);
		out += alliedSize;
		added = 1;
	}
	Put_Word(Built + 0x10, count + added);
	return Built;
}

bool Campaign_Control_Rect(int dialog, int id, int renderWidth, RectangleStruct * rect)
{
	if (dialog != CampaignDialog || renderWidth < 800 || !Menu_On()) {
		return false;
	}
	Place const * const place = Find_Place(Pixels, id);
	if (place == nullptr) {
		return false;
	}
	*rect = RectangleStruct{place->X, place->Y, place->Width, place->Height};
	return true;
}

SHPStruct * Third_Button_Shape(int dialog, int id)
{
	return dialog == CampaignDialog && id == ThirdButton && Menu_On() ? ThirdShape : nullptr;
}

ConvertClass * Third_Button_Drawer(int dialog, int id)
{
	return dialog == CampaignDialog && id == ThirdButton && Menu_On() && ThirdShape != nullptr ? ThirdConvert
		: nullptr;
}

void Read_Campaign_Menu(CCINIClass * ini)
{
	ThirdKey = Alpha7::Renamed() ? ini->ReadBool("UISettings", "ShowThirdButton", ThirdKey)
		: ini->ReadBool("General", "ThirdCampaignButton", ThirdKey);
}

void Reset_Campaign_Menu()
{
	ThirdKey = false;
	if (ThirdShapeAllocated && ThirdShape != nullptr) {
		ThirdShape->~SHPStruct();
		::operator delete(ThirdShape);
	}
	ThirdShape = nullptr;
	ThirdShapeAllocated = false;
	if (ThirdPalette != nullptr) {
		::operator delete(ThirdPalette);
		ThirdPalette = nullptr;
	}
	if (ThirdConvert != nullptr) {
		delete ThirdConvert;
		ThirdConvert = nullptr;
	}
	ThirdLoaded = false;
}

} // namespace Library::Alpha3

#include "library/gamma1.h"

#include "library/library.h"
#include "platform/window.h"

#include <cstring>

// Not game functions: library Gamma 1's random map changes (the release
// manual's "Random Map Generator": the Archipelago terrain and the Desert
// tileset offered, the 'Place Urban Areas' box with its hard-coded
// objects; ares.mix's three strings); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// The box's state, kept for the session (the dialog's other choices are
// kept by MapSeedClass itself).
bool UrbanAreas = false;

int const RandomMapDialog = 0x105; // Random_Map_Dialog's template
int const UrbanBoxId = 0x6C6;      // unused by the dialog's 25 controls
// The box: under the players' slider (y 163, 13 high), in the labels'
// column, as wide as the lists (modelled; the manual gives no place).
int const BoxX = 74;
int const BoxY = 185;
int const BoxWidth = 150;
int const BoxHeight = 10;
// A check box as the skirmish menu's (BS_AUTOCHECKBOX, WS_CHILD,
// WS_VISIBLE): its title a label the dialog code turns into text.
unsigned const BoxStyle = 0x50000003u;
char const BoxTitle[] = "GUI:UrbanAreas";

// "The objects placed by this feature are hard-coded to the following
// list for the time being".
char const * const Structures[] = {"CABUNK01", "CABUNK02", "CAARMY01", "CAARMY02", "CAARMY03", "CAARMY04", "CACHIG03",
	"CANEWY01", "CANEWY14", "CANWY09", "CANWY26", "CANWY25", "CATEXS07"};
// The infantry first, then the vehicles.
char const * const People[] = {"CIV1", "CIV2", "CIV3", "CIVA", "CIVB", "CIVC", "TRUCKA", "TRUCKB", "COP", "EUROC", "SUVW",
	"SUVB", "FTRK", "AMBU"};
int const PeopleInfantry = 6;

// ares.mix's ares.csf: "a few new strings that are used by the Random
// Map Generator".
struct DefaultText
{
	char const * Label;
	char16_t const * Text;
};
DefaultText const Defaults[] = {
	{"GUI:UrbanAreas", u"Create Urban Areas"},
	{"Name:Desert", u"Desert"},
	{"STT:RMGUrbanAreas", u"Choose whether urban areas will be present on the map."},
};
// Gamma 2 (0.2): ares.mix's thirteen.
DefaultText const SecondDefaults[] = {
	{"GUI:SelectCampaign", u"Select your Campaign"},
	{"GUI:PlayMission", u"Play"},
	{"STT:MultiEngineer", u"Engineers can capture damaged buildings only."},
	{"STT:PlayerColorLilac", u"Choose this to be lilac."},
	{"STT:PlayerColorLightBlue", u"Choose this to be light blue."},
	{"STT:PlayerColorLime", u"Choose this to be lime."},
	{"STT:PlayerColorTeal", u"Choose this to be teal."},
	{"STT:PlayerColorBrown", u"Choose this to be brown."},
	{"STT:PlayerColorCharcoal", u"Choose this to be dark grey."},
	{"TXT_COMMAND_DISABLED", u"The %s command is not available."},
};

bool Same_Label(char const * first, char const * second)
{
	for (;; ++first, ++second) {
		char a = *first;
		char b = *second;
		if (a >= 'a' && a <= 'z') {
			a = static_cast<char>(a - 'a' + 'A');
		}
		if (b >= 'a' && b <= 'z') {
			b = static_cast<char>(b - 'a' + 'A');
		}
		if (a != b) {
			return false;
		}
		if (a == '\0') {
			return true;
		}
	}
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

void Put_Dword(unsigned char * at, unsigned value)
{
	Put_Word(at, value & 0xFFFF);
	Put_Word(at + 2, value >> 16);
}

// The length in bytes of a template string or ordinal at `at`
// (sz_Or_Ord), or -1 past `end`.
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

// The template with the box (DLGTEMPLATEEX).
unsigned char Built[0x2000];

bool Append(unsigned & out, void const * bytes, unsigned size)
{
	out = (out + 3) & ~3u;
	if (out + size > sizeof(Built)) {
		return false;
	}
	std::memcpy(Built + out, bytes, size);
	out += size;
	return true;
}

} // namespace

bool Archipelago_Offered()
{
	return In_Series();
}

int Random_Map_Theaters(int theaters)
{
	// Temperate, snow and desert ("New tileset: Desert"): the list's
	// first four with urban (2) withheld.
	return In_Series() && theaters < 4 ? 4 : theaters;
}

bool Theater_Withheld(int theater)
{
	return In_Series() && theater == 2;
}

void const * Dialog_Template(int id, void const * source)
{
	if (source == nullptr || !In_Series() || id != RandomMapDialog) {
		return nullptr;
	}
	auto const * const from = static_cast<unsigned char const *>(source);
	// The template's size is not known here: the parse stops at its own
	// fields, read no farther than 8,192 bytes.
	unsigned char const * const end = from + sizeof(Built);
	if (Word(from) != 1 || Word(from + 2) != 0xFFFF) {
		return nullptr;
	}
	unsigned const style = Dword(from + 0x0C);
	unsigned const count = Word(from + 0x10);
	unsigned char const * at = from + 0x1A;
	for (int field = 0; field < 3; ++field) {
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	if ((style & 0x40) != 0) { // DS_SETFONT: point size, weight, italic, charset, typeface
		at += 6;
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	unsigned const header = static_cast<unsigned>(at - from);
	if (header > sizeof(Built)) {
		return nullptr;
	}
	std::memcpy(Built, from, header);
	unsigned out = header;
	for (unsigned item = 0; item < count; ++item) {
		at = from + ((static_cast<unsigned>(at - from) + 3) & ~3u);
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
		if (static_cast<int>(Dword(at + 0x14)) == UrbanBoxId) {
			return nullptr; // a template with the box already: left as it is
		}
		if (!Append(out, at, static_cast<unsigned>(scan - at))) {
			return nullptr;
		}
		at = scan;
	}
	// The box: help id 0, extended style 0, its style, place and size, id,
	// the button class (ordinal 0x80), the title, no extra bytes.
	unsigned char box[0x18 + 4 + sizeof(BoxTitle) * 2 + 2] = {};
	Put_Dword(box + 0x08, BoxStyle);
	Put_Word(box + 0x0C, BoxX);
	Put_Word(box + 0x0E, BoxY);
	Put_Word(box + 0x10, BoxWidth);
	Put_Word(box + 0x12, BoxHeight);
	Put_Dword(box + 0x14, static_cast<unsigned>(UrbanBoxId));
	Put_Word(box + 0x18, 0xFFFF);
	Put_Word(box + 0x1A, 0x80);
	unsigned size = 0x1C;
	for (char const * c = BoxTitle; *c != '\0'; ++c) {
		Put_Word(box + size, static_cast<unsigned char>(*c));
		size += 2;
	}
	Put_Word(box + size, 0); // the title's end
	Put_Word(box + size + 2, 0); // no extra bytes
	size += 4;
	if (!Append(out, box, size)) {
		return nullptr;
	}
	Put_Word(Built + 0x10, count + 1);
	return Built;
}

void Prepare_Urban_Box(void * dialog)
{
	void * const box = In_Series() && dialog != nullptr ? Platform::Get_Dialog_Item(dialog, UrbanBoxId) : nullptr;
	if (box != nullptr) {
		Platform::Send_Message(box, 0xF1, UrbanAreas ? 1 : 0, 0); // BM_SETCHECK
	}
}

void Read_Urban_Box(void * dialog)
{
	void * const box = In_Series() && dialog != nullptr ? Platform::Get_Dialog_Item(dialog, UrbanBoxId) : nullptr;
	if (box != nullptr) {
		UrbanAreas = Platform::Send_Message(box, 0xF0, 0, 0) == 1; // BM_GETCHECK
	}
}

void Set_Urban_Areas(bool on)
{
	UrbanAreas = on;
}

bool Place_Urban_Areas()
{
	return In_Series() && UrbanAreas;
}

char const * const * Town_Buildings(int & count)
{
	if (!In_Series()) {
		return nullptr;
	}
	count = static_cast<int>(sizeof Structures / sizeof Structures[0]);
	return Structures;
}

char const * const * Town_People(int & count, int & infantry)
{
	if (!In_Series()) {
		return nullptr;
	}
	count = static_cast<int>(sizeof People / sizeof People[0]);
	infantry = PeopleInfantry;
	return People;
}

char16_t const * Default_String(char const * label)
{
	if (!In_Series() || label == nullptr) {
		return nullptr;
	}
	for (DefaultText const & entry : Defaults) {
		if (Same_Label(label, entry.Label)) {
			return entry.Text;
		}
	}
	if (Gamma_Series() >= 2) {
		for (DefaultText const & entry : SecondDefaults) {
			if (Same_Label(label, entry.Label)) {
				return entry.Text;
			}
		}
	}
	return nullptr;
}

void Reset_Rmg()
{
	UrbanAreas = false;
}

} // namespace Gamma1
} // namespace Library

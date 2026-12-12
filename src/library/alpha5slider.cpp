#include "library/alpha5.h"

#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "platform/window.h"
#include "rules/rulesclass.h"

#include <cstdint>
#include <cstring>

// Not game functions: library Alpha 5's skirmish tech level slider
// (alpha5.h).

namespace Library {
namespace Alpha5 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 5;
}

int const SkirmishDialog = 0x102; // the skirmish menu (Resource 0x102)
int const UnitsSlider = 0x50C;    // the row above: its label and slider
int const UnitsLabel = 0x69C;
int const TechSlider = 0x7F0;     // the new row's, ids the menu does not use
int const TechLabel = 0x7F1;

// [General] ShowTechLevelSlider= (the rules'; CE: [UISettings]).
bool ShowSlider = false;
// RA2MD.INI [Skirmish] TechLevel=, -1 when not there.
int SavedLevel = -1;
// The tech level a skirmish's choice replaced, -1 when none is in force.
int Replaced = -1;

// The new row: its place 17 dialog units under the units row (as the
// rows above are), the label's and the slider's widths as theirs.
int const RowY = 244;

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

// The skirmish menu's template with the tech level row (DLGTEMPLATEEX).
unsigned char Built[0x2000];

// Appends `size` bytes at `*out`, DWORD-aligned first; false when they do
// not fit.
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

void Read_Slider(CCINIClass * ini)
{
	ShowSlider = ini->ReadBool(Alpha7::Key("General", "UISettings"), "ShowTechLevelSlider", ShowSlider);
}

bool Slider_Shown()
{
	return In_Series() && ShowSlider;
}

void const * Dialog_Template(int id, void const * original)
{
	if (id != SkirmishDialog || original == nullptr || !Slider_Shown()) {
		return nullptr;
	}
	auto const * const source = static_cast<unsigned char const *>(original);
	// The template's size is not known here (a locked resource): the
	// parse stops at its own fields, read no farther than 8,192 bytes.
	unsigned char const * const end = source + sizeof(Built);
	if (Word(source) != 1 || Word(source + 2) != 0xFFFF) {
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
	unsigned char const * slider = nullptr;
	unsigned sliderSize = 0;
	unsigned char const * label = nullptr;
	for (unsigned item = 0; item < count; ++item) {
		// Each item DWORD-aligned: helpID, exStyle, style, x, y, cx, cy
		// (+0x0C), id (+0x14, a DWORD), class, title, the extra count and
		// its bytes.
		at = source + ((static_cast<unsigned>(at - source) + 3) & ~3u);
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
		int const control = static_cast<int>(Dword(at + 0x14));
		if (control == TechSlider || control == TechLabel) {
			return nullptr; // a menu with its own row: left as it is
		}
		if (control == UnitsSlider) {
			slider = at;
			sliderSize = itemSize;
		}
		if (control == UnitsLabel) {
			label = at;
		}
		if (!Append(out, at, itemSize)) {
			return nullptr;
		}
		at = scan;
	}
	if (slider == nullptr || label == nullptr || Field_Size(label + 0x18, end) != 4) {
		return nullptr;
	}
	// The label: the units label's head and class (a static), the tech
	// level's text, no extra bytes.
	unsigned char item[0x18 + 4 + 0x40];
	std::memcpy(item, label, 0x18 + 4);
	Put_Word(item + 0x0E, RowY);
	Put_Dword(item + 0x14, TechLabel);
	char const * const text = "GUI:TechLevel"; // the stock CSF's "Tech Level"
	unsigned size = 0x18 + 4;
	for (char const * c = text; *c != '\0'; ++c) {
		Put_Word(item + size, static_cast<unsigned char>(*c));
		size += 2;
	}
	Put_Word(item + size, 0);     // the title's end
	Put_Word(item + size + 2, 0); // no extra bytes
	size += 4;
	if (!Append(out, item, size)) {
		return nullptr;
	}
	// The slider: the units slider's item, moved, with its own id.
	unsigned const at_slider = (out + 3) & ~3u;
	if (!Append(out, slider, sliderSize)) {
		return nullptr;
	}
	Put_Word(Built + at_slider + 0x0E, RowY);
	Put_Dword(Built + at_slider + 0x14, TechSlider);
	Put_Word(Built + 0x10, count + 2);
	return Built;
}

char const * Tooltip_Label(int dialog, int control)
{
	return dialog == SkirmishDialog && control == TechSlider && Slider_Shown() ? "STT:SkirmishSliderTech" : nullptr;
}

void Prepare_Tech_Slider(void * dialog)
{
	RulesClass const * const rules = RulesClass::Instance;
	void * const slider = Slider_Shown() && rules != nullptr ? Platform::Get_Dialog_Item(dialog, TechSlider) : nullptr;
	if (slider == nullptr) {
		return;
	}
	int const top = rules->TechLevel > 1 ? rules->TechLevel : 1;
	int const level = SavedLevel >= 1 && SavedLevel <= top ? SavedLevel : top;
	std::intptr_t const range = static_cast<std::intptr_t>(1u | (static_cast<std::uint32_t>(top) & 0xFFFF) << 16);
	Platform::Send_Message(slider, 0x406, 1, range); // TBM_SETRANGE
	Platform::Send_Message(slider, 0x405, 1, level); // TBM_SETPOS
}

void Apply_Tech_Slider(void * dialog)
{
	void * const slider = Slider_Shown() ? Platform::Get_Dialog_Item(dialog, TechSlider) : nullptr;
	if (slider == nullptr) {
		return;
	}
	int const level = static_cast<int>(Platform::Send_Message(slider, 0x400, 0, 0)); // TBM_GETPOS
	SavedLevel = level;
	if (Replaced == -1) {
		Replaced = Unsorted::TechLevel;
	}
	Unsorted::TechLevel = level;
}

void Restore_Tech_Level()
{
	if (Replaced != -1) {
		Unsorted::TechLevel = Replaced;
		Replaced = -1;
	}
}

void Read_Tech_Level(INIClass * ini, char const * section)
{
	if (section != nullptr && std::strcmp(section, "Skirmish") == 0) {
		SavedLevel = ini->ReadInteger(section, "TechLevel", -1);
	}
}

void Write_Tech_Level(INIClass * ini, char const * section)
{
	if (Slider_Shown() && SavedLevel >= 1 && section != nullptr && std::strcmp(section, "Skirmish") == 0) {
		ini->WriteInteger(section, "TechLevel", SavedLevel, 0);
	}
}

void Reset_Slider()
{
	ShowSlider = false;
}

} // namespace Alpha5
} // namespace Library

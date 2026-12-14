#include "library/alpha7.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "platform/window.h"

#include <cstring>

// Not game functions: library Alpha 7's [UISettings] (CE,
// RockPatch_Docs_Use_UISettings.htm; alpha7.h). ShowTechLevelSlider is
// read by Alpha 5's slider, ShowThirdButton by Alpha 3's campaign menu.

namespace Library {
namespace Alpha7 {

namespace {

// [UISettings] (the rules'), "All tags have default value no".
bool EngineerBox = false;
bool HideCampaign = false;
bool HideCampaigns = false;
// RA2MD.INI [Skirmish] MultiEngineer= (the help: the box's state "stored
// in RA2MD.INI"; the key's name modelled).
bool SavedEngineer = false;

int const SkirmishDialog = 0x102;     // the skirmish menu (Resource 0x102)
int const SinglePlayerDialog = 0x100; // the single player menu
int const CampaignDialog = 0x94;      // the campaign menu
int const CampaignButton = 0x688;     // GUI:NewCampaign
int const CampaignsButton = 0x40E;    // GUI:Load, "Loads the selected mission" (modelled)
int const EngineerBoxId = 0x551;      // the multiplayer menus' GUI:MultiEngineer box
int const RepacksBox = 0x693;         // the skirmish menu's GUI:MCVRepacks box, the model
// The box's row: the check box column's, 17 dialog units under the
// SuperWeaponsAllowed box (as the rows above), beside Alpha 5's tech level
// row (modelled; the help gives no place).
int const BoxY = 244;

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

// The template with the keys' changes (DLGTEMPLATEEX).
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

bool Box_Shown()
{
	// Gamma 2 (Ares 0.2): uimd.ini's AllowMultiEngineer=.
	return (Renamed() && EngineerBox) || Gamma2::Engineer_Box();
}

// HideSelectCampaignsBtn: CE's only (1.10's help drops it).
bool Campaigns_Hidden()
{
	return Alpha_Series() == 7 && HideCampaigns;
}

bool Hidden(int dialog, int control)
{
	return (dialog == SinglePlayerDialog && control == CampaignButton && HideCampaign)
		|| (dialog == CampaignDialog && control == CampaignsButton && Campaigns_Hidden());
}

} // namespace

void Read_General(CCINIClass * ini)
{
	EngineerBox = ini->ReadBool("UISettings", "ShowMultiEngineerBox", EngineerBox);
	HideCampaign = ini->ReadBool("UISettings", "HideCampaignButton", HideCampaign);
	HideCampaigns = ini->ReadBool("UISettings", "HideSelectCampaignsBtn", HideCampaigns);
	Read_Menu_Colors(ini);
	Read_Side_Keys(ini);
}

void const * Dialog_Template(int id, void const * source)
{
	if (source == nullptr || !Renamed()) {
		return nullptr;
	}
	bool const box = id == SkirmishDialog && Box_Shown();
	bool const hide = (id == SinglePlayerDialog && HideCampaign) || (id == CampaignDialog && Campaigns_Hidden());
	if (!box && !hide) {
		return nullptr;
	}
	auto const * const from = static_cast<unsigned char const *>(source);
	// The template's size is not known here (a locked resource or an
	// earlier library's copy): the parse stops at its own fields, read no
	// farther than 8,192 bytes.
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
	if ((style & 0x40) != 0) {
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
	unsigned char const * repacks = nullptr;
	for (unsigned item = 0; item < count; ++item) {
		// Each item DWORD-aligned: helpID, exStyle, style (+8), x, y, cx,
		// cy (+0x0C), id (+0x14, a DWORD), class, title, the extra count
		// and its bytes.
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
		unsigned const itemSize = static_cast<unsigned>(scan - at);
		int const control = static_cast<int>(Dword(at + 0x14));
		if (box && control == EngineerBoxId) {
			return nullptr; // a menu with its own box: left as it is
		}
		if (control == RepacksBox) {
			repacks = at;
		}
		if (!Append(out, at, itemSize)) {
			return nullptr;
		}
		if (Hidden(id, control)) {
			// Not shown and not enabled (WS_VISIBLE off, WS_DISABLED on):
			// the menus' button columns count the shown ones only.
			unsigned char * const placed = Built + out - itemSize;
			Put_Dword(placed + 8, (Dword(placed + 8) & ~0x10000000u) | 0x08000000u);
		}
		at = scan;
	}
	unsigned added = 0;
	if (box) {
		if (repacks == nullptr || Field_Size(repacks + 0x18, end) != 4) {
			return nullptr;
		}
		// The repacks box's head and class (a button), placed, with the
		// multiplayer menus' id and title, no extra bytes.
		unsigned char item[0x18 + 4 + 0x40];
		std::memcpy(item, repacks, 0x18 + 4);
		Put_Word(item + 0x0E, BoxY);
		Put_Dword(item + 0x14, EngineerBoxId);
		char const * const text = "GUI:MultiEngineer"; // the stock CSF's "Multi Engineer"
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
		added = 1;
	}
	Put_Word(Built + 0x10, count + added);
	return Built;
}

void Prepare_Engineer_Box(void * dialog)
{
	void * const box = Box_Shown() ? Platform::Get_Dialog_Item(dialog, EngineerBoxId) : nullptr;
	if (box != nullptr) {
		Platform::Send_Message(box, 0xF1, SavedEngineer ? 1 : 0, 0); // BM_SETCHECK
	}
}

void Apply_Engineer_Box(void * dialog, bool & multiEngineer)
{
	void * const box = Box_Shown() ? Platform::Get_Dialog_Item(dialog, EngineerBoxId) : nullptr;
	if (box != nullptr) {
		SavedEngineer = Platform::Send_Message(box, 0xF0, 0, 0) == 1; // BM_GETCHECK
		multiEngineer = SavedEngineer;
	}
}

void Read_Engineer_Box(INIClass * ini, char const * section)
{
	if (section != nullptr && std::strcmp(section, "Skirmish") == 0) {
		SavedEngineer = ini->ReadBool(section, "MultiEngineer", false);
	}
}

void Write_Engineer_Box(INIClass * ini, char const * section)
{
	if (Box_Shown() && section != nullptr && std::strcmp(section, "Skirmish") == 0) {
		ini->WriteBool(section, "MultiEngineer", SavedEngineer);
	}
}

void Reset_UI()
{
	EngineerBox = false;
	HideCampaign = false;
	HideCampaigns = false;
}

} // namespace Alpha7
} // namespace Library

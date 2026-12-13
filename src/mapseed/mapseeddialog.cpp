#include "library/alpha1.h"
#include "library/alpha4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "mapseed/mapseedclass.h"

#include "platform/window.h"
#include "text/stringtable.h"
#include "theater/theater.h"

#include <cstdint>
#include <cstdio>

// The random map dialog's controls filled from the settings (wave 22b,
// middle range). The messages to the lists are the game's combo box's:
// CB_GETCOUNT (0x146), CB_DELETESTRING (0x144), CB_SETITEMDATA (0x151),
// CB_SETCURSEL (0x14E), and two of its own on wide text (0x4C2 (?) adds
// it, answering its index; 0x4BE (?) finds it); the seed's edit control
// takes 0x4B4 (?) with the text, the players' slider TBM_SETRANGE (0x406)
// and TBM_SETPOS (0x405).

namespace {

// The label tables (0x82B034, 0x82B048, 0x82B060, 0x82B070).
char const * const MapTypeLabels[5] = {"TXT_MAP_ARCHIPELAGO", "TXT_MAP_CONTINENT", "TXT_MAP_TEAM_CONTINENTS",
	"TXT_MAP_INLAND", "TXT_MAP_MOUNTAINOUS"};
char const * const ResourceLabels[4] = {"TXT_RESOURCE_LOW", "TXT_RESOURCE_MODERATE", "TXT_RESOURCE_HIGH",
	"TXT_RESOURCE_EXTREME"};
char const * const TimeLabels[4] = {"TXT_TIME_MORNING", "TXT_TIME_AFTERNOON", "TXT_TIME_DUSK", "TXT_TIME_NIGHT"};
char const * const SizeLabels[4] = {"TXT_MAPSIZE_SMALL", "TXT_MAPSIZE_MEDIUM", "TXT_MAPSIZE_LARGE",
	"TXT_MAPSIZE_VERY_LARGE"};

char const * const SourceFile = "D:\\ra2mdpost\\MapGen.cpp"; // 0x82BA48

// The seed's text (0xABECA0).
char SeedText[0x40];

std::intptr_t Text(WideChar const * text)
{
	return reinterpret_cast<std::intptr_t>(text);
}

// Empties a list: deletes its first item while it has any.
void Empty(void * list)
{
	while (Platform::Send_Message(list, 0x146, 0, 0) > 0) { // CB_GETCOUNT; SendMessageA 0x7E14A4
		Platform::Send_Message(list, 0x144, 0, 0); // CB_DELETESTRING
	}
}

// Adds the label's text, its item data `data`.
void Add(void * list, char const * label, int data, int line)
{
	std::intptr_t const item = Platform::Send_Message(list, 0x4C2, 0,
		Text(StringTable::LoadString(label, nullptr, SourceFile, line))); // 0x734E60
	Platform::Send_Message(list, 0x151, static_cast<std::uintptr_t>(item), data); // CB_SETITEMDATA
}

// Selects the item with the label's text.
void Select(void * list, char const * label, int line)
{
	std::intptr_t const item = Platform::Send_Message(list, 0x4BE, 0,
		Text(StringTable::LoadString(label, nullptr, SourceFile, line)));
	Platform::Send_Message(list, 0x14E, static_cast<std::uintptr_t>(item), 0); // CB_SETCURSEL
}

} // namespace

// gamemd 0x596E50 MapSeedClass::Init_Dialog(void *) (?)
void MapSeedClass::Init_Dialog(void * dialog)
{
	Clamp_Settings(); // 0x5975E0

	void * list = Platform::Get_Dialog_Item(dialog, 0x3EA); // GetDlgItem 0x7E14A8
	Empty(list);
	for (int i = 0; i < 4; ++i) {
		Add(list, TimeLabels[i], i, 0x1313);
	}
	Select(list, TimeLabels[Time], 0x1317); // +0x48

	list = Platform::Get_Dialog_Item(dialog, 0x406);
	Empty(list);
	for (int i = 0; i < 4; ++i) {
		Add(list, SizeLabels[i], i, 0x1322);
	}
	Select(list, SizeLabels[Width], 0x1326); // +0x64

	// The types from the continent on (the archipelago is not offered).
	list = Platform::Get_Dialog_Item(dialog, 0x405);
	Empty(list);
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 Archipelago (1.07), Gamma1 (0.1): the archipelago
		// too.
		if (Library::Alpha4::Archipelago_Offered() || Library::Gamma1::Archipelago_Offered()) {
			Add(list, MapTypeLabels[0], 0, 0x1332);
		}
	}
	for (int i = 1; i < 5; ++i) {
		Add(list, MapTypeLabels[i], i, 0x1332);
	}
	Select(list, MapTypeLabels[MapType], 0x1336); // +0x3C

	// The first two theaters' names (temperate and snow).
	list = Platform::Get_Dialog_Item(dialog, 0x407);
	Empty(list);
	int theaters = 2;
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 Desert and Urban random maps (1.01): urban and
		// desert too.
		theaters = Library::Alpha1::Random_Map_Theaters();
		// LIBRARY Gamma1 the Desert tileset (0.1): desert too.
		theaters = Library::Gamma1::Random_Map_Theaters(theaters);
	}
	for (int i = 0; i < theaters; ++i) {
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 (1.07): urban random maps withdrawn; Gamma1
			// (0.1) offers no urban.
			if (i == 2 && (Library::Alpha4::Urban_Withdrawn() || Library::Gamma1::Theater_Withheld(i))) {
				continue;
			}
		}
		Add(list, ::Theater::Array[i].UIName, i, 0x1342); // 0x7E1B88 + 0x70 * i
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 (1.07): a kept urban choice shows as temperate.
		if (Theater == 2 && (Library::Alpha4::Urban_Withdrawn() || Library::Gamma1::Theater_Withheld(Theater))) {
			Theater = 0;
		}
	}
	Select(list, ::Theater::Array[Theater].UIName, 0x1346); // +0x38

	list = Platform::Get_Dialog_Item(dialog, 0x408);
	Empty(list);
	for (int i = 0; i < 4; ++i) {
		Add(list, ResourceLabels[i], i, 0x1351);
	}
	Select(list, ResourceLabels[Resources], 0x1355); // +0x40

	void * const seed = Platform::Get_Dialog_Item(dialog, 0x3FB);
	std::snprintf(SeedText, sizeof(SeedText), "%d", Seed); // sprintf 0x7C8EF4, "%d" 0x817F6C; +0x74
	Platform::Send_Message(seed, 0x4B4, 0, reinterpret_cast<std::intptr_t>(SeedText));

	void * const players = Platform::Get_Dialog_Item(dialog, 0x3EB);
	int const count = NumPlayers; // +0x50
	Platform::Send_Message(players, 0x406, 1, 0x80002); // TBM_SETRANGE, 2 to 8, redrawn
	Platform::Send_Message(players, 0x405, 1, count);   // TBM_SETPOS
	NumPlayers = count;
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 'Place Urban Areas' (0.1): the box's state.
		Library::Gamma1::Prepare_Urban_Box(dialog);
	}
}

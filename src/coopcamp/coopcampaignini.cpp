// The cooperative campaigns of CoopCampMD.ini (wave 18a).

#include "coopcamp/coopcampaignini.h"

#include "file/ccfileclass.h"
#include "runtime/fixes.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <new>

// gamemd 0x49B390 CoopCampaignINIClass::Instance initializer (?)
// gamemd 0x49B420 CoopCampaignINIClass::Instance exit routine (?)
CoopCampaignINIClass CoopCampaignINIClass::Instance; // 0x89F518; its exit routine 0x49B420 calls the destructor 0x49E510
char CoopCampaignINIClass::Buffer[0x80] = {};       // 0x89F5D8

namespace {

// A copy of `text` in a block of its length plus one (operator new
// 0x7C8E17, not checked; the copy is rep movs).
char * Copy(char const * text)
{
	std::size_t const length = std::strlen(text) + 1;
	char * const copy = static_cast<char *>(::operator new(length, std::nothrow));
	if constexpr (Fixes::Enabled) {
		// FIX CoopCampaignCopyNoMemory: the executable copies a campaign's
		// AI or a player's name into the null answer of a failed
		// allocation (a fault); this keeps no copy (null; ReadNames adds
		// none).
		if (copy == nullptr) {
			return nullptr;
		}
	}
	std::memcpy(copy, text, length);
	return copy;
}

// wcscpy (0x7CA489) into a block of 0x102 bytes, unbounded: a name of more
// than 0x80 characters runs on past the block.
void CopyName(WideChar * to, WideChar const * from)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopCampaignNameBound: the executable's wcscpy copies a
		// campaign name of more than 0x80 characters on past its 0x102-byte
		// block (a heap overrun); this stops the copy at 0x80 characters.
		int i = 0;
		if (from != nullptr) {
			for (; i < 0x80 && from[i] != 0; ++i) {
				to[i] = from[i];
			}
		}
		to[i] = 0;
		return;
	}
	int i = 0;
	while ((to[i] = from[i]) != 0) {
		++i;
	}
}

// The names after "<key>" in `section`, split at commas, each copied onto
// the end of list `index` of `lists` (DynamicVectorClass::AddItem in line;
// a copy that does not fit is lost). The list is read for each name
// without a check: past the count when the map's list was not made.
void ReadNames(CoopCampaignINIClass & ini, char const * section, char const * key,
	DynamicVectorClass<DynamicVectorClass<char *> *> & lists, int index)
{
	if (ini.ReadString(section, key, nullptr, CoopCampaignINIClass::Buffer, 0x80) == 0) { // 0x528A10
		return;
	}
	for (char const * token = std::strtok(CoopCampaignINIClass::Buffer, ","); token != nullptr; // 0x7C9CC2; 0x817F70
		 token = std::strtok(nullptr, ",")) {
		char * const copy = Copy(token);
		if constexpr (Fixes::Enabled) {
			if (copy == nullptr) { // FIX CoopCampaignCopyNoMemory
				continue;
			}
		}
		lists.Items[index]->AddItem(copy);
	}
}

} // namespace

// gamemd 0x49DA60 CoopCampaignINIClass::CoopCampaignINIClass() (?)
CoopCampaignINIClass::CoopCampaignINIClass()
{
	// The CCINIClass constructor in line; +0x58 and +0x5C not written.
	if constexpr (Fixes::Enabled) {
		// FIX CoopIniCtorZeroed: the executable's constructor leaves the
		// list and its count as the memory held them (zero only for the
		// global); this clears them.
		Entries = nullptr;
		Count = 0;
	}
	Loaded = false; // +0x60
}

// gamemd 0x49E7C0 CoopCampaignINIClass::Entry::~Entry() (vector deleting)
CoopCampaignINIClass::Entry::~Entry() = default;

// gamemd 0x49E510 CoopCampaignINIClass::~CoopCampaignINIClass() (?)
CoopCampaignINIClass::~CoopCampaignINIClass()
{
	if (Entries == nullptr) {
		return; // INIClass's destructor (0x5256F0) follows
	}
	for (int i = 0; i < Count; ++i) {
		Entry & entry = Entries[i];
		if (entry.Maps != nullptr) {
			::operator delete(entry.Name); // 0x7C8B3D
			::operator delete(entry.AI);
			::operator delete(entry.Maps);
		}
		for (DynamicVectorClass<DynamicVectorClass<char *> *> * lists : {&entry.Enemies, &entry.Players}) {
			for (int j = 0; j < lists->Count; ++j) {
				DynamicVectorClass<char *> * const list = lists->Items[j];
				for (int k = 0; k < list->Count; ++k) {
					::operator delete(list->Items[k]);
				}
				list->Clear(); // slot 3
				delete list;   // slot 0 with 1
			}
			lists->Clear();
		}
	}
	delete[] Entries; // the Wstrings (0x7B46F0) and the lists' storage, entry by entry from the last
	Entries = nullptr; // +0x58
	Loaded = false;    // +0x60
}

// gamemd 0x49DB00 CoopCampaignINIClass::Load() (?)
void CoopCampaignINIClass::Load()
{
	CCFileClass file("CoopCampMD.ini"); // 0x4739F0; 0x81F3C0
	if (ReadCCFile(&file, false, false) == 0) { // 0x4741F0
		Count = 0;
		Entries = nullptr;
		Loaded = false;
		return;
		// the file's destructor (in line: 0x43AE50, 0x431B80)
	}
	char const * const campaigns = "Campaigns"; // 0x81F3B4
	Count = GetKeyCount(campaigns); // 0x526960
	if (Count < 1) {
		Count = 0;
		Entries = nullptr;
		Loaded = true;
		return;
	}
	// operator new(Count * 0x4C + 4), the count in front, each entry's two
	// lists (0x49F090 with the vtable 0x7E5BE4 set after it, 0x49ECD0) and
	// two Wstrings (0x7B4620) built. A failed allocation leaves no list
	// (the Count kept) and reads no campaign.
	Entries = new (std::nothrow) Entry[static_cast<std::size_t>(Count)];
	for (int i = 0; Entries != nullptr && i < Count; ++i) {
		Entry & entry = Entries[i];
		char const * const key = GetKeyName(campaigns, i); // 0x526CC0
		if (key == nullptr) {
			continue;
		}
		char section[0x80];
		ReadString(campaigns, key, nullptr, section, 0x80); // 0x528A10
		int const maps = ReadInteger(section, "NumberOfCampaignMaps", 0); // 0x5276D0; 0x81F39C
		if (ReadString(section, "CampaignName", nullptr, Buffer, 0x80) != 0) { // 0x81F38C
			WideChar const * const text
				= StringTable::LoadString(Buffer, nullptr, "D:\\ra2mdpost\\coopcamp.cpp", 0x418); // 0x734E60; 0x81F370
			entry.Name = static_cast<WideChar *>(::operator new(0x102, std::nothrow));
			if (entry.Name != nullptr) { // checked in the executable
				CopyName(entry.Name, text);
			}
		}
		ReadString(section, "CampaignLoadScreen", nullptr, Buffer, 0x80); // 0x81F35C
		entry.LoadScreen = Buffer; // 0x7B48D0
		ReadString(section, "CampaignLoadScreenPallet", nullptr, Buffer, 0x80); // 0x81F340
		entry.LoadScreenPalette = Buffer;
		ReadString(section, "CampaignAI", "Easy", Buffer, 0x80); // 0x81F334, 0x818134
		entry.AI = Copy(Buffer);
		entry.Index = i;
		entry.MapCount = static_cast<char>(maps);
		// operator new(maps * 0x30C), the product in 32 bits and the answer
		// not checked: a count over 5,506,368 wraps to a block smaller
		// than its maps need, which the names below are written past; a
		// negative one (no names read) asks for its wrapped product, 2 GB
		// or more for one down to -2,753,184. Modelling: a request of 2 GB
		// or more is null here as in the executable, whose heap never
		// gives one (large-address aware, its 4 GB of address space hold
		// no free run that long); and the executable does not clear the
		// block (garbage C++ cannot reproduce): zeros here (a map line
		// with fewer than three names leaves the rest empty).
		std::uint32_t const bytes = static_cast<std::uint32_t>(maps) * 0x30Cu;
		static_assert(sizeof(MapNames) == 0x30C);
		bool make = bytes < 0x80000000u;
		if constexpr (Fixes::Enabled) {
			// FIX CoopCampaignMapsWrap: the executable sizes the map block
			// as the count times 0x30C in 32 bits, so a count over
			// 5,506,368 gets a block that wraps, too small for the names
			// it then writes past it (a heap overrun), and a negative one
			// a block of its wrapped product; this makes no block for a
			// negative count or one whose product leaves 32 bits (then no
			// names are read: CoopCampaignMapsNoMemory).
			make = make && maps >= 0 && static_cast<std::uint64_t>(maps) * 0x30Cu <= 0xFFFFFFFFu;
		}
		entry.Maps = make ? static_cast<MapNames *>(::operator new(bytes, std::nothrow)) : nullptr; // 0x7C8E17
		if (entry.Maps != nullptr) {
			std::memset(entry.Maps, 0, bytes);
		}
		for (int k = 1; k < maps + 1; ++k) {
			char name[0x30];
			std::snprintf(name, sizeof name, "Map%d", k); // 0x7C8EF4; 0x81F114
			bool names = true;
			if constexpr (Fixes::Enabled) {
				// FIX CoopCampaignMapsNoMemory: the executable copies the
				// map names into the null answer of a failed allocation
				// (a fault); this reads no names then.
				names = entry.Maps != nullptr;
			}
			if (names && ReadString(section, name, nullptr, Buffer, 0x80) != 0) {
				// Up to three names, each copied whole (the value is at most
				// 0x7F characters, a name has 0x104 bytes).
				char const * token = std::strtok(Buffer, ","); // 0x7C9CC2; 0x817F70
				for (int part = 0; part < 3; ++part) {
					if (token != nullptr) {
						std::strcpy(entry.Maps[k - 1][part], token);
					}
					if (part < 2) {
						token = std::strtok(nullptr, ",");
					}
				}
			}
			// The players' list for the map (operator new(0x18), checked:
			// a list not made is not added; the vtable 0x7E5BC4, nothing in
			// it, a growth of 10), then its names.
			DynamicVectorClass<char *> * const players = new (std::nothrow) DynamicVectorClass<char *>();
			if (players != nullptr) {
				entry.Players.AddItem(players);
			}
			std::snprintf(name, sizeof name, "%s%d", "CampaignPlayer", k); // 0x81F31C, 0x81F324
			// The list read back is the k-th, as the original: it is the
			// one just added.
			ReadNames(*this, section, name, entry.Players, k - 1);
			DynamicVectorClass<char *> * const enemies = new (std::nothrow) DynamicVectorClass<char *>();
			if (enemies != nullptr) {
				entry.Enemies.AddItem(enemies);
			}
			std::snprintf(name, sizeof name, "%s%d", "CampaignEnemy", k); // 0x81F30C
			ReadNames(*this, section, name, entry.Enemies, k - 1);
		}
	}
	Loaded = true;
}

// gamemd 0x49E3B0 CoopCampaignINIClass::GetEntry(int, Entry **) (?)
bool CoopCampaignINIClass::GetEntry(int index, Entry ** result)
{
	if (!Loaded) {
		Load();
	}
	if (index >= 0 && index < Count) {
		*result = &Entries[index];
		return true;
	}
	*result = nullptr;
	return false;
}

// gamemd 0x49E400 CoopCampaignINIClass::FindEntry(char const *, Entry **) (?)
bool CoopCampaignINIClass::FindEntry(char const * name, Entry ** result)
{
	if (!Loaded) {
		Load();
	}
	for (int i = 0; i < Count; ++i) {
		for (int part = 0; part < 3; ++part) {
			// The map count is read again after each map, as a signed byte.
			for (int map = 0; map < static_cast<signed char>(Entries[i].MapCount); ++map) {
				char const * const mapName = Entries[i].Maps[map][part];
				if (Game_strnicmp(name, mapName, std::strlen(mapName)) == 0) { // 0x7CD680
					*result = &Entries[i];
					return true;
				}
			}
		}
	}
	return false;
}

// gamemd 0x49E4F0 CoopCampaignINIClass::GetCount(int *) (?)
bool CoopCampaignINIClass::GetCount(int * result)
{
	if (!Loaded) {
		Load();
	}
	*result = Count;
	return Loaded;
}

// gamemd 0x49E740 CoopCampaignINIClass::GetNames(VectorClass<WideChar *> &) (?)
bool CoopCampaignINIClass::GetNames(VectorClass<WideChar *> & names)
{
	if (!Loaded) {
		Load();
		if (!Loaded) {
			return false;
		}
	}
	names.SetCapacity(Count, nullptr); // slot 2
	for (int i = 0; i < Count; ++i) {
		names.Items[i] = static_cast<WideChar *>(::operator new(0x102)); // 0x7C8E17
		WideChar const * from = Entries[i].Name; // +0x04
		if constexpr (Fixes::Enabled) {
			// FIX CoopIniNamesNullName: the executable's wcscpy reads through a campaign's null Name (no CampaignName) and faults; this gives an empty copy.
			if (from == nullptr) {
				names.Items[i][0] = 0;
				continue;
			}
		}
		// wcscpy (0x7CA489), unbounded (a loaded Name runs past its own
		// block the same way when it is longer than 0x80 characters).
		WideChar * to = names.Items[i];
		while ((*to++ = *from++) != 0) {
		}
	}
	return true;
}

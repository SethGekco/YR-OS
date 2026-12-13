#include "session/sessionclass.h"

#include "cddrive/cddrivemanagerclass.h"
#include "file/ccfileclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "platform/findfile.h"
#include "platform/stricmp.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "session/multimission.h"
#include "text/convert.h"

#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <new>

namespace {

// The finds pass over directories and hidden, system or temporary files
// (FILE_ATTRIBUTE_DIRECTORY | HIDDEN | SYSTEM | TEMPORARY).
constexpr unsigned SkippedAttributes = 0x116;

// The name of a find: the short (8.3) one, the long one when there is no
// short one.
char const * Found_Name(Platform::FindData const & found)
{
	return found.AlternateFileName[0] != '\0' ? found.AlternateFileName : found.FileName;
}

// The maps of [MultiMaps] (0x83F514) of `ini` as records, appended to
// `maps` (the loop the executable has three times): every key's value
// read (0x40 bytes, "" by default) and, when not empty, made a record.
// With `skipNull` a record that cannot be allocated is not appended (the
// YRO pass); otherwise it is appended as null.
template<class Adjust>
void Add_Pack_Maps(DynamicVectorClass< ::MultiMission *> & maps, CCINIClass & ini, bool skipNull, Adjust adjust)
{
	int const count = ini.GetKeyCount("MultiMaps"); // 0x526960
	for (int i = 0; i < count; ++i) {
		char section[0x40];
		if (ini.ReadString("MultiMaps", ini.GetKeyName("MultiMaps", i), "", section, sizeof(section)) == 0) { // 0x526CC0, 0x528A10; 0x889F64
			continue;
		}
		::MultiMission * const mission = new (std::nothrow) ::MultiMission(ini, section); // 0x7C8E17 of 0x1BC; 0x69A3B0
		if (mission == nullptr && skipNull) {
			continue;
		}
		if (mission != nullptr) {
			adjust(*mission);
		}
		maps.AddItem(mission); // inlined
	}
}

std::size_t Wide_Length(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcsncat (0x7CB504): up to `count` characters of `text` after the NUL of
// `buffer`, then a NUL.
void Wide_Append(WideChar * buffer, WideChar const * text, std::size_t count)
{
	WideChar * end = buffer + Wide_Length(buffer);
	for (std::size_t i = 0; i < count && text[i] != 0; ++i) {
		*end++ = text[i];
	}
	*end = 0;
}

void Wide_Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args); // swprintf 0x7CA564, unbounded there
	va_end(args);
}

// The description of a map from a YRO archive's PKT: the player counts
// added ("(min-max)", or "(n)" when both are the same; 0x83F4DC,
// 0x83F4CC) after a space (0x82083C), within the field's 0x2C characters
// (wcscpy, then wcsncat of 0x2C - length and 0x2C - (length + 1)), set
// again through Set_Description's copy (inlined). The executable's buffer
// holds 0x2C characters and its last NUL can land one past it; this one
// has room for it (the copy keeps the first 0x2B either way).
void Add_Player_Counts(::MultiMission & mission)
{
	WideChar counts[0x40];
	if (mission.MinPlayers != mission.MaxPlayers) { // +0x180, +0x184
		Wide_Format(counts, 0x40, u"%c%d-%d%c", u'(', mission.MinPlayers, mission.MaxPlayers, u')');
	} else {
		Wide_Format(counts, 0x40, u"%c%d%c", u'(', mission.MinPlayers, u')');
	}
	WideChar text[0x2D];
	std::size_t const length = Wide_Length(mission.Description); // 0x7CA405
	std::memcpy(text, mission.Description, (length + 1) * sizeof(WideChar)); // wcscpy 0x7CA489
	Wide_Append(text, u" ", 0x2C - length);
	Wide_Append(text, counts, 0x2C - (length + 1));
	mission.Set_Description(text);
}

} // namespace

// gamemd 0x699980 SessionClass::ReadScenarioDescriptions()
void SessionClass::ReadScenarioDescriptions()
{
	// The executable's INI is a plain INIClass (vtable 0x7EA5F4, its
	// constructor inlined) that MultiMission's constructor also reads a
	// string-table entry through (CCINIClass::ReadStringtableEntry, which
	// reads only INIClass's part); a CCINIClass here, a change of type
	// alone. INIClass's Load (0x525A10) and Clear (0x5257C0) are the ones
	// called.
	CCINIClass ini;
	MultiMission.Clear(); // slot 3: the records themselves are left (a leak kept)

	CCFileClass file("MISSIONSMD.PKT"); // 0x4739F0; 0x83F520
	auto const asRead = [](::MultiMission &) {};
	if (file.Exists(false)) { // 0x473C50
		ini.INIClass::Load(file, false);
		Add_Pack_Maps(MultiMission, ini, false, asRead);
	}
	ini.INIClass::Clear(nullptr, nullptr);
	file.Close(); // 0x473CE0

	Platform::FindData found;
	void * handle = Platform::Find_First("*.PKT", &found); // 0x7E1208; 0x83F50C
	if (handle != Platform::Find_Invalid()) {
		do {
			if ((found.Attributes & SkippedAttributes) == 0) {
				char const * const name = Found_Name(found);
				if (Platform_Stricmp(name, "MISSIONSMD.PKT") != 0) { // 0x7C8D20
					file.SetFileName(name); // 0x473FC0
					if constexpr (Library::Points) {
						// LIBRARY Gamma1 (Ares 0.1): each file on its own.
						if (Library::Gamma1::Fresh_Pkt()) {
							ini.INIClass::Clear(nullptr, nullptr);
						}
					}
					ini.INIClass::Load(file, false); // not emptied before: the sections add up
					Add_Pack_Maps(MultiMission, ini, false, asRead);
				}
			}
		} while (Platform::Find_Next(handle, &found) != 0); // 0x7E120C
		Platform::Find_Close(handle); // 0x7E1300
	}
	ini.INIClass::Clear(nullptr, nullptr);
	file.Close();

	handle = Platform::Find_First("*.YRO", &found); // 0x83F504
	int const requiredCD = Game::RequiredCD; // 0x81C1D0
	CDDriveManagerClass::SetRequiredCD(-2); // 0x4790B0
	if (handle != Platform::Find_Invalid()) {
		do {
			if ((found.Attributes & SkippedAttributes) != 0) {
				continue;
			}
			char const * const name = Found_Name(found);
			if (Platform_Stricmp(name, "MISSIONS.YRO") == 0) { // 0x83F4F4
				continue;
			}
			MixFileClass * const archive = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey); // 0x7C8E17 of 0x28; 0x5B3C20; 0x886980
			if (archive == nullptr) {
				continue;
			}
			MixFileClass::Array_Alt.AddItem(archive); // 0x884DC0, inlined

			// The PKT of the same name: the name but its last three
			// characters (strncpy 0x7C91D0, the NUL put after), then "PKT"
			// (0x83F4F0, strcat). A name shorter than three characters
			// (impossible for a *.YRO match) makes the count negative.
			char pkt[0x104];
			std::size_t const length = std::strlen(name);
			if constexpr (Fixes::Enabled) {
				// FIX SessionDescPktName: the executable strncpy's a count of
				// the name's length less three unchecked (a huge one for a
				// name shorter than three) into its 0x104 bytes; this keeps
				// the count in 0 and the buffer.
				std::size_t const kept = length >= 3 ? length - 3 : 0;
				std::size_t const fits = kept < sizeof(pkt) - 4 ? kept : sizeof(pkt) - 4;
				std::memcpy(pkt, name, fits);
				std::memcpy(pkt + fits, "PKT", 4);
			} else {
				std::size_t const kept = length - 3;
				std::strncpy(pkt, name, kept); // 0x7C91D0
				pkt[kept] = '\0';
				std::strcat(pkt, "PKT");
			}
			file.SetFileName(pkt);
			if (!file.Exists(false)) {
				Debug::Log("Can't see .pkt inside .yro!\n"); // 0x83F498
				continue;
			}
			ini.INIClass::Load(file, false);
			Add_Pack_Maps(MultiMission, ini, true, Add_Player_Counts);
			ini.INIClass::Clear(nullptr, nullptr);
		} while (Platform::Find_Next(handle, &found) != 0);
	}
	CDDriveManagerClass::SetRequiredCD(requiredCD);
	if (handle != Platform::Find_Invalid()) {
		Platform::Find_Close(handle);
	}
	ini.INIClass::Clear(nullptr, nullptr);
	file.Close();

	// The modes buffer is the same for every map and never cleared: a map
	// whose header is not read keeps the previous map's modes (kept);
	// before the first, the executable has stack garbage there (empty
	// here).
	char modes[0x100] = {};
	handle = Platform::Find_First("*.YRM", &found); // 0x83F490
	if (handle != Platform::Find_Invalid()) {
		do {
			if ((found.Attributes & SkippedAttributes) != 0) {
				continue;
			}
			char const * const name = Found_Name(found);
			// The INI is empty here: these reads give the defaults that
			// Read_Map_Header leaves when the file says nothing.
			char text[0x40];
			ini.ReadString("Basic", "Name", "No Name", text, sizeof(text)); // 0x82BF9C, 0x817854, 0x829284
			char digest[0x20];
			ini.ReadString("Digest", "1", "No Digest", digest, sizeof(digest)); // 0x81BFE0, 0x831898, 0x83F3E4
			WideChar description[0x40];
			CharToWideString(description, text, -1); // 0x735060
			bool official = ini.ReadBool("Basic", "Official", false); // 0x5295F0; 0x83DC5C
			int minPlayers = 2;
			int maxPlayers = 4;
			::MultiMission::Read_Map_Header(name, description, digest, modes, &official, &minPlayers, &maxPlayers); // 0x6994F0
			::MultiMission * const mission = new (std::nothrow) ::MultiMission(name, description, digest, official,
				modes, minPlayers, maxPlayers); // 0x7C8E17 of 0x1BC; 0x69A980
			MultiMission.AddItem(mission); // inlined; null when it could not be allocated
		} while (Platform::Find_Next(handle, &found) != 0);
		Platform::Find_Close(handle);
	}
	// The file's destructor (0x43AE50, 0x431B80) and the INI's (0x5256F0).
}

#include "game/game.h"
#include "platform/time.h"
#include "session/framecrc.h"

#include <cstdlib>

// gamemd 0x697AD0 SessionClass::One_Time() (?)
void SessionClass::One_Time()
{
	ReadScenarioDescriptions(); // 0x699980
	unsigned id = Platform_TimeGetTime(); // timeGetTime 0x7E1530
	Game::Add_CRC(&id, static_cast<int>(Game::Free_Disk_Space())); // 0x48DD50; 0x64DE80
	char const * const path = std::getenv("PATH"); // 0x7CBC11; 0x83EF00
	if (path != nullptr) {
		// The length is taken again each round (repnz scasb).
		for (std::size_t i = 0; i < std::strlen(path); ++i) {
			Game::Add_CRC(&id, static_cast<signed char>(path[i])); // movsx
		}
	}
	UniqueID = static_cast<int>(id); // +0x144
	Debug::Log("Session one time init. UniqueID is %08x\n", id); // 0x83EED4
}

// gamemd 0x697B60 SessionClass::DoNothing() (?)
void SessionClass::DoNothing()
{
}

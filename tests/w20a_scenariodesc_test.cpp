// The multiplayer maps read again (wave 20a): SessionClass::
// ReadScenarioDescriptions over MISSIONSMD.PKT, the other *.PKT, the PKT
// inside each *.YRO and every *.YRM, with the records' constructors and
// the map header reader. The finds come from handlers (lists per
// pattern); the files are written into w20a_scenariodesc_test.d. Expected
// values by hand from the disassembly of 0x699980, 0x69A3B0, 0x69A980 and
// 0x6994F0: the PKT pass keeps the INI between files (B1 listed twice);
// a YRO's description gets " (min-max)" or " (n)" within 0x2B
// characters; the YRM records start from the emptied INI's defaults
// ("No Name", "No Digest", not official, 2 to 4 players) and keep the
// previous map's modes when their header is not read; the CD list of a
// YRM record is {-2}; finds with attributes 0x116 are passed over and the
// short name is taken when there is one.
// VERIFIES 0x699980
// VERIFIES 0x69A3B0
// VERIFIES 0x69A980
// VERIFIES 0x6994F0
// VERIFIES 0x69D770
#include "session/sessionclass.h"

#include "game/globals.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "platform/cd.h"
#include "platform/findfile.h"
#include "runtime/crc.h"
#include "session/multimission.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool WideEquals(WideChar const * text, char16_t const * expected)
{
	std::size_t i = 0;
	for (; text[i] != 0 && expected[i] != 0; ++i) {
		if (text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return text[i] == 0 && expected[i] == 0;
}

void WriteFile(char const * name, std::string const & bytes)
{
	std::FILE * file = std::fopen(name, "wb");
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
}

// An old-format archive (no flag word) of one member: the count, the body
// size, the entry (the game's CRC of the upper-case name, offset 0, size),
// then the body.
void WriteArchive(char const * name, char const * member, std::string const & body)
{
	CRCEngine crc;
	int const id = static_cast<int>(crc(member, static_cast<int>(std::strlen(member))));
	std::string bytes;
	short const count = 1;
	int const size = static_cast<int>(body.size());
	int const offset = 0;
	bytes.append(reinterpret_cast<char const *>(&count), 2);
	bytes.append(reinterpret_cast<char const *>(&size), 4);
	bytes.append(reinterpret_cast<char const *>(&id), 4);
	bytes.append(reinterpret_cast<char const *>(&offset), 4);
	bytes.append(reinterpret_cast<char const *>(&size), 4);
	bytes += body;
	WriteFile(name, bytes);
}

Platform::FindData Entry(unsigned attributes, char const * name, char const * shortName = "")
{
	Platform::FindData data;
	data.Attributes = attributes;
	std::strncpy(data.FileName, name, sizeof(data.FileName) - 1);
	std::strncpy(data.AlternateFileName, shortName, sizeof(data.AlternateFileName) - 1);
	return data;
}

struct Listing
{
	char const * Pattern;
	std::vector<Platform::FindData> Entries;
	std::size_t At = 0;
};

std::vector<Listing> Listings;
std::vector<std::string> Asked;
int Closes = 0;
int RequiredInYRO = 99;  // Game::RequiredCD while the YRO pass runs
int RequestedInYRO = 99; // the CD the archive asked for

void * First(char const * pattern, Platform::FindData * data)
{
	Asked.push_back(pattern);
	for (Listing & listing : Listings) {
		if (std::strcmp(listing.Pattern, pattern) == 0 && !listing.Entries.empty()) {
			listing.At = 1;
			*data = listing.Entries[0];
			return &listing;
		}
	}
	return Platform::Find_Invalid();
}

int Next(void * handle, Platform::FindData * data)
{
	Listing & listing = *static_cast<Listing *>(handle);
	if (std::strcmp(listing.Pattern, "*.YRO") == 0) {
		RequiredInYRO = Game::RequiredCD;
		RequestedInYRO = Platform::CD_LastRequested;
	}
	if (listing.At >= listing.Entries.size()) {
		return 0;
	}
	*data = listing.Entries[listing.At++];
	return 1;
}

int Close(void *)
{
	++Closes;
	return 1;
}

bool HasModes(MultiMission const & mission, std::vector<char const *> const & modes)
{
	if (mission.Modes.Count != static_cast<int>(modes.size())) {
		return false;
	}
	for (std::size_t i = 0; i < modes.size(); ++i) {
		if (!(mission.Modes.Items[i] == modes[i])) {
			return false;
		}
	}
	return true;
}

bool HasCDs(MultiMission const & mission, std::vector<int> const & cds)
{
	if (mission.Players.Count != static_cast<int>(cds.size())) {
		return false;
	}
	for (std::size_t i = 0; i < cds.size(); ++i) {
		if (mission.Players.Items[i] != cds[i]) {
			return false;
		}
	}
	return true;
}

bool Is(MultiMission const * mission, char const * file, char16_t const * description, char const * digest,
	bool official, int minPlayers, int maxPlayers)
{
	return mission != nullptr && std::strcmp(mission->FileName, file) == 0
		&& WideEquals(mission->Description, description) && std::strcmp(mission->Digest, digest) == 0
		&& mission->TournamentMap == official && mission->MinPlayers == minPlayers
		&& mission->MaxPlayers == maxPlayers;
}

std::string Padding(int lines)
{
	std::string text;
	for (int i = 0; i < lines; ++i) {
		text += ";;;;;;;;;;;;;;;;;;;;;;;;;;;;;;\n";
	}
	return text;
}

void WriteFixtures()
{
	WriteFile("MISSIONSMD.PKT",
		"[MultiMaps]\n0=A1\n1=A2\n\n"
		"[A1]\nDescriptionText=Twin Rivers\nMinPlayers=3\nMaxPlayers=6\nCD=0,1\nGameMode=Standard, Teams ,Free For All\n\n"
		"[A2]\nDescription=Name:MP02\n");
	// A1's map: its [Digest] within the last 100 bytes.
	WriteFile("A1.MAP", "[Basic]\nName=A1\n" + Padding(8) + "[Digest]\n1=abcdefgh\n");
	WriteFile("EXTRA.PKT", "[MultiMaps]\n0=B1\n\n[B1]\nDescriptionText=Bee One\n");
	WriteFile("MORE.PKT", "[MultiMaps]\n5=C1\n\n[C1]\nDescriptionText=Cee One\n");
	WriteFile("HIDDEN.PKT", "[MultiMaps]\n9=H1\n\n[H1]\nDescriptionText=Hidden\n");
	WriteArchive("W20AYRO.YRO", "W20AYRO.PKT",
		"[MultiMaps]\n0=Y1\n1=Y2\n2=Y3\n\n"
		"[Y1]\nDescriptionText=Yuri\nMinPlayers=2\nMaxPlayers=8\n\n"
		"[Y2]\nDescriptionText=Solo\nMinPlayers=3\nMaxPlayers=3\n\n"
		"[Y3]\nDescriptionText=ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnop\nMinPlayers=2\nMaxPlayers=4\n");
	WriteArchive("NOPKT.YRO", "OTHER.INI", "[Other]\n");
	WriteFile("USER.YRM",
		"; a user map\n[Basic]\nName=User Map\nMinPlayers=2\nMaxPlayers=5\nGameMode=standard,meatgrind\nOfficial=yes\n\n"
		"[Map]\nSize=0,0,50,50\n" + Padding(16) + "[Digest]\n1=userdigest\n");
	// [Basic] is the last section: no header is taken.
	WriteFile("TAIL.YRM", "[Basic]\nName=Tail\nMinPlayers=7\n");

	using Platform::FILE_ATTRIBUTE_DIRECTORY;
	using Platform::FILE_ATTRIBUTE_NORMAL;
	Listings.clear();
	Listings.push_back({"*.PKT",
		{Entry(FILE_ATTRIBUTE_DIRECTORY, "DIR.PKT"), Entry(FILE_ATTRIBUTE_NORMAL, "missionsmd.pkt"),
			Entry(FILE_ATTRIBUTE_NORMAL, "Extra Maps.pkt", "EXTRA.PKT"), Entry(0x2, "HIDDEN.PKT"),
			Entry(FILE_ATTRIBUTE_NORMAL, "MORE.PKT")}});
	Listings.push_back({"*.YRO",
		{Entry(FILE_ATTRIBUTE_NORMAL, "missions.yro"), Entry(0x4, "SYS.YRO"),
			Entry(FILE_ATTRIBUTE_NORMAL, "W20AYRO.YRO"), Entry(FILE_ATTRIBUTE_NORMAL, "NOPKT.YRO")}});
	Listings.push_back({"*.YRM",
		{Entry(FILE_ATTRIBUTE_NORMAL, "User Map File.yrm", "USER.YRM"), Entry(FILE_ATTRIBUTE_DIRECTORY, "FOLDER.YRM"),
			Entry(FILE_ATTRIBUTE_NORMAL, "NOHEAD.YRM"), Entry(FILE_ATTRIBUTE_NORMAL, "TAIL.YRM")}});
}

void RemoveFixtures()
{
	for (char const * name : {"MISSIONSMD.PKT", "A1.MAP", "EXTRA.PKT", "MORE.PKT", "HIDDEN.PKT", "W20AYRO.YRO",
			 "NOPKT.YRO", "USER.YRM", "TAIL.YRM"}) {
		std::remove(name);
	}
}

void TestRead()
{
	WriteFixtures();
	Platform::FindFirstHandler = First;
	Platform::FindNextHandler = Next;
	Platform::FindCloseHandler = Close;
	int const savedCD = Game::RequiredCD;
	Game::RequiredCD = -1;

	SessionClass & session = SessionClass::Instance;
	static MultiMission stale;
	session.MultiMission.Clear();
	session.MultiMission.AddItem(&stale);
	int const archivesBefore = MixFileClass::Array_Alt.Count;

	session.ReadScenarioDescriptions();

	Check("finds: the three patterns in order", Asked.size() == 3 && Asked[0] == "*.PKT" && Asked[1] == "*.YRO"
		&& Asked[2] == "*.YRM");
	Check("finds: three handles closed", Closes == 3);
	Check("required CD -2 during the YRO pass", RequiredInYRO == -2 && RequestedInYRO == -2);
	Check("required CD set back after", Game::RequiredCD == -1);

	DynamicVectorClass<MultiMission *> const & maps = session.MultiMission;
	Check("eleven records, the old one gone", maps.Count == 11 && maps.Items[0] != &stale);
	if (maps.Count != 11) {
		std::printf("(count %d)\n", maps.Count);
	} else {
		// MISSIONSMD.PKT.
		MultiMission const * const a1 = maps.Items[0];
		Check("A1: file, text, digest from the map's tail, players", Is(a1, "A1.MAP", u"Twin Rivers", "abcdefgh", true, 3, 6));
		Check("A1: CDs 0 and 1", HasCDs(*a1, {0, 1}));
		Check("A1: modes trimmed", HasModes(*a1, {"Standard", "Teams", "Free For All"}));
		MultiMission const * const a2 = maps.Items[1];
		// No string table is loaded: its failure text, cut at 0x2B.
		Check("A2: the string table's text, defaults",
			Is(a2, "A2.MAP", u"***FATAL*** String Manager failed to initil", "No Digest", true, 2, 4));
		Check("A2: no CDs, no modes", HasCDs(*a2, {}) && HasModes(*a2, {}));
		// 0x69D770: the CD list built empty (no storage, increment 10).
		Check("A2: the CD vector as built", a2->Players.Items == nullptr && a2->Players.Capacity == 0
			&& a2->Players.CapacityIncrement == 10 && a2->Modes.CapacityIncrement == 10);
		// The other PKT: the INI is not emptied between files.
		Check("EXTRA.PKT: B1", Is(maps.Items[2], "B1.MAP", u"Bee One", "No Digest", true, 2, 4));
		Check("MORE.PKT: B1 again, then C1", Is(maps.Items[3], "B1.MAP", u"Bee One", "No Digest", true, 2, 4)
			&& Is(maps.Items[4], "C1.MAP", u"Cee One", "No Digest", true, 2, 4));
		// The YRO's PKT.
		Check("Y1: (2-8) added", Is(maps.Items[5], "Y1.MAP", u"Yuri (2-8)", "No Digest", true, 2, 8));
		Check("Y2: (3) added", Is(maps.Items[6], "Y2.MAP", u"Solo (3)", "No Digest", true, 3, 3));
		Check("Y3: cut at 0x2B characters", Is(maps.Items[7], "Y3.MAP",
			u"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnop ", "No Digest", true, 2, 4));
		// The YRM.
		MultiMission const * const user = maps.Items[8];
		Check("USER.YRM: its header", Is(user, "USER.YRM", u"User Map", "userdigest", true, 2, 5));
		Check("USER.YRM: CD -2, its modes", HasCDs(*user, {-2}) && HasModes(*user, {"standard", "meatgrind"}));
		MultiMission const * const nohead = maps.Items[9];
		Check("NOHEAD.YRM: the defaults", Is(nohead, "NOHEAD.YRM", u"No Name", "No Digest", false, 2, 4));
		Check("NOHEAD.YRM: the previous map's modes", HasCDs(*nohead, {-2}) && HasModes(*nohead, {"standard", "meatgrind"}));
		MultiMission const * const tail = maps.Items[10];
		Check("TAIL.YRM: [Basic] last, nothing read", Is(tail, "TAIL.YRM", u"No Name", "No Digest", false, 2, 4)
			&& HasModes(*tail, {"standard", "meatgrind"}));
	}
	Check("archives: the two YRO appended", MixFileClass::Array_Alt.Count == archivesBefore + 2);
	if (MixFileClass::Array_Alt.Count == archivesBefore + 2) {
		Check("archives: the names", std::strcmp(MixFileClass::Array_Alt.Items[archivesBefore]->FileName, "W20AYRO.YRO") == 0
			&& std::strcmp(MixFileClass::Array_Alt.Items[archivesBefore + 1]->FileName, "NOPKT.YRO") == 0);
	}

	for (int i = 0; i < maps.Count; ++i) {
		delete maps.Items[i];
	}
	session.MultiMission.Clear();
	while (MixFileClass::Array_Alt.Count > archivesBefore) {
		delete MixFileClass::Array_Alt.Items[MixFileClass::Array_Alt.Count - 1];
		MixFileClass::Array_Alt.RemoveItem(MixFileClass::Array_Alt.Count - 1);
	}
	Game::RequiredCD = savedCD;
	Platform::FindFirstHandler = nullptr;
	Platform::FindNextHandler = nullptr;
	Platform::FindCloseHandler = nullptr;
	RemoveFixtures();
}

void TestConstructors()
{
	// 0x69A3B0 without a section: the defaults alone.
	CCINIClass ini;
	MultiMission none(ini, nullptr);
	Check("ini ctor, null section: defaults", WideEquals(none.Description, u"") && std::strcmp(none.Digest, "No Digest") == 0
		&& none.TournamentMap && none.MinPlayers == 2 && none.MaxPlayers == 4 && none.Players.Count == 0);
	// 0x69A980 with nulls: "No File Name", "No Digest", no modes.
	MultiMission bare(nullptr, u"Bare", nullptr, false, nullptr, 1, 2);
	Check("file ctor, nulls", Is(&bare, "No File Name", u"Bare", "No Digest", false, 1, 2) && HasCDs(bare, {-2})
		&& HasModes(bare, {}));
	MultiMission empty("E.YRM", u"E", "d", true, "", 3, 3);
	Check("file ctor, empty modes: none", Is(&empty, "E.YRM", u"E", "d", true, 3, 3) && HasModes(empty, {}));
	// 0x6994F0 on a missing file: nothing written.
	WideChar name[0x40] = {u'x', 0};
	char digest[0x20] = "kept";
	char modes[0x100] = "m";
	bool official = true;
	int minPlayers = 9;
	int maxPlayers = 9;
	MultiMission::Read_Map_Header("MISSING.YRM", name, digest, modes, &official, &minPlayers, &maxPlayers);
	Check("header, missing file: untouched", WideEquals(name, u"x") && std::strcmp(digest, "kept") == 0
		&& std::strcmp(modes, "m") == 0 && official && minPlayers == 9 && maxPlayers == 9);
	// A [Basic] without some keys: their values as given, a missing digest
	// key "No Digest", Official false.
	WriteFile("PART.YRM", "[Basic]\nMaxPlayers=6\n\n[Map]\nSize=1\n[Digest]\n2=other\n");
	MultiMission::Read_Map_Header("PART.YRM", name, digest, modes, &official, &minPlayers, &maxPlayers);
	Check("header, partial: defaults for the missing keys", WideEquals(name, u"No Name")
		&& std::strcmp(digest, "No Digest") == 0 && modes[0] == '\0' && !official && minPlayers == 9 && maxPlayers == 6);
	std::remove("PART.YRM");
}

} // namespace

int main()
{
	mkdir("w20a_scenariodesc_test.d", 0755);
	if (chdir("w20a_scenariodesc_test.d") != 0) {
		std::printf("FAIL cannot enter w20a_scenariodesc_test.d\n");
		return 1;
	}
	TestRead();
	TestConstructors();
	if (chdir("..") == 0) {
		rmdir("w20a_scenariodesc_test.d");
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

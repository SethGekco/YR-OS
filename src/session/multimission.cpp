#include "session/multimission.h"

#include "runtime/fixes.h"

#include "file/ccfileclass.h"
#include "file/rawfileclass.h"
#include "ini/cciniclass.h"
#include "platform/stricmp.h"
#include "runtime/bufferstraw.h"
#include "runtime/debuglog.h"
#include "text/convert.h"
#include "text/stringtable.h"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>

// gamemd 0x69ADF0 MultiMission::Is_Random_Map() const (?)
bool MultiMission::Is_Random_Map() const
{
	return Platform_Stricmp(FileName, "RandMap.Sed") == 0; // +0x58; _stricmp 0x7C8D20
}

// gamemd 0x69AC30 MultiMission::Allows_Players(int) const (?)
bool MultiMission::Allows_Players(int count) const
{
	if (count == -2) {
		RawFileClass file(FileName); // 0x65CA80
		return file.Exists(false);   // slot 5; the destructor 0x65CA00
	}
	for (int i = 0; i < Players.Count; ++i) { // +0x198
		if (Players.Items[i] == -1) { // +0x18C
			return true;
		}
	}
	for (int i = 0; i < Players.Count; ++i) {
		if (Players.Items[i] == count) {
			return true;
		}
	}
	return false;
}

// gamemd 0x69ACC0 MultiMission::First_Players() const (?)
int MultiMission::First_Players() const
{
	if constexpr (Fixes::Enabled) {
		// FIX MultiMissionNoPlayers: the executable reads the first item
		// unchecked (through null without a list); this answers 0.
		if (Players.Items == nullptr) {
			return 0;
		}
	}
	return Players.Items[0]; // +0x18C
}

// gamemd 0x69ACD0 MultiMission::Set_Description(wchar_t const *) (?)
void MultiMission::Set_Description(WideChar const * text)
{
	if (text != nullptr) {
		// wcsncpy (0x7CA422) of 0x2C characters, the rest padded with 0.
		std::size_t i = 0;
		for (; i < 0x2C && text[i] != 0; ++i) {
			Description[i] = text[i];
		}
		for (; i < 0x2C; ++i) {
			Description[i] = 0;
		}
		Description[0x2B] = 0; // +0x56
		return;
	}
	// wcscpy (0x7CA489) of the string table's text, unbounded: a text
	// longer than the field copies on into FileName.
	WideChar const * const fallback = StringTable::LoadString("MSG:NoDescription", nullptr, "D:\\ra2mdpost\\Session.CPP", 0xB1D); // 0x734E60; 0x83F4B8
	std::size_t limit = static_cast<std::size_t>(-1);
	if constexpr (Fixes::Enabled) {
		// FIX MultiMissionDescriptionBound: the executable wcscpy's the
		// string table's text unbounded (a longer one runs on into
		// FileName); this cuts it at the field's end.
		limit = 0x2B;
	}
	WideChar * const out = Description; // +0x00
	std::size_t i = 0;
	for (; i < limit && fallback[i] != 0; ++i) {
		out[i] = fallback[i];
	}
	out[i] = 0;
}

// gamemd 0x69AD80 MultiMission::Set_Digest(char const *) (?)
void MultiMission::Set_Digest(char const * digest)
{
	if (digest != nullptr) {
		std::strncpy(Digest, digest, 0x20); // +0x15C
		Digest[0x1F] = '\0';                // +0x17B
		return;
	}
	std::strcpy(Digest, "No Digest");
}

// gamemd 0x69AE10 MultiMission::Allows_Mode(Wstring const &) const (?)
bool MultiMission::Allows_Mode(Wstring const & mode) const
{
	if (Modes.Count == 0) { // +0x1B4
		return mode == "standard"; // 0x7B4710
	}
	for (int i = 0; i < Modes.Count; ++i) {
		if (mode == Modes.Items[i]) { // +0x1A8; 0x7B4780
			return true;
		}
	}
	return false;
}

namespace {

// The constructor's strcpy / strcat, unbounded in the executable; under
// FIX MultiMissionFileNameBound the text stops at the field's end (`size`
// bytes with the NUL).
void CopyBounded(char * field, std::size_t size, char const * text)
{
	std::size_t i = 0;
	for (; i + 1 < size && text[i] != '\0'; ++i) {
		field[i] = text[i];
	}
	field[i] = '\0';
}

void AppendBounded(char * field, std::size_t size, char const * text)
{
	std::size_t const length = std::strlen(field);
	CopyBounded(field + length, size - length, text);
}

// The game modes of a text (both constructors, inlined there): each token
// between "," (0x817F70; Wstring::GetToken 0x7B5F10) with spaces (0x830A14)
// trimmed from its front (TrimToFirstDifference 0x7B51D0) and back
// (TrimTrailingCharacters 0x7B5230), appended (DynamicVectorClass's
// AddItem inlined: a full vector grows by its increment through slot 2
// when it may; the token's copy is Wstring's assignment 0x7B4940).
void AddModes(DynamicVectorClass<Wstring> & modes, Wstring const & text)
{
	Wstring token; // 0x7B4620
	for (int at = text.GetToken(0, ",", token); at != -1; at = text.GetToken(at, ",", token)) {
		token.TrimToFirstDifference(Wstring(" "));
		token.TrimTrailingCharacters(Wstring(" "));
		modes.AddItem(token);
	}
}

} // namespace

// gamemd 0x69A3B0 MultiMission::MultiMission(CCINIClass &, char const *) (?)
MultiMission::MultiMission(CCINIClass & ini, char const * section)
	// Players: VectorClass<DiskID>'s constructor (0x69D770) with nothing,
	// Count 0, CapacityIncrement 10, vtable 0x7F12D4; Modes:
	// VectorClass<Wstring>'s (0x69D7C0), Count 0, CapacityIncrement 10,
	// vtable 0x7F12B4.
{
	Description[0] = 0;               // +0x00 (a word)
	FileName[0x103] = '\0';           // +0x15B
	std::strcpy(Digest, "No Digest"); // +0x15C; 0x83F3E4
	TournamentMap = true;             // +0x17C
	MinPlayers = 2;                   // +0x180
	MaxPlayers = 4;                   // +0x184
	Players.Clear();                  // slot 3
	if (section == nullptr) {
		return;
	}

	if constexpr (Fixes::Enabled) {
		// FIX MultiMissionFileNameBound: the executable strcpy's the
		// section's name and strcat's ".MAP" unbounded into the 0x104
		// bytes of FileName (a longer name runs on into Digest); this
		// stops at the field's end.
		CopyBounded(FileName, sizeof(FileName), section);
		AppendBounded(FileName, sizeof(FileName), ".MAP");
	} else {
		std::strcpy(FileName, section); // +0x58
		std::strcat(FileName, ".MAP"); // 0x82DF18
	}

	// INIClass::Is_Present inlined with a constant key: only its GetEntry
	// branch is reached.
	if (ini.GetEntry(section, "DescriptionText") != nullptr) { // 0x526B10; 0x83F648
		char text[0x2C];
		ini.ReadString(section, "DescriptionText", "", text, sizeof(text)); // 0x528A10; 0x889F64
		CharToWideString(Description, text, -1);                             // 0x735060
	} else {
		ini.ReadStringtableEntry(section, "Description", Description, 0x2C); // 0x529160; 0x81B1A4
	}
	MinPlayers = ini.ReadInteger(section, "MinPlayers", MinPlayers); // 0x5276D0; 0x83F3FC
	MaxPlayers = ini.ReadInteger(section, "MaxPlayers", MaxPlayers); // 0x83F3F0

	char cds[0x80];
	if (ini.ReadString(section, "CD", "", cds, sizeof(cds)) != 0) { // 0x81B1D4
		// strtok (0x7C9CC2) over ","; an empty token would end the list.
		for (char const * token = std::strtok(cds, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			Players.AddItem(std::atoi(token)); // 0x7C9BFD; AddItem inlined
		}
	}

	Wstring modes; // 0x7B4620
	{
		Wstring empty("");             // 0x889F64
		Wstring key("GameMode");       // 0x83EFD0
		Wstring name(section);
		if (ini.ReadString(name, key, empty, modes) > 0) { // 0x528C00
			AddModes(Modes, modes);
		}
	}

	CCFileClass file(FileName); // 0x4739F0
	if (!file.Exists(false)) {  // 0x473C50
		Debug::Log("Unable to locate scenario %s - No digest info will be loaded\n", FileName); // 0x83F608
	} else if (file.Open(FileAccessMode::Read)) { // 0x473D10
		file.Seek(-100, FileSeekMode::End); // 0x473BA0
		char tail[0x80] = {};               // 0x20 words cleared
		file.ReadBytes(tail, 100);          // 0x473B10
		file.Close();                       // 0x473CE0
		if (std::strstr(tail, "[Digest]") != nullptr) { // 0x7CA4B0; 0x83F440
			CCINIClass digest;           // vtable 0x7E1AF4, its constructor inlined
			BufferStraw straw(tail, 100); // vtable 0x7E61E0; Buffer::Buffer 0x43AD00
			digest.ReadCCData(straw, false, false); // 0x474320
			digest.ReadString("Digest", "1", nullptr, tail, sizeof(tail)); // 0x81BFE0, 0x831898
			Set_Digest(tail); // inlined (the null test of the block's address never fails)
		}
	}
}

// gamemd 0x69A980 MultiMission::MultiMission(char const *, wchar_t const *, char const *, bool, char const *, int, int) (?)
MultiMission::MultiMission(char const * file, WideChar const * description, char const * digest, bool official,
	char const * modes, int minPlayers, int maxPlayers)
	// The two vectors as in the other constructor (0x69D770, 0x69D7C0).
{
	if (file != nullptr) {
		std::strncpy(FileName, file, 0x104); // 0x7C91D0
		FileName[0x103] = '\0';              // +0x15B
	} else {
		std::strcpy(FileName, "No File Name"); // 0x83F658
	}
	Set_Description(description); // inlined
	Set_Digest(digest);           // inlined
	MinPlayers = minPlayers;      // +0x180
	TournamentMap = official;     // +0x17C
	MaxPlayers = maxPlayers;      // +0x184
	Players.Clear();              // slot 3
	Players.AddItem(-2);          // inlined
	if (modes != nullptr) {
		Wstring text(modes); // 0x7B4630
		if (text.Length() != 0) { // 0x7B54B0
			AddModes(Modes, text);
		}
	}
}

namespace {

// One part of a map file (Read_Map_Header): `percent` of its size (a 32-bit
// product, divided rounding toward zero), read from its start or, with
// `fromEnd`, its end, NUL-ended. Null when the block cannot be had.
char * ReadPart(CCFileClass & file, int percent, bool fromEnd, int * length)
{
	int const size = static_cast<int>(static_cast<unsigned>(file.GetFileSize()) * static_cast<unsigned>(percent)) / 100; // 0x473C00
	*length = size;
	char * const block = size < 0 ? nullptr : static_cast<char *>(::operator new(static_cast<std::size_t>(size) + 1, std::nothrow)); // 0x7C8E17
	if (block == nullptr) {
		return nullptr;
	}
	if constexpr (Fixes::Enabled) {
		// FIX MapHeaderPartZeroed (Read_Map_Header 0x6994F0): the
		// executable leaves a part's bytes past a short read as the
		// allocator gave them (garbage C++ cannot reproduce); this zeroes
		// the block first.
		std::memset(block, 0, static_cast<std::size_t>(size) + 1);
	}
	if (fromEnd) {
		file.Seek(-size, FileSeekMode::End); // 0x473BA0
	} else {
		file.Seek(0, FileSeekMode::Set);
	}
	file.ReadBytes(block, size); // 0x473B10
	block[size] = '\0';
	return block;
}

} // namespace

// gamemd 0x6994F0 MultiMission::Read_Map_Header(char const *, wchar_t *, char *, char *, bool *, int *, int *) (?)
void MultiMission::Read_Map_Header(char const * file, WideChar * name, char * digest, char * modes,
	bool * official, int * minPlayers, int * maxPlayers)
{
	CCFileClass map(file); // 0x4739F0
	if (!map.Exists(false) || !map.Open(FileAccessMode::Read)) { // 0x473C50, 0x473D10
		return;
	}

	char * head = nullptr;
	char * headEnd = nullptr;
	int percent = 0;
	for (;;) {
		percent += 5;
		if (head != nullptr) {
			::operator delete(head); // 0x7C8B3D
		}
		int size = 0;
		head = ReadPart(map, percent, false, &size);
		if (head == nullptr) {
			return;
		}
		char * const basic = std::strstr(head, "[Basic]"); // 0x7CA4B0; 0x83F488
		if (basic != nullptr) {
			char * const next = std::strstr(basic + 5, "\n["); // 0x83F484
			if (next > basic) { // an unsigned compare: a missing one is null
				next[1] = '\0';
				headEnd = next;
				break;
			}
		}
		if (percent >= 100) {
			::operator delete(head);
			return;
		}
	}
	Debug::Log("Read first %d%% of file looking for [Basic] section\n", percent); // 0x83F44C

	char * tail = nullptr;
	percent = 0;
	for (;;) {
		++percent;
		if (tail != nullptr) {
			::operator delete(tail);
		}
		int size = 0;
		tail = ReadPart(map, percent, true, &size);
		if (tail == nullptr) {
			if constexpr (Fixes::Enabled) {
				// FIX MapHeaderLeak: the executable returns here without
				// freeing the first part (a leak each time); this frees it.
				::operator delete(head);
			}
			return;
		}
		if (std::strstr(tail, "[Digest]") != nullptr) { // 0x83F440
			break;
		}
		if (percent >= 100) {
			::operator delete(head);
			::operator delete(tail);
			return;
		}
	}
	Debug::Log("Read last  %d%% of file looking for [Digest] section\n", percent); // 0x83F408

	// Two INIs (vtable 0x7E1AF4, the constructors inlined) over block
	// straws: the first part up to the newline before the next section,
	// the last part with its NUL.
	CCINIClass basicINI;
	BufferStraw basicStraw(head, static_cast<int>(headEnd - head));
	basicINI.ReadCCData(basicStraw, false, false); // 0x474320
	CCINIClass digestINI;
	BufferStraw digestStraw(tail, static_cast<int>(std::strlen(tail) + 1));
	digestINI.ReadCCData(digestStraw, false, false);

	*minPlayers = basicINI.ReadInteger("Basic", "MinPlayers", *minPlayers); // 0x5276D0; 0x82BF9C, 0x83F3FC
	*maxPlayers = basicINI.ReadInteger("Basic", "MaxPlayers", *maxPlayers); // 0x83F3F0
	basicINI.ReadString("Basic", "GameMode", "", modes, 0x100);            // 0x528A10; 0x83EFD0
	char text[0x40];
	basicINI.ReadString("Basic", "Name", "No Name", text, sizeof(text));   // 0x817854, 0x829284
	CharToWideString(name, text, -1);                                      // 0x735060
	digestINI.ReadString("Digest", "1", "No Digest", digest, 0x20);         // 0x81BFE0, 0x831898, 0x83F3E4
	*official = basicINI.ReadBool("Basic", "Official", false);             // 0x5295F0; 0x83DC5C
	Debug::Log("MPR %s (%d/%d): official: %d, desc: %s\n", file, *minPlayers, *maxPlayers, *official ? 1 : 0, text); // 0x83F3BC
	Debug::Log("\t\tGameModes: %s\n", modes); // 0x83F3A8
	::operator delete(head);
	::operator delete(tail);
}

// gamemd 0x69AD20 MultiMission::Set_Filename(char const *) (?)
void MultiMission::Set_Filename(char const * name)
{
	if (name != nullptr) {
		std::strncpy(FileName, name, 0x104); // +0x58
		FileName[0x103] = '\0';            // +0x15B
		return;
	}
	std::strcpy(FileName, "No File Name");
}

// gamemd 0x69ADE0 MultiMission::Set_Tournament(bool) (?)
void MultiMission::Set_Tournament(bool tournament)
{
	TournamentMap = tournament; // +0x17C
}

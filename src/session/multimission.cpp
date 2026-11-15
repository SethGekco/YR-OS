#include "session/multimission.h"

#include "file/rawfileclass.h"
#include "platform/stricmp.h"
#include "text/stringtable.h"

#include <cstddef>
#include <cstring>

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
	// Deliberate: 0 without a list (the executable reads through it).
	return Players.Items != nullptr ? Players.Items[0] : 0; // +0x18C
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
	// wcscpy (0x7CA489) of the string table's text. Deliberate guard: a text
	// longer than the field is cut at its end (the original copies on into
	// FileName).
	WideChar const * const fallback = StringTable::LoadString("MSG:NoDescription", nullptr, "D:\\ra2mdpost\\Session.CPP", 0xB1D); // 0x734E60; 0x83F4B8
	std::size_t i = 0;
	for (; i < 0x2B && fallback[i] != 0; ++i) {
		Description[i] = fallback[i];
	}
	Description[i] = 0;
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

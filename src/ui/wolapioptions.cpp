#include "ui/wolapioptions.h"

#include "platform/registry.h"
#include "platform/serverregistration.h"

// gamemd 0x5175F0 WOLAPIOptions::Read() (?)
bool WOLAPIOptions::Read()
{
	IsRead = false; // +0x04
	// The key's path is copied to a 128-byte buffer first (rep movs of
	// the string at 0x8254E4); the copy changes nothing.
	void * key = nullptr;
	long result = Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI\\",
		0xF003F, &key); // RegOpenKeyExA 0x7E100C
	if (result == 0) {
		// The value is read into the variable that held the answer of the
		// open (a 4-byte buffer).
		unsigned type = 0;
		unsigned size = 4;
		unsigned value = static_cast<unsigned>(result);
		if (Platform::Registry_Query_Value(key, "Options", &type, &value, &size) == 0 // 0x7E1008; 0x8254DC
			&& type == Platform::RegistryDword) {
			IsRead = true;
			Options = value; // +0x00
		}
		Platform::Registry_Close_Key(key); // 0x7E1004
	}
	return IsRead;
}

// gamemd 0x5176A0 WOLAPIOptions::IsBit0Clear() const (?)
bool WOLAPIOptions::IsBit0Clear() const
{
	return (Options & 1) == 0;
}

// gamemd 0x5176B0 WOLAPIOptions::IsBit1Clear() const (?)
bool WOLAPIOptions::IsBit1Clear() const
{
	return (Options & 2) == 0;
}

// gamemd 0x5176C0 WOLAPIOptions::IsBit2Clear() const (?)
bool WOLAPIOptions::IsBit2Clear() const
{
	return (Options & 4) == 0;
}

// gamemd 0x5176D0 WOLAPIOptions::Write(unsigned) (?)
bool WOLAPIOptions::Write(unsigned options)
{
	// The key's path is copied to a 128-byte buffer first (rep movs of the
	// string at 0x8254E4), for each of the two opens.
	void * key = nullptr;
	if (Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI\\", 0xF003F, &key) != 0 // 0x7E100C
		&& Platform::Registry_Create_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI\\", 0xF003F,
			&key) != 0) { // RegCreateKeyExA 0x7E1018
		return false;
	}
	// The argument's own stack word is the data (4 bytes, REG_DWORD).
	long const written = Platform::Registry_Write_Value(key, "Options", Platform::RegistryDword, &options, 4); // 0x7E1014; 0x8254DC
	Platform::Registry_Close_Key(key); // 0x7E1004
	IsRead = false; // +0x04
	void * again = nullptr;
	long result = Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI\\", 0xF003F, &again);
	if (result == 0) {
		// As Read: the value lands in the variable that held the open's
		// answer.
		unsigned type = 0;
		unsigned size = 4;
		unsigned value = static_cast<unsigned>(result);
		if (Platform::Registry_Query_Value(again, "Options", &type, &value, &size) == 0 // 0x7E1008
			&& type == Platform::RegistryDword) {
			IsRead = true;
			Options = value; // +0x00
		}
		Platform::Registry_Close_Key(again);
	}
	return written == 0;
}

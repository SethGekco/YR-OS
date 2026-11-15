#include "ui/wolapioptions.h"

#include "platform/registry.h"

// gamemd 0x5175F0 WOLAPIOptions::Read() (?)
bool WOLAPIOptions::Read()
{
	IsRead = false; // +0x04
	// The key's path is copied to a 128-byte buffer first (rep movs of
	// the string at 0x8254E4); the copy changes nothing.
	void * key = nullptr;
	long result = Platform::Registry_Open_Key(Platform::RegistryLocalMachine, "SOFTWARE\\Westwood\\WOLAPI",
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

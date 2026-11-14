// AircraftTypeClass: the INI reader (wave 15b, lower range).
#include "aircrafttype/aircrafttypeclass.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"

// gamemd 0x41CC20 AircraftTypeClass::LoadFromINI(CCINIClass *)
bool AircraftTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!TechnoTypeClass::LoadFromINI(ini)) { // 0x712170
		return false;
	}
	char const * const section = ID; // +0x24
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180
	Landable = ini->ReadBool(section, "Landable", Landable);             // +0xE0A; 0x5295F0
	AirportBound = ini->ReadBool(section, "AirportBound", AirportBound); // +0xE0D
	Fighter = ini->ReadBool(section, "Fighter", Fighter);                // +0xE0E
	Carryall = ini->ReadBool(section, "Carryall", Carryall);             // +0xDFC
	// The art, in the image's section (+0x1F8).
	Rotors = art.ReadBool(ImageFile, "Rotors", Rotors);                  // +0xE08
	CustomRotor = art.ReadBool(ImageFile, "CustomRotor", CustomRotor);   // +0xE09
	char name[0x80];
	if (art.ReadString(ImageFile, "Trailer", "", name, sizeof name) != 0) { // 0x528A10
		Trailer = AnimTypeClass::FindOrAllocate(name); // +0xE00; 0x428B80
	}
	SpawnDelay = art.ReadInteger(ImageFile, "SpawnDelay", SpawnDelay);   // +0xE04; 0x5276D0
	FlyBy = ini->ReadBool(section, "FlyBy", FlyBy);                      // +0xE0B
	FlyBack = ini->ReadBool(section, "FlyBack", FlyBack);                // +0xE0C
	return true;
}

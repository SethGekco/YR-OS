// InfantryTypeClass: the INI reader and the art's sequences (wave 15b, lower
// range).
#include "infantrytype/infantrytypeclass.h"

#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// The names of the 42 sequences, in Sequence order: the pointers at
// 0x8255C8 to 0x825670.
char const * const InfantryTypeClass::SequenceNames[42] = {
	"Ready", "Guard", "Prone", "Walk", "FireUp", "Down", "Crawl", "Up", "FireProne", "Idle1", "Idle2", "Die1", "Die2",
	"Die3", "Die4", "Die5", "Tread", "Swim", "WetIdle1", "WetIdle2", "WetDie1", "WetDie2", "WetAttack", "Hover", "Fly",
	"Tumble", "FireFly", "Deploy", "Deployed", "DeployedFire", "DeployedIdle", "Undeploy", "Cheer", "Paradrop",
	"AirDeathStart", "AirDeathFalling", "AirDeathFinish", "Panic", "Shovel", "Carry", "SecondaryFire",
	"SecondaryProne",
};

namespace {

// The eight facings a sequence may name (0x8258D8 "N" to 0x8258BC "NW"),
// compared with strcmp in line.
char const * const FacingNames[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

// The delimiters of a sequence's sound list (0x8258AC): space, comma, tab.
char const SoundDelimiters[] = " ,\t";

// The size of the INI reader's name buffers (0x80 bytes on its stack).
constexpr std::size_t NameSize = 0x80;

// A list of animation types (the in-line reader 0x5240A0 has twice): every
// comma-separated name (strtok 0x7C9CC2, the delimiters at 0x817F70) that
// gives a type (AnimTypeClass::FindOrAllocate 0x428B80), in order, into a
// new list (0x525250 with 0 and null; AddItem 0x5253B0) the field is
// assigned from (a copy, 0x5255F0, then the assignment); an empty piece
// ends the list; without a value the field is assigned a copy of itself.
// The TypeList's word at +0x18 (the temporary's, never set) stays zero.
void ReadAnimList(INIClass * ini, char const * section, char const * key, DynamicVectorClass<AnimTypeClass *> & field)
{
	char value[NameSize];
	if (ini->ReadString(section, key, "", value, sizeof value) == 0) {
		field = DynamicVectorClass<AnimTypeClass *>(field);
		return;
	}
	DynamicVectorClass<AnimTypeClass *> list(0, nullptr);
	for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0';
		token = std::strtok(nullptr, ",")) {
		AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(token);
		if (type != nullptr) {
			list.AddItem(type);
		}
	}
	field = DynamicVectorClass<AnimTypeClass *>(list);
}

// A sound by name: with a value, its VocClass index (0x7514D0) unless that
// is -1; otherwise `current`.
int ReadSound(INIClass * ini, char const * section, char const * key, int current)
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) {
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			return index;
		}
	}
	return current;
}

// A weapon by name: with a value, WeaponTypeClass::FindOrAllocate's answer
// (0x772FA0); without one, `current`.
WeaponTypeClass * ReadWeapon(INIClass * ini, char const * section, char const * key, WeaponTypeClass * current)
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) {
		return WeaponTypeClass::FindOrAllocate(name);
	}
	return current;
}

} // namespace

// gamemd 0x523D00 InfantryTypeClass::ReadSequences() (?)
void InfantryTypeClass::ReadSequences()
{
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180
	char section[0x20];
	if (art.ReadString(ImageFile, "Sequence", "", section, sizeof section) <= 0) { // +0x1F8; 0x8258E8
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryTypeNoSequence (the executable writes what it reads
		// through Sequence, +0xE3C, without looking at it: a null one
		// faults at the first key found; nothing is read without one)
		if (Sequence == nullptr) {
			return;
		}
	}
	for (int i = 0; i < 42; ++i) {
		SubSequenceStruct & entry = Sequence->Sequences[i]; // 0x24 bytes each
		char value[0x20];
		if (art.ReadString(section, SequenceNames[i], "", value, sizeof value) > 0) {
			// sscanf "%d,%d,%d,%s" (0x7CA530, 0x8258DC) into the first three
			// words and a 10-byte facing name cleared first. The %s has no
			// bound: a longer name runs over the stack.
			char facing[10] = {};
			if constexpr (Fixes::Enabled) {
				// FIX InfantryTypeFacingNameBound: the executable's %s writes a
				// facing name of 10 or more characters past its 10-byte buffer
				// over the loop's locals; this cuts it to 9 (no longer one is a
				// facing).
				std::sscanf(value, "%d,%d,%d,%9s", &entry.StartFrame, &entry.CountFrames, &entry.FacingMultiplier, facing);
			} else {
				std::sscanf(value, "%d,%d,%d,%s", &entry.StartFrame, &entry.CountFrames, &entry.FacingMultiplier, facing);
			}
			for (int f = 0; f < 8; ++f) {
				if (std::strcmp(facing, FacingNames[f]) == 0) {
					entry.Facing = f; // +0x0C; another name leaves it
					break;
				}
			}
		}
		// "<name>Sounds" (sprintf 0x7C8EF4, 0x8258B0): pairs of a frame and
		// a sound name; a pair whose sound is known (VocClass::FindIndex
		// 0x7514D0, not -1) is kept while there are fewer than two. A frame
		// without a name after it ends the list.
		char key[200];
		std::snprintf(key, sizeof key, "%sSounds", SequenceNames[i]);
		if (art.ReadString(section, key, "", value, sizeof value) > 0) {
			char * token = std::strtok(value, SoundDelimiters);
			while (token != nullptr) {
				int const frame = std::atoi(token); // 0x7C9BFD
				token = std::strtok(nullptr, SoundDelimiters);
				if (token == nullptr) {
					break;
				}
				int const sound = VocClass::FindIndex(token);
				token = std::strtok(nullptr, SoundDelimiters);
				if (sound != -1 && entry.SoundCount < 2) { // +0x10
					if (entry.SoundCount == 0) {
						entry.Sound1StartFrame = frame; // +0x14
						entry.Sound1Index = sound;      // +0x18
					} else {
						entry.Sound2StartFrame = frame; // +0x1C
						entry.Sound2Index = sound;      // +0x20
					}
					++entry.SoundCount;
				}
			}
		}
	}
}

// gamemd 0x5240A0 InfantryTypeClass::LoadFromINI(CCINIClass *)
bool InfantryTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	DamageSparks = false; // +0xC8F
	if (!TechnoTypeClass::LoadFromINI(ini)) { // 0x712170
		return false;
	}
	char const * const section = ID; // +0x24
	// The argument is a CCINIClass in the executable: the pips are read
	// with its reader.
	CCINIClass * const cc = static_cast<CCINIClass *>(ini);
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180

	Pip = cc->ReadPip(section, "Pip", Pip);                   // +0xDFC; 0x4748A0
	OccupyPip = cc->ReadPip(section, "OccupyPip", OccupyPip); // +0xE00
	OccupyWeapon.WeaponType = ReadWeapon(ini, section, "OccupyWeapon", OccupyWeapon.WeaponType); // +0xE04
	EliteOccupyWeapon.WeaponType = ReadWeapon(ini, section, "EliteOccupyWeapon", EliteOccupyWeapon.WeaponType); // +0xE20
	// The sound list: INIClass::ReadSoundList (0x525430) with a copy of the
	// field (0x4779E0) as the default, assigned back (0x478720 and the
	// counts).
	{
		TypeList<int> const defaults(VoiceComment); // +0xE88
		TypeList<int> list;
		VoiceComment = *ini->ReadSoundList(&list, section, "VoiceComment", defaults);
	}
	ReadAnimList(ini, section, "DeadBodies", DeadBodies); // +0xE50
	ReadAnimList(ini, section, "DeathAnims", DeathAnims); // +0xE6C
	Cyborg = ini->ReadBool(section, "Cyborg", Cyborg);       // +0xEAC
	NotHuman = ini->ReadBool(section, "NotHuman", NotHuman); // +0xEAD
	if (Cyborg) {
		DamageSparks = true;
	}
	EnterWaterSound = ReadSound(ini, section, "EnterWaterSound", EnterWaterSound); // +0xEA4
	LeaveWaterSound = ReadSound(ini, section, "LeaveWaterSound", LeaveWaterSound); // +0xEA8
	Fearless = ini->ReadBool(section, "Fearless", Fearless);       // +0xEBC
	Fraidycat = ini->ReadBool(section, "Fraidycat", Fraidycat);    // +0xEBF
	Infiltrate = ini->ReadBool(section, "Infiltrate", Infiltrate); // +0xEBE
	Ivan = ini->ReadBool(section, "Ivan", Ivan);                   // +0xEAE
	Occupier = ini->ReadBool(section, "Occupier", Occupier);       // +0xEB4
	Assaulter = ini->ReadBool(section, "Assaulter", Assaulter);    // +0xEB5
	DirectionDistance = ini->ReadInteger(section, "DetectionDistance", DirectionDistance); // +0xEB0
	HarvestRate = ini->ReadInteger(section, "HarvestRate", HarvestRate); // +0xEB8
	C4 = ini->ReadBool(section, "C4", C4);                                  // +0xEC2
	Civilian = ini->ReadBool(section, "Civilian", Civilian);                // +0xEC1
	Engineer = ini->ReadBool(section, "Engineer", Engineer);                // +0xEC3
	TiberiumProof = ini->ReadBool(section, "TiberiumProof", TiberiumProof); // +0xEC0
	Agent = ini->ReadBool(section, "Agent", Agent);                         // +0xEC4
	Thief = ini->ReadBool(section, "Thief", Thief);                         // +0xEC5
	VehicleThief = ini->ReadBool(section, "VehicleThief", VehicleThief);    // +0xEC6
	Doggie = ini->ReadBool(section, "Doggie", Doggie);                      // +0xEC7
	Deployer = ini->ReadBool(section, "Deployer", Deployer);                // +0xEC8
	DeployedCrushable = ini->ReadBool(section, "DeployedCrushable", DeployedCrushable); // +0xEC9
	UseOwnName = ini->ReadBool(section, "UseOwnName", UseOwnName);          // +0xECA
	JumpJetTurn = ini->ReadBool(section, "JumpJetTurn", JumpJetTurn);       // +0xECB
	// A soldier with C4, an engineer or a spy walks into its targets.
	if (C4) {
		Infiltrate = true;
	}
	if (Engineer) {
		Infiltrate = true;
	}
	if (Agent) {
		Infiltrate = true;
	}
	// The art, in the image's section (+0x1F8).
	Crawls = art.ReadBool(ImageFile, "Crawls", Crawls);                      // +0xEBD
	FireUp = art.ReadInteger(ImageFile, "FireUp", FireUp);                   // +0xE40
	FireProne = art.ReadInteger(ImageFile, "FireProne", FireProne);          // +0xE44
	SecondaryFire = art.ReadInteger(ImageFile, "SecondaryFire", SecondaryFire);    // +0xE48
	SecondaryProne = art.ReadInteger(ImageFile, "SecondaryProne", SecondaryProne); // +0xE4C
	ReadSequences(); // 0x523D00
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this infantry type.
		Library::Read_Infantry_Type(this, ini);
	}
	return true;
}

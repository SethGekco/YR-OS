// UnitTypeClass: the INI reader (wave 23a foundation, fork P2).
#include "unittype/unittypeclass.h"

#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "mix/mixfileclass.h"

#include <cstdio>
#include <cstring>

namespace {

// One [FV] turret pair: <name>TurretIndex (default `index`) and
// <name>TurretWeapon (default -1), handed to SetTurretWeapon (0x717890) as
// (turret, weapon).
struct TurretKeys {
	char const * index;
	char const * weapon;
	int defaultIndex;
};

TurretKeys const FVTurrets[] = {
	{"NormalTurretIndex", "NormalTurretWeapon", 0},                     // 0x845C80
	{"RepairTurretIndex", "RepairTurretWeapon", 1},
	{"MachineGunTurretIndex", "MachineGunTurretWeapon", 2},
	{"FlakTurretIndex", "FlakTurretWeapon", 3},
	{"PistolTurretIndex", "PistolTurretWeapon", 0},
	{"SniperTurretIndex", "SniperTurretWeapon", 0},
	{"ShockTurretIndex", "ShockTurretWeapon", 0},
	{"ExplodeTurretIndex", "ExplodeTurretWeapon", 0},
	{"BrainBlastTurretIndex", "BrainBlastTurretWeapon", 0},
	{"RadCannonTurretIndex", "RadCannonTurretWeapon", 0},
	{"ChronoTurretIndex", "ChronoTurretWeapon", 0},
	{"TerroristExplodeTurretIndex", "TerroristExplodeTurretWeapon", 0},
	{"CowTurretIndex", "CowTurretWeapon", 0},
	{"InitiateTurretIndex", "InitiateTurretWeapon", 0},
	{"VirusTurretIndex", "VirusTurretWeapon", 0},
	{"YuriPrimeTurretIndex", "YuriPrimeTurretWeapon", 0},
	{"GuardianTurretIndex", "GuardianTurretWeapon", 0},                 // 0x8459D4
};

} // namespace

// gamemd 0x747620 UnitTypeClass::LoadFromINI(CCINIClass *)
bool UnitTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!TechnoTypeClass::LoadFromINI(ini)) { // 0x712170
		return false;
	}
	char const * const section = ID; // +0x24
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180

	CrateGoodie = ini->ReadBool(section, "CrateGoodie", CrateGoodie);                // +0xE0D; 0x5295F0
	DeployToFire = ini->ReadBool(section, "DeployToFire", DeployToFire);             // +0xE12
	IsSimpleDeployer = ini->ReadBool(section, "IsSimpleDeployer", IsSimpleDeployer); // +0xE13
	Harvester = ini->ReadBool(section, "Harvester", Harvester);                      // +0xE0E
	Weeder = ini->ReadBool(section, "Weeder", Weeder);                               // +0xE0F
	// An unset speed type: 1 (Track) for a Crusher (+0xD28), else 2
	// (Wheel); neg, sbb, add 2.
	if (SpeedType == -1) { // +0x67C
		SpeedType = Crusher ? 1 : 2;
	}
	SpeedType = ini->ReadSpeedType(section, "SpeedType", SpeedType); // 0x476FC0
	IsTilter = ini->ReadBool(section, "IsTilter", IsTilter);             // +0xE14
	CarriesCrate = ini->ReadBool(section, "CarriesCrate", CarriesCrate); // +0xE1A
	// Quirk kept: the flag YRpp calls HasTurret is set when the type has
	// no Turret (test, sete).
	HasTurret = !Turret; // +0xE11, +0xCA1
	TooBigToFitUnderBridge = ini->ReadBool(section, "TooBigToFitUnderBridge", TooBigToFitUnderBridge); // +0xE16
	{
		CoordStruct read;
		HalfDamageSmokeLocation = ini->ReadPoint3D(read, section, "HalfDamageSmokeLocation",
			HalfDamageSmokeLocation); // +0xE00; 0x529CA0
	}
	unknown_int_398 = 15; // +0x398
	if (Harvester || Weeder) {
		unknown_int_398 = 10;
	}

	// The art, in the image's section (+0x1F8). The two frame counts are
	// signed bytes (movsx): read as integers, stored as their low bytes.
	UseTurretShadow = art.ReadBool(ImageFile, "UseTurretShadow", UseTurretShadow); // +0xE15
	WalkFrames = static_cast<char>(
		art.ReadInteger(ImageFile, "WalkFrames", static_cast<signed char>(WalkFrames))); // +0xE5C; 0x5276D0
	FiringFrames = static_cast<char>(
		art.ReadInteger(ImageFile, "FiringFrames", static_cast<signed char>(FiringFrames))); // +0xE5D

	Passive = ini->ReadBool(section, "Passive", Passive); // +0xE0C
	MovementRestrictedTo = static_cast<LandType>(
		ini->ReadLandType(section, "MovementRestrictedTo", static_cast<int>(MovementRestrictedTo))); // +0xDFC; 0x4754B0
	CanBeach = ini->ReadBool(section, "CanBeach", CanBeach);                   // +0xE17
	SmallVisceroid = ini->ReadBool(section, "SmallVisceroid", SmallVisceroid); // +0xE18
	LargeVisceroid = ini->ReadBool(section, "LargeVisceroid", LargeVisceroid); // +0xE19
	NonVehicle = ini->ReadBool(section, "NonVehicle", NonVehicle);             // +0xE1B

	// A type that fires (a signed count above 0) stands for one frame
	// unless the art says otherwise.
	if (static_cast<signed char>(FiringFrames) > 0) {
		StandingFrames = 1; // +0xE1C
	}
	StandingFrames = art.ReadInteger(ImageFile, "StandingFrames", StandingFrames);
	DeathFrames = art.ReadInteger(ImageFile, "DeathFrames", DeathFrames);          // +0xE20
	DeathFrameRate = art.ReadInteger(ImageFile, "DeathFrameRate", DeathFrameRate); // +0xE24
	if (DeathFrameRate < 1) {
		DeathFrameRate = 1;
	}
	// Neither firing frames nor a turret: one facing unless the art says
	// otherwise.
	if (FiringFrames == 0 && !Turret) {
		Facings = 1; // +0xE3C
	}
	Facings = art.ReadInteger(ImageFile, "Facings", Facings);
	int const facings = Facings;
	int const walk = static_cast<signed char>(WalkFrames);
	int const firing = static_cast<signed char>(FiringFrames);
	// The unset start frames (-1) worked out from the counts.
	if (StartWalkFrame == -1) { // +0xE2C
		StartWalkFrame = 0;
	}
	if (StartStandFrame == -1) { // +0xE28
		StartStandFrame = StandingFrames == 0 ? StartWalkFrame : walk * facings;
	}
	if (StartFiringFrame == -1) { // +0xE30
		StartFiringFrame = firing == 0 ? StartStandFrame : (walk + StandingFrames) * facings;
	}
	if (StartDeathFrame == -1) { // +0xE34
		// Quirk kept: the walk and firing counts plus one, not the
		// standing frames, times the facings.
		StartDeathFrame = DeathFrames == 0 ? -1 : (firing + 1 + walk) * facings;
		MaxDeathCounter = StartDeathFrame + DeathFrames; // +0xE38
	}
	StartStandFrame = art.ReadInteger(ImageFile, "StartStandFrame", StartStandFrame);
	StartWalkFrame = art.ReadInteger(ImageFile, "StartWalkFrame", StartWalkFrame);
	StartFiringFrame = art.ReadInteger(ImageFile, "StartFiringFrame", StartFiringFrame);
	StartDeathFrame = art.ReadInteger(ImageFile, "StartDeathFrame", StartDeathFrame);
	MaxDeathCounter = art.ReadInteger(ImageFile, "MaxDeathCounter", MaxDeathCounter);

	// The keys are made in a 20-byte buffer on the stack (sprintf
	// 0x7C8EF4); both fit.
	char key[0x14];
	for (int i = 0; i < 2; ++i) {
		std::snprintf(key, sizeof key, "FiringSyncFrame%d", i); // 0x845CB0
		FiringSyncFrame[i] = art.ReadInteger(ImageFile, key, FiringSyncFrame[i]); // +0xE40
	}
	for (int i = 0; i < 4; ++i) {
		std::snprintf(key, sizeof key, "BurstDelay%d", i); // 0x845CA0
		BurstDelay[i] = ini->ReadInteger(section, key, BurstDelay[i]); // +0xE48
	}

	// AltImage: the current name copied (an inline strcpy into 28 bytes
	// on the stack; here the field's 25 bytes and a terminator) as the
	// default, read back into the field (0x19 bytes,
	// 0x528A10), then the shape "<name>.SHP" fetched (_makepath 0x7C9FF0,
	// MixFileClass::Retrieve 0x5B40B0) whether or not there is a name.
	char current[0x1C];
	std::memcpy(current, AltImageFile, sizeof AltImageFile);
	current[sizeof AltImageFile] = '\0';
	ini->ReadString(section, "AltImage", current, AltImageFile, sizeof AltImageFile); // +0xE5E
	char shape[0x108];
	std::snprintf(shape, sizeof shape, "%s%s", AltImageFile, ".SHP"); // 0x81834C
	AltImage = static_cast<SHPStruct *>(MixFileClass::Retrieve(shape, false)); // +0xE58

	// The IFV's turrets, read for the type named FV only (0x84314C).
	bool ifv = IsNamed("FV"); // 0x410A40
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this vehicle type;
		// Alpha2 IsIFV (1.05): its turret keys as the IFV's.
		Library::Read_Unit_Type(this, ini);
		ifv = ifv || Library::Alpha2::Is_IFV(this);
		// Gamma1 (Ares 0.1): every Gunner=yes vehicle.
		ifv = ifv || Library::Gamma1::Gunner_Reads_IFV(this);
	}
	if (ifv) {
		for (TurretKeys const & keys : FVTurrets) {
			int const turret = ini->ReadInteger(section, keys.index, keys.defaultIndex);
			int const weapon = ini->ReadInteger(section, keys.weapon, -1);
			if constexpr (Library::Points) {
				// LIBRARY Gamma10 (Ares 0.E): reparsed; nothing for weapon
				// -1, a bad index warned about.
				if (Library::Gamma10::Map_Turret(this, keys.weapon, turret, weapon)) {
					continue;
				}
			}
			SetTurretWeapon(turret, weapon);
		}
	}
	return true;
}

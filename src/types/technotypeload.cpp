// TechnoTypeClass: the INI reader (slot 25) and the small helpers only it
// calls (wave 15b, upper range).

#include "types/technotypeclass.h"

#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "runtime/fixes.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "game/game.h"
#include "graphics/voxlib.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "mix/mixfileclass.h"
#include "particle/particlesystemtypeclass.h"
#include "library/alpha1.h"
#include "library/alpha4.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

// The text buffer of a name read (0x80 bytes on the stack).
int const NameSize = 0x80;

// "<name>.SHP" as _makepath (0x7C9FF0) makes it with no drive or folder:
// the name, then the extension, which brings its own dot (0x81834C).
void ShapeName(char * result, std::size_t size, char const * name)
{
	std::snprintf(result, size, "%s%s", name, ".SHP");
}

// A sound by name (ReadString 0x528A10 with the empty default 0x889F64,
// then VocClass::FindIndex 0x7514D0): an empty value or a name no sound
// has keeps `current`.
int ReadSoundIndex(INIClass * ini, char const * section, char const * key, int current)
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

// A type by name: with a value, T::FindOrAllocate's answer; without one,
// `current`. Most are read in line; Enslaves and Spawns go through the
// out-of-line instantiations ReadType<InfantryTypeClass> (0x67BAC0) and
// ReadType<AircraftTypeClass> (0x67BD30, see rules/rulessections.cpp),
// the same body.
template<class T>
T * ReadTypeName(INIClass * ini, char const * section, char const * key, T * current)
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) {
		return T::FindOrAllocate(name);
	}
	return current;
}

// A list of types: every comma-separated name (strtok 0x7C9CC2, the
// delimiters at 0x817F70) that gives a type, in order, into a new list
// the field is assigned from; an empty value assigns the field a copy of
// itself. The TypeList's word at +0x18, which the copy brings from the
// list's (never set), stays zero here.
template<class T>
void ReadTypeList(INIClass * ini, char const * section, char const * key, DynamicVectorClass<T *> & field)
{
	// LIBRARY Gamma1 list lengths (0.1): up to 2,047 characters.
	char value[Library::Points ? 0x800 : NameSize];
	int size = NameSize;
	if constexpr (Library::Points) {
		size = Library::Gamma1::List_Size(size);
	}
	if (ini->ReadString(section, key, "", value, size) == 0) {
		field = DynamicVectorClass<T *>(field);
		return;
	}
	DynamicVectorClass<T *> list(0, nullptr);
	for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0';
		token = std::strtok(nullptr, ",")) {
		T * const type = T::FindOrAllocate(token);
		if (type != nullptr) {
			list.AddItem(type);
		}
	}
	field = DynamicVectorClass<T *>(list);
}

// A list of sounds: INIClass::ReadSoundList (0x525430) with a copy of the
// field (0x4779E0) as the default, assigned back (0x478720 and the
// counts).
void ReadSounds(INIClass * ini, char const * section, char const * key, TypeList<int> & field)
{
	TypeList<int> const defaults(field);
	TypeList<int> list;
	field = *ini->ReadSoundList(&list, section, key, defaults);
}

// A prerequisite list (INIClass::GetPrerequisites, 0x4770E0) read the
// same way.
void ReadPrerequisites(INIClass * ini, char const * section, char const * key, TypeList<int> & field)
{
	TypeList<int> const defaults(field);
	TypeList<int> list;
	field = *INIClass::GetPrerequisites(&list, ini, section, key, defaults);
}

// A float key: read as a double with the field as its default, stored
// with fstp DWORD under the game's chopping.
float ReadFloat(INIClass * ini, char const * section, char const * key, float current)
{
	return FPU::Chop_To_Float(ini->ReadDouble(section, key, static_cast<double>(current))); // 0x5283D0
}

// gamemd 0x7179D0 AbilitiesStruct::operator=(AbilitiesStruct const &) (?)
// The flags copied over `to` (unless it is `from` itself), then `to` is
// answered by value (a hidden result pointer first). Named by behavior.
AbilitiesStruct AssignAbilities(AbilitiesStruct & to, AbilitiesStruct const & from)
{
	if (&to != &from) {
		to = from;
	}
	return to;
}

// A coefficient of the AI's target choice: a field that is zero (or not a
// number: fcompl with C3) takes the [General] default as the default of
// the key.
double ReadCoefficient(INIClass * ini, char const * section, char const * key, double current, double ruleDefault)
{
	bool const unset = current == 0.0 || current != current; // 0x7E2800
	return ini->ReadDouble(section, key, unset ? ruleDefault : current);
}

// An angle in degrees (default -1, the double at 0x7E4900): any other
// value (fcoml with C3: not -1 and a number) is kept in radians, times
// the double at 0x7F4FB8; -1 keeps the field.
void ReadAngle(INIClass * ini, char const * section, char const * key, double & field)
{
	double const degrees = ini->ReadDouble(section, key, -1.0);
	bool const keep = degrees == -1.0 || degrees != degrees;
	if (!keep) {
		field = FPU::Chop_Multiply(degrees, 0x1.1df46a2529d39p-6);
	}
}

} // namespace

// gamemd 0x717A30 TurretControl::SetTravel(int) (?)
void TurretControl::SetTravel(int value)
{
	Travel = value; // +0x00
}

// gamemd 0x717A40 TurretControl::GetTravel() const (?)
int TurretControl::GetTravel() const
{
	return Travel;
}

// gamemd 0x717A50 TurretControl::SetCompressFrames(int) (?)
void TurretControl::SetCompressFrames(int value)
{
	CompressFrames = value > 0 ? value : 1; // +0x04
}

// gamemd 0x717A70 TurretControl::GetCompressFrames() const (?)
int TurretControl::GetCompressFrames() const
{
	return CompressFrames;
}

// gamemd 0x717A80 TurretControl::SetRecoverFrames(int) (?)
void TurretControl::SetRecoverFrames(int value)
{
	RecoverFrames = value > 0 ? value : 1; // +0x08
}

// gamemd 0x717AA0 TurretControl::GetRecoverFrames() const (?)
int TurretControl::GetRecoverFrames() const
{
	return RecoverFrames;
}

// gamemd 0x717AB0 TurretControl::SetHoldFrames(int) (?)
void TurretControl::SetHoldFrames(int value)
{
	HoldFrames = value > 0 ? value : 1; // +0x0C
}

// gamemd 0x717AD0 TurretControl::GetHoldFrames() const (?)
int TurretControl::GetHoldFrames() const
{
	return HoldFrames;
}

// gamemd 0x717820 TechnoTypeClass::LoadPalette() (?)
void TechnoTypeClass::LoadPalette()
{
	if (PaletteFile[0] != '\0') { // +0xDD0
		Palette = ColorScheme::GeneratePalette(PaletteFile); // 0x6263D0; +0xDF0
	}
}

// gamemd 0x712170 TechnoTypeClass::LoadFromINI(CCINIClass *)
bool TechnoTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0, called directly
		return false;
	}
	char const * const section = ID; // +0x24 (some reads through 0x524EC0, which answers it)
	// The argument is a CCINIClass in the executable: PipScale, VHPScan and
	// MovementZone are read with its readers.
	CCINIClass * const cc = static_cast<CCINIClass *>(ini);
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180

	LandTargeting = ini->ReadInteger(section, "LandTargeting", LandTargeting); // +0x604
	NavalTargeting = ini->ReadInteger(section, "NavalTargeting", NavalTargeting); // +0x600
	SpeedType = ini->ReadSpeedType(section, "SpeedType", SpeedType); // +0x67C; 0x476FC0
	// The art INI, in the type's own section.
	CanBeHidden = art.ReadBool(section, "CanBeHidden", CanBeHidden); // +0x724
	TypeImmune = ini->ReadBool(section, "TypeImmune", TypeImmune); // +0xC8C
	WalkRate = ini->ReadInteger(section, "WalkRate", WalkRate); // +0x294
	IdleRate = ini->ReadInteger(section, "IdleRate", IdleRate); // +0x298
	MoveToShroud = ini->ReadBool(section, "MoveToShroud", MoveToShroud); // +0xC8D
	IsTrain = ini->ReadBool(section, "IsTrain", IsTrain); // +0xC94
	// LIBRARY Beta4 (NPatch Extended): no longer read (slots it reuses).
	if (!(Library::Points && Library::Beta4::Withdrawn())) {
		DoubleOwned = ini->ReadBool(section, "DoubleOwned", DoubleOwned); // +0xC99
	}
	GuardRange = ini->ReadLeptons(section, "GuardRange", GuardRange); // +0x5B8
	Explodes = ini->ReadBool(section, "Explodes", Explodes); // +0xD15
	DeathWeapon = ReadTypeName<WeaponTypeClass>(ini, section, "DeathWeapon", DeathWeapon); // +0xD18; 0x772FA0
	DeathWeaponDamageModifier = ReadFloat(ini, section, "DeathWeaponDamageModifier", DeathWeaponDamageModifier); // +0xD1C
	FlightLevel = ini->ReadInteger(section, "FlightLevel", FlightLevel); // +0x618
	IsDropship = ini->ReadBool(section, "IsDropship", IsDropship); // +0xC95
	ReadAngle(ini, section, "PitchAngle", PitchAngle); // +0x3B0
	ReadAngle(ini, section, "RollAngle", RollAngle);   // +0x3A0
	PitchSpeed = ini->ReadDouble(section, "PitchSpeed", PitchSpeed); // +0x3A8
	Locomotor = ini->ReadClassID(section, "Locomotor", Locomotor); // +0x34C; 0x527920
	CloakingSpeed = ini->ReadInteger(section, "CloakingSpeed", CloakingSpeed); // +0x310
	ThreatAvoidanceCoefficient = ini->ReadDouble(section, "ThreatAvoidanceCoefficient", ThreatAvoidanceCoefficient); // +0x2F0
	SlowdownDistance = ini->ReadInteger(section, "SlowdownDistance", SlowdownDistance); // +0x2F8
	// The key's spelling.
	DecelerationFactor = ini->ReadDouble(section, "DeaccelerationFactor", DecelerationFactor); // +0x300
	AccelerationFactor = ini->ReadDouble(section, "AccelerationFactor", AccelerationFactor); // +0x308
	Weight = ini->ReadDouble(section, "Weight", Weight); // +0x370
	PhysicalSize = ini->ReadDouble(section, "PhysicalSize", PhysicalSize); // +0x378
	Size = ini->ReadDouble(section, "Size", Size); // +0x380
	SizeLimit = ini->ReadDouble(section, "SizeLimit", SizeLimit); // +0x388
	HoverAttack = ini->ReadBool(section, "HoverAttack", HoverAttack); // +0x390
	VHPScan = cc->ReadVHPScan(section, "VHPScan", VHPScan); // +0x394
	MaxDebris = ini->ReadInteger(section, "MaxDebris", MaxDebris); // +0x5BC
	MinDebris = ini->ReadInteger(section, "MinDebris", MinDebris); // +0x5C0
	if (MinDebris < 0) {
		MinDebris = 0;
	}
	if (MaxDebris < MinDebris) {
		MaxDebris = MinDebris;
	}
	// The voxel debris (VoxelAnimTypeClass::FindOrAllocate 0x74B960 and
	// its list's functions 0x67AC70, 0x67AD80, 0x67C1F0, 0x67AA80).
	ReadTypeList(ini, section, "DebrisTypes", DebrisTypes); // +0x314
	{
		// The integer-list reader (0x475D70) with a copy of the field
		// (0x4779E0) as its default, assigned back.
		TypeList<int> const defaults(DebrisMaximums);
		TypeList<int> list;
		DebrisMaximums = *ini->ReadIntegerList(&list, section, "DebrisMaximums", defaults); // +0x330
	}
	ReadTypeList(ini, section, "DebrisAnims", DebrisAnims); // +0x5C4; 0x428B80
	HasTurretTooltips = ini->ReadBool(section, "HasTurretTooltips", HasTurretTooltips); // +0x806
	TurretCount = ini->ReadInteger(section, "TurretCount", TurretCount); // +0x808
	WeaponCount = ini->ReadInteger(section, "WeaponCount", WeaponCount); // +0x80C
	IsChargeTurret = ini->ReadBool(section, "IsChargeTurret", IsChargeTurret); // +0x810
	ClearAllWeapons = ini->ReadBool(section, "ClearAllWeapons", ClearAllWeapons); // +0xA90

	// The weapons: a type with turrets reads Weapon1.. and EliteWeapon1..
	// up to WeaponCount (whatever ClearAllWeapons says); any other, unless
	// ClearAllWeapons, Primary, Secondary, ElitePrimary and EliteSecondary.
	// Each keeps its weapon when the key is empty.
	if (TurretCount > 0) {
		// Read up to WeaponCount, unchecked: a WeaponCount above 18 reads
		// on past the 18 slots, writing over the fields behind each array.
		int count = WeaponCount;
		if constexpr (Fixes::Enabled) {
			// FIX WeaponCountBound: the executable reads the numbered
			// weapons (and their art) up to WeaponCount, past the 18 slots
			// into the fields behind the arrays; this reads only the 18.
			count = WeaponCount < MaxWeapons ? WeaponCount : MaxWeapons;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma10 (Ares 0.E): the 18 here, the rest into the
			// library's table.
			count = Library::Gamma10::Weapon_Cap(count);
		}
		WeaponStruct * const weapons = &Weapon[0];
		WeaponStruct * const elites = &EliteWeapon[0];
		for (int i = 1; i <= count; ++i) {
			char key[NameSize];
			char eliteKey[NameSize];
			std::snprintf(key, sizeof key, "Weapon%d", i); // 0x844310
			std::snprintf(eliteKey, sizeof eliteKey, "EliteWeapon%d", i); // 0x844300
			weapons[i - 1].WeaponType = ReadTypeName(ini, section, key, weapons[i - 1].WeaponType);
			elites[i - 1].WeaponType = ReadTypeName(ini, section, eliteKey, elites[i - 1].WeaponType);
		}
	} else if (!ClearAllWeapons) {
		Weapon[0].WeaponType = ReadTypeName(ini, section, "Primary", Weapon[0].WeaponType); // +0x898
		Weapon[1].WeaponType = ReadTypeName(ini, section, "Secondary", Weapon[1].WeaponType); // +0x8B4
		EliteWeapon[0].WeaponType = ReadTypeName(ini, section, "ElitePrimary", EliteWeapon[0].WeaponType); // +0xA94
		EliteWeapon[1].WeaponType = ReadTypeName(ini, section, "EliteSecondary", EliteWeapon[1].WeaponType); // +0xAB0
	}
	if (ClearAllWeapons) {
		// Only the first two of each go.
		Weapon[0].WeaponType = nullptr;
		Weapon[1].WeaponType = nullptr;
		EliteWeapon[0].WeaponType = nullptr;
		EliteWeapon[1].WeaponType = nullptr;
	}

	ReadSounds(ini, section, "VoiceMove", VoiceMove); // +0x468
	ReadSounds(ini, section, "VoiceSelect", VoiceSelect); // +0x414
	ReadSounds(ini, section, "VoiceSelectEnslaved", VoiceSelectEnslaved); // +0x430
	ReadSounds(ini, section, "VoiceSelectDeactivated", VoiceSelectDeactivated); // +0x44C
	ReadSounds(ini, section, "VoiceAttack", VoiceAttack); // +0x484
	ReadSounds(ini, section, "VoiceSpecialAttack", VoiceSpecialAttack); // +0x4A0
	ReadSounds(ini, section, "VoiceDie", VoiceDie); // +0x4BC
	ReadSounds(ini, section, "VoiceFeedback", VoiceFeedback); // +0x4D8
	AuxSound1 = ReadSoundIndex(ini, section, "AuxSound1", AuxSound1); // +0x52C
	AuxSound2 = ReadSoundIndex(ini, section, "AuxSound2", AuxSound2); // +0x530
	CreateSound = ReadSoundIndex(ini, section, "CreateSound", CreateSound); // +0x534
	DamageSound = ReadSoundIndex(ini, section, "DamageSound", DamageSound); // +0x538
	ImpactWaterSound = ReadSoundIndex(ini, section, "ImpactWaterSound", ImpactWaterSound); // +0x53C
	ImpactLandSound = ReadSoundIndex(ini, section, "ImpactLandSound", ImpactLandSound); // +0x540
	CrashingSound = ReadSoundIndex(ini, section, "CrashingSound", CrashingSound); // +0x544
	SinkingSound = ReadSoundIndex(ini, section, "SinkingSound", SinkingSound); // +0x548
	VoiceFalling = ReadSoundIndex(ini, section, "VoiceFalling", VoiceFalling); // +0x54C
	VoiceCrashing = ReadSoundIndex(ini, section, "VoiceCrashing", VoiceCrashing); // +0x550
	VoiceSinking = ReadSoundIndex(ini, section, "VoiceSinking", VoiceSinking); // +0x554
	VoiceEnter = ReadSoundIndex(ini, section, "VoiceEnter", VoiceEnter); // +0x558
	VoiceCapture = ReadSoundIndex(ini, section, "VoiceCapture", VoiceCapture); // +0x55C
	CloakStop = ini->ReadBool(section, "CloakStop", CloakStop); // +0xC93
	Storage = ini->ReadInteger(section, "Storage", Storage); // +0x800
	BuildLimit = ini->ReadInteger(section, "BuildLimit", BuildLimit); // +0x3B8
	Category = ini->ReadCategory(section, "Category", Category); // +0x3BC
	// The docks (BuildingTypeClass::FindOrAllocate 0x4653C0 and its list's
	// functions 0x5AC900, 0x5AD7D0, 0x5AD660, 0x67B180).
	ReadTypeList(ini, section, "Dock", Dock); // +0x3E8
	DeploysInto = ReadTypeName<BuildingTypeClass>(ini, section, "DeploysInto", DeploysInto); // +0x404
	UndeploysInto = ReadTypeName<UnitTypeClass>(ini, section, "UndeploysInto", UndeploysInto); // +0x408
	PowersUnit = ReadTypeName<UnitTypeClass>(ini, section, "PowersUnit", PowersUnit); // +0x40C
	PoweredUnit = ini->ReadBool(section, "PoweredUnit", PoweredUnit); // +0x410
	if (!(Library::Points && Library::Beta4::Withdrawn())) { // LIBRARY Beta4: no longer read
		LightningRod = ini->ReadBool(section, "LightningRod", LightningRod); // +0xD26
	}
	ManualReload = ini->ReadBool(section, "ManualReload", ManualReload); // +0xD24
	TurretSpins = ini->ReadBool(section, "TurretSpins", TurretSpins); // +0xD21
	TiltCrashJumpjet = ini->ReadBool(section, "TiltCrashJumpjet", TiltCrashJumpjet); // +0xD22
	Turret = ini->ReadBool(section, "Turret", Turret); // +0xCA1
	TurretRotateSound = ReadSoundIndex(ini, section, "TurretRotateSound", TurretRotateSound); // +0x560
	EnterTransportSound = ReadSoundIndex(ini, section, "EnterTransportSound", EnterTransportSound); // +0x564
	LeaveTransportSound = ReadSoundIndex(ini, section, "LeaveTransportSound", LeaveTransportSound); // +0x568
	ReadSounds(ini, section, "MoveSound", MoveSound); // +0x4F4
	ReadSounds(ini, section, "DieSound", DieSound); // +0x510
	DeploySound = ReadSoundIndex(ini, section, "DeploySound", DeploySound); // +0x56C
	UndeploySound = ReadSoundIndex(ini, section, "UndeploySound", UndeploySound); // +0x570
	ChronoInSound = ReadSoundIndex(ini, section, "ChronoInSound", ChronoInSound); // +0x574
	ChronoOutSound = ReadSoundIndex(ini, section, "ChronoOutSound", ChronoOutSound); // +0x578
	VoiceHarvest = ReadSoundIndex(ini, section, "VoiceHarvest", VoiceHarvest); // +0x57C
	if (!(Library::Points && Library::Beta4::Withdrawn())) { // LIBRARY Beta4: no longer read
		VoicePrimaryWeaponAttack = ReadSoundIndex(ini, section, "VoicePrimaryWeaponAttack", VoicePrimaryWeaponAttack); // +0x580
		VoicePrimaryEliteWeaponAttack
			= ReadSoundIndex(ini, section, "VoicePrimaryEliteWeaponAttack", VoicePrimaryEliteWeaponAttack); // +0x584
	}
	VoiceSecondaryWeaponAttack
		= ReadSoundIndex(ini, section, "VoiceSecondaryWeaponAttack", VoiceSecondaryWeaponAttack); // +0x588
	VoiceSecondaryEliteWeaponAttack
		= ReadSoundIndex(ini, section, "VoiceSecondaryEliteWeaponAttack", VoiceSecondaryEliteWeaponAttack); // +0x58C
	VoiceDeploy = ReadSoundIndex(ini, section, "VoiceDeploy", VoiceDeploy); // +0x590
	VoiceUndeploy = ReadSoundIndex(ini, section, "VoiceUndeploy", VoiceUndeploy); // +0x594
	EnterGrinderSound = ReadSoundIndex(ini, section, "EnterGrinderSound", EnterGrinderSound); // +0x598
	LeaveGrinderSound = ReadSoundIndex(ini, section, "LeaveGrinderSound", LeaveGrinderSound); // +0x59C
	if (!(Library::Points && Library::Beta4::Withdrawn())) { // LIBRARY Beta4: no longer read
		EnterBioReactorSound = ReadSoundIndex(ini, section, "EnterBioReactorSound", EnterBioReactorSound); // +0x5A0
		LeaveBioReactorSound = ReadSoundIndex(ini, section, "LeaveBioReactorSound", LeaveBioReactorSound); // +0x5A4
	}
	ActivateSound = ReadSoundIndex(ini, section, "ActivateSound", ActivateSound); // +0x5A8
	DeactivateSound = ReadSoundIndex(ini, section, "DeactivateSound", DeactivateSound); // +0x5AC
	MindClearedSound = ReadSoundIndex(ini, section, "MindClearedSound", MindClearedSound); // +0x5B0
	// AnimTypeClass lists (0x428B80; 0x525250, 0x5253B0, 0x5255F0, 0x525060).
	ReadTypeList(ini, section, "Explosion", Explosion); // +0x72C
	ReadTypeList(ini, section, "DestroyAnim", DestroyAnim); // +0x748
	NaturalParticleSystem = ReadTypeName<ParticleSystemTypeClass>(ini, section, "NaturalParticleSystem",
		NaturalParticleSystem); // +0x764; 0x644890
	RefinerySmokeParticleSystem = ReadTypeName<ParticleSystemTypeClass>(ini, section, "RefinerySmokeParticleSystem",
		RefinerySmokeParticleSystem); // +0x774
	// Coordinates (INIClass::ReadCoordinates 0x476420) through a temporary,
	// copied over the field.
	auto const readCoords = [&](char const * key, CoordStruct & field) {
		CoordStruct value;
		field = *ini->ReadCoordinates(&value, section, key, &field);
	};
	readCoords("NaturalParticleLocation", NaturalParticleSystemLocation); // +0x768
	// ParticleSystemTypeClass lists (0x717C70, 0x717CD0, 0x717D20, 0x717C00).
	ReadTypeList(ini, section, "DamageParticleSystems", DamageParticleSystems); // +0x778
	ReadTypeList(ini, section, "DestroyParticleSystems", DestroyParticleSystems); // +0x794
	readCoords("DamageSmokeOffset", DamageSmokeOffset); // +0x7B0
	DamSmkOffScrnRel = ini->ReadBool(section, "DamSmkOffScrnRel", DamSmkOffScrnRel); // +0x7BC
	readCoords("DestroySmokeOffset", DestroySmokeOffset); // +0x7C0
	readCoords("RefinerySmokeOffsetOne", RefinerySmokeOffsetOne); // +0x7CC
	readCoords("RefinerySmokeOffsetTwo", RefinerySmokeOffsetTwo); // +0x7D8
	readCoords("RefinerySmokeOffsetThree", RefinerySmokeOffsetThree); // +0x7E4
	readCoords("RefinerySmokeOffsetFour", RefinerySmokeOffsetFour); // +0x7F0
	Nominal = ini->ReadBool(section, "Nominal", Nominal); // +0xC9E
	DontScore = ini->ReadBool(section, "DontScore", DontScore); // +0xC9F
	DamageSelf = ini->ReadBool(section, "DamageSelf", DamageSelf); // +0xCA0
	Cloakable = ini->ReadBool(section, "Cloakable", Cloakable); // +0xCD0
	GapGenerator = ini->ReadBool(section, "GapGenerator", GapGenerator); // +0xCD1
	// Bytes: the default sign-extended, the low byte kept.
	GapRadiusInCells = static_cast<char>(ini->ReadInteger(section, "GapRadiusInCells", GapRadiusInCells)); // +0xCD2
	SuperGapRadiusInCells
		= static_cast<char>(ini->ReadInteger(section, "SuperGapRadiusInCells", SuperGapRadiusInCells)); // +0xCD3
	Teleporter = ini->ReadBool(section, "Teleporter", Teleporter); // +0xCD4
	Sensors = ini->ReadBool(section, "Sensors", Sensors); // +0xC9D
	IsGattling = ini->ReadBool(section, "IsGattling", IsGattling); // +0xCD5
	WeaponStages = ini->ReadInteger(section, "WeaponStages", WeaponStages); // +0xCD8
	RateUp = ini->ReadInteger(section, "RateUp", RateUp); // +0xD0C
	RateDown = ini->ReadInteger(section, "RateDown", RateDown); // +0xD10
	// A gattling with more than one stage: Stage1.. and EliteStage1.., each
	// with its value as the default.
	if (IsGattling && WeaponStages > 1) {
		// Read up to WeaponStages, unchecked: above 6 the Stage%d values
		// land on EliteStage, the EliteStage%d ones on RateUp, RateDown and
		// the fields behind.
		int stages = WeaponStages;
		if constexpr (Fixes::Enabled) {
			// FIX GattlingStagesBound: the executable reads the stages up
			// to WeaponStages, past the six into the fields behind; this
			// reads only six.
			stages = WeaponStages < 6 ? WeaponStages : 6;
		}
		int * const stage = &WeaponStage[0];
		int * const eliteStage = &EliteStage[0];
		for (int i = 1; i <= stages; ++i) {
			char key[NameSize];
			char eliteKey[NameSize];
			std::snprintf(key, sizeof key, "Stage%d", i); // 0x843E20
			std::snprintf(eliteKey, sizeof eliteKey, "EliteStage%d", i); // 0x843E10
			stage[i - 1] = ini->ReadInteger(section, key, stage[i - 1]); // +0xCDC
			eliteStage[i - 1] = ini->ReadInteger(section, eliteKey, eliteStage[i - 1]); // +0xCF4
		}
	}
	PipScale = cc->ReadPipScale(section, "PipScale", PipScale); // +0x3D4
	PipsDrawForAll = ini->ReadBool(section, "PipsDrawForAll", PipsDrawForAll); // +0x3D8
	LeptonMindControlOffset = ini->ReadInteger(section, "LeptonMindControlOffset", LeptonMindControlOffset); // +0x3DC
	PixelSelectionBracketDelta
		= ini->ReadInteger(section, "PixelSelectionBracketDelta", PixelSelectionBracketDelta); // +0x3E0
	PipWrap = ini->ReadInteger(section, "PipWrap", PipWrap); // +0x3E4
	ReadPrerequisites(ini, section, "Prerequisite", Prerequisite); // +0x638
	ReadPrerequisites(ini, section, "PrerequisiteOverride", PrerequisiteOverride); // +0x654
	Sight = ini->ReadInteger(section, "Sight", Sight); // +0x5E8
	ReselectIfLimboed = ini->ReadBool(section, "ReselectIfLimboed", ReselectIfLimboed); // +0xD3C
	RejoinTeamIfLimboed = ini->ReadBool(section, "RejoinTeamIfLimboed", RejoinTeamIfLimboed); // +0xD3D
	SensorsSight = ini->ReadInteger(section, "SensorsSight", SensorsSight); // +0x5F0
	DetectDisguiseRange = ini->ReadInteger(section, "DetectDisguiseRange", DetectDisguiseRange); // +0x5F4
	BombSight = ini->ReadInteger(section, "BombSight", BombSight); // +0x5F8
	LeadershipRating = ini->ReadInteger(section, "LeadershipRating", LeadershipRating); // +0x5FC
	MindControlRingOffset = ini->ReadInteger(section, "MindControlRingOffset", MindControlRingOffset); // +0x60C
	BuildTimeMultiplier = ReadFloat(ini, section, "BuildTimeMultiplier", BuildTimeMultiplier); // +0x608
	RevealToAll = ini->ReadBool(section, "RevealToAll", RevealToAll); // +0x5EE
	Drainable = ini->ReadBool(section, "Drainable", Drainable); // +0x5EF
	OpenTopped = ini->ReadBool(section, "OpenTopped", OpenTopped); // +0x5E4
	ResourceGatherer = ini->ReadBool(section, "ResourceGatherer", ResourceGatherer); // +0x5EC
	ResourceDestination = ini->ReadBool(section, "ResourceDestination", ResourceDestination); // +0x5ED
	CanDisguise = ini->ReadBool(section, "CanDisguise", CanDisguise); // +0xD2F
	PermaDisguise = ini->ReadBool(section, "PermaDisguise", PermaDisguise); // +0xD30
	DetectDisguise = ini->ReadBool(section, "DetectDisguise", DetectDisguise); // +0xD31
	DisguiseWhenStill = ini->ReadBool(section, "DisguiseWhenStill", DisguiseWhenStill); // +0xD32
	CanPassiveAquire = ini->ReadBool(section, "CanPassiveAquire", CanPassiveAquire); // +0xD99 (the key's spelling)
	CanRetaliate = ini->ReadBool(section, "CanRetaliate", CanRetaliate); // +0xD9A
	CanApproachTarget = ini->ReadBool(section, "CanApproachTarget", CanApproachTarget); // +0xD33
	CanRecalcApproachTarget = ini->ReadBool(section, "CanRecalcApproachTarget", CanRecalcApproachTarget); // +0xD34
	RequiresStolenThirdTech = ini->ReadBool(section, "RequiresStolenThirdTech", RequiresStolenThirdTech); // +0xD9B
	RequiresStolenSovietTech = ini->ReadBool(section, "RequiresStolenSovietTech", RequiresStolenSovietTech); // +0xD9C
	RequiresStolenAlliedTech = ini->ReadBool(section, "RequiresStolenAlliedTech", RequiresStolenAlliedTech); // +0xD9D
	RequiredHouses = ini->ReadHouseTypesList(section, "RequiredHouses", RequiredHouses); // +0xDA0; 0x4750D0
	SecretHouses = ini->ReadHouseTypesList(section, "SecretHouses", SecretHouses); // +0xDA8
	ForbiddenHouses = ini->ReadHouseTypesList(section, "ForbiddenHouses", ForbiddenHouses); // +0xDA4
	TechLevel = ini->ReadInteger(section, "TechLevel", TechLevel); // +0x634
	// Each elite key defaults to the value just read for its plain twin.
	AirstrikeTeam = ini->ReadInteger(section, "AirstrikeTeam", AirstrikeTeam); // +0x61C
	EliteAirstrikeTeam = ini->ReadInteger(section, "EliteAirstrikeTeam", AirstrikeTeam); // +0x620
	AirstrikeTeamType = ReadTypeName<AircraftTypeClass>(ini, section, "AirstrikeTeamType", AirstrikeTeamType); // +0x624; 0x41CEF0
	EliteAirstrikeTeamType = ReadTypeName<AircraftTypeClass>(ini, section, "EliteAirstrikeTeamType",
		AirstrikeTeamType); // +0x628
	AirstrikeRechargeTime = ini->ReadInteger(section, "AirstrikeRechargeTime", AirstrikeRechargeTime); // +0x62C
	EliteAirstrikeRechargeTime = ini->ReadInteger(section, "EliteAirstrikeRechargeTime", AirstrikeRechargeTime); // +0x630
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): Speed= with decimals.
		Speed = Library::Delta4::Speed_Read(ini, section, Speed); // +0x678
	} else {
		// Speed as a percentage (-1 when the key is missing keeps the
		// field): at most 100, negatives 0, times 256 / 100 (a signed
		// division), at most 255.
		int percent = ini->ReadInteger(section, "Speed", -1);
		if (percent != -1) {
			if (percent >= 100) {
				percent = 100;
			}
			if (percent <= 0) {
				percent = 0;
			}
			int const speed = percent * 256 / 100;
			Speed = speed < 0xFF ? speed : 0xFF; // +0x678
		}
	}
	Cost = ini->ReadInteger(section, "Cost", Cost); // +0x610
	Soylent = ini->ReadInteger(section, "Soylent", Soylent); // +0x614
	UnloadingClass = ReadTypeName<UnitTypeClass>(ini, section, "UnloadingClass", UnloadingClass); // +0x6B8
	DeployingAnim = ReadTypeName<AnimTypeClass>(ini, section, "DeployingAnim", DeployingAnim); // +0x6BC
	InitialAmmo = ini->ReadInteger(section, "InitialAmmo", InitialAmmo); // +0x680
	Ammo = ini->ReadInteger(section, "Ammo", Ammo); // +0x684
	IFVMode = ini->ReadInteger(section, "IFVMode", IFVMode); // +0x688
	AirRangeBonus = ini->ReadLeptons(section, "AirRangeBonus", AirRangeBonus); // +0x68C
	RadialFireSegments = ini->ReadInteger(section, "RadialFireSegments", RadialFireSegments); // +0x6A4
	DeployFireWeapon = ini->ReadInteger(section, "DeployFireWeapon", DeployFireWeapon); // +0x6A8
	DeployFire = ini->ReadBool(section, "DeployFire", DeployFire); // +0x6AC
	DeployToLand = ini->ReadBool(section, "DeployToLand", DeployToLand); // +0x6AD
	MobileFire = ini->ReadBool(section, "MobileFire", MobileFire); // +0x6AE
	OpportunityFire = ini->ReadBool(section, "OpportunityFire", OpportunityFire); // +0x6AF
	DistributedFire = ini->ReadBool(section, "DistributedFire", DistributedFire); // +0x6B0
	Reload = ini->ReadInteger(section, "Reload", Reload); // +0x698
	EmptyReload = ini->ReadInteger(section, "EmptyReload", EmptyReload); // +0x69C
	ReloadIncrement = ini->ReadInteger(section, "ReloadIncrement", ReloadIncrement); // +0x6A0
	DamageReducesReadiness = ini->ReadBool(section, "DamageReducesReadiness", DamageReducesReadiness); // +0x6B1
	ReadinessReductionMultiplier
		= ReadFloat(ini, section, "ReadinessReductionMultiplier", ReadinessReductionMultiplier); // +0x6B4
	BerserkFriendly = ini->ReadBool(section, "BerserkFriendly", BerserkFriendly); // +0x690
	SprayAttack = ini->ReadBool(section, "SprayAttack", SprayAttack); // +0x691
	Pushy = ini->ReadBool(section, "Pushy", Pushy); // +0x692
	Natural = ini->ReadBool(section, "Natural", Natural); // +0x693
	Unnatural = ini->ReadBool(section, "Unnatural", Unnatural); // +0x694
	CloseRange = ini->ReadBool(section, "CloseRange", CloseRange); // +0x695
	PreventAttackMove = ini->ReadBool(section, "PreventAttackMove", PreventAttackMove); // +0x6C8
	// Points is kept twice.
	Points2 = ini->ReadInteger(section, "Points", Points2); // +0x728
	Points = Points2; // +0x674
	ThreatPosed = ini->ReadInteger(section, "ThreatPosed", ThreatPosed); // +0x670
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 Owner (1.07): room for about 50 owners.
		if (!Library::Alpha4::Read_Owners(ini, section, &OwnerFlags)) {
			OwnerFlags = ini->ReadHouseTypesList(section, "Owner", OwnerFlags);
		}
	} else {
		OwnerFlags = ini->ReadHouseTypesList(section, "Owner", OwnerFlags); // +0x6CC
	}
	AIBasePlanningSide = ini->ReadInteger(section, "AIBasePlanningSide", AIBasePlanningSide); // +0x6D0
	Trainable = ini->ReadBool(section, "Trainable", Trainable); // +0xC8E
	Crewed = ini->ReadBool(section, "Crewed", Crewed); // +0xCCD
	Gunner = ini->ReadBool(section, "Gunner", Gunner); // +0x805
	Naval = ini->ReadBool(section, "Naval", Naval); // +0xCCE
	Repairable = ini->ReadBool(section, "Repairable", Repairable); // +0xCCC
	Invisible = ini->ReadBool(section, "Invisible", Invisible); // +0xC9A
	RadarVisible = ini->ReadBool(section, "RadarVisible", RadarVisible); // +0xC9B
	SelfHealing = ini->ReadBool(section, "SelfHealing", SelfHealing); // +0xD14
	if (!(Library::Points && Library::Beta4::Withdrawn())) { // LIBRARY Beta4: no longer read
		NoAutoFire = ini->ReadBool(section, "NoAutoFire", NoAutoFire); // +0xD20
	}
	ROT = ini->ReadInteger(section, "ROT", ROT); // +0x71C
	Passengers = ini->ReadInteger(section, "Passengers", Passengers); // +0x5E0
	FireAngle = ini->ReadInteger(section, "FireAngle", FireAngle); // +0x3D0
	DeployTime = ini->ReadDouble(section, "DeployTime", DeployTime); // +0x3C8
	UndeployDelay = ini->ReadInteger(section, "UndeployDelay", UndeployDelay); // +0x6C4
	Disableable = ini->ReadBool(section, "Disableable", Disableable); // +0xC97
	ToProtect = ini->ReadBool(section, "ToProtect", ToProtect); // +0xC96
	if (!(Library::Points && Library::Beta4::Withdrawn())) { // LIBRARY Beta4: no longer read
		TiberiumHeal = ini->ReadBool(section, "TiberiumHeal", TiberiumHeal); // +0xC92
		ImmuneToVeins = ini->ReadBool(section, "ImmuneToVeins", ImmuneToVeins); // +0xC91
	}
	AllowedToStartInMultiplayer
		= ini->ReadBool(section, "AllowedToStartInMultiplayer", AllowedToStartInMultiplayer); // +0x6D5
	StupidHunt = ini->ReadBool(section, "StupidHunt", StupidHunt); // +0x6D4
	TargetLaser = ini->ReadBool(section, "TargetLaser", TargetLaser); // +0xC90
	HunterSeeker = ini->ReadBool(section, "HunterSeeker", HunterSeeker); // +0xD27
	Crusher = ini->ReadBool(section, "Crusher", Crusher); // +0xD28
	OmniCrusher = ini->ReadBool(section, "OmniCrusher", OmniCrusher); // +0xD29
	OmniCrushResistant = ini->ReadBool(section, "OmniCrushResistant", OmniCrushResistant); // +0xD2A
	AutoCrush = ini->ReadBool(section, "AutoCrush", AutoCrush); // +0xD2D
	ImmuneToRadiation = ini->ReadBool(section, "ImmuneToRadiation", ImmuneToRadiation); // +0xD37
	Underwater = ini->ReadBool(section, "Underwater", Underwater); // +0xD69
	BalloonHover = ini->ReadBool(section, "BalloonHover", BalloonHover); // +0xD6A
	Slaved = ini->ReadBool(section, "Slaved", Slaved); // +0xD3E
	Enslaves = ReadTypeName<InfantryTypeClass>(ini, section, "Enslaves", Enslaves); // +0xD40; 0x67BAC0
	SlaveRegenRate = ini->ReadInteger(section, "SlaveRegenRate", SlaveRegenRate); // +0xD48
	SlavesNumber = ini->ReadInteger(section, "SlavesNumber", SlavesNumber); // +0xD44
	SlaveReloadRate = ini->ReadInteger(section, "SlaveReloadRate", SlaveReloadRate); // +0xD4C
	OpenTransportWeapon = ini->ReadInteger(section, "OpenTransportWeapon", OpenTransportWeapon); // +0xD50
	Spawned = ini->ReadBool(section, "Spawned", Spawned); // +0xD54
	Spawns = ReadTypeName<AircraftTypeClass>(ini, section, "Spawns", Spawns); // +0xD58; 0x67BD30
	SpawnRegenRate = ini->ReadInteger(section, "SpawnRegenRate", SpawnRegenRate); // +0xD60
	SpawnsNumber = ini->ReadInteger(section, "SpawnsNumber", SpawnsNumber); // +0xD5C
	SpawnReloadRate = ini->ReadInteger(section, "SpawnReloadRate", SpawnReloadRate); // +0xD64
	MissileSpawn = ini->ReadBool(section, "MissileSpawn", MissileSpawn); // +0xD68
	DefaultToGuardArea = ini->ReadBool(section, "DefaultToGuardArea", DefaultToGuardArea); // +0xD39
	Warpable = ini->ReadBool(section, "Warpable", Warpable); // +0xD3A
	Parasiteable = ini->ReadBool(section, "Parasiteable", Parasiteable); // +0xD38
	ImmuneToPsionics = ini->ReadBool(section, "ImmuneToPsionics", ImmuneToPsionics); // +0xD35
	ImmuneToPsionicWeapons = ini->ReadBool(section, "ImmuneToPsionicWeapons", ImmuneToPsionicWeapons); // +0xD36
	ConsideredAircraft = ini->ReadBool(section, "ConsideredAircraft", ConsideredAircraft); // +0xD96
	Bunkerable = ini->ReadBool(section, "Bunkerable", Bunkerable); // +0xD2E
	Organic = ini->ReadBool(section, "Organic", Organic); // +0xD97
	ImmuneToPoison = ini->ReadBool(section, "ImmuneToPoison", ImmuneToPoison); // +0xD3B
	SuppressionThreshold = ini->ReadInteger(section, "SuppressionThreshold", SuppressionThreshold); // +0xD6C
	NoShadow = ini->ReadBool(section, "NoShadow", NoShadow); // +0xD98
	JumpjetTurnRate = ini->ReadInteger(section, "JumpjetTurnRate", JumpjetTurnRate); // +0xD70
	JumpjetSpeed = ini->ReadInteger(section, "JumpjetSpeed", JumpjetSpeed); // +0xD74
	JumpjetClimb = ReadFloat(ini, section, "JumpjetClimb", JumpjetClimb); // +0xD78
	JumpjetCrash = ReadFloat(ini, section, "JumpjetCrash", JumpjetCrash); // +0xD7C
	JumpjetHeight = ini->ReadInteger(section, "JumpjetHeight", JumpjetHeight); // +0xD80
	JumpjetAccel = ReadFloat(ini, section, "JumpjetAccel", JumpjetAccel); // +0xD84
	JumpjetWobbles = ReadFloat(ini, section, "JumpjetWobbles", JumpjetWobbles); // +0xD88
	JumpjetNoWobbles = ini->ReadBool(section, "JumpjetNoWobbles", JumpjetNoWobbles); // +0xD8C
	JumpjetDeviation = ini->ReadInteger(section, "JumpjetDeviation", JumpjetDeviation); // +0xD90
	JumpJet = ini->ReadBool(section, "JumpJet", JumpJet); // +0xD94
	Crashable = ini->ReadBool(section, "Crashable", Crashable); // +0xD95
	AttackFriendlies = ini->ReadBool(section, "AttackFriendlies", AttackFriendlies); // +0x6C0
	AttackCursorOnFriendlies = ini->ReadBool(section, "AttackCursorOnFriendlies", AttackCursorOnFriendlies); // +0x6C1
	TurretRecoil = ini->ReadBool(section, "TurretRecoil", TurretRecoil); // +0xCA2

	// The recoil of the turret (through its accessors; the three frame
	// counts at least 1), then the barrel's: a copy of the turret's 0x14
	// bytes (the flag behind included), its keys read with the turret's
	// values as the defaults.
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): the barrel values that do not
		// follow the turret's before this read (an earlier read's Barrel
		// keys set them) are noted, and kept below where this section has
		// no key for them; gamemd's later read of the type (the map's
		// section) puts the turret's values back over them.
		Library::Delta6::Barrel_Note(this);
	}
	TurretAnimData.SetTravel(ini->ReadInteger(section, "TurretTravel", TurretAnimData.GetTravel())); // +0xCA4
	TurretAnimData.SetCompressFrames(ini->ReadInteger(section, "TurretCompressFrames", TurretAnimData.GetCompressFrames()));
	TurretAnimData.SetHoldFrames(ini->ReadInteger(section, "TurretHoldFrames", TurretAnimData.GetHoldFrames()));
	TurretAnimData.SetRecoverFrames(ini->ReadInteger(section, "TurretRecoverFrames", TurretAnimData.GetRecoverFrames()));
	BarrelAnimData = TurretAnimData; // +0xCB8
	BarrelAnimData.SetTravel(ini->ReadInteger(section, "BarrelTravel", TurretAnimData.GetTravel()));
	BarrelAnimData.SetCompressFrames(ini->ReadInteger(section, "BarrelCompressFrames", TurretAnimData.GetCompressFrames()));
	BarrelAnimData.SetHoldFrames(ini->ReadInteger(section, "BarrelHoldFrames", TurretAnimData.GetHoldFrames()));
	BarrelAnimData.SetRecoverFrames(ini->ReadInteger(section, "BarrelRecoverFrames", TurretAnimData.GetRecoverFrames()));
	if constexpr (Library::Points) {
		Library::Delta6::Barrel_Keep(this, ini, section);
	}

	TiltsWhenCrushes = ini->ReadBool(section, "TiltsWhenCrushes", TiltsWhenCrushes); // +0xD2B
	Accelerates = ini->ReadBool(section, "Accelerates", Accelerates); // +0xDBD
	ZFudgeCliff = ini->ReadInteger(section, "ZFudgeCliff", ZFudgeCliff); // +0xDC0
	ZFudgeColumn = ini->ReadInteger(section, "ZFudgeColumn", ZFudgeColumn); // +0xDC4
	ZFudgeTunnel = ini->ReadInteger(section, "ZFudgeTunnel", ZFudgeTunnel); // +0xDC8
	ZFudgeBridge = ini->ReadInteger(section, "ZFudgeBridge", ZFudgeBridge); // +0xDCC
	{
		AbilitiesStruct read;
		AssignAbilities(VeteranAbilities, *ini->ReadAbilities(&read, section, "VeteranAbilities", &VeteranAbilities)); // +0x29C; 0x477640
		AssignAbilities(EliteAbilities, *ini->ReadAbilities(&read, section, "EliteAbilities", &EliteAbilities)); // +0x2AE
	}
	// The AI's coefficients default to [General]'s while the field is 0.
	RulesClass const & rules = *RulesClass::Instance; // 0x8871E0
	MyEffectivenessCoefficient = ReadCoefficient(ini, section, "MyEffectivenessCoefficient", MyEffectivenessCoefficient,
		rules.MyEffectivenessCoefficientDefault); // +0x2C8; +0x1040
	TargetEffectivenessCoefficient = ReadCoefficient(ini, section, "TargetEffectivenessCoefficient",
		TargetEffectivenessCoefficient, rules.TargetEffectivenessCoefficientDefault); // +0x2D0; +0x1048
	TargetSpecialThreatCoefficient = ReadCoefficient(ini, section, "TargetSpecialThreatCoefficient",
		TargetSpecialThreatCoefficient, rules.TargetSpecialThreatCoefficientDefault); // +0x2D8; +0x1050
	TargetStrengthCoefficient = ReadCoefficient(ini, section, "TargetStrengthCoefficient", TargetStrengthCoefficient,
		rules.TargetStrengthCoefficientDefault); // +0x2E0; +0x1058
	TargetDistanceCoefficient = ReadCoefficient(ini, section, "TargetDistanceCoefficient", TargetDistanceCoefficient,
		rules.TargetDistanceCoefficientDefault); // +0x2E8; +0x1060
	SpecialThreatValue = ini->ReadDouble(section, "SpecialThreatValue", SpecialThreatValue); // +0x2C0
	IsSelectableCombatant = ini->ReadBool(section, "IsSelectableCombatant", IsSelectableCombatant); // +0xDBC
	// The art INI, in the type's own section.
	UseBuffer = art.ReadBool(section, "UseBuffer", UseBuffer); // +0xDAC

	// A primary weapon that does damage.
	HasPrimary = false; // +0xC9C
	if (Weapon[0].WeaponType != nullptr && Weapon[0].WeaponType->Damage > 0) { // +0xA4
		HasPrimary = true;
	}

	// The shape: an image of the type's own is freed, then (not for a
	// building type) "<ImageFile>.SHP" fetched.
	char shape[0x104];
	ShapeName(shape, sizeof shape, ImageFile); // +0x1F8
	if (ImageAllocated && Image != nullptr) { // +0xA8; +0xA4
		::operator delete(Image); // 0x7C8B3D
		Image = nullptr;
		ImageAllocated = false;
	}
	if (WhatAmI() != AbstractType::BuildingType) { // slot 11
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(shape, false)); // 0x5B40B0
	}

	// The rest of the art INI is read in the section ImageFile names.
	char const * const image = ImageFile;
	art.ReadString(image, "Palette", "", PaletteFile, sizeof PaletteFile); // +0xDD0
	LoadPalette(); // 0x717820
	bool tooMany = ColorScheme::CountPaletteSchemes() > 1; // 0x626DA0
	if constexpr (Library::Points) {
		// LIBRARY Alpha1 extra palettes (1.03): "Have infinite extra
		// palettes for buildings, infantry and animations".
		tooMany = tooMany && !Library::Alpha1::Unlimited_Palettes();
		// LIBRARY Gamma1 (Ares 0.1): no limit on custom palettes.
		tooMany = tooMany && !Library::Gamma1::Unlimited_Palettes();
	}
	if (tooMany) {
		// The debug print of 0x4068E0 (a no-op) says why: "You have
		// violated the limit of having only one extra building palette."
		Game::Exit(-1); // 0x6BEC50
	}
	TurretOffset = art.ReadInteger(image, "TurretOffset", TurretOffset); // +0x720
	RotCount = art.ReadInteger(image, "RotCount", RotCount); // +0x718
	Remapable = art.ReadBool(image, "Remapable", Remapable); // +0xCCF
	Normalized = art.ReadBool(image, "Normalized", Normalized); // +0xD23
	VisibleLoad = art.ReadBool(image, "VisibleLoad", VisibleLoad); // +0xD25
	ShadowIndex = art.ReadInteger(image, "ShadowIndex", ShadowIndex); // +0x7FC
	DisableVoxelCache = art.ReadBool(image, "DisableVoxelCache", DisableVoxelCache); // +0xDBE
	DisableShadowCache = art.ReadBool(image, "DisableShadowCache", DisableShadowCache); // +0xDBF

	// The cameo: a name read (24 characters at most) becomes CameoFile, and
	// its shape is fetched when the type has no cameo yet; a type still
	// without one takes XXICON.SHP (0x8204FC).
	char cameo[0x19];
	art.ReadString(image, "Cameo", "", cameo, sizeof cameo);
	if (cameo[0] != '\0') {
		std::strcpy(CameoFile, cameo); // +0x6D6
		ShapeName(shape, sizeof shape, CameoFile);
		if (Cameo == nullptr) { // +0x6F0
			Cameo = static_cast<SHPStruct *>(MixFileClass::Retrieve(shape, false));
		}
	}
	if (Cameo == nullptr) {
		Cameo = static_cast<SHPStruct *>(MixFileClass::Retrieve("XXICON.SHP", false));
	}
	art.ReadString(image, "AltCameo", "", cameo, sizeof cameo);
	if (cameo[0] != '\0') {
		std::strcpy(AltCameoFile, cameo); // +0x6F5
		ShapeName(shape, sizeof shape, AltCameoFile);
		if (AltCameo == nullptr) { // +0x710
			AltCameo = static_cast<SHPStruct *>(MixFileClass::Retrieve(shape, false));
		}
	}

	// Where the weapons fire from (INIClass::ReadPoint3D 0x529CA0): a type
	// with several turrets per numbered weapon up to WeaponCount (the
	// elite keys default to the plain weapon's values), any other the
	// primary and secondary keys (the elite ones likewise).
	if (HasMultipleTurrets()) { // 0x717880
		// Up to WeaponCount, unchecked, as for the weapons above (FIX
		// WeaponCountBound, as above, reads only the 18 slots).
		int count = WeaponCount;
		if constexpr (Fixes::Enabled) {
			count = WeaponCount < MaxWeapons ? WeaponCount : MaxWeapons; // FIX WeaponCountBound
		}
		if constexpr (Library::Points) {
			count = Library::Gamma10::Weapon_Cap(count); // LIBRARY Gamma10, as above
		}
		for (int i = 1; i <= count; ++i) {
			WeaponStruct & weapon = (&Weapon[0])[i - 1];
			WeaponStruct & elite = (&EliteWeapon[0])[i - 1];
			char name[0x20];
			char key[NameSize];
			CoordStruct read;
			std::snprintf(name, sizeof name, "Weapon%d", i); // 0x844310
			std::snprintf(key, sizeof key, "%sFLH", name); // 0x84333C
			weapon.FLH = art.ReadPoint3D(read, image, key, weapon.FLH);
			std::snprintf(key, sizeof key, "%sBarrelLength", name); // 0x84332C
			weapon.BarrelLength = art.ReadInteger(image, key, weapon.BarrelLength);
			std::snprintf(key, sizeof key, "%sBarrelThickness", name); // 0x843318
			weapon.BarrelThickness = art.ReadInteger(image, key, weapon.BarrelThickness);
			std::snprintf(key, sizeof key, "%sTurretLocked", name); // 0x843308
			weapon.TurretLocked = art.ReadBool(image, key, weapon.TurretLocked);
			std::snprintf(name, sizeof name, "EliteWeapon%d", i); // 0x844300
			std::snprintf(key, sizeof key, "%sFLH", name);
			elite.FLH = art.ReadPoint3D(read, image, key, weapon.FLH);
			std::snprintf(key, sizeof key, "%sBarrelLength", name);
			elite.BarrelLength = art.ReadInteger(image, key, weapon.BarrelLength);
			std::snprintf(key, sizeof key, "%sBarrelThickness", name);
			elite.BarrelThickness = art.ReadInteger(image, key, weapon.BarrelThickness);
			std::snprintf(key, sizeof key, "%sTurretLocked", name);
			elite.TurretLocked = art.ReadBool(image, key, weapon.TurretLocked);
		}
	} else {
		CoordStruct read;
		Weapon[0].FLH = art.ReadPoint3D(read, image, "PrimaryFireFLH", Weapon[0].FLH); // +0x89C
		Weapon[0].BarrelLength = art.ReadInteger(image, "PBarrelLength", Weapon[0].BarrelLength); // +0x8A8
		Weapon[0].BarrelThickness = art.ReadInteger(image, "PBarrelThickness", Weapon[0].BarrelThickness); // +0x8AC
		Weapon[1].FLH = art.ReadPoint3D(read, image, "SecondaryFireFLH", Weapon[1].FLH); // +0x8B8
		Weapon[1].BarrelLength = art.ReadInteger(image, "SBarrelLength", Weapon[1].BarrelLength); // +0x8C4
		Weapon[1].BarrelThickness = art.ReadInteger(image, "SBarrelThickness", Weapon[1].BarrelThickness); // +0x8C8
		EliteWeapon[0].FLH = art.ReadPoint3D(read, image, "ElitePrimaryFireFLH", Weapon[0].FLH); // +0xA98
		EliteWeapon[0].BarrelLength = art.ReadInteger(image, "ElitePBarrelLength", Weapon[0].BarrelLength); // +0xAA4
		EliteWeapon[0].BarrelThickness
			= art.ReadInteger(image, "ElitePBarrelThickness", Weapon[0].BarrelThickness); // +0xAA8
		EliteWeapon[1].FLH = art.ReadPoint3D(read, image, "EliteSecondaryFireFLH", Weapon[1].FLH); // +0xAB4
		EliteWeapon[1].BarrelLength = art.ReadInteger(image, "EliteSBarrelLength", Weapon[1].BarrelLength); // +0xAC0
		EliteWeapon[1].BarrelThickness
			= art.ReadInteger(image, "EliteSBarrelThickness", Weapon[1].BarrelThickness); // +0xAC4
	}
	// AlternateFLH0..4, each with the primary FLH (not its own value) as
	// the default (kept quirk).
	for (int i = 0; i < 5; ++i) {
		char key[NameSize];
		CoordStruct read;
		std::snprintf(key, sizeof key, "AlternateFLH%d", i); // 0x843208
		AlternativeFLH[i] = art.ReadPoint3D(read, image, key, Weapon[0].FLH); // +0x85C
	}
	TurretNotExportedOnGround = art.ReadBool(image, "TurretNotExportedOnGround", TurretNotExportedOnGround); // +0x804
	{
		CoordStruct read;
		SecondSpawnOffset = art.ReadPoint3D(read, image, "SecondSpawnOffset", SecondSpawnOffset); // +0xDB0
	}

	// Back in the rules INI, in the type's own section.
	MovementZone = cc->ReadMovementZone(section, "MovementZone", MovementZone); // +0x5B4; 0x474E40
	IsSubterranean = MovementZone == 6; // +0xD2C

	// The voxels: all of a Voxel type's; for a shape type with Turret the
	// voxel turret and barrel.
	if constexpr (Library::Points) {
		// LIBRARY Delta3 ArtImageSwap= (Phobos 0.3): the art Image='s files.
		Library::Delta3::Swap_Image(this);
		if (Voxel) {
			LoadVoxel();
		} else if (Turret) {
			LoadTurretVoxels();
		}
		Library::Delta3::Restore_Image(this);
	} else {
		if (Voxel) { // +0x236
			LoadVoxel(); // 0x5F8110
		} else if (Turret) {
			LoadTurretVoxels(); // 0x5F8CE0
		}
	}
	// The scales from the main body's first section: X from its Y size
	// (an unsigned byte) times 0.5 (the float at 0x7E5168) plus 0.5 (the
	// double at 0x7E1738), Y from its X size times 0.5 (kept as in the
	// original).
	VoxLib const * const body = MainVoxel.VXL; // +0xB0
	if (body != nullptr && body->IsLoaded()) { // 0x717AE0
		VoxelSectionTailer const * const tailer = body->leaSectionTailer(0, 0); // 0x7564B0
		VoxelScaleX = static_cast<unsigned char>(tailer->size_Y) * 0.5 + 0.5; // +0x360; +0xA1
		VoxelScaleY = static_cast<unsigned char>(tailer->size_X) * 0.5; // +0x368; +0xA0
	}
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this type.
		Library::Read_Techno_Type(this, ini);
	}
	return true;
}

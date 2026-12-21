// BuildingTypeClass: the INI reader (wave 19b, lower range), converted from
// the pseudocode with the disassembly for the INI each read goes to (the
// pseudocode hides ECX: the rules INI the caller passes, or the art INI
// 0x887180) and for the arithmetic the pseudocode loses (the light's
// scaling).
#include "buildingtype/buildingtypeclass.h"

#include "audio/vocclass.h"
#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "ini/cciniclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

// The size of the reader's name buffer (0x80 bytes on its stack).
constexpr std::size_t NameSize = 0x80;

// A type by name: with a value, `find`'s answer (FindOrAllocate); without
// one, `current`.
template<class Type>
Type * ReadType(INIClass * ini, char const * section, char const * key, Type * current, Type * (*find)(char const *))
{
	char name[NameSize];
	if (ini->ReadString(section, key, "", name, sizeof name) != 0) {
		return find(name);
	}
	return current;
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

// A name read into `size` bytes (of the 0x80-byte buffer) and copied over
// `field` only when it is not empty (strlen, then strcpy in line).
void ReadName(INIClass * ini, char const * section, char const * key, char * field, std::size_t size)
{
	char name[NameSize];
	ini->ReadString(section, key, "", name, size);
	if (name[0] != '\0') {
		std::strcpy(field, name);
	}
}

// An offset numbered after its key ("<key><n>", _itoa 0x7D468C in base
// 10, then strcat), read as a point with (0xFFFF, 0xFFFF) for none.
Point2D ReadNumberedPoint(INIClass * ini, char const * section, char const * key, int number)
{
	char name[NameSize];
	std::snprintf(name, sizeof name, "%s%d", key, number);
	Point2D none{0xFFFF, 0xFFFF};
	Point2D result;
	ini->ReadPoint2D(result, section, name, none); // 0x529880
	return result;
}

// One of the 21 animations (in line for each slot): the name, its damaged
// and garrisoned names (each the name when it has none), then, when one
// of the three names is set, the place, the depth and sort adjustments
// and, with `powered`, the four power flags.
void ReadAnim(INIClass * ini, char const * section, char const * name, BuildingTypeClass::BuildingAnimData & anim,
	bool powered)
{
	char key[NameSize];
	ReadName(ini, section, name, anim.Anim, 0x10);
	std::snprintf(key, sizeof key, "%sDamaged", name);
	ReadName(ini, section, key, anim.Damaged, 0x10);
	if (anim.Damaged[0] == '\0') {
		std::strcpy(anim.Damaged, anim.Anim);
	}
	std::snprintf(key, sizeof key, "%sGarrisoned", name);
	ReadName(ini, section, key, anim.Garrisoned, 0x10);
	if (anim.Garrisoned[0] == '\0') {
		std::strcpy(anim.Garrisoned, anim.Anim);
	}
	if (anim.Anim[0] == '\0' && anim.Damaged[0] == '\0' && anim.Garrisoned[0] == '\0') {
		return;
	}
	std::snprintf(key, sizeof key, "%sX", name);
	anim.Position.X = ini->ReadInteger(section, key, anim.Position.X); // +0x30
	std::snprintf(key, sizeof key, "%sY", name);
	anim.Position.Y = ini->ReadInteger(section, key, anim.Position.Y); // +0x34
	std::snprintf(key, sizeof key, "%sZAdjust", name);
	anim.ZAdjust = ini->ReadInteger(section, key, anim.ZAdjust); // +0x38
	std::snprintf(key, sizeof key, "%sYSort", name);
	anim.YSort = ini->ReadInteger(section, key, anim.YSort); // +0x3C
	if (!powered) {
		return;
	}
	std::snprintf(key, sizeof key, "%sPowered", name);
	anim.Powered = ini->ReadBool(section, key, anim.Powered); // +0x40
	std::snprintf(key, sizeof key, "%sPoweredLight", name);
	anim.PoweredLight = ini->ReadBool(section, key, anim.PoweredLight); // +0x41
	std::snprintf(key, sizeof key, "%sPoweredEffect", name);
	anim.PoweredEffect = ini->ReadBool(section, key, anim.PoweredEffect); // +0x42
	std::snprintf(key, sizeof key, "%sPoweredSpecial", name);
	anim.PoweredSpecial = ini->ReadBool(section, key, anim.PoweredSpecial); // +0x43
}

// A state's frames: "start,count,duration", its present values the
// default (sprintf 0x7C8EF4 into 0x40 bytes); a value of any length is
// scanned back into the three (sscanf 0x7CA530; what it does not match is
// kept).
void ReadFrames(INIClass * ini, char const * section, char const * key, struct BuildingTypeClass::BuildingAnimFrame & frame)
{
	char current[0x40];
	char value[0x40];
	std::snprintf(current, sizeof current, "%d,%d,%d", frame.Start, frame.Count, frame.Duration);
	if (ini->ReadString(section, key, current, value, sizeof value) > 0) {
		std::sscanf(value, "%d,%d,%d", &frame.Start, &frame.Count, &frame.Duration);
	}
}

// The light's values are kept in thousandths and read as fractions: the
// default is the value / 1000 (an int division), the answer times 1000
// plus 0.1, truncated (fmul 0x7E4658, fadd 0x7E3860, _ftol).
int ReadThousandths(INIClass * ini, char const * section, char const * key, int current)
{
	double const read = ini->ReadDouble(section, key, static_cast<double>(current / 1000)); // 0x5283D0
	return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(read, 1000.0), 0.1));
}

// A float key: the double the INI gives, stored to the float (fstp DWORD).
float ReadFloat(INIClass * ini, char const * section, char const * key, float current)
{
	return FPU::Chop_To_Float(ini->ReadDouble(section, key, static_cast<double>(current)));
}

} // namespace

// gamemd 0x45FE50 BuildingTypeClass::LoadFromINI(CCINIClass *)
bool BuildingTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!TechnoTypeClass::LoadFromINI(ini)) { // 0x712170, called directly
		return false;
	}
	char const * const section = ID; // +0x24
	char const * const image = ImageFile; // +0x1F8
	CCINIClass * const rules = static_cast<CCINIClass *>(ini); // a CCINIClass in the executable (ReadFoundation is its)
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180
	(void)rules;

	BuildCat = ini->ReadBuildCat(section, "BuildCat", BuildCat); // +0xE08; 0x475060
	AntiInfantryValue = ini->ReadInteger(section, "AntiInfantryValue", AntiInfantryValue); // +0x152C
	AntiArmorValue = ini->ReadInteger(section, "AntiArmorValue", AntiArmorValue);          // +0x1528
	AntiAirValue = ini->ReadInteger(section, "AntiAirValue", AntiAirValue);                // +0x1524
	HasSpotlight = ini->ReadBool(section, "HasSpotlight", HasSpotlight);                   // +0x154B
	{
		CoordStruct result;
		HalfDamageSmokeLocation1 = ini->ReadPoint3D(result, section, "HalfDamageSmokeLocation1", HalfDamageSmokeLocation1); // +0xE0C; 0x529CA0
		HalfDamageSmokeLocation2 = ini->ReadPoint3D(result, section, "HalfDamageSmokeLocation2", HalfDamageSmokeLocation2); // +0xE18
	}
	Radar = ini->ReadBool(section, "Radar", Radar);    // +0x16A4
	SpySat = ini->ReadBool(section, "SpySat", SpySat); // +0x16A5
	// Quirk kept: WaterBound sets the speed type to 5 (the default is
	// whether it is 5), and anything else to -1.
	SpeedType = ini->ReadBool(section, "WaterBound", SpeedType == 5) ? 5 : -1; // +0x67C
	Adjacent = ini->ReadInteger(section, "Adjacent", Adjacent);                    // +0xEB4
	Capturable = ini->ReadBool(section, "Capturable", Capturable);                 // +0x1572
	Powered = ini->ReadBool(section, "Powered", Powered);                          // +0x1573
	PoweredSpecial = ini->ReadBool(section, "PoweredSpecial", PoweredSpecial);     // +0x1574
	Overpowerable = ini->ReadBool(section, "Overpowerable", Overpowerable);        // +0x1575
	Spyable = ini->ReadBool(section, "Spyable", Spyable);                          // +0x1576
	CanC4 = ini->ReadBool(section, "CanC4", CanC4);                                // +0x1577
	WantsExtraSpace = ini->ReadBool(section, "WantsExtraSpace", WantsExtraSpace);  // +0x1578
	Bib = ini->ReadBool(section, "Bib", Bib);                                      // +0x1570
	Unsellable = ini->ReadBool(section, "Unsellable", Unsellable);                 // +0x1579
	ClickRepairable = ini->ReadBool(section, "ClickRepairable", ClickRepairable);  // +0x157A
	CanBeOccupied = ini->ReadBool(section, "CanBeOccupied", CanBeOccupied);        // +0x157B
	CanOccupyFire = ini->ReadBool(section, "CanOccupyFire", CanOccupyFire);        // +0x157C
	ShowOccupantPips = ini->ReadBool(section, "ShowOccupantPips", ShowOccupantPips); // +0x1584
	MaxNumberOccupants = ini->ReadInteger(section, "MaxNumberOccupants", MaxNumberOccupants);       // +0x1580
	NumberImpassableRows = ini->ReadInteger(section, "NumberImpassableRows", NumberImpassableRows); // +0x1620
	ProduceCashStartup = ini->ReadInteger(section, "ProduceCashStartup", ProduceCashStartup);       // +0x1558
	ProduceCashAmount = ini->ReadInteger(section, "ProduceCashAmount", ProduceCashAmount);          // +0x155C
	ProduceCashDelay = ini->ReadInteger(section, "ProduceCashDelay", ProduceCashDelay);             // +0x1560
	InfantryGainSelfHeal = ini->ReadInteger(section, "InfantryGainSelfHeal", InfantryGainSelfHeal); // +0x1564
	UnitsGainSelfHeal = ini->ReadInteger(section, "UnitsGainSelfHeal", UnitsGainSelfHeal);          // +0x1568
	RefinerySmokeFrames = ini->ReadInteger(section, "RefinerySmokeFrames", RefinerySmokeFrames);    // +0x156C
	BaseNormal = ini->ReadBool(section, "BaseNormal", BaseNormal); // +0x154F
	EligibileForAllyBuilding = ini->ReadBool(section, "EligibileForAllyBuilding", EligibileForAllyBuilding); // +0x1550
	EligibleForDelayKill = ini->ReadBool(section, "EligibleForDelayKill", EligibleForDelayKill); // +0x1551
	NeedsEngineer = ini->ReadBool(section, "NeedsEngineer", NeedsEngineer);                      // +0x1552
	CaptureEvaEvent = ini->ReadVoxName(section, "CaptureEvaEvent", CaptureEvaEvent);             // +0x1554; 0x474FA0
	ProtectWithWall = ini->ReadBool(section, "ProtectWithWall", ProtectWithWall);                // +0x1765

	// The garrison's muzzle flashes, from the art's ImageFile section:
	// MuzzleFlash0 on, one per occupant; none read is (0, 0). Past the ten
	// the field holds the writes go on into DamageFireOffset and the fields
	// after it while MaxNumberOccupants asks for more.
	Point2D * const flashes = MuzzleFlash; // +0x1588
	for (int i = 0; i < MaxNumberOccupants; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX MuzzleFlashPastTen: the executable writes MuzzleFlash
			// entries past the ten into DamageFireOffset and the fields
			// after it (MaxNumberOccupants over 10); this reads at most
			// the ten.
			if (i >= 10) {
				break;
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): the rest read apart, below.
			if (i >= 10 && Library::Delta3::In_Series()) {
				break;
			}
		}
		Point2D flash = ReadNumberedPoint(&art, image, "MuzzleFlash", i);
		if (flash.X == 0xFFFF && flash.Y == 0xFFFF) {
			flash = Point2D{0, 0};
		}
		flashes[i] = flash;
	}
	if constexpr (Library::Points) {
		Library::Delta3::Read_Muzzle_Flashes(this, &art, image);
		// LIBRARY Delta4 ZShapePointMove.OnBuildup= (Phobos 0.4).
		Library::Delta4::Read_Building_Art(this, &art, image);
		// LIBRARY Delta6 IsAnimDelayedBurst= (Phobos 0.5).
		Library::Delta6::Read_Anims_Art(this, &art, image);
	}
	// The damage fires' offsets, DamageFireOffset0 to 7, from the art; the
	// first one not read is the zero point (0x89C8D0) and ends the list.
	for (int i = 0; i < 8; ++i) {
		Point2D const offset = ReadNumberedPoint(&art, image, "DamageFireOffset", i);
		DamageFireOffset[i] = offset; // +0x15D8
		if (offset.X == 0xFFFF && offset.Y == 0xFFFF) {
			DamageFireOffset[i] = Point2D{InitialValues::g_89c8d0, InitialValues::g_89c8d4};
			break;
		}
	}

	Wall = ini->ReadBool(section, "Wall", Wall);                         // +0x1571
	Weeder = ini->ReadBool(section, "Weeder", Weeder);                   // +0x16BC
	Helipad = ini->ReadBool(section, "Helipad", Helipad);                // +0x16CB
	OrePurifier = ini->ReadBool(section, "OrePurifier", OrePurifier);    // +0x16CC
	FactoryPlant = ini->ReadBool(section, "FactoryPlant", FactoryPlant); // +0x16CD
	Factory = ini->ReadRTTIName(section, "Factory", Factory);            // +0xEB8; 0x474FF0
	FreeUnit = ReadType(ini, section, "FreeUnit", FreeUnit, &UnitTypeClass::FindOrAllocate); // +0xEA0; 0x7480D0
	HoverPad = ini->ReadBool(section, "HoverPad", HoverPad); // +0x154E
	IsTemple = ini->ReadBool(section, "IsTemple", IsTemple); // +0x154C
	IsPlug = ini->ReadBool(section, "IsPlug", IsPlug);       // +0x154D
	SecretInfantry = ReadType(ini, section, "SecretInfantry", SecretInfantry, &InfantryTypeClass::FindOrAllocate); // +0xEA4; 0x524CB0
	SecretUnit = ReadType(ini, section, "SecretUnit", SecretUnit, &UnitTypeClass::FindOrAllocate); // +0xEA8
	{
		char name[NameSize];
		if (ini->ReadString(section, "SecretBuilding", "", name, sizeof name) != 0) {
			SecretBuilding = FindOrAllocateIn(name, Array); // +0xEAC; 0x466000 with 0xA83C68
		}
	}
	InfantryCostBonus = ReadFloat(ini, section, "InfantryCostBonus", InfantryCostBonus);    // +0x16D0
	UnitsCostBonus = ReadFloat(ini, section, "UnitsCostBonus", UnitsCostBonus);             // +0x16D4
	AircraftCostBonus = ReadFloat(ini, section, "AircraftCostBonus", AircraftCostBonus);    // +0x16D8
	BuildingsCostBonus = ReadFloat(ini, section, "BuildingsCostBonus", BuildingsCostBonus); // +0x16DC
	DefensesCostBonus = ReadFloat(ini, section, "DefensesCostBonus", DefensesCostBonus);    // +0x16E0
	TogglePower = ini->ReadBool(section, "TogglePower", TogglePower); // +0x154A
	BuildupSound = ReadSound(ini, section, "BuildupSound", BuildupSound);          // +0xE6C
	PackupSound = ReadSound(ini, section, "PackupSound", PackupSound);             // +0xE70
	CreateUnitSound = ReadSound(ini, section, "CreateUnitSound", CreateUnitSound); // +0xE74
	UnitExitSound = ReadSound(ini, section, "UnitExitSound", UnitExitSound);       // +0xE7C
	UnitEnterSound = ReadSound(ini, section, "UnitEnterSound", UnitEnterSound);    // +0xE78
	WorkingSound = ReadSound(ini, section, "WorkingSound", WorkingSound);          // +0xE80
	NotWorkingSound = ReadSound(ini, section, "NotWorkingSound", NotWorkingSound); // +0xE84
	UnitRepair = ini->ReadBool(section, "UnitRepair", UnitRepair);                   // +0x16A9
	UnitReload = ini->ReadBool(section, "UnitReload", UnitReload);                   // +0x16AA
	Bunker = ini->ReadBool(section, "Bunker", Bunker);                               // +0x16AB
	Cloning = ini->ReadBool(section, "Cloning", Cloning);                            // +0x16AC
	Grinding = ini->ReadBool(section, "Grinding", Grinding);                         // +0x16AD
	UnitAbsorb = ini->ReadBool(section, "UnitAbsorb", UnitAbsorb);                   // +0x16AE
	InfantryAbsorb = ini->ReadBool(section, "InfantryAbsorb", InfantryAbsorb);       // +0x16AF
	SecretLab = ini->ReadBool(section, "SecretLab", SecretLab);                      // +0x16B0
	DockUnload = ini->ReadBool(section, "DockUnload", DockUnload);                   // +0x16B3
	Gate = ini->ReadBool(section, "Gate", Gate);                                     // +0x16B7
	SAM = ini->ReadBool(section, "SAM", SAM);                                        // +0x16B8
	ConstructionYard = ini->ReadBool(section, "ConstructionYard", ConstructionYard); // +0x16B9
	NukeSilo = ini->ReadBool(section, "NukeSilo", NukeSilo);                         // +0x16BA
	Refinery = ini->ReadBool(section, "Refinery", Refinery);                         // +0x16BB
	WeaponsFactory = ini->ReadBool(section, "WeaponsFactory", WeaponsFactory);       // +0x16BD
	LaserFencePost = ini->ReadBool(section, "LaserFencePost", LaserFencePost);       // +0x16BE
	LaserFence = ini->ReadBool(section, "LaserFence", LaserFence);                   // +0x16BF
	FirestormWall = ini->ReadBool(section, "FirestormWall", FirestormWall);          // +0x16C0
	Hospital = ini->ReadBool(section, "Hospital", Hospital);                         // +0x16C1
	Armory = ini->ReadBool(section, "Armory", Armory);                               // +0x16C2
	GDIBarracks = ini->ReadBool(section, "GDIBarracks", GDIBarracks);                // +0x16E4
	NODBarracks = ini->ReadBool(section, "NODBarracks", NODBarracks);                // +0x16E5
	YuriBarracks = ini->ReadBool(section, "YuriBarracks", YuriBarracks);             // +0x16E6
	EMPulseCannon = ini->ReadBool(section, "EMPulseCannon", EMPulseCannon);          // +0x16C3
	TickTank = ini->ReadBool(section, "TickTank", TickTank);                         // +0x16C4
	ChargedAnimTime = ReadFloat(ini, section, "ChargedAnimTime", ChargedAnimTime);   // +0x16E8
	SuperWeapon = ini->ReadSWType(section, "SuperWeapon", SuperWeapon);              // +0x16F0; 0x474F50
	SuperWeapon2 = ini->ReadSWType(section, "SuperWeapon2", SuperWeapon2);           // +0x16F4
	CloakGenerator = ini->ReadBool(section, "CloakGenerator", CloakGenerator);       // +0x16C7
	SensorArray = ini->ReadBool(section, "SensorArray", SensorArray);                // +0x16C8
	// A byte, its default sign-extended; the answer's low byte kept.
	CloakRadiusInCells = static_cast<unsigned char>(ini->ReadInteger(section, "CloakRadiusInCells",
		static_cast<signed char>(CloakRadiusInCells))); // +0x1707
	PsychicDetectionRadius = ini->ReadInteger(section, "PsychicDetectionRadius", PsychicDetectionRadius); // +0x170C
	// Kept in 32nds: the INI's value shifted up by 5 (the default down).
	BarrelStartPitch = ini->ReadInteger(section, "BarrelStartPitch", BarrelStartPitch >> 5) << 5; // +0x1710
	DeployFacing = ini->ReadInteger(section, "DeployFacing", DeployFacing >> 5) << 5;             // +0xEDC
	LightVisibility = ini->ReadInteger(section, "LightVisibility", LightVisibility); // +0xE30
	LightIntensity = ReadThousandths(ini, section, "LightIntensity", LightIntensity); // +0xE34
	LightRedTint = ReadThousandths(ini, section, "LightRedTint", LightRedTint);       // +0xE38
	LightGreenTint = ReadThousandths(ini, section, "LightGreenTint", LightGreenTint); // +0xE3C
	LightBlueTint = ReadThousandths(ini, section, "LightBlueTint", LightBlueTint);    // +0xE40
	GateCloseDelay = ini->ReadDouble(section, "GateCloseDelay", GateCloseDelay);      // +0xE28
	InvisibleInGame = ini->ReadBool(section, "InvisibleInGame", InvisibleInGame);    // +0x1701
	if (InvisibleInGame) {
		Invisible = true;     // +0xC9A
		RadarVisible = false; // +0xC9B
	}
	ReadName(ini, section, "PowersUpBuilding", PowersUpBuilding, 0x18); // +0xE88
	PowersUpToLevel = ini->ReadInteger(section, "PowersUpToLevel", PowersUpToLevel); // +0x16FC
	BridgeRepairHut = ini->ReadBool(section, "BridgeRepairHut", BridgeRepairHut);          // +0x16B6
	HasStupidGuardMode = ini->ReadBool(section, "HasStupidGuardMode", HasStupidGuardMode); // +0x16B5
	CrateBeneath = ini->ReadBool(section, "CrateBeneath", CrateBeneath);                   // +0x1767
	CrateBeneathIsMoney = ini->ReadBool(section, "CrateBeneathIsMoney", CrateBeneathIsMoney); // +0x1769
	LeaveRubble = ini->ReadBool(section, "LeaveRubble", LeaveRubble);                      // +0x1768
	PlaceAnywhere = ini->ReadBool(section, "PlaceAnywhere", PlaceAnywhere);                // +0x1703
	ICBMLauncher = ini->ReadBool(section, "ICBMLauncher", ICBMLauncher);                   // +0x16C9
	Artillary = ini->ReadBool(section, "Artillary", Artillary);                            // +0x16CA
	{
		CoordStruct current = TargetCoordOffset;
		CoordStruct result;
		TargetCoordOffset = ini->ReadPoint3D(result, section, "TargetCoordOffset", current); // +0xEBC
		current = ExitCoord;
		ExitCoord = ini->ReadPoint3D(result, section, "ExitCoord", current); // +0xEC8
	}
	AIBuildThis = ini->ReadBool(section, "AIBuildThis", AIBuildThis);                      // +0x1705
	IsBaseDefense = ini->ReadBool(section, "IsBaseDefense", IsBaseDefense);                // +0x1706
	IsThreatRatingNode = ini->ReadBool(section, "IsThreatRatingNode", IsThreatRatingNode); // +0x1763
	ConcentricRadialIndicator = ini->ReadBool(section, "ConcentricRadialIndicator", ConcentricRadialIndicator); // +0x1708
	RotCount = Turret ? 32 : 1; // +0x718, +0xCA1

	// Power: one key for both; a positive value is produced, a negative one
	// drained (the default is the drain, negated, when nothing is
	// produced).
	int power = Power; // +0xEE0
	if (power < 1) {
		power = -Drain; // +0xEE4
	}
	power = ini->ReadInteger(section, "Power", power);
	Power = power;
	if (power < 0) {
		Drain = -power;
		Power = 0;
	} else {
		Drain = 0;
	}
	// The same for ExtraPower, except that (quirk kept) a value of 0 or
	// more leaves the extra drain as it was.
	int extra = ExtraPowerBonus; // +0xEE8
	if (extra < 1) {
		extra = -ExtraPowerDrain; // +0xEEC
	}
	extra = ini->ReadInteger(section, "ExtraPower", extra);
	ExtraPowerBonus = extra;
	if (extra < 0) {
		ExtraPowerDrain = -extra;
		ExtraPowerBonus = 0;
	}

	// The art, in the ImageFile section.
	Height = art.ReadInteger(image, "Height", Height);                   // +0xEF4
	OccupyHeight = art.ReadInteger(image, "OccupyHeight", Height);       // +0xEF8: the height is the default
	Recoilless = art.ReadBool(image, "Recoilless", Recoilless);          // +0x16B4
	DoubleThick = art.ReadBool(image, "DoubleThick", DoubleThick);       // +0x16B1
	Flat = art.ReadBool(image, "Flat", Flat);                            // +0x16B2
	SiloDamage = art.ReadBool(image, "SiloDamage", SiloDamage);          // +0x16A8
	ChargeAnim = art.ReadBool(image, "ChargeAnim", ChargeAnim);          // +0x16A6
	IsAnimDelayedFire = art.ReadBool(image, "IsAnimDelayedFire", IsAnimDelayedFire); // +0x16A7
	DelayedFireDelay = art.ReadInteger(image, "DelayedFireDelay", DelayedFireDelay); // +0x16EC
	ToOverlay = ReadType<OverlayTypeClass>(&art, image, "ToOverlay", ToOverlay, &OverlayTypeClass::FindOrAllocate); // +0xE54; 0x5FEC70
	// The footprint: the ImageFile section's, then the type's own section
	// of the art when it names one other than the first (index 0).
	Shape = static_cast<Foundation>(art.ReadFoundation(image, "Foundation", static_cast<int>(Shape))); // +0xEF0; 0x474DA0
	int const own = art.ReadFoundation(section, "Foundation", static_cast<int>(Shape));
	if (own != 0) {
		Shape = static_cast<Foundation>(own);
	}
	MidPoint = art.ReadInteger(image, "MidPoint", MidPoint);         // +0xEFC
	DoorStages = art.ReadInteger(image, "DoorStages", DoorStages);   // +0xF00
	DamagedDoor = art.ReadBool(image, "DamagedDoor", DamagedDoor);   // +0x1700
	TerrainPalette = art.ReadBool(image, "TerrainPalette", TerrainPalette); // +0x1702
	GateStages = art.ReadInteger(image, "GateStages", GateStages);   // +0x16F8
	{
		Point2D result;
		PrimaryFirePixelOffset = art.ReadPoint2D(result, image, "PrimaryFirePixelOffset", PrimaryFirePixelOffset); // +0xE44
		SecondaryFirePixelOffset = art.ReadPoint2D(result, image, "SecondaryFirePixelOffset", SecondaryFirePixelOffset); // +0xE4C
	}
	PrimaryFireDualOffset = art.ReadBool(image, "PrimaryFireDualOffset", PrimaryFireDualOffset); // +0x1764
	ExtraDamageStage = art.ReadBool(image, "ExtraDamageStage", ExtraDamageStage);                // +0x1704
	SpecialZOverlayZAdjust = art.ReadInteger(image, "SpecialZOverlayZAdjust", SpecialZOverlayZAdjust); // +0x1514
	NormalZAdjust = art.ReadInteger(image, "NormalZAdjust", NormalZAdjust); // +0x1520
	{
		Point2D result;
		ZShapePointMove = art.ReadPoint2D(result, image, "ZShapePointMove", ZShapePointMove); // +0x1530
	}
	ExtraLight = static_cast<short>(art.ReadInteger(image, "ExtraLight", ExtraLight)); // +0x1548
	// Quirk kept: read from the art INI's section of the type's own ID.
	CanHideThings = art.ReadBool(section, "CanHideThings", CanHideThings); // +0x1766
	// AddOccupy1 to 8 and RemoveOccupy1 to 8 (wsprintfA), (0xFFFF, 0xFFFF)
	// for none. The AddOccupy keys fill +0x1624 (YRpp's RemoveOccupy) and
	// the RemoveOccupy keys +0x1664 (YRpp's AddOccupy), as read here.
	for (int i = 1; i <= 8; ++i) {
		char key[NameSize];
		Point2D none{0xFFFF, 0xFFFF};
		Point2D result;
		std::snprintf(key, sizeof key, "AddOccupy%d", i);
		RemoveOccupy[i - 1] = art.ReadPoint2D(result, image, key, none); // +0x1624
		none = Point2D{0xFFFF, 0xFFFF};
		std::snprintf(key, sizeof key, "RemoveOccupy%d", i);
		AddOccupy[i - 1] = art.ReadPoint2D(result, image, key, none); // +0x1664
	}
	{
		// The default is (0, 0), not the present value.
		Point2D none{0, 0};
		Point2D result;
		QueueingCell = art.ReadPoint2D(result, image, "QueueingCell", none); // +0x1618
	}
	FoundationData = FoundationCells[static_cast<int>(Shape)];          // +0xDFC; 0x89C900 + 0x78 each
	FoundationOutside = FoundationOutsideCells[static_cast<int>(Shape)]; // +0xED4; 0x89D368
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1): the type's own lists.
		Library::Gamma1::Read_Custom_Foundation(this);
	}
	ReadName(&art, image, "Buildup", BuildupFile, 0x10); // +0xE5C
	LoadArt(ScenarioClass::Instance->Theater); // 0x45F230; 0xA8B230 +0x1258, not checked

	// The state frames, as "start,count,duration".
	ReadFrames(&art, image, "AnimIdle", BuildingAnimFrame[1]);   // +0xF10
	ReadFrames(&art, image, "AnimActive", BuildingAnimFrame[2]); // +0xF1C
	ReadFrames(&art, image, "AnimAux1", BuildingAnimFrame[4]);   // +0xF34
	ReadFrames(&art, image, "AnimAux2", BuildingAnimFrame[5]);   // +0xF40

	// The animations (BuildingAnimSlot), in the original's order; the
	// production pair has no power flags.
	ReadAnim(&art, image, "ActiveAnim", BuildingAnim[3], true);         // +0x1018
	ReadAnim(&art, image, "ActiveAnimTwo", BuildingAnim[4], true);      // +0x105C
	ReadAnim(&art, image, "ActiveAnimThree", BuildingAnim[5], true);    // +0x10A0
	ReadAnim(&art, image, "ActiveAnimFour", BuildingAnim[6], true);     // +0x10E4
	ReadAnim(&art, image, "SuperAnim", BuildingAnim[14], true);         // +0x1304
	ReadAnim(&art, image, "SuperAnimTwo", BuildingAnim[15], true);      // +0x1348
	ReadAnim(&art, image, "SuperAnimThree", BuildingAnim[16], true);    // +0x138C
	ReadAnim(&art, image, "SuperAnimFour", BuildingAnim[17], true);     // +0x13D0
	ReadAnim(&art, image, "SpecialAnim", BuildingAnim[10], true);       // +0x11F4
	ReadAnim(&art, image, "SpecialAnimTwo", BuildingAnim[11], true);    // +0x1238
	ReadAnim(&art, image, "SpecialAnimThree", BuildingAnim[12], true);  // +0x127C
	ReadAnim(&art, image, "SpecialAnimFour", BuildingAnim[13], true);   // +0x12C0
	ReadAnim(&art, image, "LowPower", BuildingAnim[19], true);          // +0x1458
	ReadAnim(&art, image, "SuperLowPower", BuildingAnim[20], true);     // +0x149C
	ReadAnim(&art, image, "ProductionAnim", BuildingAnim[8], false);    // +0x116C
	ReadAnim(&art, image, "IdleAnim", BuildingAnim[18], true);          // +0x1414
	ReadAnim(&art, image, "PreProductionAnim", BuildingAnim[7], false); // +0x1128

	// The turret's animation, from the rules INI in the type's section
	// (quirk kept: its garrisoned name from the rules INI's section named
	// after ImageFile); its place is read whatever the names.
	BuildingAnimData & turret = BuildingAnim[9]; // +0x11B0
	ReadName(ini, section, "TurretAnim", turret.Anim, 0x10);
	ReadName(ini, section, "TurretAnimDamaged", turret.Damaged, 0x10);
	if (turret.Damaged[0] == '\0') {
		std::strcpy(turret.Damaged, turret.Anim);
	}
	ReadName(ini, image, "TurretAnimGarrisoned", turret.Garrisoned, 0x10);
	if (turret.Garrisoned[0] == '\0') {
		std::strcpy(turret.Garrisoned, turret.Anim);
	}
	turret.Position.X = ini->ReadInteger(section, "TurretAnimX", turret.Position.X); // +0x11E0
	turret.Position.Y = ini->ReadInteger(section, "TurretAnimY", turret.Position.Y); // +0x11E4
	turret.ZAdjust = ini->ReadInteger(section, "TurretAnimZAdjust", turret.ZAdjust); // +0x11E8
	turret.YSort = ini->ReadInteger(section, "TurretAnimYSort", turret.YSort);       // +0x11EC
	TurretAnimIsVoxel = ini->ReadBool(section, "TurretAnimIsVoxel", TurretAnimIsVoxel); // +0x16C5
	BarrelAnimIsVoxel = ini->ReadBool(section, "BarrelAnimIsVoxel", BarrelAnimIsVoxel); // +0x16C6
	{
		// The original passes the field as both default and buffer; a
		// copy of it as the default gives the same.
		char current[sizeof VoxelBarrelFile];
		std::memcpy(current, VoxelBarrelFile, sizeof current);
		ini->ReadString(section, "VoxelBarrelFile", current, VoxelBarrelFile, 0x10); // +0x1714
		CoordStruct result;
		VoxelBarrelOffsetToPitchPivotPoint = ini->ReadPoint3D(result, section, "VoxelBarrelOffsetToPitchPivotPoint",
			VoxelBarrelOffsetToPitchPivotPoint); // +0x1730
		VoxelBarrelOffsetToRotatePivotPoint = ini->ReadPoint3D(result, section, "VoxelBarrelOffsetToRotatePivotPoint",
			VoxelBarrelOffsetToRotatePivotPoint); // +0x173C
		VoxelBarrelOffsetToBuildingPivotPoint = ini->ReadPoint3D(result, section, "VoxelBarrelOffsetToBuildingPivotPoint",
			VoxelBarrelOffsetToBuildingPivotPoint); // +0x1748
		VoxelBarrelOffsetToBarrelEnd = ini->ReadPoint3D(result, section, "VoxelBarrelOffsetToBarrelEnd",
			VoxelBarrelOffsetToBarrelEnd); // +0x1754
	}

	// The upgrades' pictures: slot n - 1 for PowerUp<n> (n from 1), from
	// the art, walking on past the 21 slots (into the fields after them)
	// while Upgrades asks for more.
	Upgrades = ini->ReadInteger(section, "Upgrades", Upgrades); // +0x14E0
	BuildingAnimData * const slots = BuildingAnim; // +0xF4C
	for (int n = 1; n <= Upgrades; ++n) {
		if constexpr (Fixes::Enabled) {
			// FIX PowerUpAnimPastSlots: the executable writes PowerUp
			// entries past the 21 animation slots into the fields after
			// them (Upgrades over 21); this reads at most the 21.
			if (n > 21) {
				break;
			}
		}
		BuildingAnimData & anim = slots[n - 1];
		char key[NameSize];
		std::snprintf(key, sizeof key, "PowerUp%01dAnim", n);
		ReadName(&art, image, key, anim.Anim, 0x10);
		std::snprintf(key, sizeof key, "PowerUp%01dDamagedAnim", n);
		ReadName(&art, image, key, anim.Damaged, 0x10);
		std::snprintf(key, sizeof key, "PowerUp%01dLocXX", n);
		anim.Position.X = art.ReadInteger(image, key, anim.Position.X);
		std::snprintf(key, sizeof key, "PowerUp%01dLocYY", n);
		anim.Position.Y = art.ReadInteger(image, key, anim.Position.Y);
		std::snprintf(key, sizeof key, "PowerUp%01dLocZZ", n);
		anim.ZAdjust = art.ReadInteger(image, key, anim.ZAdjust);
		std::snprintf(key, sizeof key, "PowerUp%01dYSort", n);
		anim.YSort = art.ReadInteger(image, key, anim.YSort);
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 PowerUpNPowered= and the rest (Phobos 0.4).
		Library::Delta4::Read_Power_Up_Art(this, &art, image);
		// LIBRARY Delta6 (Phobos 0.5): the production pair's.
		Library::Delta6::Read_Production_Art(this, &art, image);
	}

	// The docks: the count from the rules; when the offsets' vector is too
	// small it is grown (SetCapacity, slot 2) and the new places from the
	// old count on are zero; then DockingOffset0 on from the art, each
	// place's present value the default.
	int const docks = NumberOfDocks; // +0x1780
	NumberOfDocks = ini->ReadInteger(section, "NumberOfDocks", docks);
	if (DockingOffsets.Capacity < NumberOfDocks) { // +0x178C
		DockingOffsets.SetCapacity(NumberOfDocks, nullptr);
		for (int i = docks; i < NumberOfDocks; ++i) {
			DockingOffsets.Items[i] = CoordStruct{0, 0, 0}; // +0x1788
		}
	}
	for (int i = 0; i < NumberOfDocks; ++i) {
		char key[NameSize];
		std::snprintf(key, sizeof key, "DockingOffset%d", i);
		CoordStruct current = DockingOffsets.Items[i];
		CoordStruct result;
		DockingOffsets.Items[i] = art.ReadPoint3D(result, image, key, current);
	}
	return true;
}

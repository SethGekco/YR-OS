// TechnoTypeClass's INI reader and its small helpers, ObjectTypeClass's
// voxel turret loader for shape vehicles (wave 15b, upper range).
// Expected values by hand from the disassembly of 0x712170 and 0x5F8CE0;
// the pitch angle in radians from a small Python model (90 times the
// double at 0x7F4FB8, the exact product rounded toward zero:
// 0x1.921fb54442d18p+0). The .VXL and .HVA files are written as in
// w14m_objecttype_test (one palette, the sections a spec gives, no voxel
// bytes; real motion files).
// VERIFIES 0x712170
// VERIFIES 0x7179D0
// VERIFIES 0x717A30
// VERIFIES 0x717A40
// VERIFIES 0x717A50
// VERIFIES 0x717A70
// VERIFIES 0x717A80
// VERIFIES 0x717AA0
// VERIFIES 0x717AB0
// VERIFIES 0x717AD0
// VERIFIES 0x717AE0
// VERIFIES 0x717820
// VERIFIES 0x5F8CE0
#include "types/technotypeclass.h"

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "graphics/voxlib.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <string>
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

std::vector<std::string> Written;

void WriteBytes(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	if (!bytes.empty()) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
	}
	std::fclose(file);
	Written.push_back(name);
}

void Put32(std::vector<unsigned char> & bytes, unsigned value)
{
	for (int i = 0; i < 4; ++i) {
		bytes.push_back(static_cast<unsigned char>(value >> (8 * i)));
	}
}

void PutFloat(std::vector<unsigned char> & bytes, float value)
{
	unsigned bits = 0;
	std::memcpy(&bits, &value, sizeof bits);
	Put32(bytes, bits);
}

// A motion file of one frame and one section: the identity rotation with
// the translation (1, 2, 3).
void WriteHva(char const * name)
{
	std::vector<unsigned char> bytes(16, 0);
	Put32(bytes, 1);
	Put32(bytes, 1);
	bytes.insert(bytes.end(), 16, 0);
	float const values[12] = {1, 0, 0, 1, 0, 1, 0, 2, 0, 0, 1, 3};
	for (float value : values) {
		PutFloat(bytes, value);
	}
	WriteBytes(name, bytes);
}

// A voxel file with one section of the sizes given and the HVA multiplier
// given; a failing one promises a section and stops after the header.
void WriteVxl(char const * name, unsigned char x, unsigned char y, unsigned char z, float multiplier, bool fail = false)
{
	std::vector<unsigned char> bytes;
	char const magic[16] = "Voxel Animation";
	bytes.insert(bytes.end(), magic, magic + 16);
	Put32(bytes, 1); // palettes
	Put32(bytes, 1); // headers
	Put32(bytes, 1); // tailers
	Put32(bytes, 0); // voxel bytes
	if (!fail) {
		bytes.push_back(0x10);
		bytes.push_back(0xEF);
		bytes.insert(bytes.end(), 768, 0x3F);
		bytes.insert(bytes.end(), 16, 0); // the section's name
		Put32(bytes, 0);
		Put32(bytes, 7);
		Put32(bytes, 0);
		Put32(bytes, 0);
		Put32(bytes, 0);
		Put32(bytes, 0);
		PutFloat(bytes, multiplier);
		float const identity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
		for (float value : identity) {
			PutFloat(bytes, value);
		}
		bytes.insert(bytes.end(), 24, 0); // the box
		bytes.push_back(x);
		bytes.push_back(y);
		bytes.push_back(z);
		bytes.push_back(2);
	}
	WriteBytes(name, bytes);
}

bool At(CoordStruct const & c, int x, int y, int z)
{
	return c.X == x && c.Y == y && c.Z == z;
}

void TestTurretControl()
{
	TurretControl data{};
	data.SetTravel(-3);
	data.SetCompressFrames(0);
	data.SetRecoverFrames(-1);
	data.SetHoldFrames(4);
	Check("recoil: travel as given", data.Travel == -3 && data.GetTravel() == -3);
	Check("recoil: frames at least 1", data.CompressFrames == 1 && data.RecoverFrames == 1 && data.HoldFrames == 4);
	Check("recoil: the getters", data.GetCompressFrames() == 1 && data.GetRecoverFrames() == 1 && data.GetHoldFrames() == 4);
	data.SetCompressFrames(9);
	Check("recoil: a count above 0 kept", data.GetCompressFrames() == 9);
}

void TestVoxLibLoaded()
{
	VoxLib lib{};
	Check("voxlib: clear mark, loaded", lib.IsLoaded());
	lib.Initialized = true;
	Check("voxlib: failure mark, not loaded", !lib.IsLoaded());
}

void TestLoadPalette()
{
	UnitTypeClass type;
	auto * const sentinel = reinterpret_cast<DynamicVectorClass<ColorScheme *> *>(&type);
	type.Palette = sentinel;
	type.LoadPalette();
	Check("palette: no file, kept", type.Palette == sentinel);
	// Without a theater GeneratePalette answers null (see
	// w11u_schemetable_test).
	std::strcpy(type.PaletteFile, "W15UPAL");
	type.LoadPalette();
	Check("palette: a file, GeneratePalette's answer", type.Palette == nullptr);
}

void TestLoadFromINI()
{
	RulesClass & rules = *RulesClass::Instance;
	rules.MyEffectivenessCoefficientDefault = 0.75;
	CCINIClass ini;
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const keys[][2] = {
		{"Image", "W15UART"}, {"LandTargeting", "2"}, {"NavalTargeting", "3"}, {"WalkRate", "4"},
		{"GuardRange", "2"}, {"DeathWeapon", "W15UDW"}, {"DeathWeaponDamageModifier", "0.5"},
		{"PitchAngle", "90"}, {"MinDebris", "-3"}, {"MaxDebris", "-7"}, {"DebrisAnims", "W15UAN1,W15UAN2"},
		{"TurretCount", "0"}, {"Primary", "W15UPRI"}, {"Secondary", ""}, {"AirstrikeTeam", "3"},
		{"AirstrikeRechargeTime", "100"}, {"Speed", "50"}, {"Points", "7"}, {"IsGattling", "yes"},
		{"WeaponStages", "3"}, {"Stage1", "10"}, {"Stage2", "20"}, {"EliteStage3", "30"},
		{"GapRadiusInCells", "-2"}, {"TurretTravel", "4"}, {"TurretCompressFrames", "0"},
		{"BarrelTravel", "6"}, {"VeteranAbilities", "FASTER,STRONGER"}, {"Turret", "yes"},
		{"MovementZone", "Subterannean"}, {"Dock", "W15UDOCK"}, {"Cost", "900"},
	};
	for (auto const & key : keys) {
		ini.WriteString("W15UTANK", key[0], key[1]);
	}
	art.WriteString("W15UTANK", "UseBuffer", "yes");
	art.WriteString("W15UTANK", "CanBeHidden", "yes");
	art.WriteString("W15UART", "UseBuffer", "no"); // the image's section is not read for it
	art.WriteString("W15UART", "PrimaryFireFLH", "10,20,30");
	art.WriteString("W15UART", "PBarrelLength", "7");
	art.WriteString("W15UART", "Cameo", "W15UICON");
	art.WriteString("W15UART", "AltCameo", "W15UALT");
	art.WriteString("W15UART", "RotCount", "16");
	art.WriteString("W15UART", "SecondaryFireFLH", "1,1,1");
	art.WriteString("W15UART", "AlternateFLH2", "5,6,7");

	WeaponTypeClass * const primary = WeaponTypeClass::FindOrAllocate("W15UPRI");
	primary->Damage = 5;
	WeaponTypeClass * const kept = WeaponTypeClass::FindOrAllocate("W15UKEPT");

	UnitTypeClass type;
	std::strcpy(type.ID, "W15UTANK");
	std::strcpy(type.ImageFile, "W15UTANK");
	type.RollAngle = 0.25;
	type.Weapon[1].WeaponType = kept;
	type.EliteWeapon[0].WeaponType = kept;
	type.WeaponStage[2] = 5;
	type.WeaponStage[3] = 44;
	type.TurretAnimData.HoldFrames = 0;
	type.TargetStrengthCoefficient = 2.5;
	type.Speed = 77;
	Check("ini: true", type.TechnoTypeClass::LoadFromINI(&ini));
	Check("ini: numbers", type.LandTargeting == 2 && type.NavalTargeting == 3 && type.WalkRate == 4
		&& type.GuardRange == 512 && type.Cost == 900);
	Check("ini: the death weapon made", type.DeathWeapon != nullptr && std::strcmp(type.DeathWeapon->ID, "W15UDW") == 0);
	Check("ini: a float", type.DeathWeaponDamageModifier == 0.5f);
	Check("ini: pitch in radians, roll kept", type.PitchAngle == 0x1.921fb54442d18p+0 && type.RollAngle == 0.25);
	Check("ini: debris clamped", type.MinDebris == 0 && type.MaxDebris == 0);
	Check("ini: debris anims", type.DebrisAnims.Count == 2 && type.DebrisAnims.Items[1] != nullptr
		&& std::strcmp(type.DebrisAnims.Items[1]->ID, "W15UAN2") == 0);
	Check("ini: the dock", type.Dock.Count == 1 && std::strcmp(type.Dock.Items[0]->ID, "W15UDOCK") == 0);
	Check("ini: weapons by name, an empty one kept", type.Weapon[0].WeaponType == primary
		&& type.Weapon[1].WeaponType == kept && type.EliteWeapon[0].WeaponType == kept);
	Check("ini: elite airstrike keys default to the plain ones", type.AirstrikeTeam == 3 && type.EliteAirstrikeTeam == 3
		&& type.AirstrikeRechargeTime == 100 && type.EliteAirstrikeRechargeTime == 100);
	Check("ini: speed 50% is 128", type.Speed == 128);
	Check("ini: points twice", type.Points == 7 && type.Points2 == 7);
	Check("ini: gattling stages", type.WeaponStage[0] == 10 && type.WeaponStage[1] == 20 && type.WeaponStage[2] == 5
		&& type.EliteStage[2] == 30 && type.WeaponStage[3] == 44);
	Check("ini: a byte", type.GapRadiusInCells == -2);
	Check("ini: turret recoil", type.TurretAnimData.Travel == 4 && type.TurretAnimData.CompressFrames == 1
		&& type.TurretAnimData.HoldFrames == 1);
	Check("ini: barrel from the turret", type.BarrelAnimData.Travel == 6 && type.BarrelAnimData.CompressFrames == 1
		&& type.BarrelAnimData.HoldFrames == 1);
	Check("ini: abilities", type.VeteranAbilities.Flags[0] && type.VeteranAbilities.Flags[1]
		&& !type.VeteranAbilities.Flags[2] && !type.EliteAbilities.Flags[0]);
	Check("ini: coefficients", type.MyEffectivenessCoefficient == 0.75 && type.TargetStrengthCoefficient == 2.5);
	Check("ini: art in the type's section", type.UseBuffer && type.CanBeHidden);
	Check("ini: HasPrimary", type.HasPrimary);
	Check("ini: cameo names", std::strcmp(type.CameoFile, "W15UICON") == 0 && std::strcmp(type.AltCameoFile, "W15UALT") == 0);
	Check("ini: art in the image's section", type.RotCount == 16);
	Check("ini: fire positions", At(type.Weapon[0].FLH, 10, 20, 30) && type.Weapon[0].BarrelLength == 7
		&& At(type.Weapon[1].FLH, 1, 1, 1));
	Check("ini: elite fire positions default to the plain ones", At(type.EliteWeapon[0].FLH, 10, 20, 30)
		&& type.EliteWeapon[0].BarrelLength == 7 && At(type.EliteWeapon[1].FLH, 1, 1, 1));
	Check("ini: AlternateFLH defaults to the primary", At(type.AlternativeFLH[0], 10, 20, 30)
		&& At(type.AlternativeFLH[2], 5, 6, 7) && At(type.AlternativeFLH[4], 10, 20, 30));
	Check("ini: subterranean", type.MovementZone == 6 && type.IsSubterranean);
	Check("ini: no shape vehicle voxels without a shape", type.TurretVoxel.VXL == nullptr);

	// Speed edges; a missing key keeps the speed.
	ini.WriteString("W15UTANK", "Speed", "100");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("ini: speed 100% is 255", type.Speed == 255);
	ini.WriteString("W15UTANK", "Speed", "-5");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("ini: a negative speed is 0", type.Speed == 0);
	ini.Clear("W15UTANK", "Speed");
	type.Speed = 33;
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("ini: no speed key, kept", type.Speed == 33);
	// A decimal: gamemd's whole number (4.5 as 4: 10); Library Delta 4
	// (Phobos 0.4) the decimal (4.5 x 256 / 100 = 11.52: 11).
	ini.WriteString("W15UTANK", "Speed", "4.5");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("ini: speed 4.5 read as 4", type.Speed == 10);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: speed 4.5", type.Speed == 11);
	ini.WriteString("W15UTANK", "Speed", "50");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: speed 50% is 128", type.Speed == 128);
	ini.WriteString("W15UTANK", "Speed", "100.5");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: speed past 100 is 255", type.Speed == 255);
	ini.WriteString("W15UTANK", "Speed", "-2.5");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: a negative speed is 0", type.Speed == 0);
	ini.WriteString("W15UTANK", "Speed", "-1");
	type.Speed = 33;
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: -1 keeps the speed", type.Speed == 33);
	ini.Clear("W15UTANK", "Speed");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("delta4 ini: no speed key, kept", type.Speed == 33);
	Library::Clear();

	// A later read of the type whose section has no barrel keys (the
	// map's): gamemd puts the turret's values over the barrel's; LIBRARY
	// Delta6 (Phobos 0.5's fix) keeps a barrel value of its own, and one
	// that followed the turret still follows it.
	ini.Clear("W15UTANK", "BarrelTravel");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("map read: the barrel's travel lost", type.BarrelAnimData.Travel == 4);
	type.BarrelAnimData.Travel = 6;
	Library::Select(Library::Id::Delta6);
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("map read, delta6: the barrel's travel kept", type.BarrelAnimData.Travel == 6
		&& type.BarrelAnimData.CompressFrames == 1 && type.BarrelAnimData.HoldFrames == 1);
	ini.WriteString("W15UTANK", "TurretTravel", "8");
	ini.WriteString("W15UTANK", "TurretCompressFrames", "3");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("map read, delta6: a new turret travel, the barrel's kept", type.TurretAnimData.Travel == 8
		&& type.BarrelAnimData.Travel == 6);
	Check("map read, delta6: a value that followed the turret follows it", type.TurretAnimData.CompressFrames == 3
		&& type.BarrelAnimData.CompressFrames == 3);
	ini.WriteString("W15UTANK", "BarrelTravel", "9");
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("map read, delta6: a barrel key still read", type.BarrelAnimData.Travel == 9);
	Library::Clear();
	ini.WriteString("W15UTANK", "TurretTravel", "4");
	ini.WriteString("W15UTANK", "TurretCompressFrames", "0");
	ini.WriteString("W15UTANK", "BarrelTravel", "6");

	// ClearAllWeapons: the first two weapons of each kind go; the primary
	// is not read.
	ini.WriteString("W15UTANK", "ClearAllWeapons", "yes");
	type.Weapon[2].WeaponType = kept;
	type.TechnoTypeClass::LoadFromINI(&ini);
	Check("ini: ClearAllWeapons", type.Weapon[0].WeaponType == nullptr && type.Weapon[1].WeaponType == nullptr
		&& type.EliteWeapon[0].WeaponType == nullptr && type.Weapon[2].WeaponType == kept && !type.HasPrimary);
	ini.Clear("W15UTANK", "ClearAllWeapons");

	// A type with turrets: numbered weapons and their art keys, the elite
	// ones defaulting to the plain weapon's.
	CCINIClass multi;
	multi.WriteString("W15UMULTI", "TurretCount", "1");
	multi.WriteString("W15UMULTI", "WeaponCount", "2");
	multi.WriteString("W15UMULTI", "Weapon1", "W15UPRI");
	multi.WriteString("W15UMULTI", "EliteWeapon2", "W15UKEPT");
	multi.WriteString("W15UMULTI", "Primary", "W15UKEPT"); // not read for a type with turrets
	art.WriteString("W15UMULTI", "Weapon1FLH", "1,2,3");
	art.WriteString("W15UMULTI", "Weapon1BarrelLength", "9");
	art.WriteString("W15UMULTI", "Weapon1TurretLocked", "yes");
	art.WriteString("W15UMULTI", "EliteWeapon2FLH", "4,5,6");
	UnitTypeClass many;
	std::strcpy(many.ID, "W15UMULTI");
	std::strcpy(many.ImageFile, "W15UMULTI");
	Check("multi: true", many.TechnoTypeClass::LoadFromINI(&multi));
	Check("multi: numbered weapons", many.Weapon[0].WeaponType == primary && many.Weapon[1].WeaponType == nullptr
		&& many.EliteWeapon[0].WeaponType == nullptr && many.EliteWeapon[1].WeaponType == kept);
	Check("multi: the first weapon's art", At(many.Weapon[0].FLH, 1, 2, 3) && many.Weapon[0].BarrelLength == 9
		&& many.Weapon[0].TurretLocked);
	Check("multi: elite art defaults to the plain weapon's", At(many.EliteWeapon[0].FLH, 1, 2, 3)
		&& many.EliteWeapon[0].BarrelLength == 9 && many.EliteWeapon[0].TurretLocked
		&& At(many.EliteWeapon[1].FLH, 4, 5, 6));
	Check("multi: AlternateFLH from the first weapon", At(many.AlternativeFLH[1], 1, 2, 3));

	// A voxel type: the scales from the main body's first section.
	CCINIClass vox;
	vox.WriteString("W15UVOXT", "Image", "W15UVOX");
	art.WriteString("W15UVOX", "Voxel", "yes");
	WriteVxl("W15UVOX.VXL", 4, 6, 2, 1.0f);
	WriteHva("W15UVOX.HVA");
	UnitTypeClass voxel;
	std::strcpy(voxel.ID, "W15UVOXT");
	Check("voxel: true", voxel.TechnoTypeClass::LoadFromINI(&vox));
	Check("voxel: the body", voxel.MainVoxel.VXL != nullptr && voxel.MainVoxel.VXL->IsLoaded());
	Check("voxel: scales", voxel.VoxelScaleX == 3.5 && voxel.VoxelScaleY == 2.0);

	// No section: false, nothing read.
	CCINIClass none;
	UnitTypeClass missing;
	std::strcpy(missing.ID, "W15UNONE");
	missing.Cost = 12;
	Check("ini: no section, false", !missing.TechnoTypeClass::LoadFromINI(&none) && missing.Cost == 12);

	for (char const * section : {"W15UTANK", "W15UART", "W15UMULTI", "W15UVOX"}) {
		art.Clear(section, nullptr);
	}
}

void TestLoadTurretVoxels()
{
	static SHPStruct picture{};
	WriteVxl("W15USVTUR.VXL", 2, 2, 2, 2.0f);
	WriteHva("W15USVTUR.HVA");
	UnitTypeClass type;
	std::strcpy(type.ImageFile, "W15USV");
	type.Image = &picture;
	type.Turret = true;
	type.LoadTurretVoxels();
	Check("turret voxels: the turret", type.TurretVoxel.VXL != nullptr && type.TurretVoxel.VXL->IsLoaded()
		&& type.TurretVoxel.HVA != nullptr);
	Check("turret voxels: the motion scaled", type.TurretVoxel.HVA != nullptr
		&& type.TurretVoxel.HVA->Matrixes[0].row[0][3] == 2.0f && type.TurretVoxel.HVA->Matrixes[0].row[2][3] == 6.0f);
	Check("turret voxels: no barrel file, none", type.BarrelVoxel.VXL == nullptr && type.BarrelVoxel.HVA == nullptr);

	// A body that fails stays; the old motion is kept.
	WriteVxl("W15USFTUR.VXL", 0, 0, 0, 1.0f, true);
	UnitTypeClass failing;
	std::strcpy(failing.ImageFile, "W15USF");
	failing.Image = &picture;
	failing.Turret = true;
	MotLib * const motion = type.TurretVoxel.HVA;
	failing.TurretVoxel.HVA = motion;
	type.TurretVoxel.HVA = nullptr;
	failing.LoadTurretVoxels();
	Check("turret voxels: a failed body stays", failing.TurretVoxel.VXL != nullptr && !failing.TurretVoxel.VXL->IsLoaded());
	Check("turret voxels: the old motion kept", failing.TurretVoxel.HVA == motion);

	// Not without Turret, not without a shape, not for another kind.
	UnitTypeClass plain;
	std::strcpy(plain.ImageFile, "W15USV");
	plain.Image = &picture;
	plain.LoadTurretVoxels();
	Check("turret voxels: no Turret, nothing", plain.TurretVoxel.VXL == nullptr);
	plain.Turret = true;
	plain.Image = nullptr;
	plain.LoadTurretVoxels();
	Check("turret voxels: no shape, nothing", plain.TurretVoxel.VXL == nullptr);
	InfantryTypeClass man;
	std::strcpy(man.ImageFile, "W15USV");
	man.Image = &picture;
	man.Turret = true;
	man.LoadTurretVoxels();
	Check("turret voxels: not a unit type, nothing", man.TurretVoxel.VXL == nullptr);
	plain.Image = nullptr;
	man.Image = nullptr;
	type.Image = nullptr;
	failing.Image = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	scenario.Theater = 0;
	ScenarioClass::Instance = &scenario;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;

	TestTurretControl();
	TestVoxLibLoaded();
	TestLoadPalette();
	TestLoadFromINI();
	TestLoadTurretVoxels();

	for (std::string const & name : Written) {
		std::remove(name.c_str());
	}
	MixFileClass::CacheRoot = savedRoot;
	ScenarioClass::Instance = savedScenario;
	if (failures == 0) {
		std::printf("w15u_technotypeload: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}

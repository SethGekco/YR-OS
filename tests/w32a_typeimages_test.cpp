// The saved images of BuildingTypeClass, InfantryTypeClass,
// AircraftTypeClass, BulletTypeClass, SideClass, VoxelAnimClass and
// WaveClass (wave 32a; not game functions, no VERIFIES). Expected offsets by
// hand from the fields' offsets (YRpp, the headers' comments, checked in the
// constructors, INI readers and checksums of the executable). For each
// class, between the end of its base's image and Size(): the bytes Unpack
// does not take back (found with an image of 0xA5 and one of zeros) are
// exactly the listed gaps and the words Load makes again; a patterned image
// unpacked and packed again gives back every other byte (a flag as 0 or 1);
// and the base's bytes are the base's own image.
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "side/sideclass.h"
#include "voxelanim/voxelanimclass.h"
#include "wave/waveclass.h"
#include "w12a_typerules.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

using Image = std::vector<unsigned char>;

unsigned Word(Image const & image, int at)
{
	return static_cast<unsigned>(image[at]) | static_cast<unsigned>(image[at + 1]) << 8
		| static_cast<unsigned>(image[at + 2]) << 16 | static_cast<unsigned>(image[at + 3]) << 24;
}

template<class T>
T * Id(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// [From, To): bytes Unpack_Image does not take back, a gap no field covers
// (padding, or a word the executable leaves unknown) or a word only
// Pack_Image writes (Load makes it again).
struct Range
{
	int From;
	int To;
};

unsigned Seed = 0x32A0001u;

unsigned Next()
{
	Seed = Seed * 1103515245u + 12345u;
	return Seed >> 16;
}

// The object's image after Unpack_Image of `in`.
template<class T>
Image Again(T & object, Image const & in)
{
	object.Unpack_Image(in.data());
	Image out(in.size(), 0);
	object.Pack_Image(out.data());
	return out;
}

std::string Hex(int value)
{
	char text[16];
	std::snprintf(text, sizeof text, "%#x", value);
	return text;
}

// The class's own bytes [begin, Size()) of `object` (made for the test and
// never destroyed: its pointers hold ids afterwards).
template<class Base, class T>
void Cover(char const * name, T & object, int begin, int size, std::vector<Range> const & notTaken)
{
	std::string const who = name;
	Check(who + ": Size()", object.Size() == size);
	std::vector<bool> left(static_cast<std::size_t>(size), false);
	for (Range const & range : notTaken) {
		for (int i = range.From; i < range.To; ++i) {
			left[i] = true;
		}
	}
	// What Unpack takes back: the bytes that follow the image.
	Image const high = Again(object, Image(size, 0xA5));
	Image const low = Again(object, Image(size, 0x00));
	std::string wrong;
	for (int i = begin; i < size; ++i) {
		bool const taken = high[i] != low[i];
		if (taken == left[i]) {
			wrong += " " + Hex(i) + (taken ? "(taken)" : "(left)");
		}
	}
	Check(who + ": the bytes not taken back are the listed ones:" + wrong.substr(0, 400), wrong.empty());
	// A flag reads 0xA5 as set and writes 1.
	auto const want = [&](Image const & in, int i) {
		return high[i] == 1 ? static_cast<unsigned char>(in[i] != 0) : in[i];
	};
	// Patterns of 0 and 1 (and the same flipped) come back exactly, any
	// byte with its flags as 0 or 1.
	for (int pass = 0; pass < 12; ++pass) {
		Image in(static_cast<std::size_t>(size));
		for (unsigned char & byte : in) {
			byte = pass < 8 ? static_cast<unsigned char>(Next() & 1) : static_cast<unsigned char>(Next());
		}
		for (int flip = 0; flip < (pass < 8 ? 2 : 1); ++flip) {
			if (flip != 0) {
				for (unsigned char & byte : in) {
					byte ^= 1;
				}
			}
			Image const out = Again(object, in);
			int bad = -1;
			for (int i = begin; i < size && bad < 0; ++i) {
				if (!left[i] && out[i] != want(in, i)) {
					bad = i;
				}
			}
			Check(who + ": a patterned image comes back, pass " + std::to_string(pass) + " at " + Hex(bad), bad < 0);
		}
	}
	// Below `begin`, the base's own image.
	Image mine(static_cast<std::size_t>(size), 0);
	Image base(static_cast<std::size_t>(size), 0);
	object.Pack_Image(mine.data());
	object.Base::Pack_Image(base.data());
	Check(who + ": the base's bytes", std::memcmp(mine.data(), base.data(), static_cast<std::size_t>(begin)) == 0);
}

void TestBuildingType()
{
	BuildingTypeClass & type = *new BuildingTypeClass();
	type.ArrayIndex = 17;
	type.Shape = Foundation::_3x3Refinery;
	type.TurretAnimIsVoxel = true;
	type.BarrelAnimIsVoxel = false;
	std::strcpy(type.BuildingAnim[9].Anim, "GTGCANTUR"); // the turret's animation
	type.BuildingAnim[9].Position = Point2D{-3, 4};
	type.BuildingAnim[9].PoweredSpecial = true;
	type.ToOverlay = Id<OverlayTypeClass>(0x3201);
	type.FreeUnit = Id<UnitTypeClass>(0x3202);
	type.SecretBuilding = Id<BuildingTypeClass>(0x3203);
	type.FoundationData = BuildingTypeClass::FoundationCells[9];
	type.DoorAnim = Id<SHPStruct>(0x3204);
	type.GateCloseDelay = 0.25;
	type.ExtraLight = -2;
	type.TogglePower = true;
	type.CloakRadiusInCells = 0xF0;
	type.ChargedAnimTime = 12.5f;
	type.VoxelBarrelScale = 1.5;
	std::strcpy(type.VoxelBarrelFile, "GCBARREL");
	type.VoxelBarrelOffsetToBarrelEnd = CoordStruct{5, -6, 7};
	type.NumberOfDocks = 2;
	type.DockingOffsets.SetCapacity(3);
	type.MuzzleFlash[9] = Point2D{11, -12};
	type.AddOccupy[7] = Point2D{1, 2};
	type.CrateBeneathIsMoney = true;
	std::strcpy(type.TheaterSpecificID, "GTGCANT.TEM");

	Image image(0x1798, 0);
	type.Pack_Image(image.data());
	Check("building: ArrayIndex at +0xDF8", Word(image, 0xDF8) == 17);
	Check("building: Shape at +0xEF0", Word(image, 0xEF0) == 9);
	Check("building: TurretAnimIsVoxel at +0x16C5", image[0x16C5] == 1 && image[0x16C6] == 0 && image[0x16C4] == 0);
	Check("building: the turret animation's name at +0x11B0",
		std::strcmp(reinterpret_cast<char const *>(image.data() + 0x11B0), "GTGCANTUR") == 0
		&& Word(image, 0x11B0 + 0x30) == 0xFFFFFFFDu && Word(image, 0x11B0 + 0x34) == 4 && image[0x11B0 + 0x43] == 1);
	Check("building: the swizzled pointers as ids", Word(image, 0xE54) == 0x3201 && Word(image, 0xEA0) == 0x3202
		&& Word(image, 0xEAC) == 0x3203);
	Check("building: the pointers Load makes again, written", Word(image, 0xDFC) == IdOf(BuildingTypeClass::FoundationCells[9])
		&& Word(image, 0x150C) == 0x3204);
	double delay = 0;
	std::memcpy(&delay, image.data() + 0xE28, 8);
	double scale = 0;
	std::memcpy(&scale, image.data() + 0x1728, 8);
	float charged = 0;
	std::memcpy(&charged, image.data() + 0x16E8, 4);
	Check("building: the doubles and a float", delay == 0.25 && scale == 1.5 && charged == 12.5f);
	Check("building: ExtraLight, a short at +0x1548", image[0x1548] == 0xFE && image[0x1549] == 0xFF && image[0x154A] == 1);
	Check("building: CloakRadiusInCells, a byte at +0x1707", image[0x1707] == 0xF0);
	Check("building: the barrel's file and end", std::strcmp(reinterpret_cast<char const *>(image.data() + 0x1714), "GCBARREL") == 0
		&& Word(image, 0x1754) == 5 && Word(image, 0x1758) == 0xFFFFFFFAu && Word(image, 0x175C) == 7);
	Check("building: the last muzzle and occupy cell", Word(image, 0x1588 + 9 * 8) == 11 && Word(image, 0x1664 + 7 * 8 + 4) == 2);
	Check("building: the docks' words, the vtable zero", Word(image, 0x1780) == 2 && Word(image, 0x1784) == 0
		&& Word(image, 0x1788) == IdOf(type.DockingOffsets.Items) && Word(image, 0x178C) == 3 && image[0x1790] == 1);
	Check("building: the last flag and the theater's name", image[0x1769] == 1
		&& std::strcmp(reinterpret_cast<char const *>(image.data() + 0x176A), "GTGCANT.TEM") == 0);

	BuildingTypeClass & back = *new BuildingTypeClass();
	back.FoundationData = BuildingTypeClass::FoundationCells[0];
	back.Unpack_Image(image.data());
	Check("building: back, the counts by type", back.ArrayIndex == 17 && back.GetArrayIndex() == 17);
	Check("building: back, the foundation", back.Shape == Foundation::_3x3Refinery);
	Check("building: back, the voxel turret", back.TurretAnimIsVoxel && !back.BarrelAnimIsVoxel
		&& std::strcmp(back.BuildingAnim[9].Anim, "GTGCANTUR") == 0 && back.BuildingAnim[9].Position.X == -3
		&& back.BuildingAnim[9].PoweredSpecial);
	Check("building: back, the swizzled pointers as ids", IdOf(back.ToOverlay) == 0x3201 && IdOf(back.FreeUnit) == 0x3202
		&& IdOf(back.SecretBuilding) == 0x3203);
	Check("building: back, Load's pointers left", back.FoundationData == BuildingTypeClass::FoundationCells[0]
		&& back.DoorAnim == nullptr && back.DockingOffsets.Items == nullptr && back.DockingOffsets.Capacity == 0);
	Check("building: back, the numbers", back.GateCloseDelay == 0.25 && back.ExtraLight == -2
		&& back.CloakRadiusInCells == 0xF0 && back.ChargedAnimTime == 12.5f && back.VoxelBarrelScale == 1.5
		&& back.VoxelBarrelOffsetToBarrelEnd.Y == -6 && back.MuzzleFlash[9].Y == -12 && back.NumberOfDocks == 2
		&& back.CrateBeneathIsMoney && std::strcmp(back.TheaterSpecificID, "GTGCANT.TEM") == 0);

	Cover<TechnoTypeClass>("building", *new BuildingTypeClass(), 0xDF8, 0x1798,
		{
			{0xDFC, 0xE04},   // FoundationData, Buildup: Load's
			{0xE05, 0xE08},   // padding
			{0xE24, 0xE28},   // padding before GateCloseDelay
			{0xE58, 0xE5C},   // ToTile: cleared by Load
			{0xED4, 0xED8},   // FoundationOutside: Load's
			{0x14E4, 0x14E8}, // DeployingAnim: Load's
			{0x14E9, 0x14F0}, // padding, UnderDoorAnim
			{0x14F1, 0x14F8}, // padding, Rubble
			{0x14F9, 0x1500}, // padding, RoofDeployingAnim
			{0x1501, 0x1508}, // padding, UnderRoofDoorAnim
			{0x1509, 0x1514}, // padding, DoorAnim, SpecialZOverlay (LoadArt's)
			{0x1518, 0x151C}, // BibShape
			{0x151D, 0x1520}, // padding
			{0x1553, 0x1554}, // padding
			{0x157D, 0x1580}, // padding
			{0x1585, 0x1588}, // padding
			{0x16CE, 0x16D0}, // padding
			{0x16E7, 0x16E8}, // padding
			{0x1709, 0x170C}, // padding
			{0x177D, 0x1780}, // padding
			{0x1784, 0x1794}, // DockingOffsets: made anew by Load
			{0x1794, 0x1798}, // unknown: nothing in the executable reads or writes it
		});
}

void TestInfantryType()
{
	InfantryTypeClass & type = *new InfantryTypeClass();
	type.ArrayIndex = 23;
	type.OccupyPip = 7;
	type.EliteOccupyWeapon.WeaponType = Id<WeaponTypeClass>(0x3211);
	type.EliteOccupyWeapon.FLH = CoordStruct{1, 2, -3};
	type.EliteOccupyWeapon.TurretLocked = true;
	type.Sequence = Id<SequenceStruct>(0x3212);
	type.Engineer = true;
	type.JumpJetTurn = true;
	type.DeathAnims.AddItem(Id<AnimTypeClass>(0x3213));
	Image image(0xED0, 0);
	type.Pack_Image(image.data());
	Check("infantry: ArrayIndex at +0xDF8", Word(image, 0xDF8) == 23 && Word(image, 0xE00) == 7);
	Check("infantry: the elite occupy weapon at +0xE20", Word(image, 0xE20) == 0x3211 && Word(image, 0xE28) == 2
		&& Word(image, 0xE2C) == 0xFFFFFFFDu && image[0xE38] == 1);
	Check("infantry: the sequences' pointer written", Word(image, 0xE3C) == 0x3212);
	Check("infantry: a list's words", Word(image, 0xE6C) == 0 && Word(image, 0xE70) == IdOf(type.DeathAnims.Items)
		&& Word(image, 0xE7C) == 1 && Word(image, 0xE80) == 10);
	Check("infantry: the flags", image[0xEC3] == 1 && image[0xECB] == 1 && image[0xEC4] == 0);
	InfantryTypeClass & back = *new InfantryTypeClass();
	back.Unpack_Image(image.data());
	Check("infantry: back", back.ArrayIndex == 23 && back.GetArrayIndex() == 23 && back.OccupyPip == 7
		&& IdOf(back.EliteOccupyWeapon.WeaponType) == 0x3211 && back.EliteOccupyWeapon.FLH.Z == -3
		&& back.EliteOccupyWeapon.TurretLocked && back.Engineer && back.JumpJetTurn);
	Check("infantry: back, Load's left", back.Sequence == nullptr && back.DeathAnims.Count == 0);
	type.DeathAnims.Clear();

	Cover<TechnoTypeClass>("infantry", *new InfantryTypeClass(), 0xDF8, 0xED0,
		{
			{0xE1D, 0xE20}, // the occupy weapon's padding
			{0xE39, 0xE40}, // the elite one's padding, Sequence (read anew by Load)
			{0xE50, 0xEA4}, // DeadBodies, DeathAnims, VoiceComment: made anew by Load (each with
			                // the TypeList's word at +0x18)
			{0xEAF, 0xEB0}, // padding
			{0xEB6, 0xEB8}, // padding
			{0xECC, 0xED0}, // padding
		});
}

void TestAircraftType()
{
	AircraftTypeClass & type = *new AircraftTypeClass();
	type.ArrayIndex = 5;
	type.Carryall = true;
	type.Trailer = Id<AnimTypeClass>(0x3221);
	type.SpawnDelay = 9;
	type.Fighter = true;
	Image image(0xE10, 0);
	type.Pack_Image(image.data());
	Check("aircraft: ArrayIndex at +0xDF8", Word(image, 0xDF8) == 5);
	Check("aircraft: the fields", image[0xDFC] == 1 && Word(image, 0xE00) == 0x3221 && Word(image, 0xE04) == 9
		&& image[0xE0E] == 1 && image[0xE08] == 0);
	AircraftTypeClass & back = *new AircraftTypeClass();
	back.Unpack_Image(image.data());
	Check("aircraft: back", back.ArrayIndex == 5 && back.GetArrayIndex() == 5 && back.Carryall
		&& IdOf(back.Trailer) == 0x3221 && back.SpawnDelay == 9 && back.Fighter && !back.Rotors);

	Cover<TechnoTypeClass>("aircraft", *new AircraftTypeClass(), 0xDF8, 0xE10,
		{
			{0xDFD, 0xE00}, // padding
			{0xE0F, 0xE10}, // padding
		});
}

void TestBulletType()
{
	BulletTypeClass & type = *new BulletTypeClass();
	type.Arcing = true;
	type.Inaccurate = true;
	type.Elasticity = 0.75;
	type.Trailer = Id<AnimTypeClass>(0x3231);
	type.ShrapnelWeapon = Id<WeaponTypeClass>(0x3232);
	type.AnimRate = 0xC8;
	type.Flat = true;
	Image image(0x2F8, 0);
	type.Pack_Image(image.data());
	Check("bullet: Arcing at +0x29B, Inaccurate at +0x2A2", image[0x29B] == 1 && image[0x2A2] == 1
		&& image[0x29A] == 0 && image[0x2A3] == 0);
	double elasticity = 0;
	std::memcpy(&elasticity, image.data() + 0x2C8, 8);
	Check("bullet: the fields", elasticity == 0.75 && Word(image, 0x2D8) == 0x3231 && Word(image, 0x2B4) == 0x3232
		&& image[0x2F6] == 0xC8 && image[0x2F7] == 1);
	BulletTypeClass & back = *new BulletTypeClass();
	back.Unpack_Image(image.data());
	Check("bullet: back", back.Arcing && back.Inaccurate && !back.Shadow && back.Elasticity == 0.75
		&& IdOf(back.Trailer) == 0x3231 && IdOf(back.ShrapnelWeapon) == 0x3232 && back.AnimRate == 0xC8 && back.Flat);

	Cover<ObjectTypeClass>("bullet", *new BulletTypeClass(), 0x294, 0x2F8,
		{
			{0x2AA, 0x2AC}, // padding
			{0x2C1, 0x2C8}, // padding before Elasticity
			{0x2ED, 0x2F0}, // padding
		});
}

void TestSide()
{
	SideClass & side = *new SideClass();
	side.HouseTypes.unknown_18 = 0x3241;
	side.HouseTypes.AddItem(4);
	side.HouseTypes.AddItem(6);
	Image image(0xB4, 0);
	side.Pack_Image(image.data());
	Check("side: the word at +0xB0", Word(image, 0xB0) == 0x3241);
	Check("side: the house list's words", Word(image, 0x98) == 0 && Word(image, 0x9C) == IdOf(side.HouseTypes.Items)
		&& Word(image, 0xA8) == 2 && Word(image, 0xAC) == 10);
	SideClass & back = *new SideClass();
	back.Unpack_Image(image.data());
	Check("side: back", back.HouseTypes.unknown_18 == 0x3241 && back.HouseTypes.Count == 0);
	side.HouseTypes.Clear();

	Cover<AbstractTypeClass>("side", *new SideClass(), 0x98, 0xB4,
		{
			{0x98, 0xB0}, // HouseTypes: made anew by Load
		});
}

void TestVoxelAnim()
{
	VoxelAnimClass & piece = *new VoxelAnimClass();
	piece.Bounce.Gravity = 3.0;
	piece.Bounce.AngularVelocity.W = 0.5f;
	piece.Type = Id<VoxelAnimTypeClass>(0x3251);
	piece.OwnerHouse = Id<HouseClass>(0x3252);
	piece.TimeToDie = true;
	piece.Audio4.Stamp = 0x3253;
	piece.Audio4.Unused = 0x3254;
	piece.Invisible = true;
	piece.Duration = 44;
	Image image(0x148, 0);
	piece.Pack_Image(image.data());
	double gravity = 0;
	std::memcpy(&gravity, image.data() + 0xB8, 8);
	float spin = 0;
	std::memcpy(&spin, image.data() + 0xF0 + 0xC, 4);
	Check("voxel anim: the tumble", gravity == 3.0 && spin == 0.5f);
	Check("voxel anim: Duration at +0x140", Word(image, 0x140) == 44 && image[0x13C] == 1 && image[0x110] == 1);
	Check("voxel anim: the type and owner as ids", Word(image, 0x104) == 0x3251 && Word(image, 0x10C) == 0x3252);
	Check("voxel anim: a sound handle's words", Word(image, 0x128 + 4) == 0x3253 && Word(image, 0x128 + 0x10) == 0x3254
		&& Word(image, 0x128 + 0xC) == IdOf(piece.Audio4.AudioIndex));
	VoxelAnimClass & back = *new VoxelAnimClass();
	back.Unpack_Image(image.data());
	Check("voxel anim: back", back.Bounce.Gravity == 3.0 && back.Bounce.AngularVelocity.W == 0.5f
		&& IdOf(back.Type) == 0x3251 && IdOf(back.OwnerHouse) == 0x3252 && back.TimeToDie && back.Invisible
		&& back.Duration == 44);
	Check("voxel anim: back, of the handle the last word", back.Audio4.Unused == 0x3254 && back.Audio4.Stamp == 0);

	Cover<ObjectClass>("voxel anim", *new VoxelAnimClass(), 0xAC, 0x148,
		{
			{0xAC, 0xB0},   // padding (the tumble's doubles)
			{0x111, 0x114}, // padding
			{0x114, 0x124}, // Audio3 but its last word: made again by Load
			{0x128, 0x138}, // Audio4 likewise
			{0x13D, 0x140}, // padding
			{0x144, 0x148}, // padding (the object's eight-byte size)
		});
}

void TestWave()
{
	WaveClass & wave = *new WaveClass();
	wave.Type = WaveType::Magnetron;
	wave.Target = Id<AbstractClass>(0x3261);
	wave.Owner = Id<TechnoClass>(0x3262);
	wave.LaserEC = 154;
	wave.MatrixScale2 = 2.5;
	wave.MagPoints[3] = Point2D{-7, 8};
	wave.PointData_Pointer = wave.MagPoints;
	wave.Facing.DesiredFacing.Raw = 0x4000;
	wave.Facing.RotationTimer.Clock = 31;
	wave.ColorData[13] = 99;
	wave.Cells.AddItem(Id<CellClass>(0x3263));
	Image image(0x240, 0);
	wave.Pack_Image(image.data());
	Check("wave: Type at +0xB0", Word(image, 0xB0) == static_cast<unsigned>(WaveType::Magnetron));
	Check("wave: the target and owner as ids", Word(image, 0xAC) == 0x3261 && Word(image, 0x1D4) == 0x3262);
	double scale = 0;
	std::memcpy(&scale, image.data() + 0x140, 8);
	Check("wave: the fields", Word(image, 0x1D0) == 154 && scale == 2.5 && Word(image, 0x180 + 3 * 8) == 0xFFFFFFF9u
		&& Word(image, 0x1D8) == 0x4000 && Word(image, 0x1E4) == 31 && Word(image, 0x208 + 13 * 4) == 99);
	Check("wave: the point pointer and the cells' words", Word(image, 0x14C) == IdOf(wave.MagPoints)
		&& Word(image, 0x1F4) == IdOf(wave.Cells.Items) && Word(image, 0x200) == 1);
	WaveClass & back = *new WaveClass();
	back.Unpack_Image(image.data());
	Check("wave: back", back.Type == WaveType::Magnetron && IdOf(back.Target) == 0x3261 && IdOf(back.Owner) == 0x3262
		&& back.LaserEC == 154 && back.MatrixScale2 == 2.5 && back.MagPoints[3].X == -7
		&& back.Facing.DesiredFacing.Raw == 0x4000 && back.Facing.RotationTimer.Clock == 31 && back.ColorData[13] == 99);
	Check("wave: back, Load's left", back.PointData_Pointer == nullptr && back.Cells.Count == 0);
	wave.Cells.Clear();

	Cover<ObjectClass>("wave", *new WaveClass(), 0xAC, 0x240,
		{
			{0x14C, 0x150}, // PointData_Pointer: set again by Load
			{0x1A8, 0x1AC}, // PointData2_Pointer: cleared by Load
			{0x1F0, 0x208}, // Cells: made anew by Load
		});
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestBuildingType();
	TestInfantryType();
	TestAircraftType();
	TestBulletType();
	TestSide();
	TestVoxelAnim();
	TestWave();
	if (failures == 0) {
		std::printf("w32a_typeimages: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}

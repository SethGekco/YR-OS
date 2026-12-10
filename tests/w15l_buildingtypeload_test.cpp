// BuildingTypeClass's loading path (wave 15b, lower range): the two
// foundation tables the start-up list builds, the no-init constructor, the
// voxel turret and barrel loader, the art loader and Load. Expected values
// by hand from the disassembly of each function; the foundation lists'
// lengths from a small Python model of the initializers' stores
// (/tmp/w15l/w15l_foundations.py), the cells checked here by hand. The
// shape, .VXL and .HVA files are written into the working directory (the
// .VXL and .HVA as w15u_technotypeload_test writes them: one palette, one
// section, no voxel bytes; a motion of one frame translating by (1, 2, 3))
// and removed at the end; each name is used once, since the archives'
// cache (MixFileClass::Retrieve) keeps what it read.
// VERIFIES 0x45B1B0
// VERIFIES 0x45B1C0
// VERIFIES 0x45C2F0
// VERIFIES 0x45C300
// VERIFIES 0x45E520
// VERIFIES 0x45FA90
// VERIFIES 0x45F230
// VERIFIES 0x465010
#include "buildingtype/buildingtypeclass.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "w12a_typerules.h"

#include <cstdint>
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

// A voxel file with one 2 x 2 x 2 section and the HVA multiplier given; a
// failing one promises a section and stops after the header.
void WriteVxl(char const * name, float multiplier, bool fail = false)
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
		bytes.push_back(2);
		bytes.push_back(2);
		bytes.push_back(2);
		bytes.push_back(2);
	}
	WriteBytes(name, bytes);
}

// A shape file: kind 0, width 5, height 6, the frames given, then a mark
// byte telling the files apart.
void WriteShp(char const * name, short frames, unsigned char mark)
{
	std::vector<unsigned char> bytes = {0, 0, 5, 0, 6, 0, static_cast<unsigned char>(frames & 0xFF),
		static_cast<unsigned char>(frames >> 8), mark};
	WriteBytes(name, bytes);
}

// Which file a fetched shape came from: a ".SHP" comes back from the
// archives' cache as a reference to its file (Type -1, the name as asked
// for); another file as its bytes, told apart by the mark byte.
std::string Which(SHPStruct const * shape)
{
	if (shape == nullptr) {
		return "";
	}
	if (shape->Type == -1) {
		char const * const name = static_cast<SHPReference const *>(shape)->Filename;
		return name == nullptr ? "?" : name;
	}
	return "mark " + std::to_string(reinterpret_cast<unsigned char const *>(shape)[8]);
}

// The translation of a part's motion (frame 0, section 0) is (x, y, z).
bool Moved(VoxelStruct const & part, float x, float y, float z)
{
	if (part.HVA == nullptr || part.HVA->Matrixes == nullptr) {
		return false;
	}
	Matrix3D const & m = part.HVA->Matrixes[0];
	return m.row[0][3] == x && m.row[1][3] == y && m.row[2][3] == z;
}

bool Loaded(VoxelStruct const & part)
{
	return part.VXL != nullptr && part.VXL->IsLoaded() && part.HVA != nullptr && !part.HVA->LoadedFailed;
}

// A stream that keeps what is written and reads it back in order; reads
// past the end succeed with nothing read. The read numbered FailReadAt
// (from 1) and every later one fail.
struct Tape : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (FailReadAt != 0 && ++Reads >= FailReadAt) {
			return static_cast<long>(0x80004005u);
		}
		if (FailReadAt == 0) {
			++Reads;
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Reads = 0;
	int FailReadAt = 0;
};

long const Failed = static_cast<long>(0x80004005u);

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

// The swizzle requests made since `from`, by saved id.
std::vector<unsigned> Requests(int from)
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = from; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// The cells of a list before its end, (0x7FFF, 0x7FFF); -1 when there is
// no end in the 30 cells or a cell after it is not zero.
int Length(CellStruct const (&list)[30])
{
	for (int i = 0; i < 30; ++i) {
		if (Is(list[i], 0x7FFF, 0x7FFF)) {
			for (int j = i + 1; j < 30; ++j) {
				if (!Is(list[j], 0, 0)) {
					return -1;
				}
			}
			return i;
		}
	}
	return -1;
}

void TestFoundationTables()
{
	// The lengths of the 22 lists (the Python model of the stores).
	int const cells[22] = {1, 2, 2, 4, 6, 6, 9, 15, 8, 8, 3, 3, 12, 4, 5, 12, 10, 15, 16, 12, 24, 0};
	int const around[22] = {8, 10, 10, 12, 14, 14, 16, 20, 16, 1, 12, 12, 16, 14, 16, 18, 16, 20, 22, 16, 1, 0};
	bool lengths = true;
	for (int i = 0; i < 22; ++i) {
		lengths = lengths && Length(BuildingTypeClass::FoundationCells[i]) == cells[i]
			&& Length(BuildingTypeClass::FoundationOutsideCells[i]) == around[i];
	}
	Check("foundations: every list's length, zeros after its end", lengths);
	CellStruct const (&twoByTwo)[30] = BuildingTypeClass::FoundationCells[3];
	Check("foundations: 2x2 by rows", Is(twoByTwo[0], 0, 0) && Is(twoByTwo[1], 1, 0) && Is(twoByTwo[2], 0, 1)
		&& Is(twoByTwo[3], 1, 1));
	CellStruct const (&refinery)[30] = BuildingTypeClass::FoundationCells[9];
	Check("foundations: the refinery has no (2, 1)", Is(refinery[4], 1, 1) && Is(refinery[5], 0, 2)
		&& Is(refinery[7], 2, 2));
	CellStruct const (&sixByFour)[30] = BuildingTypeClass::FoundationCells[20];
	Check("foundations: 6x4 ends at (5, 3)", Is(sixByFour[23], 5, 3));
	CellStruct const (&ring)[30] = BuildingTypeClass::FoundationOutsideCells[0];
	Check("around: 1x1 from below, the top row last", Is(ring[0], 0, 1) && Is(ring[1], -1, 1) && Is(ring[2], 1, 1)
		&& Is(ring[3], -1, 0) && Is(ring[4], 1, 0) && Is(ring[5], 0, -1) && Is(ring[6], -1, -1) && Is(ring[7], 1, -1));
	Check("around: the refinery's one cell (0, 0)", Is(BuildingTypeClass::FoundationOutsideCells[9][0], 0, 0));
	Check("around: the 6x4's one cell (2, -1)", Is(BuildingTypeClass::FoundationOutsideCells[20][0], 2, -1));
	Check("around: 4x3 is the 3x3 list", std::memcmp(BuildingTypeClass::FoundationOutsideCells[12],
		BuildingTypeClass::FoundationOutsideCells[6], sizeof(CellStruct) * 30) == 0);
	CellStruct const (&fourByFour)[30] = BuildingTypeClass::FoundationOutsideCells[18];
	Check("around: 4x4 has (-1, 4) twice", Is(fourByFour[6], -1, 4) && Is(fourByFour[16], -1, 4)
		&& Is(fourByFour[11], 4, 4) && Is(fourByFour[21], 4, 4));
}

void TestConstructNoInit()
{
	BuildingTypeClass type;
	type.Buildup = Fake<SHPStruct>(0x99);
	type.DockingOffsets.SetCapacity(3);
	CoordStruct * const block = type.DockingOffsets.Items;
	Check("no-init: not in Array before", TechnoTypeClass::Array.FindItemIndex(&type) < 0);
	type.ConstructNoInit();
	Check("no-init: Buildup cleared", type.Buildup == nullptr);
	Check("no-init: the docks made again empty", type.DockingOffsets.Items == nullptr
		&& type.DockingOffsets.Capacity == 0 && type.DockingOffsets.IsInitialized && !type.DockingOffsets.IsAllocated);
	Check("no-init: TechnoTypeClass's part (into Array)", TechnoTypeClass::Array.FindItemIndex(&type) >= 0);
	::operator delete(block); // dropped, not freed, by the constructor
}

void TestVoxels()
{
	// Neither flag: nothing, though the files exist.
	WriteVxl("W15LKTURZ.VXL", 2.0f);
	WriteHva("W15LKTURZ.HVA");
	WriteVxl("W15LKBARL.VXL", 3.0f);
	WriteHva("W15LKBARL.HVA");
	BuildingTypeClass none;
	std::strcpy(none.BuildingAnim[9].Anim, "W15LKTURZ");
	none.LoadTurretBarrelVoxels();
	Check("voxels: neither flag, nothing", none.TurretVoxel.VXL == nullptr && none.BarrelVoxel.VXL == nullptr);

	// The turret from the animation's name, scaled by 2; the barrel's name
	// "BARL" over "TUR", the "Z" after it lost; scaled by 3.
	BuildingTypeClass both;
	both.TurretAnimIsVoxel = true;
	std::strcpy(both.BuildingAnim[9].Anim, "W15LKTURZ");
	both.LoadTurretBarrelVoxels();
	Check("voxels: the turret", Loaded(both.TurretVoxel) && Moved(both.TurretVoxel, 2, 4, 6));
	Check("voxels: the barrel BARL", Loaded(both.BarrelVoxel) && Moved(both.BarrelVoxel, 3, 6, 9));
	Check("voxels: the animation's name left alone", std::strcmp(both.BuildingAnim[9].Anim, "W15LKTURZ") == 0);
	// Again: the old parts deleted, new ones made.
	VoxLib * const oldBody = both.TurretVoxel.VXL;
	both.LoadTurretBarrelVoxels();
	Check("voxels: made again", Loaded(both.TurretVoxel) && both.TurretVoxel.VXL != nullptr && oldBody != nullptr);

	// Upper-cased from the fifth character on: the body under that
	// spelling, the turret's motion under the name's own, the barrel's
	// both under the upper-cased name.
	WriteVxl("w15lMTUR.VXL", 2.0f);
	WriteHva("w15lmtur.HVA");
	WriteVxl("w15lMBARL.VXL", 3.0f);
	WriteHva("w15lMBARL.HVA");
	BuildingTypeClass lower;
	lower.TurretAnimIsVoxel = true;
	std::strcpy(lower.BuildingAnim[9].Anim, "w15lmtur");
	lower.LoadTurretBarrelVoxels();
	Check("voxels: lower case, the turret", Loaded(lower.TurretVoxel) && Moved(lower.TurretVoxel, 2, 4, 6));
	Check("voxels: lower case, the barrel", Loaded(lower.BarrelVoxel) && Moved(lower.BarrelVoxel, 3, 6, 9));

	// "TUR" in the first four characters is not seen: no turret, and the
	// barrel is the turret animation's own file.
	WriteVxl("TURW15LX.VXL", 5.0f);
	WriteHva("TURW15LX.HVA");
	BuildingTypeClass early;
	early.TurretAnimIsVoxel = true;
	std::strcpy(early.BuildingAnim[9].Anim, "TURW15LX");
	early.LoadTurretBarrelVoxels();
	Check("voxels: TUR too early, no turret", early.TurretVoxel.VXL == nullptr && early.TurretVoxel.HVA == nullptr);
	Check("voxels: the barrel from the turret's file", Loaded(early.BarrelVoxel) && Moved(early.BarrelVoxel, 5, 10, 15));

	// Without "TUR" a barrel voxel type reads VoxelBarrelFile.
	WriteVxl("W15LVBF.VXL", 1.0f);
	WriteHva("W15LVBF.HVA");
	BuildingTypeClass barrel;
	barrel.BarrelAnimIsVoxel = true;
	std::strcpy(barrel.BuildingAnim[9].Anim, "W15LNONE");
	std::strcpy(barrel.VoxelBarrelFile, "W15LVBF");
	barrel.LoadTurretBarrelVoxels();
	Check("voxels: VoxelBarrelFile", barrel.TurretVoxel.VXL == nullptr && Loaded(barrel.BarrelVoxel)
		&& Moved(barrel.BarrelVoxel, 1, 2, 3));

	// A body that does not load: replaced all the same, the motion made
	// and left unscaled with the fixes (TurretVoxelBodyUnread: the
	// executable reads the empty body, a fault). No barrel file: the
	// barrel part is left as it was.
	if constexpr (Fixes::Enabled) {
		WriteVxl("W15LFTUR.VXL", 4.0f, true);
		WriteHva("W15LFTUR.HVA");
		BuildingTypeClass failing;
		failing.TurretAnimIsVoxel = true;
		std::strcpy(failing.BuildingAnim[9].Anim, "W15LFTUR");
		failing.TurretVoxel.VXL = new VoxLib();
		failing.TurretVoxel.HVA = new MotLib();
		failing.LoadTurretBarrelVoxels();
		Check("voxels: a failed body", failing.TurretVoxel.VXL != nullptr && !failing.TurretVoxel.VXL->IsLoaded());
		Check("voxels: its motion unscaled", Moved(failing.TurretVoxel, 1, 2, 3));
		Check("voxels: no barrel file, none", failing.BarrelVoxel.VXL == nullptr && failing.BarrelVoxel.HVA == nullptr);
	}

	// No turret file: the turret part stays, the barrel is still tried.
	WriteVxl("W15LGBARL.VXL", 2.0f);
	WriteHva("W15LGBARL.HVA");
	BuildingTypeClass missing;
	missing.TurretAnimIsVoxel = true;
	std::strcpy(missing.BuildingAnim[9].Anim, "W15LGTUR");
	missing.LoadTurretBarrelVoxels();
	Check("voxels: no turret file, none", missing.TurretVoxel.VXL == nullptr);
	Check("voxels: the barrel all the same", Loaded(missing.BarrelVoxel) && Moved(missing.BarrelVoxel, 2, 4, 6));
}

void TestArt()
{
	CCINIClass & art = CCINIClass::INI_Art;
	RulesClass::Instance->BuildupTime = 0.0625;

	// Snow (1, letter A): every key once.
	art.WriteString("W15LART1", "DeployingAnim", "GTW15LD1");
	art.WriteString("W15LART1", "RoofDeployingAnim", "GTW15LR1");
	art.WriteString("W15LART1", "DoorAnim", "NTW15LO1");
	art.WriteString("W15LART1", "UnderDoorAnim", "YTW15LU1");
	art.WriteString("W15LART1", "Rubble", "CTW15LQ1");
	art.WriteString("W15LART1", "UnderRoofDoorAnim", "W15LV1");
	art.WriteString("W15LART1", "SpecialZOverlay", "W15LZ1");
	art.WriteString("W15LART1", "BibShape", "CTW15LB1");
	WriteShp("YAW15LBU.SHP", 8, 1);  // the build-up, the theater's
	WriteShp("GAW15LD1.SHP", 1, 2);  // deploying, the theater's
	WriteShp("GGW15LR1.SHP", 1, 3);  // roof deploying, the generic only
	WriteShp("NAW15LO1.SHP", 1, 4);  // door
	WriteShp("YGW15LU1.SHP", 1, 5);  // under door, the generic only
	WriteShp("CAW15LQ1.SHP", 1, 6);  // rubble
	WriteShp("WG5LV1.SHP", 1, 7);    // under roof door: the generic letter is set anyway
	WriteShp("CAW15LB1.SHP", 1, 8);  // bib
	WriteShp("W15LART1.SHP", 1, 9);  // the shape: no letter for a W
	BuildingTypeClass type;
	std::strcpy(type.ImageFile, "W15LART1");
	std::strcpy(type.BuildupFile, "YTW15LBU");
	type.Rubble = static_cast<SHPStruct *>(::operator new(4)); // freed first
	type.RubbleLoaded = true;
	type.TurretAnimIsVoxel = true;
	std::strcpy(type.BuildingAnim[9].Anim, "W15LATUR");
	WriteVxl("W15LATUR.VXL", 1.0f);
	WriteHva("W15LATUR.HVA");
	type.LoadArt(1);
	Check("art: the build-up from the archives, not owned", Which(type.Buildup) == "YAW15LBU.SHP" && !type.BuildupLoaded);
	// 8 frames: 4 of build-up; 0.0625 * 900 / 4 = 14.0625: 14 each.
	Check("art: the build-up's frames", type.BuildingAnimFrame[0].Start == 0 && type.BuildingAnimFrame[0].Count == 4
		&& type.BuildingAnimFrame[0].Duration == 14);
	Check("art: deploying", Which(type.DeployingAnim) == "GAW15LD1.SHP" && !type.DeployingAnimLoaded);
	Check("art: roof deploying, generic", Which(type.RoofDeployingAnim) == "GGW15LR1.SHP");
	Check("art: door", Which(type.DoorAnim) == "NAW15LO1.SHP");
	Check("art: under door, generic", Which(type.UnderDoorAnim) == "YGW15LU1.SHP");
	Check("art: rubble", Which(type.Rubble) == "CAW15LQ1.SHP" && !type.RubbleLoaded);
	Check("art: under roof door", Which(type.UnderRoofDoorAnim) == "WG5LV1.SHP");
	Check("art: no special Z overlay file", type.SpecialZOverlay == nullptr);
	Check("art: bib", Which(type.BibShape) == "CAW15LB1.SHP");
	Check("art: the shape", Which(type.Image) == "W15LART1.SHP" && std::strcmp(type.TheaterSpecificID, "W15LART1.SHP") == 0);
	Check("art: the voxels last", Loaded(type.TurretVoxel));

	// The generic roof file's ownership lands in DeployingAnimLoaded (kept
	// quirk; the archives' copy is not owned, so it is cleared); found
	// under the theater's name, it does not.
	art.WriteString("W15LART2", "RoofDeployingAnim", "GTW15LR2");
	WriteShp("GGW15LR2.SHP", 1, 10);
	BuildingTypeClass roof;
	std::strcpy(roof.ImageFile, "W15LART2");
	roof.DemandLoadBuildup = true;
	std::strcpy(roof.BuildupFile, "YTW15LBU"); // read on demand: left alone
	roof.DeployingAnimLoaded = true;
	roof.RoofDeployingAnimLoaded = true;
	roof.Rubble = Fake<SHPStruct>(0x44); // not the type's own: kept
	roof.LoadArt(1);
	Check("art: generic roof, DeployingAnimLoaded cleared", Which(roof.RoofDeployingAnim) == "GGW15LR2.SHP"
		&& !roof.DeployingAnimLoaded && !roof.RoofDeployingAnimLoaded);
	Check("art: demand loaded build-up untouched", roof.Buildup == nullptr);
	Check("art: rubble not owned, kept", roof.Rubble == Fake<SHPStruct>(0x44));
	roof.Rubble = nullptr;
	art.WriteString("W15LART3", "RoofDeployingAnim", "GTW15LR3");
	WriteShp("GAW15LR3.SHP", 1, 11);
	BuildingTypeClass roof2;
	std::strcpy(roof2.ImageFile, "W15LART3");
	roof2.DeployingAnimLoaded = true;
	roof2.LoadArt(1);
	Check("art: theater roof, DeployingAnimLoaded kept", Which(roof2.RoofDeployingAnim) == "GAW15LR3.SHP" && roof2.DeployingAnimLoaded);
	roof2.DeployingAnimLoaded = false;

	// No Rubble key: the owned rubble freed all the same.
	BuildingTypeClass rubble;
	std::strcpy(rubble.ImageFile, "W15LART4");
	rubble.Rubble = static_cast<SHPStruct *>(::operator new(4));
	rubble.RubbleLoaded = true;
	rubble.LoadArt(1);
	Check("art: owned rubble freed without a key", rubble.Rubble == nullptr && !rubble.RubbleLoaded);

	// A Theater type: the Image key with the theater's extension, the
	// theater's letter, else the generic name, which TheaterSpecificID
	// then holds.
	art.WriteString("W15LART5", "Image", "GTW15LI5");
	WriteShp("GGW15LI5.SNO", 1, 12);
	BuildingTypeClass theater;
	std::strcpy(theater.ImageFile, "W15LART5");
	theater.Theater = true;
	theater.LoadArt(1);
	Check("art: theater image, generic", Which(theater.Image) == "mark 12"
		&& std::strcmp(theater.TheaterSpecificID, "GGW15LI5.SNO") == 0);

	// No theater (-1): ".SHP" and no letter; demand loading fetches
	// nothing but names the file.
	art.WriteString("W15LART6", "Image", "GTW15LI6");
	BuildingTypeClass demand;
	std::strcpy(demand.ImageFile, "W15LART6");
	demand.Theater = true;
	demand.DemandLoad = true;
	demand.LoadArt(-1);
	Check("art: no theater, demand loaded", demand.Image == nullptr
		&& std::strcmp(demand.TheaterSpecificID, "GTW15LI6.SHP") == 0);
}

void TestLoad()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	scenario.Theater = 0;
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("W15LLIMG", "BibShape", "W15LLB");
	WriteShp("W15LLB.SHP", 1, 20);

	BuildingTypeClass saver("W15LBSAV");
	std::strcpy(saver.ImageFile, "W15LLIMG");
	saver.DockingOffsets.SetCapacity(2);
	saver.DockingOffsets.Items[0] = CoordStruct{1, 2, 3};
	saver.DockingOffsets.Items[1] = CoordStruct{-4, 5, -6};
	// Fields the image carries (wave 32a): the shape, and the pointers as
	// their ids.
	saver.Shape = Foundation::_3x3Refinery;
	saver.ToOverlay = Fake<OverlayTypeClass>(0x5100);
	saver.FreeUnit = Fake<UnitTypeClass>(0x5104);
	saver.SecretInfantry = Fake<InfantryTypeClass>(0x5108);
	saver.SecretUnit = Fake<UnitTypeClass>(0x510C);
	saver.SecretBuilding = Fake<BuildingTypeClass>(0x5110);
	Tape tape;
	Check("save: 0", saver.Save(&tape, 0) == 0);
	saver.ToOverlay = nullptr;
	saver.FreeUnit = nullptr;
	saver.SecretInfantry = nullptr;
	saver.SecretUnit = nullptr;
	saver.SecretBuilding = nullptr;

	ClearSwizzles();
	BuildingTypeClass * const loader = new BuildingTypeClass();
	loader->FreeBuildup = true;
	loader->Buildup = static_cast<SHPStruct *>(::operator new(4)); // freed first
	loader->BibShape = static_cast<SHPStruct *>(::operator new(4));
	loader->BibShapeLoaded = true;
	loader->ToTile = Fake<IsometricTileTypeClass>(0x77);
	Check("load: 0", loader->Load(&tape) == 0);
	int const reads = tape.Reads;
	Check("load: the docks", loader->DockingOffsets.Capacity == 2 && loader->DockingOffsets.Items[0].X == 1
		&& loader->DockingOffsets.Items[0].Z == 3 && loader->DockingOffsets.Items[1].X == -4
		&& loader->DockingOffsets.Items[1].Y == 5 && loader->DockingOffsets.Items[1].Z == -6);
	Check("load: the foundation lists of the shape", loader->FoundationData == BuildingTypeClass::FoundationCells[9]
		&& loader->FoundationOutside == BuildingTypeClass::FoundationOutsideCells[9]);
	Check("load: ToTile cleared", loader->ToTile == nullptr);
	std::vector<unsigned> const requests = Requests(0);
	Check("load: the five swizzles last, in order", requests.size() >= 5
		&& std::vector<unsigned>(requests.end() - 5, requests.end())
			== std::vector<unsigned>{0x5100, 0x5104, 0x5108, 0x510C, 0x5110});
	Check("load: the shapes cleared, the art read after", loader->Buildup == nullptr && Which(loader->BibShape) == "W15LLB.SHP"
		&& !loader->BibShapeLoaded && loader->DeployingAnim == nullptr && loader->Rubble == nullptr);
	// No shape file: the generic name is the last one tried.
	Check("load: the shape's name", std::strcmp(loader->TheaterSpecificID, "WG5LLIMG.SHP") == 0
		&& loader->Image == nullptr);
	Check("load: in Array", TechnoTypeClass::Array.FindItemIndex(loader) >= 0);
	ClearSwizzles();

	// The last offset's read fails: its answer, the first offset in.
	Tape last;
	last.Bytes = tape.Bytes;
	last.FailReadAt = reads;
	BuildingTypeClass * const short1 = new BuildingTypeClass();
	short1->BibShape = Fake<SHPStruct>(0x66); // not owned: kept
	Check("load: the last read's failure", short1->Load(&last) == Failed);
	Check("load: one offset in", short1->DockingOffsets.Capacity == 2 && short1->DockingOffsets.Items[0].Y == 2);
	Check("load: nothing after it", short1->BibShape == Fake<SHPStruct>(0x66) && short1->FoundationData == nullptr);
	short1->BibShape = nullptr;
	ClearSwizzles();

	// The count's read fails: the docks are not made again.
	Tape count;
	count.Bytes = tape.Bytes;
	count.FailReadAt = reads - 2;
	BuildingTypeClass * const short2 = new BuildingTypeClass();
	Check("load: the count's failure", short2->Load(&count) == Failed);
	Check("load: no docks", short2->DockingOffsets.Items == nullptr && short2->DockingOffsets.Capacity == 0);
	Check("load: the no-init constructor ran", TechnoTypeClass::Array.FindItemIndex(short2) >= 0);
	ClearSwizzles();

	// The first read fails: TechnoTypeClass's answer, the owned shapes
	// already freed, the no-init constructor not run.
	Tape broken;
	broken.Bytes = tape.Bytes;
	broken.FailReadAt = 1;
	BuildingTypeClass * const refused = new BuildingTypeClass();
	refused->DeployingAnim = static_cast<SHPStruct *>(::operator new(4));
	refused->DeployingAnimLoaded = true;
	refused->Buildup = Fake<SHPStruct>(0x88); // FreeBuildup clear: kept
	Check("load: the part's failure", refused->Load(&broken) == Failed);
	Check("load: owned shapes freed first", refused->DeployingAnim == nullptr && !refused->DeployingAnimLoaded);
	Check("load: the build-up kept without FreeBuildup", refused->Buildup == Fake<SHPStruct>(0x88));
	Check("load: not into Array", TechnoTypeClass::Array.FindItemIndex(refused) < 0);
	refused->Buildup = nullptr;
	ClearSwizzles();
	// The loaded types stay to the end of the run (as the game's do).
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestFoundationTables();
	TestConstructNoInit();
	TestVoxels();
	TestArt();
	TestLoad();
	for (std::string const & name : Written) {
		std::remove(name.c_str());
	}
	if (failures == 0) {
		std::printf("w15l_buildingtypeload: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}

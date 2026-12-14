// BuildingTypeClass: the loading path (Load and the no-init constructor) and
// the two art loaders it and the INI reader run (wave 15b, lower range).
#include "buildingtype/buildingtypeclass.h"

#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/motlib.h"
#include "graphics/shpstruct.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "object/imagename.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "theater/theater.h"

#include <cstring>
#include <new>

namespace {

// _makepath(name, null, null, file, extension) (0x7C9FF0): the file name,
// a dot unless the extension begins with one, the extension. The names
// here are far shorter than the buffers.
void MakeName(char * name, char const * file, char const * extension)
{
	std::strcpy(name, file);
	if (extension[0] != '.') {
		std::strcat(name, ".");
	}
	std::strcat(name, extension);
}

// _strupr (0x7DCFC4) in place, the ASCII fold; answers `text`.
char * Upper(char * text)
{
	for (char * p = text; *p != '\0'; ++p) {
		if (*p >= 'a' && *p <= 'z') {
			*p = static_cast<char>(*p - ('a' - 'A'));
		}
	}
	return text;
}

// strstr(_strupr(text), _strupr("TUR")) (0x7CA4B0; 0x8194A8): the
// original upper-cases its "TUR" in place too, which changes nothing.
char * FindTurret(char * text)
{
	return std::strstr(Upper(text), "TUR");
}

// One voxel part as 0x45FA90 loads it twice in line: nothing unless the
// body's file `bodyPath` exists (CCFileClass 0x4739F0, Exists 0x473C50);
// then the old body deleted (0x755D10, then the block) and a new one made
// from the file (0x1C bytes from 0x7C8E17; 0x755CD0 with false), the old
// motion deleted (0x5BD5A0) and a new one made from `name`'s ".HVA"
// (0x8194A0; 0x10 bytes, 0x5BD570), whether the body loaded or not; a
// motion that loaded is scaled by the body's first section (0x7564B0, its
// HVAMultiplier +0x0C; 0x5BD730), read without looking at the body.
// (Defined after LoadTurretBarrelVoxels, the function its fix is listed
// under.)
void LoadVoxelPart(VoxelStruct & part, char const * bodyPath, char const * name);

// Frees `shape` when the type loaded it itself (`loaded`), as each block of
// 0x45F230 and 0x465010 does in line (0x7C8B3D).
void FreeOwned(SHPStruct *& shape, bool & loaded)
{
	if (loaded && shape != nullptr) {
		::operator delete(static_cast<void *>(shape));
		shape = nullptr;
		loaded = false;
	}
}

// The art INI's `key` under `section` (ReadString 0x528A10 on the object
// at 0x887180, the empty default 0x889F64, 0x40 bytes) as a shape file's
// name for `theater` into `name`: the value, ".SHP" (0x81834C), the
// theater's letter (0x5F96B0). False, `name` untouched, for an empty value.
bool ArtShapeName(char * name, char const * section, char const * key, int theater)
{
	char value[0x40];
	CCINIClass::INI_Art.ReadString(section, key, "", value, sizeof value);
	if (value[0] == '\0') { // strlen inlined
		return false;
	}
	MakeName(name, value, ".SHP");
	ImageName_SetTheaterLetter(name, theater);
	return true;
}

SHPStruct * Fetch(char const * name)
{
	return static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0, DL clear
}

SHPStruct * FetchOwned(char const * name, bool & loaded)
{
	return static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, loaded)); // 0x4A38D0
}

} // namespace

// gamemd 0x45E520 BuildingTypeClass::BuildingTypeClass(noinit_t)
void BuildingTypeClass::ConstructNoInit()
{
	TechnoTypeClass::ConstructNoInit(); // 0x711840
	Buildup = nullptr; // +0xE00
	// VectorClass<CoordStruct>'s no-init constructor in line (vtable
	// 0x7E4638): the block the saving process had is dropped, not freed.
	DockingOffsets.Items = nullptr;      // +0x1788
	DockingOffsets.Capacity = 0;         // +0x178C
	DockingOffsets.IsInitialized = true; // +0x1790
	DockingOffsets.IsAllocated = false;  // +0x1791
	// (Then the four vtable words: 0x7E4570, 0x7E4554, 0x7E454C, 0x7E4544.)
}

// gamemd 0x45FA90 BuildingTypeClass::LoadTurretBarrelVoxels() (?)
void BuildingTypeClass::LoadTurretBarrelVoxels()
{
	if (!TurretAnimIsVoxel && !BarrelAnimIsVoxel) { // +0x16C5, +0x16C6
		return;
	}
	// The turret animation's name (BuildingAnim[Turret], +0x11B0), always
	// ended within its 0x10 bytes by the INI reader.
	char name[0x80];
	std::strcpy(name, BuildingAnim[9].Anim);
	char path[0x100];
	MakeName(path, name, ".VXL"); // 0x8194AC
	// Quirk: the search starts at the fifth character of the path, which
	// is upper-cased from there in place; the body is read under that
	// spelling, the motion under the name's own.
	if (FindTurret(path + 4) != nullptr) {
		LoadVoxelPart(TurretVoxel, path, name); // +0xB8, +0xBC
		// "BARL" and its terminator over "TUR" (from the fifth character,
		// upper-cased again): what followed "TUR" is lost.
		char * const turret = FindTurret(name + 4);
		if (turret != nullptr) {
			std::memcpy(turret, "BARL", 5);
		}
	} else if (BarrelAnimIsVoxel) {
		// strncpy of 0x80 characters (0x7C91D0) from VoxelBarrelFile
		// (+0x1714, ended within its 0x14 bytes): the name, then zeros.
		std::memset(name, 0, sizeof name);
		std::memcpy(name, VoxelBarrelFile, std::strlen(VoxelBarrelFile));
	}
	// Otherwise the turret animation's name stays: the barrel is then read
	// from the turret's file (kept quirk).
	MakeName(path, name, ".VXL");
	LoadVoxelPart(BarrelVoxel, path, name); // +0xC0, +0xC4
}

namespace {

void LoadVoxelPart(VoxelStruct & part, char const * bodyPath, char const * name)
{
	CCFileClass body(bodyPath);
	if (!body.Exists(false)) {
		return;
	}
	delete part.VXL; // +0x00
	part.VXL = new (std::nothrow) VoxLib(&body, false);
	char path[0x100];
	MakeName(path, name, ".HVA");
	CCFileClass motion(path);
	delete part.HVA; // +0x04
	part.HVA = new (std::nothrow) MotLib(&motion);
	if (part.HVA != nullptr && !part.HVA->LoadedFailed) { // +0x00
		bool scale = true;
		if constexpr (Fixes::Enabled) {
			// FIX TurretVoxelBodyUnread: the executable reads the body's
			// first section without looking at the body, through a null
			// block when it could not be had and through null section
			// tables when its file did not load (a fault); this leaves the
			// motion unscaled then.
			scale = part.VXL != nullptr && part.VXL->IsLoaded();
		}
		if (scale) {
			part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier);
		}
	}
}

} // namespace

// gamemd 0x45F230 BuildingTypeClass::LoadArt(int) (?)
void BuildingTypeClass::LoadArt(int theater)
{
	char name[260];

	// The build-up shape, unless it is read on demand (LoadBuildup): from
	// the archives, the theater's file, else the generic one; not the
	// type's own block (BuildupLoaded is not set).
	if (!DemandLoadBuildup && BuildupFile[0] != '\0') { // +0x1761, +0xE5C
		MakeName(name, BuildupFile, ".SHP");
		ImageName_SetTheaterLetter(name, theater);
		SHPStruct * shape = Fetch(name);
		if (shape == nullptr) {
			ImageName_SetGenericLetter(name); // 0x5F9710
			shape = Fetch(name);
		}
		Buildup = shape; // +0xE00
		if (shape != nullptr) {
			// As LoadBuildup: half the frames (the other half are the
			// shadows), toward zero; a gate has its own count.
			int count = shape->Frames / 2; // +0x06
			if (Gate) { // +0x16B7
				count = GateStages + 1; // +0x16F8
			}
			int duration = 1;
			if (count > 0) {
				// fld BuildupTime; fmul 900.0 (0x7E27F8); fidiv count; _ftol.
				duration = FPU::Ftol(FPU::Chop_Divide(
					FPU::Chop_Multiply(Library::Points // LIBRARY Gamma9 BuildupTime= (Ares 0.D)
							? Library::Gamma9::Buildup_Time(this, RulesClass::Instance->BuildupTime)
							: RulesClass::Instance->BuildupTime, 900.0), // 0x8871E0; +0x1518
					static_cast<double>(count)));
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma9 (Ares 0.D): no frame skipped.
				duration = Library::Gamma9::Buildup_Duration(duration);
			}
			BuildingAnimFrame[0].Start = 0;           // +0xF04
			BuildingAnimFrame[0].Count = count;       // +0xF08
			BuildingAnimFrame[0].Duration = duration; // +0xF0C
		}
	}

	// Each shape of the art INI's section ImageFile (+0x1F8): the
	// theater's file, else the generic one. The owned ones (their Loaded
	// flags) are freed before each read.
	if (ArtShapeName(name, ImageFile, "DeployingAnim", theater)) { // 0x819490
		FreeOwned(DeployingAnim, DeployingAnimLoaded); // +0x14E4, +0x14E8
		DeployingAnim = FetchOwned(name, DeployingAnimLoaded);
		if (DeployingAnim == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(DeployingAnim, DeployingAnimLoaded);
			DeployingAnim = FetchOwned(name, DeployingAnimLoaded);
		}
	}
	if (ArtShapeName(name, ImageFile, "RoofDeployingAnim", theater)) { // 0x81947C
		FreeOwned(RoofDeployingAnim, RoofDeployingAnimLoaded); // +0x14FC, +0x1500
		RoofDeployingAnim = FetchOwned(name, RoofDeployingAnimLoaded);
		if (RoofDeployingAnim == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(RoofDeployingAnim, RoofDeployingAnimLoaded);
			// Kept quirk: the generic file's ownership goes into
			// DeployingAnimLoaded (+0x14E8), not RoofDeployingAnimLoaded.
			RoofDeployingAnim = FetchOwned(name, DeployingAnimLoaded);
		}
	}
	if (ArtShapeName(name, ImageFile, "DoorAnim", theater)) { // 0x819470
		DoorAnim = Fetch(name); // +0x150C
		if (DoorAnim == nullptr) {
			ImageName_SetGenericLetter(name);
			DoorAnim = Fetch(name);
		}
	}
	if (ArtShapeName(name, ImageFile, "UnderDoorAnim", theater)) { // 0x819460
		FreeOwned(UnderDoorAnim, UnderDoorAnimLoaded); // +0x14EC, +0x14F0
		UnderDoorAnim = FetchOwned(name, UnderDoorAnimLoaded);
		if (UnderDoorAnim == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(UnderDoorAnim, UnderDoorAnimLoaded);
			// The generic file from the archives' cache, the flag as the
			// first read left it.
			UnderDoorAnim = Fetch(name);
		}
	}
	// The rubble is freed whether or not the INI names one.
	FreeOwned(Rubble, RubbleLoaded); // +0x14F4, +0x14F8
	if (ArtShapeName(name, ImageFile, "Rubble", theater)) { // 0x819458
		Rubble = FetchOwned(name, RubbleLoaded);
		if (Rubble == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(Rubble, RubbleLoaded);
			Rubble = Fetch(name);
		}
	}
	if (ArtShapeName(name, ImageFile, "UnderRoofDoorAnim", theater)) { // 0x819444
		FreeOwned(UnderRoofDoorAnim, UnderRoofDoorAnimLoaded); // +0x1504, +0x1508
		UnderRoofDoorAnim = FetchOwned(name, UnderRoofDoorAnimLoaded);
		if (UnderRoofDoorAnim == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(UnderRoofDoorAnim, UnderRoofDoorAnimLoaded);
			UnderRoofDoorAnim = Fetch(name);
		}
	}
	if (ArtShapeName(name, ImageFile, "SpecialZOverlay", theater)) { // 0x819434
		SpecialZOverlay = Fetch(name); // +0x1510
		if (SpecialZOverlay == nullptr) {
			ImageName_SetGenericLetter(name);
			SpecialZOverlay = Fetch(name);
		}
	}
	if (ArtShapeName(name, ImageFile, "BibShape", theater)) { // 0x819428
		FreeOwned(BibShape, BibShapeLoaded); // +0x1518, +0x151C
		BibShape = FetchOwned(name, BibShapeLoaded);
		if (BibShape == nullptr) {
			ImageName_SetGenericLetter(name);
			FreeOwned(BibShape, BibShapeLoaded);
			BibShape = Fetch(name);
		}
	}

	// The shape itself: the Image key, else ImageFile, with the theater's
	// extension (0x7E1BC6 + theater * 0x70, a 16-byte copy) for a Theater
	// type (+0x22C) when there is a theater, else ".SHP"; the theater's
	// letter; its first 0x13 characters as TheaterSpecificID (+0x176A,
	// strncpy 0x7C91D0: not ended when the name fills them). The original
	// indexes the table with any theater but -1; outside the six it reads
	// foreign bytes as the extension, and ".SHP" is used here.
	char image[0x40];
	CCINIClass::INI_Art.ReadString(ImageFile, "Image", "", image, sizeof image); // 0x819420
	char extension[0x10];
	if (Theater && theater >= 0 && theater < 6) {
		std::strcpy(extension, ::Theater::Array[theater].Extension);
	} else {
		std::strcpy(extension, ".SHP");
	}
	MakeName(name, image[0] != '\0' ? image : ImageFile, extension);
	ImageName_SetTheaterLetter(name, theater);
	std::strncpy(TheaterSpecificID, name, sizeof TheaterSpecificID);
	if (!DemandLoad) { // +0x1760
		Image = Fetch(name); // +0xA4
		if (Image == nullptr) {
			ImageName_SetGenericLetter(name);
			std::strncpy(TheaterSpecificID, name, sizeof TheaterSpecificID);
			Image = Fetch(name);
		}
		// The generic name tried again the same way (kept: it finds
		// nothing new).
		if (Image == nullptr) {
			ImageName_SetGenericLetter(name);
			std::strncpy(TheaterSpecificID, name, sizeof TheaterSpecificID);
			Image = Fetch(name);
		}
	}
	LoadTurretBarrelVoxels(); // 0x45FA90
}

// gamemd 0x465010 BuildingTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BuildingTypeClass::Load(IStream * stream)
{
	// The build-up shape when it may be freed (FreeBuildup, +0x1762: not
	// BuildupLoaded), then the six owned shapes.
	if (FreeBuildup && Buildup != nullptr) {
		::operator delete(static_cast<void *>(Buildup)); // 0x7C8B3D
		Buildup = nullptr;      // +0xE00
		BuildupLoaded = false;  // +0xE04
	}
	FreeOwned(BibShape, BibShapeLoaded);                   // +0x1518, +0x151C
	FreeOwned(DeployingAnim, DeployingAnimLoaded);         // +0x14E4, +0x14E8
	FreeOwned(UnderDoorAnim, UnderDoorAnimLoaded);         // +0x14EC, +0x14F0
	FreeOwned(Rubble, RubbleLoaded);                       // +0x14F4, +0x14F8
	FreeOwned(RoofDeployingAnim, RoofDeployingAnimLoaded); // +0x14FC, +0x1500
	FreeOwned(UnderRoofDoorAnim, UnderRoofDoorAnimLoaded); // +0x1504, +0x1508

	long result = TechnoTypeClass::Load(stream); // 0x7162F0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit(); // 0x45E520
	// The count is read into the stream argument's stack slot (slot +0x0C
	// of the stream); a short read would leave the stream's address there.
	// Here a short read leaves 0.
	int count = 0;
	result = stream->Read(&count, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The vector made again in line, as in ConstructNoInit, then its
	// capacity (slot 2, +0x08, with no block of the caller's).
	DockingOffsets.Items = nullptr;      // +0x1788
	DockingOffsets.Capacity = 0;         // +0x178C
	DockingOffsets.IsInitialized = true; // +0x1790
	DockingOffsets.IsAllocated = false;  // +0x1791
	DockingOffsets.SetCapacity(count, nullptr);
	for (int i = 0; i < count; ++i) {
		CoordStruct offset{0, 0, 0}; // cleared before each read
		long const read = stream->Read(&offset, 12, nullptr);
		if (static_cast<int>(read) < 0) {
			return read;
		}
		bool room = true;
		if constexpr (Fixes::Enabled) {
			// FIX DockingOffsetsLoadNoBlock: the executable stores each
			// offset without looking at the block (through null, or past
			// it, when SetCapacity could not give the count); this drops an
			// offset beyond what it gave.
			room = i < DockingOffsets.Capacity;
		}
		if (room) {
			DockingOffsets.Items[i] = offset;
		}
	}
	LoadTurretBarrelVoxels(); // 0x45FA90
	LoadTheaterImage();       // 0x5F9070
	ToTile = nullptr; // +0xE58
	// The two lists of the shape (+0xEF0): 0x78 bytes each from 0x89C900
	// and 0x89D368. The original takes any value; outside the 22 lists
	// both point nowhere here (null).
	int const shape = static_cast<int>(Shape);
	if (shape >= 0 && shape < 22) {
		FoundationData = FoundationCells[shape];           // +0xDFC
		FoundationOutside = FoundationOutsideCells[shape]; // +0xED4
	} else {
		FoundationData = nullptr;
		FoundationOutside = nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Foundation=Custom (Ares 0.1): the type's own lists.
		Library::Gamma1::Read_Custom_Foundation(this);
	}
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&ToOverlay));      // +0xE54
	swizzle.Swizzle(reinterpret_cast<void **>(&FreeUnit));       // +0xEA0
	swizzle.Swizzle(reinterpret_cast<void **>(&SecretInfantry)); // +0xEA4
	swizzle.Swizzle(reinterpret_cast<void **>(&SecretUnit));     // +0xEA8
	swizzle.Swizzle(reinterpret_cast<void **>(&SecretBuilding)); // +0xEAC
	LoadTurretBarrelVoxels();
	// The saving process's shapes: dropped, not freed.
	Buildup = nullptr;
	BuildupLoaded = false;
	BibShape = nullptr;
	BibShapeLoaded = false;
	DeployingAnim = nullptr;
	DeployingAnimLoaded = false;
	UnderDoorAnim = nullptr;
	UnderDoorAnimLoaded = false;
	Rubble = nullptr;
	RubbleLoaded = false;
	RoofDeployingAnim = nullptr;
	RoofDeployingAnimLoaded = false;
	UnderRoofDoorAnim = nullptr;
	UnderRoofDoorAnimLoaded = false;
	LoadArt(ScenarioClass::Instance->Theater); // 0xA8B230; +0x1258
	return 0;
}

// ObjectTypeClass: the INI reader, the stream slots, the loading
// constructor's body and the voxel loaders (wave 14b, middle range).

#include "types/objecttypeclass.h"

#include "audio/vocclass.h"
#include "file/ccfileclass.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <cstring>
#include <new>

int ObjectTypeClass::VoxelCacheBaseline = 0; // 0x887464
int ObjectTypeClass::VoxelCacheLevel = 0;    // 0x887468

namespace {

// _makepath(result, null, null, name, extension): the name and the
// extension, which brings its own dot.
void NameWithExtension(char * result, std::size_t size, char const * name, char const * extension)
{
	std::snprintf(result, size, "%s%s", name, extension);
}

// operator new(0x1C) and VoxLib::VoxLib(file, false) (0x755CD0); null when
// the block cannot be had.
VoxLib * NewVoxLib(CCFileClass * file)
{
	return new (std::nothrow) VoxLib(file, false); // 0x755CD0
}

// The IndexClass::Clear body as the voxel loaders inline it (0x5F9B60 is
// the same body as a function).
void ClearCache(IndexClass<VoxelCacheStruct *> & cache)
{
	::operator delete(cache.IndexTable);
	cache.IndexTable = nullptr;
	cache.IndexCount = 0;
	cache.IndexSize = 0;
	cache.IsSorted = false;
	cache.Archive = nullptr;
}

// The fields of a cache zeroed without freeing the table (the loading
// constructor's IndexClass noinit, and Load after the image).
void ForgetCache(IndexClass<VoxelCacheStruct *> & cache)
{
	cache.IndexTable = nullptr;
	cache.IndexCount = 0;
	cache.IndexSize = 0;
	cache.IsSorted = false;
	cache.Archive = nullptr;
}

// Whether a body loaded: made, and the first byte (the failure mark the
// constructor sets) clear.
bool BodyLoaded(VoxLib const * body)
{
	return body != nullptr && !body->Initialized;
}

// The block LoadVoxel repeats for each part: "<name>.VXL" into
// part.VXL and "<name>.HVA" into part.HVA, the old ones deleted first, and
// the motion scaled by the body's first section. Nothing happens when the
// body file does not exist (a failure only when `missingFails`). A body or
// a motion block that did not load sets `failed`.
void LoadVoxelPart(VoxelStruct & part, char const * name, bool missingFails, bool & failed)
{
	char fileName[0x104];
	NameWithExtension(fileName, sizeof fileName, name, ".VXL"); // 0x8194AC
	CCFileClass bodyFile(fileName);
	if (!bodyFile.Exists(false)) {
		if (missingFails) {
			failed = true;
		}
		return;
	}
	// The old pointer is overwritten right away, so it is not cleared.
	delete part.VXL; // 0x755D10, then the block
	part.VXL = NewVoxLib(&bodyFile);
	if (!BodyLoaded(part.VXL)) {
		failed = true;
	}
	NameWithExtension(fileName, sizeof fileName, name, ".HVA"); // 0x8194A0
	CCFileClass motionFile(fileName);
	delete part.HVA; // 0x5BD5A0, then the block
	part.HVA = new (std::nothrow) MotLib(&motionFile); // 0x10 bytes; 0x5BD570
	if (part.HVA != nullptr && !part.HVA->LoadedFailed) {
		// The original reads the first section of the body whether or not
		// it loaded; a body that is missing or failed is not read here (the
		// load has failed already) and the motion stays unscaled.
		if (BodyLoaded(part.VXL)) {
			part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier); // 0x7564B0, +0x0C; 0x5BD730
		}
	} else {
		failed = true;
	}
}

// Whether the type is a UnitType with several turrets that is not a
// gattling: the case of the charger voxels.
bool HasChargerVoxels(ObjectTypeClass * type)
{
	if (type->WhatAmI() != AbstractType::UnitType) {
		return false;
	}
	TechnoTypeClass * const techno = static_cast<TechnoTypeClass *>(type);
	return techno->HasMultipleTurrets() && !techno->IsGattling; // 0x717880; +0xCD5
}

} // namespace

// gamemd 0x5F92D0 ObjectTypeClass::LoadFromINI(CCINIClass *)
bool ObjectTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60, called directly
		return false;
	}
	char const * const section = ID; // +0x24
	// The current names, copied first, are the defaults; 0x19 bytes each.
	char current[0x1C];
	std::strcpy(current, ImageFile);
	ini->ReadString(section, "Image", current, ImageFile, 0x19); // +0x1F8
	std::strcpy(current, AlphaImageFile);
	ini->ReadString(section, "AlphaImage", current, AlphaImageFile, 0x19); // +0x213

	// A sound by name; an empty value or a name no sound has keeps the
	// index.
	char sound[0x80];
	int crush = CrushSound; // +0x1F0
	if (ini->ReadString(section, "CrushSound", "", sound, sizeof sound) != 0) {
		int const index = VocClass::FindIndex(sound); // 0x7514D0
		if (index != -1) {
			crush = index;
		}
	}
	CrushSound = crush;
	int ambient = AmbientSound; // +0x1F4
	if (ini->ReadString(section, "AmbientSound", "", sound, sizeof sound) != 0) {
		int const index = VocClass::FindIndex(sound);
		if (index != -1) {
			ambient = index;
		}
	}
	AmbientSound = ambient;

	Crushable = ini->ReadBool(section, "Crushable", Crushable);                            // +0x22D
	Bombable = ini->ReadBool(section, "Bombable", Bombable);                               // +0x22E
	NoSpawnAlt = ini->ReadBool(section, "NoSpawnAlt", NoSpawnAlt);                         // +0x1E8
	AlternateArcticArt = ini->ReadBool(section, "AlternateArcticArt", AlternateArcticArt); // +0x211
	RadarInvisible = ini->ReadBool(section, "RadarInvisible", RadarInvisible);             // +0x22F
	Selectable = ini->ReadBool(section, "Selectable", Selectable);                         // +0x230
	LegalTarget = ini->ReadBool(section, "LegalTarget", LegalTarget);                      // +0x231
	Armor = ini->ReadArmorType(section, "Armor", Armor);                                   // +0x9C; 0x4753F0
	Strength = ini->ReadInteger(section, "Strength", Strength);                            // +0xA0
	Immune = ini->ReadBool(section, "Immune", Immune);                                     // +0x233
	Insignificant = ini->ReadBool(section, "Insignificant", Insignificant);                // +0x232
	HasRadialIndicator = ini->ReadBool(section, "HasRadialIndicator", HasRadialIndicator); // +0x238
	{
		// CCINIClass::Read3Bytes on the slot's argument (a CCINIClass in the
		// executable) into a temporary, then copied over the field.
		unsigned char const defaults[3] = {RadialColor.R, RadialColor.G, RadialColor.B};
		unsigned char bytes[3];
		static_cast<CCINIClass *>(ini)->Read3Bytes(bytes, section, "RadialColor", defaults); // 0x474B50; +0x98
		RadialColor = ColorStruct{bytes[0], bytes[1], bytes[2]};
	}
	IgnoresFirestorm = ini->ReadBool(section, "IgnoresFirestorm", IgnoresFirestorm); // +0x239

	// The art INI, in the section named by the image.
	CCINIClass & art = CCINIClass::INI_Art; // 0x887180
	char const * const image = ImageFile;
	UseLineTrail = art.ReadBool(image, "UseLineTrail", UseLineTrail); // +0x23A
	{
		unsigned char const defaults[3] = {LineTrailColor.R, LineTrailColor.G, LineTrailColor.B};
		unsigned char bytes[3];
		art.Read3Bytes(bytes, image, "LineTrailColor", defaults); // +0x23B
		LineTrailColor = ColorStruct{bytes[0], bytes[1], bytes[2]};
	}
	LineTrailColorDecrement = art.ReadInteger(image, "LineTrailColorDecrement", LineTrailColorDecrement); // +0x240
	Theater = art.ReadBool(image, "Theater", Theater);          // +0x22C
	NewTheater = art.ReadBool(image, "NewTheater", NewTheater); // +0x237
	Voxel = art.ReadBool(image, "Voxel", Voxel);                // +0x236

	if (!Voxel && WhatAmI() != AbstractType::AnimType) {
		if constexpr (Library::Points) {
			// LIBRARY Delta3 ArtImageSwap= (Phobos 0.3): the art Image='s
			// files.
			Library::Delta3::Swap_Image(this);
			LoadTheaterImage(); // 0x5F9070
			Library::Delta3::Restore_Image(this);
		} else {
			LoadTheaterImage(); // 0x5F9070
		}
	}
	if (AlphaImageFile[0] != '\0') {
		char name[0x104];
		NameWithExtension(name, sizeof name, AlphaImageFile, ".SHP"); // 0x81834C
		AlphaImage = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0; +0xAC
	}
	return true;
}

// gamemd 0x5F9720 ObjectTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ObjectTypeClass::Load(IStream * stream)
{
	// The first cache's Clear is inlined, the other three call 0x5F9B60.
	VoxelMainCache.Clear();         // +0x244
	VoxelTurretWeaponCache.Clear(); // +0x258
	VoxelShadowCache.Clear();       // +0x26C
	VoxelTurretBarrelCache.Clear(); // +0x280
	// VoxelStruct::Release's body inlined for the three voxels.
	MainVoxel.Release();   // +0xB0
	TurretVoxel.Release(); // +0xB8
	BarrelVoxel.Release(); // +0xC0
	ReleaseChargerVoxels(); // 0x5F8080
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// What the image brought along belongs to the saving process: dropped,
	// not freed.
	Image = nullptr;          // +0xA4
	ImageAllocated = false;   // +0xA8
	AlphaImage = nullptr;     // +0xAC
	ForgetCache(VoxelMainCache);
	ForgetCache(VoxelTurretWeaponCache);
	ForgetCache(VoxelShadowCache);
	ForgetCache(VoxelTurretBarrelCache);
	MainVoxel = VoxelStruct{};
	TurretVoxel = VoxelStruct{};
	BarrelVoxel = VoxelStruct{};
	for (int i = 0; i < 18; ++i) {
		ChargerTurrets[i] = VoxelStruct{};
		ChargerBarrels[i] = VoxelStruct{};
	}
	if (AlphaImageFile[0] != '\0') {
		char name[0x104];
		NameWithExtension(name, sizeof name, AlphaImageFile, ".SHP");
		AlphaImage = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0
	}
	return 0;
}

// gamemd 0x5F9950 ObjectTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ObjectTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

// gamemd 0x5F9970 ObjectTypeClass::GetSizeMax(ULARGE_INTEGER *) const
long OPENYR_SYSTEM_CALL ObjectTypeClass::GetSizeMax(unsigned long long * size) const
{
	long result = AbstractClass::GetSizeMax(size); // 0x4103E0, called directly
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

void ObjectTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	image[0x98] = RadialColor.R;
	image[0x99] = RadialColor.G;
	image[0x9A] = RadialColor.B;
	Put32(image, 0x9C, static_cast<unsigned>(Armor));
	Put32(image, 0xA0, static_cast<unsigned>(Strength));
	Put32(image, 0xA4, IdOf(Image));
	image[0xA8] = ImageAllocated ? 1 : 0;
	Put32(image, 0xAC, IdOf(AlphaImage));
	VoxelStruct const * const parts[3] = {&MainVoxel, &TurretVoxel, &BarrelVoxel};
	for (int i = 0; i < 3; ++i) {
		Put32(image, 0xB0 + 8 * i, IdOf(parts[i]->VXL));
		Put32(image, 0xB4 + 8 * i, IdOf(parts[i]->HVA));
	}
	for (int i = 0; i < 18; ++i) {
		Put32(image, 0xC8 + 8 * i, IdOf(ChargerTurrets[i].VXL));
		Put32(image, 0xCC + 8 * i, IdOf(ChargerTurrets[i].HVA));
		Put32(image, 0x158 + 8 * i, IdOf(ChargerBarrels[i].VXL));
		Put32(image, 0x15C + 8 * i, IdOf(ChargerBarrels[i].HVA));
	}
	image[0x1E8] = NoSpawnAlt ? 1 : 0;
	Put32(image, 0x1EC, static_cast<unsigned>(MaxDimension));
	Put32(image, 0x1F0, static_cast<unsigned>(CrushSound));
	Put32(image, 0x1F4, static_cast<unsigned>(AmbientSound));
	std::memcpy(image + 0x1F8, ImageFile, sizeof ImageFile);
	image[0x211] = AlternateArcticArt ? 1 : 0;
	image[0x212] = ArcticArtInUse ? 1 : 0;
	std::memcpy(image + 0x213, AlphaImageFile, sizeof AlphaImageFile);
	bool const flags[15] = {Theater, Crushable, Bombable, RadarInvisible, Selectable, LegalTarget, Insignificant,
		Immune, IsLogic, AllowCellContent, Voxel, NewTheater, HasRadialIndicator, IgnoresFirestorm, UseLineTrail};
	for (int i = 0; i < 15; ++i) {
		image[0x22C + i] = flags[i] ? 1 : 0;
	}
	image[0x23B] = LineTrailColor.R;
	image[0x23C] = LineTrailColor.G;
	image[0x23D] = LineTrailColor.B;
	Put32(image, 0x240, static_cast<unsigned>(LineTrailColorDecrement));
	IndexClass<VoxelCacheStruct *> const * const caches[4] = {&VoxelMainCache, &VoxelTurretWeaponCache,
		&VoxelShadowCache, &VoxelTurretBarrelCache};
	for (int i = 0; i < 4; ++i) {
		int const at = 0x244 + 0x14 * i;
		Put32(image, at, IdOf(caches[i]->IndexTable));
		Put32(image, at + 4, static_cast<unsigned>(caches[i]->IndexCount));
		Put32(image, at + 8, static_cast<unsigned>(caches[i]->IndexSize));
		image[at + 0xC] = caches[i]->IsSorted ? 1 : 0;
		Put32(image, at + 0x10, IdOf(caches[i]->Archive));
	}
}

void ObjectTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	RadialColor = ColorStruct{image[0x98], image[0x99], image[0x9A]};
	Armor = static_cast<int>(Get32(image, 0x9C));
	Strength = static_cast<int>(Get32(image, 0xA0));
	ImageAllocated = image[0xA8] != 0;
	NoSpawnAlt = image[0x1E8] != 0;
	MaxDimension = static_cast<int>(Get32(image, 0x1EC));
	CrushSound = static_cast<int>(Get32(image, 0x1F0));
	AmbientSound = static_cast<int>(Get32(image, 0x1F4));
	std::memcpy(ImageFile, image + 0x1F8, sizeof ImageFile);
	AlternateArcticArt = image[0x211] != 0;
	ArcticArtInUse = image[0x212] != 0;
	std::memcpy(AlphaImageFile, image + 0x213, sizeof AlphaImageFile);
	bool * const flags[15] = {&Theater, &Crushable, &Bombable, &RadarInvisible, &Selectable, &LegalTarget,
		&Insignificant, &Immune, &IsLogic, &AllowCellContent, &Voxel, &NewTheater, &HasRadialIndicator,
		&IgnoresFirestorm, &UseLineTrail};
	for (int i = 0; i < 15; ++i) {
		*flags[i] = image[0x22C + i] != 0;
	}
	LineTrailColor = ColorStruct{image[0x23B], image[0x23C], image[0x23D]};
	LineTrailColorDecrement = static_cast<int>(Get32(image, 0x240));
}

// gamemd 0x5F7320 ObjectTypeClass::ObjectTypeClass(noinit_t)
void ObjectTypeClass::ConstructNoInit()
{
	AbstractTypeClass::ConstructNoInit(); // 0x410960
	Image = nullptr; // +0xA4
	// The VoxelStruct constructors of the two arrays; the main, turret and
	// barrel voxels are not touched.
	for (int i = 0; i < 18; ++i) {
		ChargerTurrets[i] = VoxelStruct{}; // +0xC8
	}
	for (int i = 0; i < 18; ++i) {
		ChargerBarrels[i] = VoxelStruct{}; // +0x158
	}
	// IndexClass's constructor on each cache: zeroed, nothing freed.
	ForgetCache(VoxelMainCache);
	ForgetCache(VoxelTurretWeaponCache);
	ForgetCache(VoxelShadowCache);
	ForgetCache(VoxelTurretBarrelCache);
	// (Then the four vtables 0x7EF2D8, 0x7EF2BC, 0x7EF2B4, 0x7EF2AC, which
	// the object already has.)
}

// gamemd 0x5F7A90 ObjectTypeClass::LoadChargerTurret(char const *, int) (?)
bool ObjectTypeClass::LoadChargerTurret(char const * imageFile, int index)
{
	// The index is not checked against the 18 entries; one past them
	// writes over the fields that follow. Refused here as a failure.
	if (index < 0 || index >= 18) {
		return false;
	}
	char name[0x100];
	if (index == 0) {
		std::snprintf(name, sizeof name, "%sTUR", imageFile); // 0x832ABC
	} else {
		std::snprintf(name, sizeof name, "%sTUR%d", imageFile, index); // 0x832AB4
	}
	char fileName[0x104];
	NameWithExtension(fileName, sizeof fileName, name, ".VXL");
	CCFileClass bodyFile(fileName);
	if (!bodyFile.Exists(false)) {
		return false;
	}
	VoxelStruct & part = ChargerTurrets[index]; // +0xC8 + 8 * index
	if (part.VXL != nullptr) {
		delete part.VXL;
		part.VXL = nullptr;
	}
	part.VXL = NewVoxLib(&bodyFile);
	bool const bodyOk = BodyLoaded(part.VXL);
	// The name is printed again for the motion file.
	NameWithExtension(fileName, sizeof fileName, name, ".HVA");
	CCFileClass motionFile(fileName);
	if (part.HVA != nullptr) {
		delete part.HVA;
		part.HVA = nullptr;
	}
	part.HVA = new (std::nothrow) MotLib(&motionFile);
	bool const motionOk = part.HVA != nullptr && !part.HVA->LoadedFailed;
	if (bodyOk && motionOk) {
		part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier); // 0x7564B0, +0x0C; 0x5BD730
		return true;
	}
	part.Release(); // both deleted and cleared
	return false;
}

// gamemd 0x5F7DB0 ObjectTypeClass::LoadChargerBarrel(char const *, int) (?)
bool ObjectTypeClass::LoadChargerBarrel(char const * imageFile, int index)
{
	// As in LoadChargerTurret, an index past the 18 entries is refused.
	if (index < 0 || index >= 18) {
		return false;
	}
	char name[0x100];
	if (index == 0) {
		std::snprintf(name, sizeof name, "%sBARL", imageFile); // 0x832AD0
	} else {
		std::snprintf(name, sizeof name, "%sBARL%d", imageFile, index); // 0x832AC4
	}
	char fileName[0x104];
	NameWithExtension(fileName, sizeof fileName, name, ".VXL");
	CCFileClass bodyFile(fileName);
	if (!bodyFile.Exists(false)) {
		return true; // a missing barrel is no failure
	}
	VoxelStruct & part = ChargerBarrels[index]; // +0x158 + 8 * index
	// The old body and motion are not deleted first (they leak).
	part.VXL = NewVoxLib(&bodyFile);
	bool const bodyOk = BodyLoaded(part.VXL);
	NameWithExtension(fileName, sizeof fileName, name, ".HVA");
	CCFileClass motionFile(fileName);
	part.HVA = new (std::nothrow) MotLib(&motionFile);
	bool const motionOk = part.HVA != nullptr && !part.HVA->LoadedFailed;
	if (bodyOk && motionOk) {
		part.HVA->Scale(part.VXL->leaSectionTailer(0, 0)->HVAMultiplier);
		return true;
	}
	// Both are deleted; the original leaves the pointers dangling (and
	// ReleaseChargerVoxels, which LoadVoxel runs next, deletes them a
	// second time). They are cleared here.
	delete part.VXL;
	delete part.HVA;
	part.VXL = nullptr;
	part.HVA = nullptr;
	return false;
}

// gamemd 0x5F8110 ObjectTypeClass::LoadVoxel()
void ObjectTypeClass::LoadVoxel()
{
	bool failed = false;
	char name[0x100];
	// The main body (its file object lives to the end in the original).
	LoadVoxelPart(MainVoxel, ImageFile, true, failed); // +0xB0

	// WhatAmI is asked anew for each test (slot +0x2C).
	if (WhatAmI() == AbstractType::UnitType && !static_cast<TechnoTypeClass *>(this)->Turret) { // +0xCA1
		// A case-sensitive compare, inlined.
		if (std::strcmp(ID, "APC") == 0) { // 0x832AE4
			std::snprintf(name, sizeof name, "%sW", ImageFile); // 0x832AE0
			LoadVoxelPart(TurretVoxel, name, false, failed);
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): WaterVoxel= loads the same pair.
			if (NoSpawnAlt || Library::Gamma1::Water_Voxel(this)) {
				std::snprintf(name, sizeof name, "%sWO", ImageFile);
				LoadVoxelPart(TurretVoxel, name, false, failed);
			}
		} else {
			if (NoSpawnAlt) {
				std::snprintf(name, sizeof name, "%sWO", ImageFile); // 0x832AD8
				LoadVoxelPart(TurretVoxel, name, false, failed);
			}
		}
	} else if (HasChargerVoxels(this)) {
		int const count = static_cast<TechnoTypeClass *>(this)->TurretCount; // +0x808
		// LIBRARY Gamma10 (Ares 0.E): the first 18 here, the rest into the
		// library's table.
		for (int i = 0; i < (Library::Points ? Library::Gamma10::Turret_Cap(count) : count); ++i) {
			if (!LoadChargerTurret(ImageFile, i)) { // 0x5F7A90
				failed = true;
				break;
			}
		}
		if constexpr (Library::Points) {
			if (!failed && !Library::Gamma10::Load_Chargers(static_cast<TechnoTypeClass *>(this), ImageFile, false)) {
				failed = true;
			}
		}
	} else {
		std::snprintf(name, sizeof name, "%sTUR", ImageFile); // 0x832ABC
		LoadVoxelPart(TurretVoxel, name, false, failed);
	}

	// The barrels, except for a UnitType without Turret.
	if (!(WhatAmI() == AbstractType::UnitType && !static_cast<TechnoTypeClass *>(this)->Turret)) {
		if (HasChargerVoxels(this)) {
			int const count = static_cast<TechnoTypeClass *>(this)->TurretCount;
			// LIBRARY Gamma10 (Ares 0.E): as for the turrets.
			for (int i = 0; i < (Library::Points ? Library::Gamma10::Turret_Cap(count) : count); ++i) {
				if (!LoadChargerBarrel(ImageFile, i)) { // 0x5F7DB0; straight to the failure
					failed = true;
					break;
				}
			}
			if constexpr (Library::Points) {
				if (!failed && !Library::Gamma10::Load_Chargers(static_cast<TechnoTypeClass *>(this), ImageFile, true)) {
					failed = true;
				}
			}
		} else {
			std::snprintf(name, sizeof name, "%sBARL", ImageFile); // 0x832AD0
			LoadVoxelPart(BarrelVoxel, name, false, failed);
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma12 "NoSpawnAlt and Turret" (Ares 3.0): a turreted
		// one's "%sWO" pair beside the type.
		if (!failed && !Library::Gamma12::Load_Spawn_Alt(this, ImageFile)) {
			failed = true;
		}
	}

	if (failed) {
		// The main voxel goes, then the charger voxels or the turret voxel;
		// the barrel voxel is kept.
		MainVoxel.Release();
		if (HasChargerVoxels(this)) {
			ReleaseChargerVoxels(); // 0x5F8080
			if constexpr (Library::Points) {
				// LIBRARY Gamma10 (Ares 0.E): the library's turrets too.
				Library::Gamma10::Release_Chargers(static_cast<TechnoTypeClass *>(this));
			}
		} else {
			TurretVoxel.Release();
		}
		return;
	}

	// The largest size of any section along any axis (the sizes are
	// unsigned bytes), at least 8; the sections are counted as a signed
	// number. The original starts from the first section's X size
	// unconditionally; a body without sections starts from 0 here.
	VoxLib const * const body = MainVoxel.VXL;
	int const sections = static_cast<int>(body->CountHeaders); // +0x04
	int largest = sections > 0 ? static_cast<unsigned char>(body->leaSectionTailer(0, 0)->size_X) : 0;
	for (int i = 0; i < sections; ++i) {
		VoxelSectionTailer const * const tailer = body->leaSectionTailer(i, 0);
		if (largest <= static_cast<unsigned char>(tailer->size_X)) {
			largest = static_cast<unsigned char>(tailer->size_X);
		}
		if (largest <= static_cast<unsigned char>(tailer->size_Y)) {
			largest = static_cast<unsigned char>(tailer->size_Y);
		}
		if (largest <= static_cast<unsigned char>(tailer->size_Z)) {
			largest = static_cast<unsigned char>(tailer->size_Z);
		}
	}
	if (largest <= 8) {
		largest = 8;
	}
	MaxDimension = largest; // +0x1EC
	ClearCache(VoxelMainCache);
	ClearCache(VoxelTurretWeaponCache);
	ClearCache(VoxelShadowCache);
	ClearCache(VoxelTurretBarrelCache);
}

// gamemd 0x5F99E0 ObjectTypeClass::DestroyVoxelCaches() (?)
// gamemd 0x755C50 Game::DestroyVoxelCaches() (a jmp to 0x5F99E0)
void ObjectTypeClass::DestroyVoxelCaches()
{
	// The count is read again every step; the Clears are inlined.
	for (int i = 0; i < Array.Count; ++i) {
		ObjectTypeClass * const type = Array.Items[i];
		ClearCache(type->VoxelMainCache);
		ClearCache(type->VoxelTurretWeaponCache);
		ClearCache(type->VoxelShadowCache);
		ClearCache(type->VoxelTurretBarrelCache);
	}
	VoxelCacheLevel = VoxelCacheBaseline;
}

// gamemd 0x5F9B60 IndexClass<VoxelCacheStruct *>::Clear()
template void IndexClass<VoxelCacheStruct *>::Clear();

#include "overlaytype/overlaytypeclass.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/shapedraw.h"
#include "file/filesystem.h"
#include "graphics/surface.h"
#include "graphics/shpstruct.h"
#include "runtime/fixes.h"
#include "types/technotypeclass.h"
#include "theater/theater.h"

// gamemd 0x4E71E0 OverlayTypeClass::Array initializer (?)
// gamemd 0x4E7220 OverlayTypeClass::Array exit routine (?)
DynamicVectorClass<OverlayTypeClass *> OverlayTypeClass::Array;
OverlayTypeClass **& OverlayTypeClass::ArrayItems = OverlayTypeClass::Array.Items;
int & OverlayTypeClass::ArrayCount = OverlayTypeClass::Array.Count;

// Unmarked: the loading path; the INI constructor below is the one the
// executable has.
OverlayTypeClass::OverlayTypeClass()
	: Land(LandType::Clear)
{
}

// gamemd 0x5FE250 OverlayTypeClass::OverlayTypeClass(char const *)
OverlayTypeClass::OverlayTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	DamageLevels = 1;          // +0x2A0
	Strength = 1;              // +0x2A4
	NoUseTileLandType = true;  // +0x2AC
	DrawFlat = true;           // +0x2B3
	ArrayIndex = -1;           // +0x294
	Land = LandType::Clear;    // +0x298
	CellAnim = nullptr;        // +0x29C
	Wall = false;              // +0x2A8
	Tiberium = false;
	Crate = false;
	CrateTrigger = false;
	IsVeinholeMonster = false; // +0x2AD
	IsVeins = false;
	ImageLoaded = false;
	Explodes = false;          // +0x2B0
	ChainReaction = false;
	Overrides = false;
	IsRubble = false;          // +0x2B4
	IsARock = false;
	RadarColor = ColorStruct{0, 0, 0}; // +0x2B6
	Create_ID(); // 0x410230
	RadarInvisible = true;     // +0x22F
	Selectable = false;        // +0x230
	Insignificant = true;      // +0x232
	AllowCellContent = false;  // +0x235
	Array.AddItem(this); // 0xA83D80, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
}

// gamemd 0x5FE3F0 OverlayTypeClass::~OverlayTypeClass()
// gamemd 0x5FEF30 OverlayTypeClass::~OverlayTypeClass() (deleting)
OverlayTypeClass::~OverlayTypeClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	OverlayTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x5FE4C0 OverlayTypeClass::GetFoundationData(bool) const
CellStruct * OverlayTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct data[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	return data;
}

// gamemd 0x5FEC30 OverlayTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL OverlayTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 5AF2CE79, 11D20634, 6000A4AC, B55B0508.
	*id = ClassID{0x5AF2CE79u, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "overlay/overlayclass.h"
#include "game/initialvalues.h"
#include "runtime/gamenew.h"
#include "text/stricmp.h"

// gamemd 0x5FE530 OverlayTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool OverlayTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	(void)owner;
	new OverlayClass(this, *mapCoords, -1);
	return true;
}

// gamemd 0x5FE570 OverlayTypeClass::CreateObject(HouseClass *)
ObjectClass * OverlayTypeClass::CreateObject(HouseClass * owner)
{
	(void)owner;
	static CellStruct const offMap{InitialValues::g_ac1608, InitialValues::g_ac160a}; // 0xAC1608
	return new OverlayClass(this, offMap, -1);
}

// gamemd 0x5FE470 OverlayTypeClass::FindIndex(char const *)
int OverlayTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA83D90
			if (Game_stricmp(Array.Items[i]->ID, id) == 0) { // +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x5FEC70 OverlayTypeClass::FindOrAllocate(char const *)
OverlayTypeClass * OverlayTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694.
	if (Game_stricmp("<none>", name) == 0 || Game_stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA83D90, read anew each time
		if (Game_stricmp(Array.Items[i]->ID, name) == 0) { // 0xA83D84; +0x24
			return Array.Items[i];
		}
	}
	return GameNew<OverlayTypeClass>(name); // 0x2BC bytes; 0x5FE250
}

// gamemd 0x5FED00 OverlayTypeClass::GetFrameColor(ColorStruct *, int) (?)
ColorStruct * OverlayTypeClass::GetFrameColor(ColorStruct * result, int frame)
{
	SHPStruct * image = GetImage(); // slot 39
	if (image == nullptr) {
		if (CellAnim != nullptr) { // +0x29C
			image = CellAnim->GetImage();
		}
		if (image == nullptr) {
			*result = ColorStruct{0, 0, 0};
			return result;
		}
	}
	ColorStruct color;
	image->GetColor(&color, frame);
	int const index = ArrayIndex; // +0x294
	if ((index >= 0x7F && index <= 0x8A) || (index >= 0x93 && index <= 0x9E)) {
		// Red stays, green and blue change places.
		*result = ColorStruct{color.R, color.B, color.G};
	} else {
		*result = color;
	}
	return result;
}

#include "runtime/crc.h"

// gamemd 0x5FEA50 OverlayTypeClass::ComputeCRC(CRCEngine &) const
void OverlayTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0 (ObjectTypeClass has no override)
	crc(ArrayIndex);                    // +0x294
	crc(static_cast<int>(Land));        // +0x298
	crc(DamageLevels);                  // +0x2A0
	crc(Strength);                      // +0x2A4
	crc(Wall);                          // +0x2A8
	crc(Tiberium);                      // +0x2A9
	crc(Crate);                         // +0x2AA
	crc(CrateTrigger);                  // +0x2AB
	crc(Explodes);                      // +0x2B0
}

#include "file/ccfileclass.h"
#include "object/imagename.h"
#include "scenario/scenarioclass.h"

#include <cstring>

// gamemd 0x5FEDE0 OverlayTypeClass::GetImage() const
SHPStruct * OverlayTypeClass::GetImage() const
{
	// Loading on demand fills Image: the original is not const.
	OverlayTypeClass * const self = const_cast<OverlayTypeClass *>(this);
	if (self->Image != nullptr || !self->ImageLoaded) { // +0xA4, +0x2AF
		return self->Image;
	}
	// ("Demand loading image for %s" goes to the debug log, a no-op.)
	// The 260-byte name is not cleared.
	char name[260];
	if constexpr (Fixes::Enabled) {
		// FIX OverlayImageNameGarbage: a type that is neither Theater nor
		// NewTheater has the executable open whatever name the stack held;
		// this opens the empty name, which names no file.
		name[0] = '\0';
	}
	if (self->Theater) { // +0x22C
		// _makepath(name, null, null, ImageFile, extension) with the
		// theater's extension (0x7E1BC6 + theater * 0x70), the table
		// indexed with whatever the scenario holds.
		std::strcpy(name, self->ImageFile); // +0x1F8
		int const theater = ScenarioClass::Instance->Theater; // +0x1258
		// FIX OverlayTheaterIndexBound: for an index outside the six
		// theaters the executable reads foreign bytes as the extension;
		// this gives the bare ImageFile.
		if (!Fixes::Enabled || (theater >= 0 && theater < 6)) {
			std::strcat(name, ".");
			std::strcat(name, Theater::Array[theater].Extension); // 0x7E1BC6 + 0x70 * n
		}
	} else if (self->NewTheater) { // +0x237
		// _makepath(name, null, null, ImageFile, ".SHP"), then the theater's
		// letter in the second place.
		std::strcpy(name, self->ImageFile);
		std::strcat(name, ".SHP");
		ImageName_SetTheaterLetter(name, ScenarioClass::Instance->Theater); // 0x5F96B0
	}
	// Unlike BuildingTypeClass's, no Exists call and no generic retry.
	CCFileClass file(name); // 0x4739F0
	self->Image = static_cast<SHPStruct *>(file.ReadWholeFile()); // 0x4A3890
	if (self->Image != nullptr) {
		self->ImageAllocated = true; // +0xA8
	}
	return self->Image;
}

#include "mix/mixfileclass.h"
#include "swizzle/swizzlemanagerclass.h"

// gamemd 0x5FE620 OverlayTypeClass::Init(TheaterType) (?)
void OverlayTypeClass::Init(int theater)
{
	for (int i = 0; i < ArrayCount; ++i) { // 0xA83D90, read anew each time
		OverlayTypeClass * const type = ArrayItems[i]; // 0xA83D84
		if (!type->ImageLoaded) { // +0x2AF
			char name[0x200];
			if (type->Theater) { // +0x22C
				// _makepath(name, null, null, ImageFile, extension): the
				// name, a dot and the theater's extension (0x7E1BC6 +
				// theater * 0x70; an index outside the six theaters reads
				// foreign bytes there). No theater letter for these.
				std::strcpy(name, type->ImageFile); // +0x1F8
				if (!Fixes::Enabled || (theater >= 0 && theater < 6)) { // FIX OverlayTheaterIndexBound
					std::strcat(name, ".");
					std::strcat(name, Theater::Array[theater].Extension);
				}
			} else if (type->NewTheater) { // +0x237
				std::strcpy(name, type->ImageFile);
				std::strcat(name, ".SHP"); // 0x81834C
				ImageName_SetTheaterLetter(name, theater); // 0x5F96B0
			} else {
				continue;
			}
			// An allocated picture held here is dropped, not freed (as in
			// the executable).
			type->Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // +0xA4; 0x5B40B0
			if (type->Image == nullptr) {
				ImageName_SetGenericLetter(name); // 0x5F9710
				type->Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
			}
		} else if ((type->Theater || type->NewTheater) && type->Image != nullptr && type->ImageAllocated) { // +0xA8
			::operator delete(type->Image); // 0x7C8B3D
			type->Image = nullptr;
			type->ImageAllocated = false;
		}
	}
}
#include "trigger/triggerimage.h"

// gamemd 0x5FEAF0 OverlayTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL OverlayTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x5FE3C0's body: 0x5F7320, then
	// the four vtable words, which the object has): the UI name is
	// resolved again from its label, the rest it resets is already reset.
	ConstructNoInit(); // inlined: 0x5FE3C0
	LoadVoxel();        // 0x5F8110
	LoadTheaterImage(); // 0x5F9070
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&CellAnim)); // 0x6CF240 on 0xB0C110; +0x29C
	if (!ImageLoaded) { // +0x2AF
		char name[0x200] = {};
		int const theater = ScenarioClass::Instance->Theater; // 0xA8B230 +0x1258
		if (Theater) { // +0x22C
			// _makepath(name, null, null, ImageFile, extension) with the
			// theater's extension (0x7E1BC6 + theater * 0x70; _makepath
			// supplies the dot), the table indexed with whatever the
			// scenario holds.
			std::strcpy(name, ImageFile); // +0x1F8
			if (!Fixes::Enabled || (theater >= 0 && theater < 6)) { // FIX OverlayTheaterIndexBound
				std::strcat(name, ".");
				std::strcat(name, ::Theater::Array[theater].Extension);
			}
		} else {
			// _makepath(name, null, null, ImageFile, ".SHP") (0x81834C),
			// then the theater's letter (EDX the theater).
			std::strcpy(name, ImageFile);
			std::strcat(name, ".SHP");
			ImageName_SetTheaterLetter(name, theater); // 0x5F96B0
		}
		if (Image == nullptr) { // +0xA4
			Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // 0x5B40B0
		}
	}
	return 0;
}

// gamemd 0x5FEC10 OverlayTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL OverlayTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

void OverlayTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	if (Size() < 0x2BC) {
		return;
	}
	Put32(image, 0x294, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x298, static_cast<unsigned>(static_cast<int>(Land)));
	Put32(image, 0x29C, IdOf(CellAnim));
	Put32(image, 0x2A0, static_cast<unsigned>(DamageLevels));
	Put32(image, 0x2A4, static_cast<unsigned>(Strength));
	bool const flags[14] = {Wall, Tiberium, Crate, CrateTrigger, NoUseTileLandType, IsVeinholeMonster, IsVeins,
		ImageLoaded, Explodes, ChainReaction, Overrides, DrawFlat, IsRubble, IsARock};
	for (int i = 0; i < 14; ++i) {
		image[0x2A8 + i] = flags[i] ? 1 : 0;
	}
	image[0x2B6] = RadarColor.R;
	image[0x2B7] = RadarColor.G;
	image[0x2B8] = RadarColor.B;
}

void OverlayTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	if (Size() < 0x2BC) {
		return;
	}
	ArrayIndex = static_cast<int>(Get32(image, 0x294));
	Land = static_cast<LandType>(static_cast<int>(Get32(image, 0x298)));
	// The saved game's id; Load hands it to the swizzle manager.
	CellAnim = FromId<AnimTypeClass>(Get32(image, 0x29C));
	DamageLevels = static_cast<int>(Get32(image, 0x2A0));
	Strength = static_cast<int>(Get32(image, 0x2A4));
	bool * const flags[14] = {&Wall, &Tiberium, &Crate, &CrateTrigger, &NoUseTileLandType, &IsVeinholeMonster,
		&IsVeins, &ImageLoaded, &Explodes, &ChainReaction, &Overrides, &DrawFlat, &IsRubble, &IsARock};
	for (int i = 0; i < 14; ++i) {
		*flags[i] = image[0x2A8 + i] != 0;
	}
	RadarColor.R = image[0x2B6];
	RadarColor.G = image[0x2B7];
	RadarColor.B = image[0x2B8];
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for OverlayTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0570 VectorClass<OverlayTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F05C0 DynamicVectorClass<OverlayTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<OverlayTypeClass *>::~VectorClass();
// gamemd 0x4ED140 VectorClass<OverlayTypeClass *>::operator==(VectorClass<OverlayTypeClass *> const &) const
template bool VectorClass<OverlayTypeClass *>::operator==(VectorClass<OverlayTypeClass *> const &) const;
// gamemd 0x4ED180 VectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *)
template bool VectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *);
// gamemd 0x4ED2C0 DynamicVectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *)
template bool DynamicVectorClass<OverlayTypeClass *>::SetCapacity(int, OverlayTypeClass * *);
// gamemd 0x4ED230 VectorClass<OverlayTypeClass *>::Clear()
template void VectorClass<OverlayTypeClass *>::Clear();
// gamemd 0x4E8C60 DynamicVectorClass<OverlayTypeClass *>::Clear()
template void DynamicVectorClass<OverlayTypeClass *>::Clear();
// gamemd 0x4ED260 VectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const
template int VectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const;
// gamemd 0x4ED370 DynamicVectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const
template int DynamicVectorClass<OverlayTypeClass *>::FindItemIndex(OverlayTypeClass * const &) const;
// gamemd 0x4ED2A0 VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const
// gamemd 0x4E8C90 VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<OverlayTypeClass *>::GetItemIndex(OverlayTypeClass * const *) const;
// gamemd 0x4E8CB0 VectorClass<OverlayTypeClass *>::GetItem(int) const
template OverlayTypeClass * VectorClass<OverlayTypeClass *>::GetItem(int) const;

// gamemd 0x5FE5A0 OverlayTypeClass::Draw(Point2D *, RectangleStruct *, int)
void OverlayTypeClass::Draw(Point2D const * point, RectangleStruct const * bounds, int frame) const
{
	Point2D const where{point->X + DSurface::ViewBounds.X + 30, point->Y + DSurface::ViewBounds.Y + 15}; // 0x886FA0, 0x886FA4
	CC_Draw_Shape(DSurface::Temp, FileSystem::x_PAL, GetImage(), frame, &where, bounds, 0x600, nullptr, 0, 0, 1000, 0, nullptr, 0,
		0, 0); // 0x4AED70; 0x887314, 0x87F6B8; slot 39
}

#include "ini/cciniclass.h"

// gamemd 0x5FE770 OverlayTypeClass::LoadFromINI(CCINIClass *)
bool OverlayTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	char const * const section = ID; // +0x24
	Land = static_cast<LandType>(ini->ReadLandType(section, "Land", static_cast<int>(Land))); // 0x4754B0; +0x298
	Strength = ini->ReadInteger(section, "Strength", Strength); // 0x5276D0; +0x2A4
	Wall = ini->ReadBool(section, "Wall", Wall); // 0x5295F0; +0x2A8
	Tiberium = ini->ReadBool(section, "Tiberium", Tiberium); // +0x2A9
	Crate = ini->ReadBool(section, "Crate", Crate); // +0x2AA
	CrateTrigger = ini->ReadBool(section, "CrateTrigger", CrateTrigger); // +0x2AB
	Explodes = ini->ReadBool(section, "Explodes", Explodes); // +0x2B0
	Overrides = ini->ReadBool(section, "Overrides", Overrides); // +0x2B2
	char value[0x80];
	if (ini->ReadString(section, "CellAnim", "", value, sizeof(value)) != 0) { // 0x528A10; "" at 0x889F64
		CellAnim = AnimTypeClass::FindOrAllocate(value); // 0x428B80; +0x29C
	}
	// Quirk kept: DamageLevels comes from the art INI under the image's name.
	DamageLevels = CCINIClass::INI_Art.ReadInteger(ImageFile, "DamageLevels", DamageLevels); // 0x887180; +0x1F8, +0x2A0
	if (Tiberium) {
		Armor = 6; // +0x9C
		if (Land == LandType::Clear) {
			Land = LandType::Tiberium;
		}
	}
	if (!Theater && !ImageLoaded) { // +0x22C, +0x2AF
		// _makepath(name, null, null, ImageFile, ".SHP") (0x7C9FF0; 0x81834C).
		char name[0x200];
		std::strcpy(name, ImageFile);
		std::strcat(name, ".SHP");
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // 0x5B40B0; +0xA4
	}
	unsigned char color[3];
	unsigned char const old[3] = {RadarColor.R, RadarColor.G, RadarColor.B};
	static_cast<CCINIClass *>(ini)->Read3Bytes(color, section, "RadarColor", old); // 0x474B50; +0x2B6
	RadarColor.R = color[0];
	RadarColor.G = color[1];
	RadarColor.B = color[2];
	NoUseTileLandType = ini->ReadBool(section, "NoUseTileLandType", NoUseTileLandType); // +0x2AC
	IsVeinholeMonster = ini->ReadBool(section, "IsVeinholeMonster", IsVeinholeMonster); // +0x2AD
	IsVeins = ini->ReadBool(section, "IsVeins", IsVeins); // +0x2AE
	ChainReaction = ini->ReadBool(section, "ChainReaction", ChainReaction); // +0x2B1
	DrawFlat = ini->ReadBool(section, "DrawFlat", DrawFlat); // +0x2B3
	IsARock = ini->ReadBool(section, "IsARock", IsARock); // +0x2B5
	IsRubble = ini->ReadBool(section, "IsRubble", IsRubble); // +0x2B4
	return true;
}

// gamemd 0x5FE3C0 OverlayTypeClass::OverlayTypeClass(noinit_t)
void OverlayTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// Then the four vtables (0x7EF600, 0x7EF5E4, 0x7EF5DC, 0x7EF5D4),
	// which the object already has.
}

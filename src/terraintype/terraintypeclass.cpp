#include "terraintype/terraintypeclass.h"

#include "library/delta3.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "game/initialvalues.h"

DynamicVectorClass<TerrainTypeClass *> & TerrainTypeClass::Array = InitialValues::g_a8e318; // 0xA8E318

// gamemd 0x71DA80 TerrainTypeClass::TerrainTypeClass(char const *)
TerrainTypeClass::TerrainTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	ArrayIndex = -1;                  // +0x294
	Foundation = 0;                   // +0x298
	RadarColor = ColorStruct{0, 0, 0}; // +0x29C
	TemperateOccupationBits = 7;      // +0x2A8
	SnowOccupationBits = 7;           // +0x2AC
	AnimationRate = 0;                // +0x2A0
	AnimationProbability = 0.0f;      // +0x2A4 (a zero dword)
	WaterBound = false;               // +0x2B0
	SpawnsTiberium = false;
	IsFlammable = false;
	IsAnimated = false;
	IsVeinhole = false;               // +0x2B4
	FoundationData = nullptr;         // +0x2B8
	Create_ID(); // 0x410230
	Selectable = false;     // +0x230
	IsLogic = true;         // +0x234
	RadarInvisible = true;  // +0x22F
	LegalTarget = false;    // +0x231
	Insignificant = true;   // +0x232
	Array.AddItem(this); // 0xA8E318, inline AddItem
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
	Strength = -1; // +0xA0
	Armor = 6;     // +0x9C
}

// gamemd 0x71DE40 TerrainTypeClass::GetFoundationData(bool) const
CellStruct * TerrainTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib; // not read
	CellStruct * const data = FoundationData;
	if (data == nullptr) {
		// The fallback is a function-local static of the executable at
		// 0xB0ED78, initialized on the first call to the terminator alone.
		static CellStruct terminator[1] = {{0x7FFF, 0x7FFF}};
		return terminator;
	}
	return data;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TerrainTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F06B0 VectorClass<TerrainTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0700 DynamicVectorClass<TerrainTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TerrainTypeClass *>::~VectorClass();
// gamemd 0x4ED600 VectorClass<TerrainTypeClass *>::operator==(VectorClass<TerrainTypeClass *> const &) const
template bool VectorClass<TerrainTypeClass *>::operator==(VectorClass<TerrainTypeClass *> const &) const;
// gamemd 0x4ED640 VectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *)
template bool VectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *);
// gamemd 0x4ED780 DynamicVectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *)
template bool DynamicVectorClass<TerrainTypeClass *>::SetCapacity(int, TerrainTypeClass * *);
// gamemd 0x4ED6F0 VectorClass<TerrainTypeClass *>::Clear()
template void VectorClass<TerrainTypeClass *>::Clear();
// gamemd 0x4E8D20 DynamicVectorClass<TerrainTypeClass *>::Clear()
template void DynamicVectorClass<TerrainTypeClass *>::Clear();
// gamemd 0x4ED720 VectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const
template int VectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const;
// gamemd 0x4ED830 DynamicVectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const
template int DynamicVectorClass<TerrainTypeClass *>::FindItemIndex(TerrainTypeClass * const &) const;
// gamemd 0x4ED760 VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const
// gamemd 0x4E8D50 VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainTypeClass *>::GetItemIndex(TerrainTypeClass * const *) const;
// gamemd 0x4E8D70 VectorClass<TerrainTypeClass *>::GetItem(int) const
template TerrainTypeClass * VectorClass<TerrainTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for TerrainTypeClass const *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x67C150 VectorClass<TerrainTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x67C1A0 DynamicVectorClass<TerrainTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x67AA30 TypeList<TerrainTypeClass const *>::~TypeList() (deleting)
// gamemd 0x67A060 VectorClass<TerrainTypeClass const *>::~VectorClass() (complete object)
template VectorClass<TerrainTypeClass const *>::~VectorClass();
// gamemd 0x67B1F0 VectorClass<TerrainTypeClass const *>::operator==(VectorClass<TerrainTypeClass const *> const &) const
template bool VectorClass<TerrainTypeClass const *>::operator==(VectorClass<TerrainTypeClass const *> const &) const;
// gamemd 0x67B230 VectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *)
template bool VectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *);
// gamemd 0x67B3D0 DynamicVectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *)
template bool DynamicVectorClass<TerrainTypeClass const *>::SetCapacity(int, TerrainTypeClass const * *);
// gamemd 0x67B2E0 VectorClass<TerrainTypeClass const *>::Clear()
template void VectorClass<TerrainTypeClass const *>::Clear();
// gamemd 0x67A930 DynamicVectorClass<TerrainTypeClass const *>::Clear()
template void DynamicVectorClass<TerrainTypeClass const *>::Clear();
// gamemd 0x67B310 VectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const
template int VectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const;
// gamemd 0x67B4D0 DynamicVectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const
template int DynamicVectorClass<TerrainTypeClass const *>::FindItemIndex(TerrainTypeClass const * const &) const;
// gamemd 0x67B350 VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const
// gamemd 0x67A960 VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TerrainTypeClass const *>::GetItemIndex(TerrainTypeClass const * const *) const;
// gamemd 0x67A980 VectorClass<TerrainTypeClass const *>::GetItem(int) const
template TerrainTypeClass const * VectorClass<TerrainTypeClass const *>::GetItem(int) const;
// The constructor RulesClass's terrain list is built with (wave 14a; the
// body of 0x477BE0 again, its vtable 0x7F0D9C).
// gamemd 0x67C430 VectorClass<TerrainTypeClass const *>::VectorClass(int, TerrainTypeClass const * *)
template VectorClass<TerrainTypeClass const *>::VectorClass(int, TerrainTypeClass const * *);

#include "platform/stricmp.h"
#include "runtime/gamenew.h"

// gamemd 0x71E2A0 TerrainTypeClass::FindOrAllocate(char const *)
TerrainTypeClass * TerrainTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694 (_stricmp, 0x7C8D20).
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) {
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E328
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<TerrainTypeClass>(name); // 700 bytes; 0x71DA80
}

// gamemd 0x71DD80 TerrainTypeClass::FindIndex(char const *)
int TerrainTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8E328
			if (Platform_Stricmp(name, Array.Items[i]->ID) == 0) { // +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

// The ones RulesClass::Read_General uses for its terrain lists (wave 15a):
// each body equals the reference named in its line (objdump compared by
// hand, only jump targets and vtables differ). A TypeList is the
// DynamicVectorClass with one more word at +0x18, which is not modelled:
// its copy leaves that word unset, its assignment copies it.
// gamemd 0x67BFA0 VectorClass<TerrainTypeClass const *>::operator=(VectorClass<TerrainTypeClass const *> const &) (as 0x478720)
template VectorClass<TerrainTypeClass const *> & VectorClass<TerrainTypeClass const *>::operator=(VectorClass<TerrainTypeClass const *> const &);
// gamemd 0x67A310 TypeList<TerrainTypeClass const *>::operator=(TypeList<TerrainTypeClass const *> const &) (as 0x67A110)
template DynamicVectorClass<TerrainTypeClass const *> & DynamicVectorClass<TerrainTypeClass const *>::operator=(DynamicVectorClass<TerrainTypeClass const *> const &);

#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "graphics/shpstruct.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "terrain/terrainclass.h"
#include "trigger/triggerimage.h"

#include <cstdio>
#include <cstring>

// gamemd 0x71D580 TerrainTypeClass::Foundations initializer (?)
// Every cell not listed is (0, 0): the original zeroes the rest of each
// row and runs CellStruct's empty constructor (0x465D80) over it.
CellStruct TerrainTypeClass::Foundations[23][10] = {
	{{0, 0}, {0x7FFF, 0x7FFF}},                                                         // 1x1, 0xB0EDC0
	{{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}},                                                 // 2x1
	{{0, 0}, {0, 1}, {0x7FFF, 0x7FFF}},                                                 // 1x2
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0x7FFF, 0x7FFF}},                                 // 2x2
	{{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0, 2}, {1, 2}, {0x7FFF, 0x7FFF}},                 // 2x3
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0x7FFF, 0x7FFF}},                 // 3x2
	{{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2}, {0x7FFF, 0x7FFF}}, // 3x3
	{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {0, 1}, {1, 1}, {2, 1}, {3, 1}, {0x7FFF, 0x7FFF}}, // 4x2, ends at 0xB0EEF8
	{}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, // 0xB0EEFC .. 0xB0F12F: zero
	// Not in the executable: zero by default (a walk through an empty
	// entry runs on past the table); the end under FIX FoundationTableEnd
	// (see Load).
	{{static_cast<short>(Fixes::Enabled ? 0x7FFF : 0), static_cast<short>(Fixes::Enabled ? 0x7FFF : 0)}},
};

// gamemd 0x71DC00 TerrainTypeClass::~TerrainTypeClass()
// gamemd 0x71E360 TerrainTypeClass::~TerrainTypeClass() (deleting)
TerrainTypeClass::~TerrainTypeClass()
{
	if (Image != nullptr) { // +0xA4
		if constexpr (Fixes::Enabled) {
			// FIX TerrainImageNotFreed: the executable frees Image
			// (operator delete), though the picture is MixFileClass::
			// Retrieve's, which keeps answering it for that name (a
			// dangling picture C++ cannot reproduce safely); this only
			// forgets it.
			Image = nullptr;
		} else {
			::operator delete(Image); // 0x7C8B3D
			// Then +0xA4 nulled, so ObjectTypeClass's destructor (which
			// frees an image of the type's own) does not free it again.
			Image = nullptr;
		}
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	TerrainTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x71E260 TerrainTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL TerrainTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 5AF2CE7B, 11D20634, 6000A4AC, B55B0508.
	*id = ClassIds::TerrainType;
	return 0;
}

// gamemd 0x71E1D0 TerrainTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TerrainTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place: the UI name is resolved again
	// from its label, the rest it resets is already reset.
	ConstructNoInit(); // inlined: 0x71DBD0
	LoadVoxel();        // 0x5F8110
	LoadTheaterImage(); // 0x5F9070
	// A Foundation outside the table (a foreign save) points past it.
	if constexpr (Fixes::Enabled) {
		// FIX TerrainLoadFoundationBound: the executable points
		// FoundationData at 0xB0EDC0 + 0x28 * Foundation for any loaded
		// Foundation (past the table for a foreign save: garbage C++
		// cannot reproduce; the default points past it); this gives no
		// list then.
		// FIX FoundationTableEnd: the executable's 22 foundation rows have
		// no end after them, so a walk through one of the fourteen empty
		// entries runs on past the table; this adds a 23rd row holding
		// the end.
		FoundationData = Foundation >= 0 && Foundation < 22 ? Foundations[Foundation] : nullptr;
	} else {
		FoundationData = reinterpret_cast<CellStruct *>(reinterpret_cast<std::uintptr_t>(&Foundations[0][0])
			+ 0x28 * static_cast<std::intptr_t>(Foundation)); // +0x2B8 = 0xB0EDC0 + 0x28 * +0x298
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 Foundation=0x0 (Phobos 0.3): no cells.
		FoundationData = Library::Delta3::Terrain_Foundation(Foundation, FoundationData);
	}
	return 0;
}

// gamemd 0x71E240 TerrainTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL TerrainTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

// gamemd 0x71E140 TerrainTypeClass::ComputeCRC(CRCEngine &) const
void TerrainTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ArrayIndex);           // +0x294
	crc(WaterBound);           // +0x2B0
	crc(SpawnsTiberium);       // +0x2B1
	crc(IsFlammable);          // +0x2B2
	crc(Foundation);           // +0x298
	crc(IsAnimated);           // +0x2B3
	crc(AnimationRate);        // +0x2A0
	crc(AnimationProbability); // +0x2A4, the float overload
}

// gamemd 0x71DEA0 TerrainTypeClass::LoadFromINI(CCINIClass *)
bool TerrainTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	if (Strength == -1) { // +0xA0
		Strength = RulesClass::Instance->TreeStrength; // 0x8871E0 +0x1144, unchecked
	}
	char const * const section = ID; // +0x24
	IsVeinhole = ini->ReadBool(section, "IsVeinhole", IsVeinhole); // +0x2B4; 0x5295F0
	if (IsVeinhole) {
		IsLogic = false;    // +0x234
		LegalTarget = true; // +0x231
	}
	WaterBound = ini->ReadBool(section, "WaterBound", WaterBound);             // +0x2B0
	SpawnsTiberium = ini->ReadBool(section, "SpawnsTiberium", SpawnsTiberium); // +0x2B1
	IsFlammable = ini->ReadBool(section, "IsFlammable", IsFlammable);          // +0x2B2
	Foundation = CCINIClass::INI_Art.ReadFoundation(ImageFile, "Foundation", Foundation); // 0x887180, 0x474DA0; +0x298, +0x1F8
	FoundationData = Foundations[Foundation]; // +0x2B8; ReadFoundation answers 0..21
	if constexpr (Library::Points) {
		// LIBRARY Delta3 Foundation=0x0 (Phobos 0.3): no cells.
		FoundationData = Library::Delta3::Terrain_Foundation(Foundation, FoundationData);
	}
	if (!Theater) { // +0x22C
		// _makepath(name, null, null, ImageFile, ".SHP") (0x81834C).
		char name[0x200];
		std::snprintf(name, sizeof name, "%s%s", ImageFile, ".SHP");
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // 0x5B40B0
	}
	if (SHPStruct * const image = GetImage()) { // slot 39
		ColorStruct color;
		RadarColor = *image->GetColor(&color, 0); // 0x69E860; +0x29C
	}
	unsigned char bytes[3];
	unsigned char const defaults[3] = {RadarColor.R, RadarColor.G, RadarColor.B};
	static_cast<CCINIClass *>(ini)->Read3Bytes(bytes, section, "RadarColor", defaults); // 0x474B50
	RadarColor = ColorStruct{bytes[0], bytes[1], bytes[2]};
	IsAnimated = ini->ReadBool(section, "IsAnimated", IsAnimated);          // +0x2B3
	AnimationRate = ini->ReadInteger(section, "AnimationRate", AnimationRate); // +0x2A0; 0x5276D0
	AnimationProbability = FPU::Chop_To_Float(ini->ReadDouble(section, "AnimationProbability", AnimationProbability)); // +0x2A4; 0x5283D0
	TemperateOccupationBits = ini->ReadInteger(section, "TemperateOccupationBits", TemperateOccupationBits); // +0x2A8
	SnowOccupationBits = ini->ReadInteger(section, "SnowOccupationBits", SnowOccupationBits);                // +0x2AC
	if constexpr (Library::Points) {
		// LIBRARY: the chosen libraries' own keys of this terrain type.
		Library::Read_Terrain_Type(this, ini);
	}
	return true;
}

// gamemd 0x71E0D0 TerrainTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
CoordStruct * TerrainTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	// On the global map (0x87F7E8).
	CoordStruct coord = *source;
	if (coord.Z < MapClass::Instance.GetZPos(coord)) { // 0x578080
		coord.Z = MapClass::Instance.GetZPos(coord);
	}
	*dest = coord;
	return dest;
}

// gamemd 0x71DDD0 TerrainTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool TerrainTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	(void)owner;
	// operator new(0xE0) and TerrainClass's constructor (0x71BB90), which
	// answers the object.
	return GameNew<TerrainClass>(this, *mapCoords) != nullptr;
}

// gamemd 0x71DE10 TerrainTypeClass::CreateObject(HouseClass *)
ObjectClass * TerrainTypeClass::CreateObject(HouseClass * owner)
{
	(void)owner;
	static CellStruct const nowhere{InitialValues::g_b0ed7c, InitialValues::g_b0ed7e}; // 0xB0ED7C
	return GameNew<TerrainClass>(this, nowhere); // operator new(0xE0), 0x71BB90
}

void TerrainTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	if (Size() < 0x2BC) {
		return;
	}
	unsigned probability = 0;
	std::memcpy(&probability, &AnimationProbability, 4);
	Put32(image, 0x294, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x298, static_cast<unsigned>(Foundation));
	image[0x29C] = RadarColor.R;
	image[0x29D] = RadarColor.G;
	image[0x29E] = RadarColor.B;
	Put32(image, 0x2A0, static_cast<unsigned>(AnimationRate));
	Put32(image, 0x2A4, probability);
	Put32(image, 0x2A8, static_cast<unsigned>(TemperateOccupationBits));
	Put32(image, 0x2AC, static_cast<unsigned>(SnowOccupationBits));
	image[0x2B0] = WaterBound ? 1 : 0;
	image[0x2B1] = SpawnsTiberium ? 1 : 0;
	image[0x2B2] = IsFlammable ? 1 : 0;
	image[0x2B3] = IsAnimated ? 1 : 0;
	image[0x2B4] = IsVeinhole ? 1 : 0;
	Put32(image, 0x2B8, IdOf(FoundationData));
}

void TerrainTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	if (Size() < 0x2BC) {
		return;
	}
	ArrayIndex = static_cast<int>(Get32(image, 0x294));
	Foundation = static_cast<int>(Get32(image, 0x298));
	RadarColor = ColorStruct{image[0x29C], image[0x29D], image[0x29E]};
	AnimationRate = static_cast<int>(Get32(image, 0x2A0));
	unsigned const probability = Get32(image, 0x2A4);
	std::memcpy(&AnimationProbability, &probability, 4);
	TemperateOccupationBits = static_cast<int>(Get32(image, 0x2A8));
	SnowOccupationBits = static_cast<int>(Get32(image, 0x2AC));
	WaterBound = image[0x2B0] != 0;
	SpawnsTiberium = image[0x2B1] != 0;
	IsFlammable = image[0x2B2] != 0;
	IsAnimated = image[0x2B3] != 0;
	IsVeinhole = image[0x2B4] != 0;
}

#include "file/ccfileclass.h"
#include "theater/theater.h"

// gamemd 0x71DCA0 TerrainTypeClass::Init(int) (?)
void TerrainTypeClass::Init(int theater)
{
	for (int i = 0; i < Array.Count; ++i) { // 0xA8E328, read anew each time
		TerrainTypeClass * const type = Array.Items[i]; // 0xA8E31C
		if (!type->Theater) {                            // +0x22C
			continue;
		}
		// _makepath(name, null, null, ID, extension) into 512 bytes: the
		// ID, a dot and the theater's extension (0x7E1BC6 + theater *
		// 0x70). An index outside the six theaters reads foreign bytes
		// there in the original; such a theater changes nothing here.
		if (theater < 0 || theater >= 6) {
			continue;
		}
		char name[0x200] = {};
		std::strcpy(name, type->ID);
		std::strcat(name, ".");
		std::strcat(name, Theater::Array[theater].Extension);
		if (type->ImageAllocated && type->Image != nullptr) { // +0xA8, +0xA4
			::operator delete(type->Image);                   // 0x7C8B3D
		}
		type->Image = nullptr;
		type->ImageAllocated = false;
		CCFileClass file(name);                                         // 0x4739F0
		type->Image = static_cast<SHPStruct *>(file.ReadWholeFile()); // 0x4A3890
	}
}

// gamemd 0x71DBD0 TerrainTypeClass::TerrainTypeClass(noinit_t)
void TerrainTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// Then the four vtable words, which the object has.
}

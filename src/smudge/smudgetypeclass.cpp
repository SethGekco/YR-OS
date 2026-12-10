#include "smudge/smudgetypeclass.h"

#include "runtime/fixes.h"
#include "cell/cellclass.h"
#include "drawing/shapedraw.h"
#include "graphics/surface.h"
#include "file/ccfileclass.h"
#include "ini/iniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "smudge/smudgeclass.h"
#include "tactical/tacticalclass.h"
#include "theater/theater.h"
#include "trigger/triggerimage.h"

#include <cstring>
#include <new>

// gamemd 0x4E7260 SmudgeTypeClass::Array initializer (?)
// gamemd 0x4E72A0 SmudgeTypeClass::Array exit routine (?)
DynamicVectorClass<SmudgeTypeClass *> SmudgeTypeClass::Array; // 0xA8EC18

namespace {

// A lepton coordinate's cell: divided by 256 toward zero (cdq / and 0xFF
// / add / sar 8), cut to a word.
short CellOf(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}

} // namespace

// gamemd 0x6B5260 SmudgeTypeClass::SmudgeTypeClass(char const *)
SmudgeTypeClass::SmudgeTypeClass(char const * id)
	: ObjectTypeClass(id)
{
	ArrayIndex = -1;
	Width = 1;
	Height = 1;
	Crater = false;
	Burn = false;
	Create_ID();
	RadarInvisible = true;    // +0x22F
	Selectable = false;       // +0x230
	LegalTarget = false;      // +0x231
	Insignificant = true;     // +0x232
	Immune = true;            // +0x233
	AllowCellContent = false; // +0x235
	Array.AddItem(this);
	// The search is inlined: the first entry that is this type.
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
}

// gamemd 0x6B53A0 SmudgeTypeClass::~SmudgeTypeClass()
// gamemd 0x6B6160 SmudgeTypeClass::~SmudgeTypeClass() (deleting)
SmudgeTypeClass::~SmudgeTypeClass()
{
	// Freed whether or not the type says the image is its own.
	if (Image != nullptr) { // +0xA4
		::operator delete(Image);
		Image = nullptr;
	}
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	SmudgeTypeClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400) follows.
}

// gamemd 0x6B58D0 SmudgeTypeClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL SmudgeTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 5AF2CE78, 11D20634, 6000A4AC, B55B0508.
	*id = ClassID{0x5AF2CE78u, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6B5850 SmudgeTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL SmudgeTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place: the UI name is resolved again
	// from its label, the rest it resets is already reset.
	ConstructNoInit(); // inlined: 0x6B5370
	LoadVoxel();        // 0x5F8110
	LoadTheaterImage(); // 0x5F9070
	return 0;
}

// gamemd 0x6B58B0 SmudgeTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL SmudgeTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

void SmudgeTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	if (Size() < 0x2A4) {
		return;
	}
	Put32(image, 0x294, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x298, static_cast<unsigned>(Width));
	Put32(image, 0x29C, static_cast<unsigned>(Height));
	image[0x2A0] = Crater ? 1 : 0;
	image[0x2A1] = Burn ? 1 : 0;
}

void SmudgeTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	if (Size() < 0x2A4) {
		return;
	}
	ArrayIndex = static_cast<int>(Get32(image, 0x294));
	Width = static_cast<int>(Get32(image, 0x298));
	Height = static_cast<int>(Get32(image, 0x29C));
	Crater = image[0x2A0] != 0;
	Burn = image[0x2A1] != 0;
}

// gamemd 0x6B57F0 SmudgeTypeClass::ComputeCRC(CRCEngine &) const
void SmudgeTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(ArrayIndex); // +0x294
	crc(Crater);     // +0x2A0
	crc(Burn);       // +0x2A1
	crc(Width);      // +0x298
	crc(Height);     // +0x29C
}

// gamemd 0x6B56D0 SmudgeTypeClass::LoadFromINI(CCINIClass *)
bool SmudgeTypeClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!ObjectTypeClass::LoadFromINI(ini)) { // 0x5F92D0
		return false;
	}
	Crater = ini->ReadBool(ID, "Crater", Crater); // +0x2A0, +0x24
	Burn = ini->ReadBool(ID, "Burn", Burn);       // +0x2A1
	Width = ini->ReadInteger(ID, "Width", Width);    // +0x298
	Height = ini->ReadInteger(ID, "Height", Height); // +0x29C
	// _makepath(name, null, null, ImageFile, extension) (0x7C9FF0): the
	// file name, a dot unless the extension brings one, the extension.
	char name[0x200] = {};
	std::strcpy(name, ImageFile); // +0x1F8
	if (Theater) { // +0x22C
		// The theater's extension (0x7E1BC6 + theater * 0x70), the table
		// indexed with whatever the scenario holds: an index outside the
		// six theaters reads foreign bytes there.
		int const theater = ScenarioClass::Instance->Theater; // +0x1258
		bool inside = true;
		if constexpr (Fixes::Enabled) {
			// FIX SmudgeTheaterOutsideTable: the executable appends the
			// extension of a theater outside the table from the bytes
			// around it (garbage C++ cannot reproduce; the default reads
			// around this table); this gives the bare ImageFile then.
			inside = theater >= 0 && theater < 6;
		}
		if (inside) {
			std::strcat(name, ".");
			std::strcat(name, (::Theater::Array + theater)->Extension); // unchecked
		}
	} else {
		std::strcat(name, ".SHP"); // 0x81834C
	}
	// Whatever Image held is overwritten, not freed (quirk kept).
	Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, false)); // +0xA4; 0x5B40B0
	return true;
}

// gamemd 0x6B55F0 SmudgeTypeClass::DrawIt(Point2D const &, RectangleStruct const &, int, int, CellStruct const &) const
void SmudgeTypeClass::DrawIt(Point2D const * point, RectangleStruct const * bounds, int smudgeData, int height,
	CellStruct const * mapCoords) const
{
	SHPStruct * const image = GetImage(); // slot 39 (+0x9C)
	if (image == nullptr) {
		return;
	}
	Point2D at = *point;
	// A zero Width traps (integer division).
	// FIX SmudgeZeroWidth: the executable divides the part by Width (an
	// integer divide fault for Width 0); this leaves the part's offset out
	// then.
	if (smudgeData != 0 && (!Fixes::Enabled || Width != 0)) {
		int const column = smudgeData % Width; // +0x298
		int const row = smudgeData / Width;
		at.Y += (row + column) * -15;
		at.X += ((row - column) * 60) / 2; // signed halving, toward zero
	}
	CellClass const * const cell = MapClass::Instance.GetCellAt(*mapCoords); // 0x87F7E8; 0x5657A0
	int const zAdjust = -1 - TacticalClass::AdjustForZ(height); // 0x6D20E0
	CC_Draw_Shape(DSurface::Temp, cell->LightConvert, image, 0, &at, bounds, 0xE00, nullptr, zAdjust, 0,
		static_cast<short>(cell->Intensity_Terrain), 0, nullptr, 0, 0, 0); // 0x887314; +0x34, +0x10C signed; 0x4AED70
}

// gamemd 0x6B5550 SmudgeTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool SmudgeTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	(void)owner;
	// The middle of the cell at height 0.
	CoordStruct const coords{mapCoords->X * 256 + 128, mapCoords->Y * 256 + 128, 0};
	SmudgeClass const * const smudge = new (std::nothrow) SmudgeClass(this, coords, -1); // 0xB0 bytes
	return smudge != nullptr;
}

// gamemd 0x6B55C0 SmudgeTypeClass::CreateObject(HouseClass *)
ObjectClass * SmudgeTypeClass::CreateObject(HouseClass * owner)
{
	(void)owner;
	// The zero coordinates at 0xB0B7A8: the smudge is put nowhere.
	return new (std::nothrow) SmudgeClass(this, CoordStruct{0, 0, 0}, -1);
}

// gamemd 0x6B5440 SmudgeTypeClass::FindIndex(char const *) (?)
int SmudgeTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		// The count is read again on every pass.
		for (int i = 0; i < Array.Count; ++i) {
			if (Platform_Stricmp(Array.Items[i]->ID, id) == 0) { // +0x24
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x6B5910 SmudgeTypeClass::FindOrAllocate(char const *) (?)
SmudgeTypeClass * SmudgeTypeClass::FindOrAllocate(char const * id)
{
	if (Platform_Stricmp("<none>", id) == 0 || Platform_Stricmp("none", id) == 0) { // 0x817474, 0x817694
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(Array.Items[i]->ID, id) == 0) {
			return Array.Items[i];
		}
	}
	return new (std::nothrow) SmudgeTypeClass(id); // 0x2A4 bytes
}

// gamemd 0x6B5490 SmudgeTypeClass::LoadFromIniList(int)
void SmudgeTypeClass::LoadFromIniList(int theater)
{
	// The count is read again on every pass.
	for (int i = 0; i < Array.Count; ++i) {
		SmudgeTypeClass * const type = Array.Items[i];
		if (!type->Theater) { // +0x22C
			continue;
		}
		// _makepath(name, null, null, ID, extension): the ID, a dot and
		// the theater's extension (0x7E1BC6 + theater * 0x70). An index
		// outside the six theaters reads foreign bytes there in the
		// original; no file is read for it here.
		if (theater < 0 || theater >= 6) {
			continue;
		}
		char name[260] = {};
		std::strcpy(name, type->ID);
		std::strcat(name, ".");
		std::strcat(name, Theater::Array[theater].Extension); // 0x7E1BC6 + 0x70 * n
		CCFileClass file(name);
		// The image the type had is overwritten, not freed.
		type->Image = static_cast<SHPStruct *>(file.ReadWholeFile()); // +0xA4
	}
}

// gamemd 0x6B5F80 SmudgeTypeClass::CanPlaceHere(CellStruct const *, bool) const (?)
bool SmudgeTypeClass::CanPlaceHere(CellStruct const * cell, bool ignoreBuildings) const
{
	for (int row = 0; row < Height; ++row) { // +0x29C, read again on every pass
		for (int column = 0; column < Width; ++column) { // +0x298
			// 16-bit sums.
			CellStruct const at{static_cast<short>(cell->X + static_cast<short>(column)),
				static_cast<short>(cell->Y + static_cast<short>(row))};
			CellClass const * const place = MapClass::Instance.GetCellAt(at);
			// Quirk kept: the legality test is given `cell`, not `at`.
			if (!MapClass::Instance.CoordinatesLegal(*cell) || place->SlopeIndex != 0 // +0x11C
				|| place->SmudgeTypeIndex != -1                                       // +0x48
				|| place->OverlayTypeIndex != -1) {                                   // +0x44
				return false;
			}
			if (!ignoreBuildings && place->GetBuilding() != nullptr) {
				return false;
			}
			int tile = place->IsoTileTypeIndex; // +0x38
			if (tile < 0 || tile >= IsometricTileTypeClass::Array.Count) {
				tile = 0;
			}
			if (!IsometricTileTypeClass::Array.Items[tile]->Morphable) { // +0x2E0
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x6B6080 SmudgeTypeClass::PlaceAt(CellStruct const *) const (?)
void SmudgeTypeClass::PlaceAt(CellStruct const * cell) const
{
	for (int row = 0; row < Height; ++row) {
		for (int column = 0; column < Width; ++column) {
			CellStruct const at{static_cast<short>(cell->X + static_cast<short>(column)),
				static_cast<short>(cell->Y + static_cast<short>(row))};
			CellClass * const place = MapClass::Instance.GetCellAt(at);
			// imul of the two low bytes, plus the column's low byte.
			place->SmudgeTypeIndex = ArrayIndex; // +0x48
			place->SmudgeData = static_cast<unsigned char>(static_cast<unsigned char>(row) * static_cast<unsigned char>(Width)
				+ static_cast<unsigned char>(column)); // +0x11F
			place->MarkForRedraw();
		}
	}
}

namespace {

// The body 0x6B59A0 and 0x6B5C90 share: they differ only in the flag that
// picks the types (Burn +0x2A1 against Crater +0x2A0).
bool CreateRandomSmudge(bool SmudgeTypeClass::* flag, CoordStruct const & coords, int width, int height, bool big)
{
	CellStruct cell{CellOf(coords.X), CellOf(coords.Y)};
	if (cell.X == 0 && cell.Y == 0) { // the zero cell at 0xB0B788
		return false;
	}
	// Every type of the kind that can be laid here.
	DynamicVectorClass<SmudgeTypeClass const *> placeable;
	for (int i = 0; i < SmudgeTypeClass::Array.Count; ++i) {
		SmudgeTypeClass const * const type = SmudgeTypeClass::Array.Items[i];
		if (type->*flag) {
			cell = CellStruct{CellOf(coords.X), CellOf(coords.Y)}; // worked out again for each
			if (type->CanPlaceHere(&cell, big)) {
				placeable.AddItem(type);
			}
		}
	}
	// Of those, the ones of the wanted size.
	DynamicVectorClass<SmudgeTypeClass const *> fitting;
	for (int i = 0; i < placeable.Count; ++i) {
		SmudgeTypeClass const * const type = placeable.Items[i];
		if (!big) {
			if ((type->Width == 1 && type->Height == 1) || (width > 60 && height > 50)) {
				fitting.AddItem(type);
			}
		} else if (type->Width > 1 && type->Height > 1) {
			fitting.AddItem(type);
		}
	}
	// The block is asked for before the draw: without memory nothing is
	// drawn from the generator.
	DynamicVectorClass<SmudgeTypeClass const *> const * const pool =
		fitting.Count > 0 ? &fitting : placeable.Count > 0 ? &placeable : nullptr;
	if (pool != nullptr) {
		void * const block = ::operator new(sizeof(SmudgeClass), std::nothrow); // 0xB0 bytes
		if (block != nullptr) {
			int const pick = ScenarioClass::Instance->Random.RandomRanged(0, pool->Count - 1); // +0x218
			new (block) SmudgeClass(const_cast<SmudgeTypeClass *>(pool->Items[pick]), coords, -1);
		}
	}
	// (Both vectors free their storage.)
	return false;
}

} // namespace

// gamemd 0x6B59A0 SmudgeTypeClass::CreateRandomBurn(CoordStruct const &, int, int, bool) (?)
bool SmudgeTypeClass::CreateRandomBurn(CoordStruct const & coords, int width, int height, bool big)
{
	return CreateRandomSmudge(&SmudgeTypeClass::Burn, coords, width, height, big);
}

// gamemd 0x6B5C90 SmudgeTypeClass::CreateRandomCrater(CoordStruct const &, int, int, bool) (?)
bool SmudgeTypeClass::CreateRandomCrater(CoordStruct const & coords, int width, int height, bool big)
{
	return CreateRandomSmudge(&SmudgeTypeClass::Crater, coords, width, height, big);
}

// The executable's instantiation of the vector constructor for the two
// local lists above (and RulesClass's smudge lists).
// gamemd 0x67C3A0 VectorClass<SmudgeTypeClass const *>::VectorClass(int, SmudgeTypeClass const * *)
template VectorClass<SmudgeTypeClass const *>::VectorClass(int, SmudgeTypeClass const * *);

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SmudgeTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0610 VectorClass<SmudgeTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0660 DynamicVectorClass<SmudgeTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SmudgeTypeClass *>::~VectorClass();
// gamemd 0x4ED3A0 VectorClass<SmudgeTypeClass *>::operator==(VectorClass<SmudgeTypeClass *> const &) const
template bool VectorClass<SmudgeTypeClass *>::operator==(VectorClass<SmudgeTypeClass *> const &) const;
// gamemd 0x4ED3E0 VectorClass<SmudgeTypeClass *>::SetCapacity(int, SmudgeTypeClass * *)
template bool VectorClass<SmudgeTypeClass *>::SetCapacity(int, SmudgeTypeClass * *);
// gamemd 0x4ED520 DynamicVectorClass<SmudgeTypeClass *>::SetCapacity(int, SmudgeTypeClass * *)
template bool DynamicVectorClass<SmudgeTypeClass *>::SetCapacity(int, SmudgeTypeClass * *);
// gamemd 0x4ED490 VectorClass<SmudgeTypeClass *>::Clear()
template void VectorClass<SmudgeTypeClass *>::Clear();
// gamemd 0x4E8CC0 DynamicVectorClass<SmudgeTypeClass *>::Clear()
template void DynamicVectorClass<SmudgeTypeClass *>::Clear();
// gamemd 0x4ED4C0 VectorClass<SmudgeTypeClass *>::FindItemIndex(SmudgeTypeClass * const &) const
template int VectorClass<SmudgeTypeClass *>::FindItemIndex(SmudgeTypeClass * const &) const;
// gamemd 0x4ED5D0 DynamicVectorClass<SmudgeTypeClass *>::FindItemIndex(SmudgeTypeClass * const &) const
template int DynamicVectorClass<SmudgeTypeClass *>::FindItemIndex(SmudgeTypeClass * const &) const;
// gamemd 0x4ED500 VectorClass<SmudgeTypeClass *>::GetItemIndex(SmudgeTypeClass * const *) const
// gamemd 0x4E8CF0 VectorClass<SmudgeTypeClass *>::GetItemIndex(SmudgeTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SmudgeTypeClass *>::GetItemIndex(SmudgeTypeClass * const *) const;
// gamemd 0x4E8D10 VectorClass<SmudgeTypeClass *>::GetItem(int) const
template SmudgeTypeClass * VectorClass<SmudgeTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for SmudgeTypeClass const *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x67C0B0 VectorClass<SmudgeTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x67C100 DynamicVectorClass<SmudgeTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x67A9E0 TypeList<SmudgeTypeClass const *>::~TypeList() (deleting)
template VectorClass<SmudgeTypeClass const *>::~VectorClass();
// gamemd 0x67AE70 VectorClass<SmudgeTypeClass const *>::operator==(VectorClass<SmudgeTypeClass const *> const &) const
template bool VectorClass<SmudgeTypeClass const *>::operator==(VectorClass<SmudgeTypeClass const *> const &) const;
// gamemd 0x67AEB0 VectorClass<SmudgeTypeClass const *>::SetCapacity(int, SmudgeTypeClass const * *)
template bool VectorClass<SmudgeTypeClass const *>::SetCapacity(int, SmudgeTypeClass const * *);
// gamemd 0x67B050 DynamicVectorClass<SmudgeTypeClass const *>::SetCapacity(int, SmudgeTypeClass const * *)
template bool DynamicVectorClass<SmudgeTypeClass const *>::SetCapacity(int, SmudgeTypeClass const * *);
// gamemd 0x67AF60 VectorClass<SmudgeTypeClass const *>::Clear()
template void VectorClass<SmudgeTypeClass const *>::Clear();
// gamemd 0x67A680 DynamicVectorClass<SmudgeTypeClass const *>::Clear()
template void DynamicVectorClass<SmudgeTypeClass const *>::Clear();
// gamemd 0x67AF90 VectorClass<SmudgeTypeClass const *>::FindItemIndex(SmudgeTypeClass const * const &) const
template int VectorClass<SmudgeTypeClass const *>::FindItemIndex(SmudgeTypeClass const * const &) const;
// gamemd 0x67B150 DynamicVectorClass<SmudgeTypeClass const *>::FindItemIndex(SmudgeTypeClass const * const &) const
template int DynamicVectorClass<SmudgeTypeClass const *>::FindItemIndex(SmudgeTypeClass const * const &) const;
// gamemd 0x67AFD0 VectorClass<SmudgeTypeClass const *>::GetItemIndex(SmudgeTypeClass const * const *) const
// gamemd 0x67A6B0 VectorClass<SmudgeTypeClass const *>::GetItemIndex(SmudgeTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SmudgeTypeClass const *>::GetItemIndex(SmudgeTypeClass const * const *) const;
// gamemd 0x67A6D0 VectorClass<SmudgeTypeClass const *>::GetItem(int) const
template SmudgeTypeClass const * VectorClass<SmudgeTypeClass const *>::GetItem(int) const;

// gamemd 0x6B5370 SmudgeTypeClass::SmudgeTypeClass(noinit_t)
void SmudgeTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// Then the four vtable words, which the object has.
}

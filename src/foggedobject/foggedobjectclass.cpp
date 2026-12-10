#include "foggedobject/foggedobjectclass.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"

#include <cstdint>
#include <new>

// gamemd 0x4D0750 FoggedObjectClass::Array initializer (?)
// gamemd 0x4D0790 FoggedObjectClass::Array exit routine (?)
DynamicVectorClass<FoggedObjectClass *> FoggedObjectClass::Array; // 0x8B3D10
// gamemd 0x4D07F0 FoggedObjectClass::Index initializer (?)
// gamemd 0x4D0820 FoggedObjectClass::Index exit routine (?)
IndexClass<FoggedObjectClass *> FoggedObjectClass::Index;         // 0x8B3CC0

// The table's growth and its binary search have their own copies for this
// instantiation (the search is a __fastcall: the table in ECX, the count
// in EDX, a pointer to the key on the stack).
// gamemd 0x4D2E40 IndexClass<FoggedObjectClass *>::Increase_Table_Size(int)
template bool IndexClass<FoggedObjectClass *>::Increase_Table_Size(int);
// gamemd 0x4D2F00 IndexClass<FoggedObjectClass *>::Search_Sorted(NodeElement *, int, int)
template IndexClass<FoggedObjectClass *>::NodeElement * IndexClass<FoggedObjectClass *>::Search_Sorted(
	IndexClass<FoggedObjectClass *>::NodeElement *, int, int);

// gamemd 0x4D2DB0 VectorClass<FoggedObjectClass::DrawRecord>::VectorClass(int, DrawRecord *)
template<>
VectorClass<FoggedObjectClass::DrawRecord>::VectorClass(int capacity, FoggedObjectClass::DrawRecord * items)
	: Items(nullptr)
	, Capacity(capacity)
	, IsInitialized(true)
	, IsAllocated(false)
{
	if (capacity != 0) {
		if (items != nullptr) {
			for (int i = 0; i < capacity; ++i) {
				items[i] = FoggedObjectClass::DrawRecord{};
			}
			Items = items;
			return;
		}
		void * const block = ::operator new(static_cast<std::size_t>(capacity) * sizeof(FoggedObjectClass::DrawRecord), std::nothrow);
		if (block != nullptr) {
			Items = static_cast<FoggedObjectClass::DrawRecord *>(block);
			for (int i = 0; i < capacity; ++i) {
				new (&Items[i]) FoggedObjectClass::DrawRecord{};
			}
		}
		IsAllocated = true;
	}
}

namespace {

// The records of a new block (or of the caller's buffer) as the
// executable's vector new constructs them: all zero.
FoggedObjectClass::DrawRecord * NewRecords(int capacity, FoggedObjectClass::DrawRecord * items)
{
	FoggedObjectClass::DrawRecord * block = items;
	if (items == nullptr) {
		void * const raw = ::operator new(static_cast<std::size_t>(capacity) * sizeof(FoggedObjectClass::DrawRecord), std::nothrow);
		if (raw == nullptr) {
			return nullptr;
		}
		block = static_cast<FoggedObjectClass::DrawRecord *>(raw);
		for (int i = 0; i < capacity; ++i) {
			new (&block[i]) FoggedObjectClass::DrawRecord{};
		}
		return block;
	}
	for (int i = 0; i < capacity; ++i) {
		block[i] = FoggedObjectClass::DrawRecord{};
	}
	return block;
}

} // namespace

// The template's body (runtime/vectorclass.h) but for the records'
// construction: a block from the allocator and the caller's buffer alike
// are zeroed before the old records that fit are copied in. A caller's
// buffer that is the vector's own storage is therefore cleared, as in the
// original.
// gamemd 0x4D2A10 VectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int, FoggedObjectClass::DrawRecord *)
template<>
bool VectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int capacity, FoggedObjectClass::DrawRecord * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
		return true;
	}
	IsInitialized = false; // +0x0C
	FoggedObjectClass::DrawRecord * const block = NewRecords(capacity, items);
	IsInitialized = true;
	if (block == nullptr) {
		return false;
	}
	if (Items != nullptr) { // +0x04
		int const kept = (capacity < Capacity) ? capacity : Capacity; // +0x08
		for (int i = 0; i < kept; ++i) {
			block[i] = Items[i];
		}
		if (IsAllocated) { // +0x0D
			::operator delete(Items);
			Items = nullptr;
		}
	}
	Items = block;
	Capacity = capacity;
	IsAllocated = (items == nullptr);
	return true;
}

// The same with the count cut to the new capacity (also after Clear).
// gamemd 0x4D2BC0 DynamicVectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int, FoggedObjectClass::DrawRecord *)
template<>
bool DynamicVectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int capacity, FoggedObjectClass::DrawRecord * items)
{
	if (capacity == 0) {
		Clear(); // through the vtable
	} else {
		IsInitialized = false;
		FoggedObjectClass::DrawRecord * const block = NewRecords(capacity, items);
		IsInitialized = true;
		if (block == nullptr) {
			return false;
		}
		if (Items != nullptr) {
			int const kept = (capacity < Capacity) ? capacity : Capacity;
			for (int i = 0; i < kept; ++i) {
				block[i] = Items[i];
			}
			if (IsAllocated) {
				::operator delete(Items);
				Items = nullptr;
			}
		}
		Items = block;
		Capacity = capacity;
		IsAllocated = (items == nullptr);
	}
	if (Capacity < Count) { // +0x10
		Count = Capacity;
	}
	return true;
}

namespace {

void Put32(unsigned char * image, int offset, unsigned value)
{
	image[offset] = static_cast<unsigned char>(value);
	image[offset + 1] = static_cast<unsigned char>(value >> 8);
	image[offset + 2] = static_cast<unsigned char>(value >> 16);
	image[offset + 3] = static_cast<unsigned char>(value >> 24);
}

unsigned Get32(unsigned char const * image, int offset)
{
	return static_cast<unsigned>(image[offset]) | static_cast<unsigned>(image[offset + 1]) << 8
		| static_cast<unsigned>(image[offset + 2]) << 16 | static_cast<unsigned>(image[offset + 3]) << 24;
}

// A pointer as the four bytes a saved game holds, and back (the value the
// swizzle manager then replaces).
unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

template<class T>
T * FromId(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

short CellOf(int leptons)
{
	return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
}

} // namespace

// gamemd 0x4D0860 FoggedObjectClass::FoggedObjectClass(noinit_t) (?)
void FoggedObjectClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) sets the vtables only.
	DrawRecords.Items = nullptr;        // +0x60
	DrawRecords.Capacity = 0;           // +0x64
	DrawRecords.IsInitialized = true;   // +0x68
	DrawRecords.IsAllocated = false;    // +0x69
	DrawRecords.CapacityIncrement = 10; // +0x70
	DrawRecords.Count = 0;              // +0x6C
	// The list's vtable (0x7E8BA0) and the four of the object (0x7E8B38 ..)
	// have no counterpart here.
}

// gamemd 0x4D08B0 FoggedObjectClass::FoggedObjectClass()
FoggedObjectClass::FoggedObjectClass()
{
	unknown_24 = -1;                      // +0x24
	Owner = nullptr;                      // +0x28
	unknown_2C = 0;                       // +0x2C
	CoveredType = AbstractType::None;     // +0x30
	Location = CoordStruct{0, 0, 0};      // +0x34
	Bounds = RectangleStruct{0, 0, 0, 0}; // +0x40
	unknown_54 = -1;                      // +0x54
	Level = 0;                            // +0x50
	unknown_58 = 0;                       // +0x58
	// (DrawRecords: no storage, a step of 10.)
	unknown_74 = true;                    // +0x74
	Array.AddItem(this); // inlined
}

int FoggedObjectClass::IndexKey(CellStruct cell, AbstractType kind)
{
	// 74 * (y - 512 * (x + y) - x) - kind + 0x7FFFFFFF, as the executable
	// computes it.
	unsigned const x = static_cast<unsigned>(static_cast<int>(cell.X));
	unsigned const y = static_cast<unsigned>(static_cast<int>(cell.Y));
	unsigned const mixed = y - ((x + y) << 9) - x;
	return static_cast<int>(mixed * 74u - static_cast<unsigned>(kind) + 0x7FFFFFFFu);
}

// gamemd 0x4D1650 FoggedObjectClass::~FoggedObjectClass()
// gamemd 0x4D2910 FoggedObjectClass::~FoggedObjectClass() (deleting)
FoggedObjectClass::~FoggedObjectClass()
{
	FoggedObjectClass * self = this;
	int const listed = Array.FindItemIndex(self); // slot 4
	if (listed != -1) {
		Array.RemoveItem(listed); // inlined
	}
	CellStruct const cell{CellOf(Location.X), CellOf(Location.Y)};
	// IndexClass::Remove_Index inlined: the table is sorted when it has to
	// be, and the entry the search lands on goes.
	Index.Remove_Index(IndexKey(cell, CoveredType));
	if (CoveredType == AbstractType::Building) {
		BuildingClass * const building = static_cast<BuildingClass *>(MapClass::Instance.GetCellAt(cell)->GetBuilding());
		if (building != nullptr) {
			building->IsFogged = false; // +0x6E7
			for (AnimClass * anim : building->Anims) { // +0x55C
				if (anim != nullptr) {
					anim->IsFogged = false; // +0x199
				}
			}
		}
	}
	if (TacticalClass::Instance != nullptr) {
		TacticalClass const * const view = TacticalClass::Instance;
		TacticalClass::Instance->RegisterDirtyArea(
			RectangleStruct{Bounds.X - view->TacticalPos.X, Bounds.Y - view->TacticalPos.Y, Bounds.Width, Bounds.Height}, false);
	}
	// (The vector frees its records and AbstractClass's destructor
	// follows.)
}

// gamemd 0x4D28D0 FoggedObjectClass::GetMapCoords(CellStruct *) const (?)
CellStruct * FoggedObjectClass::GetMapCoords(CellStruct * result) const
{
	*result = CellStruct{CellOf(Location.X), CellOf(Location.Y)};
	return result;
}

// gamemd 0x4D2810 FoggedObjectClass::ComputeCRC(CRCEngine &) const
void FoggedObjectClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(unknown_24);
	crc(unknown_2C);
	crc(static_cast<int>(CoveredType));
	crc(Location.X);
	crc(Location.Y);
	crc(Location.Z);
	crc(Bounds.X);
	crc(Bounds.Y);
	crc(Bounds.Width);
	crc(Bounds.Height);
	crc(Level);
	crc(unknown_54);
	crc(unknown_58);
	crc(DrawRecords.Count);
}

void FoggedObjectClass::Pack_Image(unsigned char * image) const
{
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, static_cast<unsigned>(unknown_24));
	Put32(image, 0x28, IdOf(Owner));
	Put32(image, 0x2C, static_cast<unsigned>(unknown_2C));
	Put32(image, 0x30, static_cast<unsigned>(CoveredType));
	Put32(image, 0x34, static_cast<unsigned>(Location.X));
	Put32(image, 0x38, static_cast<unsigned>(Location.Y));
	Put32(image, 0x3C, static_cast<unsigned>(Location.Z));
	Put32(image, 0x40, static_cast<unsigned>(Bounds.X));
	Put32(image, 0x44, static_cast<unsigned>(Bounds.Y));
	Put32(image, 0x48, static_cast<unsigned>(Bounds.Width));
	Put32(image, 0x4C, static_cast<unsigned>(Bounds.Height));
	Put32(image, 0x50, static_cast<unsigned>(Level));
	Put32(image, 0x54, static_cast<unsigned>(unknown_54));
	Put32(image, 0x58, static_cast<unsigned>(unknown_58));
	Put32(image, 0x64, static_cast<unsigned>(DrawRecords.Capacity));
	image[0x68] = DrawRecords.IsInitialized ? 1 : 0;
	image[0x69] = DrawRecords.IsAllocated ? 1 : 0;
	Put32(image, 0x6C, static_cast<unsigned>(DrawRecords.Count));
	Put32(image, 0x70, static_cast<unsigned>(DrawRecords.CapacityIncrement));
	image[0x74] = unknown_74 ? 1 : 0;
}

void FoggedObjectClass::Unpack_Image(unsigned char const * image)
{
	AbstractClass::Unpack_Image(image);
	unknown_24 = static_cast<int>(Get32(image, 0x24));
	Owner = FromId<HouseClass>(Get32(image, 0x28));
	unknown_2C = static_cast<int>(Get32(image, 0x2C));
	CoveredType = static_cast<AbstractType>(Get32(image, 0x30));
	Location.X = static_cast<int>(Get32(image, 0x34));
	Location.Y = static_cast<int>(Get32(image, 0x38));
	Location.Z = static_cast<int>(Get32(image, 0x3C));
	Bounds.X = static_cast<int>(Get32(image, 0x40));
	Bounds.Y = static_cast<int>(Get32(image, 0x44));
	Bounds.Width = static_cast<int>(Get32(image, 0x48));
	Bounds.Height = static_cast<int>(Get32(image, 0x4C));
	Level = static_cast<int>(Get32(image, 0x50));
	unknown_54 = static_cast<int>(Get32(image, 0x54));
	unknown_58 = static_cast<int>(Get32(image, 0x58));
	unknown_74 = image[0x74] != 0;
}

// gamemd 0x4D24A0 FoggedObjectClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL FoggedObjectClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	unsigned char word[4];
	int const count = DrawRecords.Count; // +0x6C
	Put32(word, 0, static_cast<unsigned>(count));
	result = stream->Write(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		// A record as it lies in memory: 16 bytes (the three bytes after
		// the flag are padding, zero here).
		DrawRecord const & record = DrawRecords.Items[i];
		unsigned char bytes[16] = {};
		Put32(bytes, 0x0, IdOf(record.Type));
		Put32(bytes, 0x4, static_cast<unsigned>(record.Frame));
		bytes[0x8] = record.Flag08 ? 1 : 0;
		Put32(bytes, 0xC, static_cast<unsigned>(record.Unknown0C));
		if (static_cast<int>(stream->Write(bytes, 16, nullptr)) < 0) {
			break;
		}
	}
	return 0;
}

// gamemd 0x4D2510 FoggedObjectClass::Load(IStream *)
long OPENYR_SYSTEM_CALL FoggedObjectClass::Load(IStream * stream)
{
	long result = Internal_Load(stream);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The executable runs the no-init constructors here: the vtables
	// again, and the vector of pictures made anew (whatever the image
	// held of it is not freed).
	DrawRecords.Items = nullptr;
	DrawRecords.Capacity = 0;
	DrawRecords.IsInitialized = true;
	DrawRecords.IsAllocated = false;
	DrawRecords.Count = 0;
	DrawRecords.CapacityIncrement = 10;

	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner)); // +0x28

	unsigned char word[4] = {};
	result = stream->Read(word, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	int const count = static_cast<int>(Get32(word, 0));
	for (int i = 0; i < count; ++i) {
		unsigned char bytes[16] = {};
		result = stream->Read(bytes, 16, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		DrawRecord record;
		record.Type = FromId<ObjectTypeClass>(Get32(bytes, 0x0));
		record.Frame = static_cast<int>(Get32(bytes, 0x4));
		record.Flag08 = bytes[0x8] != 0;
		record.Unknown0C = static_cast<int>(Get32(bytes, 0xC));
		bool const added = DrawRecords.AddItem(record); // inlined
		bool swizzle = true; // the executable swizzles the last record whether or not this one was added
		if constexpr (Fixes::Enabled) {
			// FIX FoggedLoadRefusedRecord: the executable swizzles the record before the vector's end again when the vector refuses one (with an empty vector the word before its block); this swizzles only a record that was added.
			swizzle = added;
		}
		if (swizzle) {
			SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&DrawRecords.Items[DrawRecords.Count - 1].Type));
		}
	}

	CellStruct cell;
	GetMapCoords(&cell); // slot 24
	// IndexClass::Add_Index inlined; a table that cannot grow leaves the
	// object out.
	Index.Add_Index(IndexKey(cell, CoveredType), this);
	return result;
}

// gamemd 0x4D27D0 FoggedObjectClass::GetClassID(CLSID *) const
long OPENYR_SYSTEM_CALL FoggedObjectClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 1C470B0E, 11D269D7, 6000F2B8, ED09C808.
	*id = ClassID{0x1C470B0Eu, 0x69D7, 0x11D2, {0xB8, 0xF2, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}};
	return 0;
}

// gamemd 0x4D2790 FoggedObjectClass::GetFoundationData() const (?)
CellStruct * FoggedObjectClass::GetFoundationData() const
{
	if (CoveredType != AbstractType::Building) {
		return nullptr;
	}
	// The original reads the first record without looking at the count: a
	// fogged building without a picture reads through a null or stale
	// array there. No picture answers no foundation here.
	if (DrawRecords.Count <= 0 || DrawRecords.Items == nullptr) {
		return nullptr;
	}
	return DrawRecords.Items[0].Type->GetFoundationData(false); // slot 36
}

// gamemd 0x4D28C0 FoggedObjectClass::GetFirstPictureType() const (?)
ObjectTypeClass * FoggedObjectClass::GetFirstPictureType() const
{
	if (DrawRecords.Count > 0) { // +0x6C
		return DrawRecords.Items[0].Type; // +0x60
	}
	return nullptr;
}

// gamemd 0x4D2370 FoggedObjectClass::MarkFoggedCells() (?)
void FoggedObjectClass::MarkFoggedCells()
{
	for (int i = 0; i < Array.Count; ++i) { // 0x8B3D20
		FoggedObjectClass * const object = Array.Items[i]; // 0x8B3D14
		// GetFoundationData inlined, twice (the second for the list read);
		// both answer the same. The executable reads the first picture
		// without its count; GetFoundationData answers none for no picture,
		// so such a building takes the Location path here.
		CellStruct const * offset = object->GetFoundationData();
		if (offset != nullptr) {
			CellStruct origin;
			object->GetMapCoords(&origin); // slot 24 (+0x60)
			for (; !(offset->X == 0x7FFF && offset->Y == 0x7FFF); ++offset) {
				CellStruct const cell{static_cast<short>(origin.X + offset->X), static_cast<short>(origin.Y + offset->Y)};
				MapClass::Instance.GetCellAt(cell)->Flags |= static_cast<unsigned>(CellFlag::Fogged); // 0x5657A0; +0x140
			}
		} else {
			Point2D const where{object->Location.X, object->Location.Y}; // +0x34; the executable hands the whole CoordStruct
			MapClass::Instance.GetTargetCell(where)->Flags |= static_cast<unsigned>(CellFlag::Fogged); // 0x565730
		}
	}
}

#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"

// gamemd 0x4D0EF0 FoggedObjectClass::FoggedObjectClass(BuildingClass *, bool) (?)
FoggedObjectClass::FoggedObjectClass(BuildingClass * building, bool flag)
{
	unknown_24 = -1;                       // +0x24
	Owner = building->Owner;               // +0x28; building +0x21C
	unknown_2C = 0;                        // +0x2C
	CoveredType = AbstractType::Building;  // +0x30
	Location = building->Location;         // +0x34; building +0x9C
	CoordStruct const where = building->Location;
	Level = static_cast<signed char>(MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->Level); // +0x50; 0x565730; cell +0x11B, sign-extended
	unknown_54 = -1;                       // +0x54
	unknown_58 = 0;                        // +0x58
	// (DrawRecords: no storage, a step of 10.)
	unknown_74 = flag;                     // +0x74
	RectangleStruct picture;
	Bounds = *building->GetRenderDimensions(&picture); // +0x40; slot 75
	Array.AddItem(this); // inlined
	// IndexClass::Add_Index inlined; a table that cannot grow leaves the
	// object out.
	Index.Add_Index(IndexKey(CellStruct{CellOf(Location.X), CellOf(Location.Y)}, CoveredType), this);

	building->IsFogged = true; // +0x6E7
	int const shape = building->GetShapeNumber(); // 0x43EF90
	BuildingTypeClass * const type = building->Type; // +0x520
	bool mark = false;
	if ((type->LaserFence && (building->LaserFenceFrame == 12 || building->LaserFenceFrame == 8)) // +0x16BF; +0x618
		|| type->FirestormWall) { // +0x16C0
		mark = true;
	}
	DrawRecord own;
	own.Type = type;
	own.Frame = shape;
	own.Flag08 = mark;
	own.Unknown0C = 0;
	DrawRecords.AddItem(own); // inlined

	for (AnimClass * anim : building->Anims) { // +0x55C, 21 of them
		if (anim == nullptr) {
			continue;
		}
		anim->IsFogged = true; // +0x199
		AnimTypeClass * const animType = anim->Type; // +0xC8
		RectangleStruct animBounds;
		anim->GetDimensions(&animBounds); // slot 74
		// Drawing::Union inlined.
		RectangleStruct const before = Bounds;
		Drawing::Union(&Bounds, before, animBounds);
		DrawRecord record;
		record.Type = animType;
		record.Frame = anim->Animation.Value + animType->Start; // +0xAC; type +0x2B4
		record.Flag08 = false;
		record.Unknown0C = anim->ZAdjust; // +0x100
		DrawRecords.AddItem(record); // inlined
	}

	// The view (0x887324) is read unchecked in the original; without one
	// nothing is registered and the rectangle stays in view pixels.
	if (TacticalClass::Instance != nullptr) {
		TacticalClass::Instance->RegisterDirtyArea(Bounds, false);
		Bounds.X += TacticalClass::Instance->TacticalPos.X; // +0xB0
		Bounds.Y += TacticalClass::Instance->TacticalPos.Y; // +0xB4
	}
}

#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "terrain/terrainclass.h"

namespace {

// 0x8B3D68: the height of one level in leptons (initialvalues).
int const & LevelHeight_8B3D68 = InitialValues::g_8b3d68;

} // namespace

// gamemd 0x4D0980 FoggedObjectClass::FoggedObjectClass(CoordStruct *, int, int) (overlay) (?)
FoggedObjectClass::FoggedObjectClass(OverlayTag, CoordStruct const * location, int overlay, int frame)
{
	unknown_24 = overlay;                 // +0x24
	Owner = nullptr;                      // +0x28
	unknown_2C = frame;                   // +0x2C
	CoveredType = AbstractType::Overlay;  // +0x30
	Location = *location;                 // +0x34
	// The executable hands the whole CoordStruct to 0x565730.
	Point2D const where{location->X, location->Y};
	Level = static_cast<signed char>(MapClass::Instance.GetTargetCell(where)->Level); // 0x565730; cell +0x11B, sign-extended
	unknown_54 = -1;                      // +0x54
	unknown_58 = 0;                       // +0x58
	// (DrawRecords: no storage, a step of 10.)
	unknown_74 = true;                    // +0x74
	CellClass * const cell = MapClass::Instance.GetTargetCell(where); // 0x565730 again
	RectangleStruct shapeRect;
	RectangleStruct const * const shadow = cell->ShapeRect(&shapeRect); // 0x47FDE0
	RectangleStruct containingRect;
	RectangleStruct const * const picture = cell->GetContainingRect(&containingRect); // 0x47FB90
	Drawing::Union(&Bounds, *picture, *shadow); // inlined; +0x40
	Bounds.X += TacticalClass::Instance->TacticalPos.X; // 0x887324 +0xB0
	Bounds.Y += TacticalClass::Instance->TacticalPos.Y; // +0xB4
	Bounds.X -= DSurface::ViewBounds.X;                 // 0x886FA0
	Bounds.Y -= DSurface::ViewBounds.Y;                 // 0x886FA4
	Array.AddItem(this); // inlined
	// IndexClass::Add_Index inlined; a table that cannot grow leaves the
	// object out.
	Index.Add_Index(IndexKey(CellStruct{CellOf(Location.X), CellOf(Location.Y)}, CoveredType), this);
}

// gamemd 0x4D0C40 FoggedObjectClass::FoggedObjectClass(CoordStruct *, int, int) (smudge) (?)
FoggedObjectClass::FoggedObjectClass(SmudgeTag, CoordStruct const * location, int smudge, int frame)
{
	unknown_24 = -1;                     // +0x24
	Owner = nullptr;                     // +0x28
	unknown_2C = 0;                      // +0x2C
	CoveredType = AbstractType::Smudge;  // +0x30
	Point2D const where{location->X, location->Y}; // the executable hands the whole CoordStruct to 0x565730
	Level = static_cast<signed char>(MapClass::Instance.GetTargetCell(where)->Level); // 0x565730; cell +0x11B
	unknown_54 = smudge;                 // +0x54
	unknown_58 = frame;                  // +0x58
	// (DrawRecords: no storage, a step of 10.)
	unknown_74 = true;                   // +0x74
	CellClass const * const cell = MapClass::Instance.GetTargetCell(where); // 0x565730 again
	CoordStruct const ground{location->X, location->Y,
		static_cast<signed char>(cell->Level) * LevelHeight_8B3D68}; // 0x8B3D68
	Location = ground;                   // +0x34
	Point2D client;
	TacticalClass::Instance->CoordsToClient(&ground, &client); // 0x887324; 0x6D2140
	Bounds = RectangleStruct{client.X - 30, client.Y - 15, 60, 30}; // +0x40
	Bounds.X += TacticalClass::Instance->TacticalPos.X; // +0xB0
	Bounds.Y += TacticalClass::Instance->TacticalPos.Y; // +0xB4
	Array.AddItem(this); // inlined
	// IndexClass::Add_Index inlined (Increase_Table_Size too).
	Index.Add_Index(IndexKey(CellStruct{CellOf(Location.X), CellOf(Location.Y)}, CoveredType), this);
}

// gamemd 0x4D1370 FoggedObjectClass::FoggedObjectClass(TerrainClass *) (?)
FoggedObjectClass::FoggedObjectClass(TerrainClass * terrain)
{
	unknown_24 = -1;                     // +0x24
	Owner = nullptr;                     // +0x28
	unknown_2C = 0;                      // +0x2C
	CoveredType = AbstractType::Terrain; // +0x30
	Location = terrain->Location;        // +0x34; terrain +0x9C
	CoordStruct const where = terrain->Location;
	Level = static_cast<signed char>(MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->Level); // 0x565730; cell +0x11B
	unknown_54 = -1;                     // +0x54
	unknown_58 = 0;                      // +0x58
	// (DrawRecords: no storage, a step of 10.)
	unknown_74 = true;                   // +0x74
	RectangleStruct picture;
	Bounds = *terrain->GetRenderDimensions(&picture); // +0x40; slot 75
	Bounds.X += TacticalClass::Instance->TacticalPos.X; // 0x887324 +0xB0
	Bounds.Y += TacticalClass::Instance->TacticalPos.Y; // +0xB4
	Array.AddItem(this); // inlined
	DrawRecord own;
	own.Type = terrain->Type; // +0xC8
	own.Frame = 0;
	// Quirk (not modelled): the executable sets only the low byte of the
	// stack dword it stores at +0x08, so the record's padding keeps the
	// upper three bytes of the slot 75 rectangle's Width; a save writes
	// them, the game never reads them.
	own.Flag08 = false;
	own.Unknown0C = 0;
	DrawRecords.AddItem(own); // inlined
	// IndexClass::Add_Index inlined (Increase_Table_Size too).
	Index.Add_Index(IndexKey(CellStruct{CellOf(Location.X), CellOf(Location.Y)}, CoveredType), this);
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for FoggedObjectClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x45AC90 VectorClass<FoggedObjectClass *>::~VectorClass() (deleting)
// gamemd 0x45AB00 DynamicVectorClass<FoggedObjectClass *>::~DynamicVectorClass() (deleting)
template VectorClass<FoggedObjectClass *>::~VectorClass();
// gamemd 0x45A640 VectorClass<FoggedObjectClass *>::operator==(VectorClass<FoggedObjectClass *> const &) const
template bool VectorClass<FoggedObjectClass *>::operator==(VectorClass<FoggedObjectClass *> const &) const;
// gamemd 0x45AB50 VectorClass<FoggedObjectClass *>::SetCapacity(int, FoggedObjectClass * *)
template bool VectorClass<FoggedObjectClass *>::SetCapacity(int, FoggedObjectClass * *);
// gamemd 0x45A680 DynamicVectorClass<FoggedObjectClass *>::SetCapacity(int, FoggedObjectClass * *)
template bool DynamicVectorClass<FoggedObjectClass *>::SetCapacity(int, FoggedObjectClass * *);
// gamemd 0x45AC00 VectorClass<FoggedObjectClass *>::Clear()
template void VectorClass<FoggedObjectClass *>::Clear();
// gamemd 0x45A070 DynamicVectorClass<FoggedObjectClass *>::Clear()
template void DynamicVectorClass<FoggedObjectClass *>::Clear();
// gamemd 0x45AC30 VectorClass<FoggedObjectClass *>::FindItemIndex(FoggedObjectClass * const &) const
template int VectorClass<FoggedObjectClass *>::FindItemIndex(FoggedObjectClass * const &) const;
// gamemd 0x45A730 DynamicVectorClass<FoggedObjectClass *>::FindItemIndex(FoggedObjectClass * const &) const
template int DynamicVectorClass<FoggedObjectClass *>::FindItemIndex(FoggedObjectClass * const &) const;
// gamemd 0x45AC70 VectorClass<FoggedObjectClass *>::GetItemIndex(FoggedObjectClass * const *) const
// gamemd 0x45A0A0 VectorClass<FoggedObjectClass *>::GetItemIndex(FoggedObjectClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<FoggedObjectClass *>::GetItemIndex(FoggedObjectClass * const *) const;
// gamemd 0x45A0C0 VectorClass<FoggedObjectClass *>::GetItem(int) const
template FoggedObjectClass * VectorClass<FoggedObjectClass *>::GetItem(int) const;

// The vector functions the executable holds for FoggedObjectClass::DrawRecord:
// each is a template body of runtime/vectorclass.h again (tools/vectors.py
// compared its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4D2D10 VectorClass<FoggedObjectClass::DrawRecord>::~VectorClass() (deleting)
// gamemd 0x4D2D60 DynamicVectorClass<FoggedObjectClass::DrawRecord>::~DynamicVectorClass() (deleting)
template VectorClass<FoggedObjectClass::DrawRecord>::~VectorClass();
// gamemd 0x4D2B20 VectorClass<FoggedObjectClass::DrawRecord>::Clear()
template void VectorClass<FoggedObjectClass::DrawRecord>::Clear();
// gamemd 0x4D2930 DynamicVectorClass<FoggedObjectClass::DrawRecord>::Clear()
template void DynamicVectorClass<FoggedObjectClass::DrawRecord>::Clear();
// gamemd 0x4D2BA0 VectorClass<FoggedObjectClass::DrawRecord>::GetItemIndex(FoggedObjectClass::DrawRecord const *) const
// gamemd 0x4D2960 VectorClass<FoggedObjectClass::DrawRecord>::GetItemIndex(FoggedObjectClass::DrawRecord const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<FoggedObjectClass::DrawRecord>::GetItemIndex(FoggedObjectClass::DrawRecord const *) const;
// gamemd 0x4D2980 VectorClass<FoggedObjectClass::DrawRecord>::GetItem(int) const
template FoggedObjectClass::DrawRecord VectorClass<FoggedObjectClass::DrawRecord>::GetItem(int) const;
// The three below (vectors.tsv: "differs"; read in the disassembly, wave
// 15b) are the template bodies over the 16-byte record, comparing with
// DrawRecord's operator== (the type and the frame).
// gamemd 0x4D29B0 VectorClass<FoggedObjectClass::DrawRecord>::operator==(VectorClass<FoggedObjectClass::DrawRecord> const &) const
template bool VectorClass<FoggedObjectClass::DrawRecord>::operator==(VectorClass<FoggedObjectClass::DrawRecord> const &) const;
// gamemd 0x4D2B50 VectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const
template int VectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const;
// gamemd 0x4D2CD0 DynamicVectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const
template int DynamicVectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const;

#include "foggedobject/foggedobjectclass.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "types/objecttypeclass.h"

#include <cstdint>
#include <new>

DynamicVectorClass<FoggedObjectClass *> FoggedObjectClass::Array; // 0x8B3D10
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
long FoggedObjectClass::Save(IStream * stream, int clearDirty)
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
long FoggedObjectClass::Load(IStream * stream)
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
		if (DrawRecords.AddItem(record)) { // inlined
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
long FoggedObjectClass::GetClassID(ClassID * id) const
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

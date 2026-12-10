#include "base/baseclass.h"

#include "runtime/crc.h"

// gamemd 0x42F180 BaseClass::ComputeCRC(CRCEngine &) const
void BaseClass::ComputeCRC(CRCEngine & crc) const
{
	crc(BaseNodes.Count);
	// The count is read again on every pass, the items through the
	// vector each time.
	for (int i = 0; i < BaseNodes.Count; ++i) {
		crc(BaseNodes.Items[i].BuildingTypeIndex);
		crc(BaseNodes.Items[i].MapCoords.X);
		crc(BaseNodes.Items[i].MapCoords.Y);
	}
}

// gamemd 0x42F380 BaseClass::FailedToPlaceNode(BaseNodeClass*)
int BaseClass::FailedToPlaceNode(BaseNodeClass * node)
{
	if (node == nullptr) {
		return 0;
	}
	return ++node->Attempts;
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"

// gamemd 0x42F260 BaseClass::MarkNodePlaced(BuildingClass *) (?)
void BaseClass::MarkNodePlaced(BuildingClass * building)
{
	BaseNodeClass * found = nullptr;
	if (building->Owner == Owner) { // +0x21C, +0x74
		for (int i = 0; i < BaseNodes.Count; ++i) {
			BaseNodeClass * const node = &BaseNodes.Items[i];
			if (building->Type->ArrayIndex == node->BuildingTypeIndex) { // +0x520, +0xDF8
				CellStruct where;
				CellStruct const * const at = building->GetMapCoords(&where); // slot 110
				if (at->X == node->MapCoords.X && at->Y == node->MapCoords.Y) {
					found = node;
					break;
				}
			}
		}
	}
	if (found == nullptr) {
		if (building->Type->UndeploysInto == nullptr) { // +0x408
			return;
		}
		for (int i = 0; i < BaseNodes.Count; ++i) {
			BaseNodeClass * const node = &BaseNodes.Items[i];
			if (node->BuildingTypeIndex == building->Type->ArrayIndex && !node->Placed) {
				found = node;
				break;
			}
		}
		if (found == nullptr) {
			return;
		}
	}
	found->Placed = true; // +0x08
	found->Attempts = 0;  // +0x0C
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for BaseNodeClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x42FB50 VectorClass<BaseNodeClass>::~VectorClass() (deleting)
// gamemd 0x42F970 DynamicVectorClass<BaseNodeClass>::~DynamicVectorClass() (deleting)
template VectorClass<BaseNodeClass>::~VectorClass();
// gamemd 0x42FAB0 VectorClass<BaseNodeClass>::Clear()
template void VectorClass<BaseNodeClass>::Clear();
// gamemd 0x42F3A0 DynamicVectorClass<BaseNodeClass>::Clear()
template void DynamicVectorClass<BaseNodeClass>::Clear();
// gamemd 0x42FB30 VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const
// gamemd 0x42F3D0 VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<BaseNodeClass>::GetItemIndex(BaseNodeClass const *) const;
// gamemd 0x42F3F0 VectorClass<BaseNodeClass>::GetItem(int) const
template BaseNodeClass VectorClass<BaseNodeClass>::GetItem(int) const;
// The five below (vectors.tsv: "differs"; read in the disassembly, wave
// 15b) are the template bodies over the 16-byte node: equality is
// BaseNodeClass's operator== (type and cell, the words at +0x00, +0x04 and
// +0x06), SetCapacity copies whole nodes (four dwords each).
// gamemd 0x42F490 VectorClass<BaseNodeClass>::operator==(VectorClass<BaseNodeClass> const &) const
template bool VectorClass<BaseNodeClass>::operator==(VectorClass<BaseNodeClass> const &) const;
// gamemd 0x42F9C0 VectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *)
template bool VectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *);
// gamemd 0x42F4F0 DynamicVectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *)
template bool DynamicVectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *);
// gamemd 0x42FAE0 VectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const
template int VectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const;
// gamemd 0x42F5E0 DynamicVectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const
template int DynamicVectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const;

#include "ini/cciniclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace TriggerImage;

namespace {

// A list's header in the image: the vtable word zero, Items as an id,
// Capacity, the two flags, Count, CapacityIncrement.
template<class T>
void Put_List(unsigned char * image, int offset, DynamicVectorClass<T> const & list)
{
	Put32(image, offset + 0x04, IdOf(list.Items));
	Put32(image, offset + 0x08, static_cast<unsigned>(list.Capacity));
	image[offset + 0x0C] = list.IsInitialized ? 1 : 0;
	image[offset + 0x0D] = list.IsAllocated ? 1 : 0;
	Put32(image, offset + 0x10, static_cast<unsigned>(list.Count));
	Put32(image, offset + 0x14, static_cast<unsigned>(list.CapacityIncrement));
}

// The loading constructor's work on one list (VectorClass's constructor
// with no storage, then DynamicVectorClass's part): nothing held, nothing
// freed.
template<class T>
void Empty_List(DynamicVectorClass<T> & list)
{
	list.Items = nullptr;
	list.Capacity = 0;
	list.IsInitialized = true;
	list.IsAllocated = false;
	list.CapacityIncrement = 10;
	list.Count = 0;
}

// A node as it lies in memory (16 bytes): the type, the cell, Placed and
// the three bytes after it (zero here: the executable writes whatever the
// node's padding holds), Attempts.
void Put_Node(unsigned char * bytes, BaseNodeClass const & node)
{
	std::memset(bytes, 0, 16);
	Put32(bytes, 0x00, static_cast<unsigned>(node.BuildingTypeIndex));
	Put16(bytes, 0x04, static_cast<unsigned>(static_cast<unsigned short>(node.MapCoords.X)));
	Put16(bytes, 0x06, static_cast<unsigned>(static_cast<unsigned short>(node.MapCoords.Y)));
	bytes[0x08] = node.Placed ? 1 : 0;
	Put32(bytes, 0x0C, static_cast<unsigned>(node.Attempts));
}

BaseNodeClass Get_Node(unsigned char const * bytes)
{
	BaseNodeClass node;
	node.BuildingTypeIndex = static_cast<int>(Get32(bytes, 0x00));
	node.MapCoords.X = static_cast<short>(Get16(bytes, 0x04));
	node.MapCoords.Y = static_cast<short>(Get16(bytes, 0x06));
	node.Placed = bytes[0x08] != 0;
	node.Attempts = static_cast<int>(Get32(bytes, 0x0C));
	return node;
}

void Put_Cell(unsigned char * bytes, CellStruct cell)
{
	Put16(bytes, 0, static_cast<unsigned>(static_cast<unsigned short>(cell.X)));
	Put16(bytes, 2, static_cast<unsigned>(static_cast<unsigned short>(cell.Y)));
}

CellStruct Get_Cell(unsigned char const * bytes)
{
	return CellStruct{static_cast<short>(Get16(bytes, 0)), static_cast<short>(Get16(bytes, 2))};
}

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

} // namespace

void BaseClass::Pack_Image(unsigned char * image) const
{
	Put_List(image, 0x04, BaseNodes);
	Put32(image, 0x1C, static_cast<unsigned>(PercentBuilt));
	Put_List(image, 0x20, Cells_24);
	Put_List(image, 0x38, Cells_38);
	Put_Cell(image + 0x50, Center);
	Put32(image, 0x54, static_cast<unsigned>(BaseAreaX));
	Put32(image, 0x58, static_cast<unsigned>(BaseAreaY));
	Put32(image, 0x5C, static_cast<unsigned>(BaseAreaWidth));
	Put32(image, 0x60, static_cast<unsigned>(BaseAreaHeight));
	Put32(image, 0x64, static_cast<unsigned>(WallAreaX));
	Put32(image, 0x68, static_cast<unsigned>(WallAreaY));
	Put32(image, 0x6C, static_cast<unsigned>(WallAreaWidth));
	Put32(image, 0x70, static_cast<unsigned>(WallAreaHeight));
	Put32(image, 0x74, IdOf(Owner));
}

void BaseClass::Unpack_Image(unsigned char const * image)
{
	PercentBuilt = static_cast<int>(Get32(image, 0x1C));
	Center = Get_Cell(image + 0x50);
	BaseAreaX = static_cast<int>(Get32(image, 0x54));
	BaseAreaY = static_cast<int>(Get32(image, 0x58));
	BaseAreaWidth = static_cast<int>(Get32(image, 0x5C));
	BaseAreaHeight = static_cast<int>(Get32(image, 0x60));
	WallAreaX = static_cast<int>(Get32(image, 0x64));
	WallAreaY = static_cast<int>(Get32(image, 0x68));
	WallAreaWidth = static_cast<int>(Get32(image, 0x6C));
	WallAreaHeight = static_cast<int>(Get32(image, 0x70));
	Owner = FromId<HouseClass>(Get32(image, 0x74));
}

// gamemd 0x42E6F0 BaseClass::BaseClass()
BaseClass::BaseClass()
{
	// The lists by VectorClass's constructor (0x42FC40 for the nodes,
	// 0x42FCB0 for the cells), then DynamicVectorClass's vtable, Count 0
	// and CapacityIncrement 10 in line; the other fields by their
	// initializers (every word from +0x50 to +0x74 is zeroed).
}

// gamemd 0x42F1E0 BaseClass::BaseClass(NoInit) (?)
void BaseClass::ConstructNoInit()
{
	Empty_List(BaseNodes); // +0x04 (0x42FC40, then the vtable, 10 and 0)
	Empty_List(Cells_24);  // +0x20 (0x42F670)
	Empty_List(Cells_38);  // +0x38 (0x42F670)
}

// gamemd 0x42EE30 BaseClass::Load(IStream *)
long OPENYR_SYSTEM_CALL BaseClass::Load(IStream * stream)
{
	// The object's own bytes first. A failed read leaves the fields as
	// they were here (the original's raw read may have written part of
	// them).
	unsigned char image[0x78] = {};
	if (Failed(stream->Read(image, 0x78, nullptr))) {
		return 0;
	}
	Unpack_Image(image);
	// The original tests `this` for null before the loading constructors
	// (dropped: a member is never called on null here). Their work, in
	// line: the saved headers are replaced, so the lists are empty.
	ConstructNoInit();

	// The count's word is cleared before the first read only; the node
	// buffer is never cleared (a stack buffer reused for every node).
	unsigned char word[4] = {};
	if (Failed(stream->Read(word, 4, nullptr))) {
		return 0;
	}
	int count = static_cast<int>(Get32(word, 0));
	unsigned char bytes[16] = {};
	for (int i = 0; i < count; ++i) {
		if (Failed(stream->Read(bytes, 16, nullptr))) {
			return 0;
		}
		BaseNodes.AddItem(Get_Node(bytes)); // inlined; a node that does not fit is dropped
	}

	DynamicVectorClass<CellStruct> * const lists[2] = {&Cells_24, &Cells_38};
	for (DynamicVectorClass<CellStruct> * list : lists) {
		if (Failed(stream->Read(word, 4, nullptr))) {
			return 0;
		}
		count = static_cast<int>(Get32(word, 0));
		unsigned char cell[4] = {};
		for (int i = 0; i < count; ++i) {
			if (Failed(stream->Read(cell, 4, nullptr))) {
				return 0;
			}
			list->AddItem(Get_Cell(cell)); // inlined
		}
	}

	// 0x6CF240 on the swizzle manager (0xB0C110); its answer is dropped.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner)); // +0x74
	return 0;
}

// gamemd 0x42F070 BaseClass::Save(IStream *)
long OPENYR_SYSTEM_CALL BaseClass::Save(IStream * stream)
{
	unsigned char image[0x78] = {};
	Pack_Image(image);
	long result = stream->Write(image, 0x78, nullptr);
	if (Failed(result)) {
		return 0;
	}

	// The count goes through a stack word, from which the loop also takes
	// it.
	unsigned char word[4];
	int count = BaseNodes.Count; // +0x14
	Put32(word, 0, static_cast<unsigned>(count));
	result = stream->Write(word, 4, nullptr);
	if (Failed(result)) {
		return 0;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char bytes[16];
		Put_Node(bytes, BaseNodes.Items[i]);
		result = stream->Write(bytes, 16, nullptr);
		if (Failed(result)) {
			return 0;
		}
	}

	DynamicVectorClass<CellStruct> const * const lists[2] = {&Cells_24, &Cells_38}; // +0x30, +0x48
	for (DynamicVectorClass<CellStruct> const * list : lists) {
		count = list->Count;
		Put32(word, 0, static_cast<unsigned>(count));
		result = stream->Write(word, 4, nullptr);
		if (Failed(result)) {
			return 0;
		}
		for (int i = 0; i < count; ++i) {
			unsigned char cell[4];
			Put_Cell(cell, list->Items[i]);
			result = stream->Write(cell, 4, nullptr);
			if (Failed(result)) {
				return 0;
			}
		}
	}
	return result;
}

// gamemd 0x42EBE0 BaseClass::Read_INI(CCINIClass &, char const *) (?)
void BaseClass::Read_INI(CCINIClass & ini, char const * section)
{
	ini.Reset(); // 0x526B00
	PercentBuilt = ini.ReadInteger(section, "PercentBuilt", PercentBuilt); // +0x1C; 0x8189A0
	int const count = ini.ReadInteger(section, "NodeCount", 0);           // 0x818994
	for (int i = 0; i < count; ++i) {
		char key[16]; // room for any int
		std::sprintf(key, "%03d", i); // 0x81898C
		char buffer[0x80];
		ini.ReadString(section, key, nullptr, buffer, sizeof(buffer));
		// strtok (0x7C9CC2) over "," (0x817F70); atoi (0x7C9BFD). A
		// missing token faults in atoi.
		auto const number = [](char const * token) {
			if constexpr (Fixes::Enabled) {
				// FIX BaseINIMissingToken: the executable hands atoi the
				// null of a missing token (a fault); this reads it as 0.
				if (token == nullptr) {
					return 0;
				}
			}
			return std::atoi(token);
		};
		int type;
		if (buffer[0] == '-') {
			type = number(std::strtok(buffer, ","));
		} else {
			// An empty value gives a null token, which FindIndex (0x45E7B0)
			// answers -1 for by its own test.
			type = BuildingTypeClass::FindIndex(std::strtok(buffer, ","));
		}
		short const x = static_cast<short>(number(std::strtok(nullptr, ",")));
		short const y = static_cast<short>(number(std::strtok(nullptr, ",")));
		BaseNodeClass node;
		node.BuildingTypeIndex = type;
		node.MapCoords = CellStruct{x, y};
		// Modelling: Placed and Attempts come from two stack words the
		// executable never writes (stale garbage C++ cannot reproduce);
		// false and 0 here.
		node.Placed = false;
		node.Attempts = 0;
		BaseNodes.AddItem(node); // inlined
	}
}

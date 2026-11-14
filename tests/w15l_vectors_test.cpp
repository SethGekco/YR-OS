// Wave 15b (lower): the vector functions of 0x401000-0x4FFFFF still
// unclaimed. The pointer ones are the template bodies of
// runtime/vectorclass.h again (tools/vectors.py matched their normalized
// pseudocode; their bytes equal the reference's but for call displacements
// and the vtable immediate) and get the shared checks of w9v_vectors.h. The
// CellStruct, ConnectionData, BaseNodeClass, unsigned short and
// DrawRecord ones were read in the disassembly; the checks below pin how
// they compare, search, copy and (DrawRecord) construct items. Expected
// values by hand from the asm of each function.
// VERIFIES 0x40C110 (VectorClass<CommandClass const *>::~VectorClass(), deleting)
// VERIFIES 0x40C160 (DynamicVectorClass<CommandClass const *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x40BEB0 (VectorClass<CommandClass const *>::operator==(VectorClass<CommandClass const *> const &) const)
// VERIFIES 0x40BEF0 (VectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *))
// VERIFIES 0x40C030 (DynamicVectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *))
// VERIFIES 0x40BFA0 (VectorClass<CommandClass const *>::Clear())
// VERIFIES 0x40BE50 (DynamicVectorClass<CommandClass const *>::Clear())
// VERIFIES 0x40BFD0 (VectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const)
// VERIFIES 0x40C0E0 (DynamicVectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const)
// VERIFIES 0x40C010 (VectorClass<CommandClass const *>::GetItemIndex(CommandClass const * const *) const)
// VERIFIES 0x40BE80 (VectorClass<CommandClass const *>::GetItemIndex(CommandClass const * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x40BEA0 (VectorClass<CommandClass const *>::GetItem(int) const)
// VERIFIES 0x40CAE0 (VectorClass<IsometricTileClass *>::~VectorClass(), deleting)
// VERIFIES 0x40CB30 (DynamicVectorClass<IsometricTileClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x40C880 (VectorClass<IsometricTileClass *>::operator==(VectorClass<IsometricTileClass *> const &) const)
// VERIFIES 0x40C8C0 (VectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *))
// VERIFIES 0x40CA00 (DynamicVectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *))
// VERIFIES 0x40C970 (VectorClass<IsometricTileClass *>::Clear())
// VERIFIES 0x40C820 (DynamicVectorClass<IsometricTileClass *>::Clear())
// VERIFIES 0x40C9A0 (VectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const)
// VERIFIES 0x40CAB0 (DynamicVectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const)
// VERIFIES 0x40C9E0 (VectorClass<IsometricTileClass *>::GetItemIndex(IsometricTileClass * const *) const)
// VERIFIES 0x40C850 (VectorClass<IsometricTileClass *>::GetItemIndex(IsometricTileClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x40C870 (VectorClass<IsometricTileClass *>::GetItem(int) const)
// VERIFIES 0x42FBA0 (VectorClass<CellStruct>::~VectorClass(), deleting)
// VERIFIES 0x42FBF0 (DynamicVectorClass<CellStruct>::~DynamicVectorClass(), deleting)
// VERIFIES 0x42F620 (VectorClass<CellStruct>::operator==(VectorClass<CellStruct> const &) const)
// VERIFIES 0x42F6F0 (VectorClass<CellStruct>::SetCapacity(int, CellStruct *))
// VERIFIES 0x42F860 (DynamicVectorClass<CellStruct>::SetCapacity(int, CellStruct *))
// VERIFIES 0x42F420 (DynamicVectorClass<CellStruct>::Clear())
// VERIFIES 0x42F7F0 (VectorClass<CellStruct>::FindItemIndex(CellStruct const &) const)
// VERIFIES 0x42F930 (DynamicVectorClass<CellStruct>::FindItemIndex(CellStruct const &) const)
// VERIFIES 0x42F840 (VectorClass<CellStruct>::GetItemIndex(CellStruct const *) const)
// VERIFIES 0x42F450 (VectorClass<CellStruct>::GetItemIndex(CellStruct const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x42F470 (VectorClass<CellStruct>::GetItem(int) const)
// VERIFIES 0x45ACE0 (VectorClass<Reestablish *>::~VectorClass(), deleting)
// VERIFIES 0x45AD30 (DynamicVectorClass<Reestablish *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x45A760 (VectorClass<Reestablish *>::operator==(VectorClass<Reestablish *> const &) const)
// VERIFIES 0x45A7A0 (VectorClass<Reestablish *>::SetCapacity(int, Reestablish * *))
// VERIFIES 0x45A8E0 (DynamicVectorClass<Reestablish *>::SetCapacity(int, Reestablish * *))
// VERIFIES 0x45A850 (VectorClass<Reestablish *>::Clear())
// VERIFIES 0x45A0D0 (DynamicVectorClass<Reestablish *>::Clear())
// VERIFIES 0x45A880 (VectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const)
// VERIFIES 0x45A990 (DynamicVectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const)
// VERIFIES 0x45A8C0 (VectorClass<Reestablish *>::GetItemIndex(Reestablish * const *) const)
// VERIFIES 0x45A100 (VectorClass<Reestablish *>::GetItemIndex(Reestablish * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x45A120 (VectorClass<Reestablish *>::GetItem(int) const)
// VERIFIES 0x48AFD0 (VectorClass<DamageGroup *>::~VectorClass(), deleting)
// VERIFIES 0x48B020 (DynamicVectorClass<DamageGroup *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x48AD70 (VectorClass<DamageGroup *>::operator==(VectorClass<DamageGroup *> const &) const)
// VERIFIES 0x48ADB0 (VectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *))
// VERIFIES 0x48AEF0 (DynamicVectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *))
// VERIFIES 0x48AE60 (VectorClass<DamageGroup *>::Clear())
// VERIFIES 0x48AD10 (DynamicVectorClass<DamageGroup *>::Clear())
// VERIFIES 0x48AE90 (VectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const)
// VERIFIES 0x48AFA0 (DynamicVectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const)
// VERIFIES 0x48AED0 (VectorClass<DamageGroup *>::GetItemIndex(DamageGroup * const *) const)
// VERIFIES 0x48AD40 (VectorClass<DamageGroup *>::GetItemIndex(DamageGroup * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x48AD60 (VectorClass<DamageGroup *>::GetItem(int) const)
// VERIFIES 0x4A14A0 (VectorClass<ConnectionData>::~VectorClass(), deleting)
// VERIFIES 0x4A0E10 (DynamicVectorClass<ConnectionData>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4A0F80 (VectorClass<ConnectionData>::operator==(VectorClass<ConnectionData> const &) const)
// VERIFIES 0x4A0FE0 (VectorClass<ConnectionData>::SetCapacity(int, ConnectionData *))
// VERIFIES 0x4A1140 (DynamicVectorClass<ConnectionData>::SetCapacity(int, ConnectionData *))
// VERIFIES 0x4A10A0 (VectorClass<ConnectionData>::Clear())
// VERIFIES 0x4A0EB0 (DynamicVectorClass<ConnectionData>::Clear())
// VERIFIES 0x4A10D0 (VectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const)
// VERIFIES 0x4A1200 (DynamicVectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const)
// VERIFIES 0x4A1120 (VectorClass<ConnectionData>::GetItemIndex(ConnectionData const *) const)
// VERIFIES 0x4A0EE0 (VectorClass<ConnectionData>::GetItemIndex(ConnectionData const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4A0F00 (VectorClass<ConnectionData>::GetItem(int) const)
// VERIFIES 0x4A14F0 (VectorClass<IConnectionPoint *>::~VectorClass(), deleting)
// VERIFIES 0x4A0E60 (DynamicVectorClass<IConnectionPoint *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4A1240 (VectorClass<IConnectionPoint *>::operator==(VectorClass<IConnectionPoint *> const &) const)
// VERIFIES 0x4A1280 (VectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *))
// VERIFIES 0x4A13C0 (DynamicVectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *))
// VERIFIES 0x4A1330 (VectorClass<IConnectionPoint *>::Clear())
// VERIFIES 0x4A0F20 (DynamicVectorClass<IConnectionPoint *>::Clear())
// VERIFIES 0x4A1360 (VectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const)
// VERIFIES 0x4A1470 (DynamicVectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const)
// VERIFIES 0x4A13A0 (VectorClass<IConnectionPoint *>::GetItemIndex(IConnectionPoint * const *) const)
// VERIFIES 0x4A0F50 (VectorClass<IConnectionPoint *>::GetItemIndex(IConnectionPoint * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4A0F70 (VectorClass<IConnectionPoint *>::GetItem(int) const)
// VERIFIES 0x4A4D90 (VectorClass<DDSurfaceDesc *>::~VectorClass(), deleting)
// VERIFIES 0x4A4DE0 (DynamicVectorClass<DDSurfaceDesc *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4A4B30 (VectorClass<DDSurfaceDesc *>::operator==(VectorClass<DDSurfaceDesc *> const &) const)
// VERIFIES 0x4A4B70 (VectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *))
// VERIFIES 0x4A4CB0 (DynamicVectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *))
// VERIFIES 0x4A4C20 (VectorClass<DDSurfaceDesc *>::Clear())
// VERIFIES 0x4A4AD0 (DynamicVectorClass<DDSurfaceDesc *>::Clear())
// VERIFIES 0x4A4C50 (VectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const)
// VERIFIES 0x4A4D60 (DynamicVectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const)
// VERIFIES 0x4A4C90 (VectorClass<DDSurfaceDesc *>::GetItemIndex(DDSurfaceDesc * const *) const)
// VERIFIES 0x4A4B00 (VectorClass<DDSurfaceDesc *>::GetItemIndex(DDSurfaceDesc * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4A4B20 (VectorClass<DDSurfaceDesc *>::GetItem(int) const)
// VERIFIES 0x4BA1B0 (VectorClass<ButtonFadeEffect *>::~VectorClass(), deleting)
// VERIFIES 0x4BA200 (DynamicVectorClass<ButtonFadeEffect *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4B9CA0 (VectorClass<ButtonFadeEffect *>::operator==(VectorClass<ButtonFadeEffect *> const &) const)
// VERIFIES 0x4B9CE0 (VectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *))
// VERIFIES 0x4B9E20 (DynamicVectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *))
// VERIFIES 0x4B9D90 (VectorClass<ButtonFadeEffect *>::Clear())
// VERIFIES 0x4B9BE0 (DynamicVectorClass<ButtonFadeEffect *>::Clear())
// VERIFIES 0x4B9DC0 (VectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const)
// VERIFIES 0x4B9ED0 (DynamicVectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const)
// VERIFIES 0x4B9E00 (VectorClass<ButtonFadeEffect *>::GetItemIndex(ButtonFadeEffect * const *) const)
// VERIFIES 0x4B9C10 (VectorClass<ButtonFadeEffect *>::GetItemIndex(ButtonFadeEffect * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4B9C30 (VectorClass<ButtonFadeEffect *>::GetItem(int) const)
// VERIFIES 0x4BA250 (VectorClass<CrossDissolveEffect *>::~VectorClass(), deleting)
// VERIFIES 0x4BA2A0 (DynamicVectorClass<CrossDissolveEffect *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4B9F00 (VectorClass<CrossDissolveEffect *>::operator==(VectorClass<CrossDissolveEffect *> const &) const)
// VERIFIES 0x4B9F40 (VectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *))
// VERIFIES 0x4BA080 (DynamicVectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *))
// VERIFIES 0x4B9FF0 (VectorClass<CrossDissolveEffect *>::Clear())
// VERIFIES 0x4B9C40 (DynamicVectorClass<CrossDissolveEffect *>::Clear())
// VERIFIES 0x4BA020 (VectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const)
// VERIFIES 0x4BA130 (DynamicVectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const)
// VERIFIES 0x4BA060 (VectorClass<CrossDissolveEffect *>::GetItemIndex(CrossDissolveEffect * const *) const)
// VERIFIES 0x4B9C70 (VectorClass<CrossDissolveEffect *>::GetItemIndex(CrossDissolveEffect * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4B9C90 (VectorClass<CrossDissolveEffect *>::GetItem(int) const)
// VERIFIES 0x4C4C60 (VectorClass<EgoClass *>::~VectorClass(), deleting)
// VERIFIES 0x4C4CB0 (DynamicVectorClass<EgoClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4C4A00 (VectorClass<EgoClass *>::operator==(VectorClass<EgoClass *> const &) const)
// VERIFIES 0x4C4A40 (VectorClass<EgoClass *>::SetCapacity(int, EgoClass * *))
// VERIFIES 0x4C4B80 (DynamicVectorClass<EgoClass *>::SetCapacity(int, EgoClass * *))
// VERIFIES 0x4C4AF0 (VectorClass<EgoClass *>::Clear())
// VERIFIES 0x4C49A0 (DynamicVectorClass<EgoClass *>::Clear())
// VERIFIES 0x4C4B20 (VectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const)
// VERIFIES 0x4C4C30 (DynamicVectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const)
// VERIFIES 0x4C4B60 (VectorClass<EgoClass *>::GetItemIndex(EgoClass * const *) const)
// VERIFIES 0x4C49D0 (VectorClass<EgoClass *>::GetItemIndex(EgoClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4C49F0 (VectorClass<EgoClass *>::GetItem(int) const)
// VERIFIES 0x4F2B60 (VectorClass<GraphicMenuItem *>::~VectorClass(), deleting)
// VERIFIES 0x4F2BB0 (DynamicVectorClass<GraphicMenuItem *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x4F28E0 (VectorClass<GraphicMenuItem *>::operator==(VectorClass<GraphicMenuItem *> const &) const)
// VERIFIES 0x4F2920 (VectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *))
// VERIFIES 0x4F2A60 (DynamicVectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *))
// VERIFIES 0x4F29D0 (VectorClass<GraphicMenuItem *>::Clear())
// VERIFIES 0x4F2850 (DynamicVectorClass<GraphicMenuItem *>::Clear())
// VERIFIES 0x4F2A00 (VectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const)
// VERIFIES 0x4F2B10 (DynamicVectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const)
// VERIFIES 0x4F2A40 (VectorClass<GraphicMenuItem *>::GetItemIndex(GraphicMenuItem * const *) const)
// VERIFIES 0x4F2880 (VectorClass<GraphicMenuItem *>::GetItemIndex(GraphicMenuItem * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x4F28A0 (VectorClass<GraphicMenuItem *>::GetItem(int) const)
// VERIFIES 0x42D8B0 (VectorClass<unsigned short>::operator==(VectorClass<unsigned short> const &) const)
// VERIFIES 0x42D9D0 (VectorClass<unsigned short>::FindItemIndex(unsigned short const &) const)
// VERIFIES 0x42DAE0 (DynamicVectorClass<unsigned short>::FindItemIndex(unsigned short const &) const)
// VERIFIES 0x42D5F0 (VectorClass<unsigned short>::GetItem(int) const)
// VERIFIES 0x42F490 (VectorClass<BaseNodeClass>::operator==(VectorClass<BaseNodeClass> const &) const)
// VERIFIES 0x42F9C0 (VectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *))
// VERIFIES 0x42F4F0 (DynamicVectorClass<BaseNodeClass>::SetCapacity(int, BaseNodeClass *))
// VERIFIES 0x42FAE0 (VectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const)
// VERIFIES 0x42F5E0 (DynamicVectorClass<BaseNodeClass>::FindItemIndex(BaseNodeClass const &) const)
// VERIFIES 0x4D29B0 (VectorClass<FoggedObjectClass::DrawRecord>::operator==(VectorClass<FoggedObjectClass::DrawRecord> const &) const)
// VERIFIES 0x4D2A10 (VectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int, FoggedObjectClass::DrawRecord *))
// VERIFIES 0x4D2BC0 (DynamicVectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int, FoggedObjectClass::DrawRecord *))
// VERIFIES 0x4D2B50 (VectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const)
// VERIFIES 0x4D2CD0 (DynamicVectorClass<FoggedObjectClass::DrawRecord>::FindItemIndex(FoggedObjectClass::DrawRecord const &) const)
#include "w9v_vectors.h"

#include "base/baseclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "platform/ddraw.h"
#include "runtime/lowervectors.h"
#include "runtime/structures.h"

class ButtonFadeEffect;
class CommandClass;
class CrossDissolveEffect;
class DamageGroup;
class EgoClass;
class GraphicMenuItem;
class IsometricTileClass;
class Reestablish;
struct IConnectionPoint;

using Platform::DDSurfaceDesc;

namespace {

using w9v::Check;

CellStruct MakeCell(int n)
{
	return CellStruct(static_cast<short>(n), static_cast<short>(100 + n));
}

ConnectionData MakeConnection(int n)
{
	ConnectionData data;
	data.Sink = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x2000 + n * 0x10));
	data.Cookie = static_cast<unsigned long>(n + 1);
	return data;
}

// The slots that look at items, for an element made by `make`: operator==
// (every one of Capacity), FindItemIndex (VectorClass's: all Capacity, 0
// when not initialized; DynamicVectorClass's: the first Count), GetItem,
// and both SetCapacity (the items that fit are copied whole).
template<class T, class Make>
void TestItems(char const * type, Make make, T const & halfEqual)
{
	std::string const what = std::string(type) + ": ";
	VectorClass<T> vector;
	Check(what + "SetCapacity(3) owns three", vector.SetCapacity(3) && vector.Capacity == 3 && vector.IsAllocated);
	for (int i = 0; i < 3; ++i) {
		vector.Items[i] = make(i);
	}
	Check(what + "SetCapacity(5) keeps the three", vector.SetCapacity(5) && vector.Capacity == 5
		&& vector.Items[0] == make(0) && vector.Items[2] == make(2));
	vector.Items[3] = make(1);
	vector.Items[4] = make(4);
	Check(what + "FindItemIndex: the first equal item", vector.FindItemIndex(make(1)) == 1
		&& vector.FindItemIndex(make(4)) == 4 && vector.FindItemIndex(make(7)) == -1);
	// Only whole items are equal: one word alike is not enough.
	Check(what + "FindItemIndex: half an item is not equal", vector.FindItemIndex(halfEqual) == -1);
	vector.IsInitialized = false;
	Check(what + "FindItemIndex of an uninitialized vector", vector.FindItemIndex(make(7)) == 0);
	vector.IsInitialized = true;
	Check(what + "GetItem", vector.GetItem(4) == make(4) && vector.GetItem(0) == make(0));

	VectorClass<T> other;
	other.SetCapacity(5);
	for (int i = 0; i < 5; ++i) {
		other.Items[i] = vector.Items[i];
	}
	Check(what + "operator== of equal vectors", vector == other);
	other.Items[2] = halfEqual;
	Check(what + "operator== with half an item different", !(vector == other));
	other.Items[2] = vector.Items[2];
	other.SetCapacity(4);
	Check(what + "operator== with different capacities", !(vector == other));

	T block[2] = {};
	Check(what + "SetCapacity(2, block) copies what fits", vector.SetCapacity(2, block) && vector.Items == block
		&& !vector.IsAllocated && block[0] == make(0) && block[1] == make(1));
	vector.Clear();

	DynamicVectorClass<T> list;
	for (int i = 0; i < 4; ++i) {
		list.AddItem(make(i));
	}
	list.Items[2] = make(1);
	list.Count = 3;
	Check(what + "DynamicVectorClass FindItemIndex: the first Count", list.FindItemIndex(make(1)) == 1
		&& list.FindItemIndex(make(3)) == -1 && list.FindItemIndex(halfEqual) == -1);
	list.IsInitialized = false;
	Check(what + "DynamicVectorClass FindItemIndex ignores the flag", list.FindItemIndex(make(0)) == 0);
	list.IsInitialized = true;
	T small[2] = {};
	Check(what + "DynamicVectorClass SetCapacity(2, block) cuts the count", list.SetCapacity(2, small)
		&& list.Count == 2 && small[0] == make(0) && small[1] == make(1));
	Check(what + "DynamicVectorClass SetCapacity(0) clears", list.SetCapacity(0) && list.Count == 0
		&& list.Capacity == 0);
}

void TestBaseNodes()
{
	auto const node = [](int type, short x, short y, bool placed, int attempts) {
		BaseNodeClass made;
		made.BuildingTypeIndex = type;
		made.MapCoords = CellStruct(x, y);
		made.Placed = placed;
		made.Attempts = attempts;
		return made;
	};
	VectorClass<BaseNodeClass> nodes;
	Check("nodes: SetCapacity(2)", nodes.SetCapacity(2));
	nodes.Items[0] = node(4, 10, 11, true, 3);
	nodes.Items[1] = node(5, 12, 13, false, 0);
	Check("nodes: SetCapacity(3) copies whole nodes", nodes.SetCapacity(3) && nodes.Items[0].Placed
		&& nodes.Items[0].Attempts == 3 && nodes.Items[1].BuildingTypeIndex == 5);
	nodes.Items[2] = node(4, 10, 12, false, 0);
	// Placed and Attempts are not compared.
	Check("nodes: FindItemIndex by type and cell", nodes.FindItemIndex(node(5, 12, 13, true, 9)) == 1
		&& nodes.FindItemIndex(node(4, 10, 12, true, 1)) == 2 && nodes.FindItemIndex(node(4, 11, 11, true, 3)) == -1);
	VectorClass<BaseNodeClass> twin;
	twin.SetCapacity(3);
	for (int i = 0; i < 3; ++i) {
		twin.Items[i] = nodes.Items[i];
	}
	twin.Items[1].Placed = true;
	twin.Items[1].Attempts = 7;
	Check("nodes: operator== ignores Placed and Attempts", nodes == twin);
	twin.Items[1].MapCoords.Y = 14;
	Check("nodes: operator== sees the cell", !(nodes == twin));

	DynamicVectorClass<BaseNodeClass> list;
	list.AddItem(node(1, 1, 1, false, 0));
	list.AddItem(node(2, 2, 2, true, 5));
	Check("nodes: DynamicVectorClass FindItemIndex", list.FindItemIndex(node(2, 2, 2, false, 0)) == 1
		&& list.FindItemIndex(node(2, 2, 3, true, 5)) == -1);
	Check("nodes: DynamicVectorClass SetCapacity(1) cuts the count", list.SetCapacity(1) && list.Count == 1
		&& list.Items[0].BuildingTypeIndex == 1);
	Check("nodes: and grows again keeping the node", list.SetCapacity(4) && list.Count == 1
		&& list.Items[0].MapCoords == CellStruct(1, 1));
}

void TestDrawRecords()
{
	using Record = FoggedObjectClass::DrawRecord;
	auto const record = [](std::uintptr_t type, int frame, bool flag, int z) {
		Record made;
		made.Type = reinterpret_cast<ObjectTypeClass *>(type);
		made.Frame = frame;
		made.Flag08 = flag;
		made.Unknown0C = z;
		return made;
	};
	// A caller's buffer is constructed (zeroed) before the old records are
	// copied in: the records past the old capacity end up zero.
	VectorClass<Record> records;
	Check("records: SetCapacity(1)", records.SetCapacity(1));
	records.Items[0] = record(0x40, 3, true, 9);
	Record buffer[3] = {record(0x50, 1, true, 1), record(0x60, 2, true, 2), record(0x70, 4, true, 4)};
	Check("records: SetCapacity(3, buffer)", records.SetCapacity(3, buffer) && records.Items == buffer
		&& !records.IsAllocated);
	Check("records: the old record copied whole", buffer[0].Type == reinterpret_cast<ObjectTypeClass *>(0x40)
		&& buffer[0].Frame == 3 && buffer[0].Flag08 && buffer[0].Unknown0C == 9);
	Check("records: the others zeroed", buffer[1].Type == nullptr && buffer[1].Frame == 0 && !buffer[1].Flag08
		&& buffer[1].Unknown0C == 0 && buffer[2].Type == nullptr && buffer[2].Unknown0C == 0);
	Check("records: a new block constructed", records.SetCapacity(4) && records.IsAllocated
		&& records.Items[0].Frame == 3 && records.Items[3].Type == nullptr && records.Items[3].Frame == 0
		&& !records.Items[3].Flag08 && records.Items[3].Unknown0C == 0);
	// Equality: type and frame only.
	records.Items[1] = record(0x80, 5, false, 0);
	Check("records: FindItemIndex by type and frame", records.FindItemIndex(record(0x80, 5, true, 7)) == 1
		&& records.FindItemIndex(record(0x80, 6, false, 0)) == -1);
	VectorClass<Record> twin;
	twin.SetCapacity(4);
	for (int i = 0; i < 4; ++i) {
		twin.Items[i] = records.Items[i];
	}
	twin.Items[0].Flag08 = false;
	twin.Items[0].Unknown0C = 1;
	Check("records: operator== ignores the flag and the word at +0x0C", records == twin);
	twin.Items[0].Frame = 8;
	Check("records: operator== sees the frame", !(records == twin));

	DynamicVectorClass<Record> list;
	list.AddItem(record(0x10, 1, false, 0));
	list.AddItem(record(0x20, 2, false, 0));
	Check("records: DynamicVectorClass FindItemIndex", list.FindItemIndex(record(0x20, 2, true, 3)) == 1
		&& list.FindItemIndex(record(0x20, 3, false, 0)) == -1);
	Record small[1] = {record(0x90, 9, true, 9)};
	Check("records: DynamicVectorClass SetCapacity(1, buffer) cuts the count", list.SetCapacity(1, small)
		&& list.Count == 1 && small[0].Type == reinterpret_cast<ObjectTypeClass *>(0x10) && small[0].Frame == 1
		&& !small[0].Flag08);
	Check("records: DynamicVectorClass grows into a zeroed block", list.SetCapacity(3) && list.Count == 1
		&& list.Items[0].Frame == 1 && list.Items[2].Type == nullptr && list.Items[2].Frame == 0);
	Check("records: DynamicVectorClass SetCapacity(0)", list.SetCapacity(0) && list.Count == 0);
}

} // namespace

int main()
{
	using namespace w9v;

	// 0x40BE50, 0x40BE80, 0x40BEA0, 0x40BEB0, 0x40BEF0, 0x40BFA0, 0x40BFD0, 0x40C010, 0x40C030, 0x40C0E0, 0x40C110, 0x40C160
	TestVector<CommandClass const *>("CommandClass const *");
	TestDynamic<CommandClass const *>("CommandClass const *");
	// 0x40C820, 0x40C850, 0x40C870, 0x40C880, 0x40C8C0, 0x40C970, 0x40C9A0, 0x40C9E0, 0x40CA00, 0x40CAB0, 0x40CAE0, 0x40CB30
	TestVector<IsometricTileClass *>("IsometricTileClass *");
	TestDynamic<IsometricTileClass *>("IsometricTileClass *");
	// 0x45A0D0, 0x45A100, 0x45A120, 0x45A760, 0x45A7A0, 0x45A850, 0x45A880, 0x45A8C0, 0x45A8E0, 0x45A990, 0x45ACE0, 0x45AD30
	TestVector<Reestablish *>("Reestablish *");
	TestDynamic<Reestablish *>("Reestablish *");
	// 0x48AD10, 0x48AD40, 0x48AD60, 0x48AD70, 0x48ADB0, 0x48AE60, 0x48AE90, 0x48AED0, 0x48AEF0, 0x48AFA0, 0x48AFD0, 0x48B020
	TestVector<DamageGroup *>("DamageGroup *");
	TestDynamic<DamageGroup *>("DamageGroup *");
	// 0x4A0E60, 0x4A0F20, 0x4A0F50, 0x4A0F70, 0x4A1240, 0x4A1280, 0x4A1330, 0x4A1360, 0x4A13A0, 0x4A13C0, 0x4A1470, 0x4A14F0
	TestVector<IConnectionPoint *>("IConnectionPoint *");
	TestDynamic<IConnectionPoint *>("IConnectionPoint *");
	// 0x4A4AD0, 0x4A4B00, 0x4A4B20, 0x4A4B30, 0x4A4B70, 0x4A4C20, 0x4A4C50, 0x4A4C90, 0x4A4CB0, 0x4A4D60, 0x4A4D90, 0x4A4DE0
	TestVector<DDSurfaceDesc *>("DDSurfaceDesc *");
	TestDynamic<DDSurfaceDesc *>("DDSurfaceDesc *");
	// 0x4B9BE0, 0x4B9C10, 0x4B9C30, 0x4B9CA0, 0x4B9CE0, 0x4B9D90, 0x4B9DC0, 0x4B9E00, 0x4B9E20, 0x4B9ED0, 0x4BA1B0, 0x4BA200
	TestVector<ButtonFadeEffect *>("ButtonFadeEffect *");
	TestDynamic<ButtonFadeEffect *>("ButtonFadeEffect *");
	// 0x4B9C40, 0x4B9C70, 0x4B9C90, 0x4B9F00, 0x4B9F40, 0x4B9FF0, 0x4BA020, 0x4BA060, 0x4BA080, 0x4BA130, 0x4BA250, 0x4BA2A0
	TestVector<CrossDissolveEffect *>("CrossDissolveEffect *");
	TestDynamic<CrossDissolveEffect *>("CrossDissolveEffect *");
	// 0x4C49A0, 0x4C49D0, 0x4C49F0, 0x4C4A00, 0x4C4A40, 0x4C4AF0, 0x4C4B20, 0x4C4B60, 0x4C4B80, 0x4C4C30, 0x4C4C60, 0x4C4CB0
	TestVector<EgoClass *>("EgoClass *");
	TestDynamic<EgoClass *>("EgoClass *");
	// 0x4F2850, 0x4F2880, 0x4F28A0, 0x4F28E0, 0x4F2920, 0x4F29D0, 0x4F2A00, 0x4F2A40, 0x4F2A60, 0x4F2B10, 0x4F2B60, 0x4F2BB0
	TestVector<GraphicMenuItem *>("GraphicMenuItem *");
	TestDynamic<GraphicMenuItem *>("GraphicMenuItem *");
	// 0x42F420, 0x42F450, 0x42F470, 0x42F620, 0x42F6F0, 0x42F7F0, 0x42F840, 0x42F860, 0x42F930, 0x42FBA0, 0x42FBF0
	TestVectorStorage<CellStruct>("CellStruct");
	TestDynamicStorage<CellStruct>("CellStruct");
	TestItems<CellStruct>("CellStruct", MakeCell, CellStruct(1, 0));
	// 0x4A0E10, 0x4A0EB0, 0x4A0EE0, 0x4A0F00, 0x4A0F80, 0x4A0FE0, 0x4A10A0, 0x4A10D0, 0x4A1120, 0x4A1140, 0x4A1200, 0x4A14A0
	TestVectorStorage<ConnectionData>("ConnectionData");
	TestDynamicStorage<ConnectionData>("ConnectionData");
	{
		ConnectionData half = MakeConnection(1);
		half.Sink = nullptr;
		TestItems<ConnectionData>("ConnectionData", MakeConnection, half);
	}
	// 0x42D5F0, 0x42D8B0, 0x42D9D0, 0x42DAE0
	TestVector<unsigned short>("unsigned short");
	TestDynamic<unsigned short>("unsigned short");
	// 0x42F490, 0x42F4F0, 0x42F5E0, 0x42F9C0, 0x42FAE0
	TestBaseNodes();
	// 0x4D29B0, 0x4D2A10, 0x4D2B50, 0x4D2BC0, 0x4D2CD0
	TestDrawRecords();
	return Finish();
}

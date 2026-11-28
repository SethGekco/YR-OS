// Wave 16b (lower): the vector functions of WaypointClass (12 bytes) that
// are the template's bodies: both deleting destructors, both Clear bodies
// (tools/vectors.py matched them with the DistributionObject ones) and
// DynamicVectorClass::FindItemIndex (read in the disassembly: all three
// words compared, over Count, no IsInitialized check). Expected values by
// hand from the asm.
// VERIFIES 0x764050 (VectorClass<WaypointClass>::~VectorClass(), deleting)
// VERIFIES 0x763FF0 (DynamicVectorClass<WaypointClass>::~DynamicVectorClass(), deleting)
// VERIFIES 0x764220 (VectorClass<WaypointClass>::Clear())
// VERIFIES 0x763EF0 (DynamicVectorClass<WaypointClass>::Clear())
// VERIFIES 0x764420 (DynamicVectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const)
// VERIFIES 0x42FC40 (VectorClass<BaseNodeClass>::VectorClass(int, BaseNodeClass *))
//
// The pointer instantiations outside 0x401000-0x4FFFFF are the template
// bodies again (each compared instruction for instruction with its
// converted reference) and get the shared checks of w9v_vectors.h.
// VERIFIES 0x5C5940 (VectorClass<CoopCampaignClass *>::~VectorClass(), deleting)
// VERIFIES 0x5C5990 (DynamicVectorClass<CoopCampaignClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5C55F0 (VectorClass<CoopCampaignClass *>::operator==(VectorClass<CoopCampaignClass *> const &) const)
// VERIFIES 0x5C5630 (VectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *))
// VERIFIES 0x5C5770 (DynamicVectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *))
// VERIFIES 0x5C56E0 (VectorClass<CoopCampaignClass *>::Clear())
// VERIFIES 0x5C50D0 (DynamicVectorClass<CoopCampaignClass *>::Clear())
// VERIFIES 0x5C5710 (VectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const)
// VERIFIES 0x5C5820 (DynamicVectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const)
// VERIFIES 0x5C5750 (VectorClass<CoopCampaignClass *>::GetItemIndex(CoopCampaignClass * const *) const)
// VERIFIES 0x5C5100 (VectorClass<CoopCampaignClass *>::GetItemIndex(CoopCampaignClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5C5120 (VectorClass<CoopCampaignClass *>::GetItem(int) const)
// VERIFIES 0x69D630 (VectorClass<GlobalPacketType *>::~VectorClass(), deleting)
// VERIFIES 0x69D680 (DynamicVectorClass<GlobalPacketType *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x69CFA0 (VectorClass<GlobalPacketType *>::operator==(VectorClass<GlobalPacketType *> const &) const)
// VERIFIES 0x69CFE0 (VectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *))
// VERIFIES 0x69D120 (DynamicVectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *))
// VERIFIES 0x69D090 (VectorClass<GlobalPacketType *>::Clear())
// VERIFIES 0x69C600 (DynamicVectorClass<GlobalPacketType *>::Clear())
// VERIFIES 0x69D0C0 (VectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const)
// VERIFIES 0x69D1D0 (DynamicVectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const)
// VERIFIES 0x69D100 (VectorClass<GlobalPacketType *>::GetItemIndex(GlobalPacketType * const *) const)
// VERIFIES 0x69C630 (VectorClass<GlobalPacketType *>::GetItemIndex(GlobalPacketType * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x69C650 (VectorClass<GlobalPacketType *>::GetItem(int) const)
// VERIFIES 0x5D1800 (VectorClass<MapSelection *>::~VectorClass(), deleting)
// VERIFIES 0x5D1850 (DynamicVectorClass<MapSelection *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D0D40 (VectorClass<MapSelection *>::operator==(VectorClass<MapSelection *> const &) const)
// VERIFIES 0x5D0D80 (VectorClass<MapSelection *>::SetCapacity(int, MapSelection * *))
// VERIFIES 0x5D0EC0 (DynamicVectorClass<MapSelection *>::SetCapacity(int, MapSelection * *))
// VERIFIES 0x5D0E30 (VectorClass<MapSelection *>::Clear())
// VERIFIES 0x5D0670 (DynamicVectorClass<MapSelection *>::Clear())
// VERIFIES 0x5D0E60 (VectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const)
// VERIFIES 0x5D0F70 (DynamicVectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const)
// VERIFIES 0x5D0EA0 (VectorClass<MapSelection *>::GetItemIndex(MapSelection * const *) const)
// VERIFIES 0x5D06A0 (VectorClass<MapSelection *>::GetItemIndex(MapSelection * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D06C0 (VectorClass<MapSelection *>::GetItem(int) const)
// VERIFIES 0x5D18A0 (VectorClass<MapStage *>::~VectorClass(), deleting)
// VERIFIES 0x5D18F0 (DynamicVectorClass<MapStage *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D0FA0 (VectorClass<MapStage *>::operator==(VectorClass<MapStage *> const &) const)
// VERIFIES 0x5D0FE0 (VectorClass<MapStage *>::SetCapacity(int, MapStage * *))
// VERIFIES 0x5D1120 (DynamicVectorClass<MapStage *>::SetCapacity(int, MapStage * *))
// VERIFIES 0x5D1090 (VectorClass<MapStage *>::Clear())
// VERIFIES 0x5D06D0 (DynamicVectorClass<MapStage *>::Clear())
// VERIFIES 0x5D10C0 (VectorClass<MapStage *>::FindItemIndex(MapStage * const &) const)
// VERIFIES 0x5D11D0 (DynamicVectorClass<MapStage *>::FindItemIndex(MapStage * const &) const)
// VERIFIES 0x5D1100 (VectorClass<MapStage *>::GetItemIndex(MapStage * const *) const)
// VERIFIES 0x5D0700 (VectorClass<MapStage *>::GetItemIndex(MapStage * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D0720 (VectorClass<MapStage *>::GetItem(int) const)
// VERIFIES 0x5C5850 (VectorClass<MPlayerScoreType *>::~VectorClass(), deleting)
// VERIFIES 0x5C4FC0 (DynamicVectorClass<MPlayerScoreType *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5C5130 (VectorClass<MPlayerScoreType *>::operator==(VectorClass<MPlayerScoreType *> const &) const)
// VERIFIES 0x5C5170 (VectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *))
// VERIFIES 0x5C52B0 (DynamicVectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *))
// VERIFIES 0x5C5220 (VectorClass<MPlayerScoreType *>::Clear())
// VERIFIES 0x5C5010 (DynamicVectorClass<MPlayerScoreType *>::Clear())
// VERIFIES 0x5C5250 (VectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const)
// VERIFIES 0x5C5360 (DynamicVectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const)
// VERIFIES 0x5C5290 (VectorClass<MPlayerScoreType *>::GetItemIndex(MPlayerScoreType * const *) const)
// VERIFIES 0x5C5040 (VectorClass<MPlayerScoreType *>::GetItemIndex(MPlayerScoreType * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5C5060 (VectorClass<MPlayerScoreType *>::GetItem(int) const)
// VERIFIES 0x5D1940 (VectorClass<MSAnimEntry *>::~VectorClass(), deleting)
// VERIFIES 0x5D1990 (DynamicVectorClass<MSAnimEntry *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D1200 (VectorClass<MSAnimEntry *>::operator==(VectorClass<MSAnimEntry *> const &) const)
// VERIFIES 0x5D1240 (VectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *))
// VERIFIES 0x5D1380 (DynamicVectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *))
// VERIFIES 0x5D12F0 (VectorClass<MSAnimEntry *>::Clear())
// VERIFIES 0x5D0730 (DynamicVectorClass<MSAnimEntry *>::Clear())
// VERIFIES 0x5D1320 (VectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const)
// VERIFIES 0x5D1430 (DynamicVectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const)
// VERIFIES 0x5D1360 (VectorClass<MSAnimEntry *>::GetItemIndex(MSAnimEntry * const *) const)
// VERIFIES 0x5D0760 (VectorClass<MSAnimEntry *>::GetItemIndex(MSAnimEntry * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D0780 (VectorClass<MSAnimEntry *>::GetItem(int) const)
// VERIFIES 0x5D19E0 (VectorClass<MSSfxEntry *>::~VectorClass(), deleting)
// VERIFIES 0x5D1A30 (DynamicVectorClass<MSSfxEntry *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D1460 (VectorClass<MSSfxEntry *>::operator==(VectorClass<MSSfxEntry *> const &) const)
// VERIFIES 0x5D14A0 (VectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *))
// VERIFIES 0x5D15E0 (DynamicVectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *))
// VERIFIES 0x5D1550 (VectorClass<MSSfxEntry *>::Clear())
// VERIFIES 0x5D0790 (DynamicVectorClass<MSSfxEntry *>::Clear())
// VERIFIES 0x5D1580 (VectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const)
// VERIFIES 0x5D1690 (DynamicVectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const)
// VERIFIES 0x5D15C0 (VectorClass<MSSfxEntry *>::GetItemIndex(MSSfxEntry * const *) const)
// VERIFIES 0x5D07C0 (VectorClass<MSSfxEntry *>::GetItemIndex(MSSfxEntry * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D07E0 (VectorClass<MSSfxEntry *>::GetItem(int) const)
// VERIFIES 0x5D2D40 (VectorClass<MSSfx *>::~VectorClass(), deleting)
// VERIFIES 0x5D2D90 (DynamicVectorClass<MSSfx *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D2A40 (VectorClass<MSSfx *>::operator==(VectorClass<MSSfx *> const &) const)
// VERIFIES 0x5D2A80 (VectorClass<MSSfx *>::SetCapacity(int, MSSfx * *))
// VERIFIES 0x5D2BC0 (DynamicVectorClass<MSSfx *>::SetCapacity(int, MSSfx * *))
// VERIFIES 0x5D2B30 (VectorClass<MSSfx *>::Clear())
// VERIFIES 0x5D2780 (DynamicVectorClass<MSSfx *>::Clear())
// VERIFIES 0x5D2B60 (VectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const)
// VERIFIES 0x5D2C70 (DynamicVectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const)
// VERIFIES 0x5D2BA0 (VectorClass<MSSfx *>::GetItemIndex(MSSfx * const *) const)
// VERIFIES 0x5D27B0 (VectorClass<MSSfx *>::GetItemIndex(MSSfx * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D27D0 (VectorClass<MSSfx *>::GetItem(int) const)
// VERIFIES 0x5D1760 (VectorClass<MSTextEntry *>::~VectorClass(), deleting)
// VERIFIES 0x5D17B0 (DynamicVectorClass<MSTextEntry *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5D0AE0 (VectorClass<MSTextEntry *>::operator==(VectorClass<MSTextEntry *> const &) const)
// VERIFIES 0x5D0B20 (VectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *))
// VERIFIES 0x5D0C60 (DynamicVectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *))
// VERIFIES 0x5D0BD0 (VectorClass<MSTextEntry *>::Clear())
// VERIFIES 0x5D0610 (DynamicVectorClass<MSTextEntry *>::Clear())
// VERIFIES 0x5D0C00 (VectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const)
// VERIFIES 0x5D0D10 (DynamicVectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const)
// VERIFIES 0x5D0C40 (VectorClass<MSTextEntry *>::GetItemIndex(MSTextEntry * const *) const)
// VERIFIES 0x5D0640 (VectorClass<MSTextEntry *>::GetItemIndex(MSTextEntry * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5D0660 (VectorClass<MSTextEntry *>::GetItem(int) const)
// VERIFIES 0x5EEEC0 (VectorClass<MultiMission const *>::~VectorClass(), deleting)
// VERIFIES 0x5EEF10 (DynamicVectorClass<MultiMission const *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x5EEC10 (VectorClass<MultiMission const *>::operator==(VectorClass<MultiMission const *> const &) const)
// VERIFIES 0x5EEC50 (VectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *))
// VERIFIES 0x5EED90 (DynamicVectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *))
// VERIFIES 0x5EED00 (VectorClass<MultiMission const *>::Clear())
// VERIFIES 0x5EEBB0 (DynamicVectorClass<MultiMission const *>::Clear())
// VERIFIES 0x5EED30 (VectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const)
// VERIFIES 0x5EEE90 (DynamicVectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const)
// VERIFIES 0x5EED70 (VectorClass<MultiMission const *>::GetItemIndex(MultiMission const * const *) const)
// VERIFIES 0x5EEBE0 (VectorClass<MultiMission const *>::GetItemIndex(MultiMission const * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x5EEC00 (VectorClass<MultiMission const *>::GetItem(int) const)
// VERIFIES 0x69D590 (VectorClass<MultiMission *>::~VectorClass(), deleting)
// VERIFIES 0x69D5E0 (DynamicVectorClass<MultiMission *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x69CD40 (VectorClass<MultiMission *>::operator==(VectorClass<MultiMission *> const &) const)
// VERIFIES 0x69CD80 (VectorClass<MultiMission *>::SetCapacity(int, MultiMission * *))
// VERIFIES 0x69CEC0 (DynamicVectorClass<MultiMission *>::SetCapacity(int, MultiMission * *))
// VERIFIES 0x69CE30 (VectorClass<MultiMission *>::Clear())
// VERIFIES 0x69C5A0 (DynamicVectorClass<MultiMission *>::Clear())
// VERIFIES 0x69CE60 (VectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const)
// VERIFIES 0x69CF70 (DynamicVectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const)
// VERIFIES 0x69CEA0 (VectorClass<MultiMission *>::GetItemIndex(MultiMission * const *) const)
// VERIFIES 0x69C5D0 (VectorClass<MultiMission *>::GetItemIndex(MultiMission * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x69C5F0 (VectorClass<MultiMission *>::GetItem(int) const)
// VERIFIES 0x69D6D0 (VectorClass<PhoneEntryClass *>::~VectorClass(), deleting)
// VERIFIES 0x69D720 (DynamicVectorClass<PhoneEntryClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x69D200 (VectorClass<PhoneEntryClass *>::operator==(VectorClass<PhoneEntryClass *> const &) const)
// VERIFIES 0x69D240 (VectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *))
// VERIFIES 0x69D380 (DynamicVectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *))
// VERIFIES 0x69D2F0 (VectorClass<PhoneEntryClass *>::Clear())
// VERIFIES 0x69C660 (DynamicVectorClass<PhoneEntryClass *>::Clear())
// VERIFIES 0x69D320 (VectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const)
// VERIFIES 0x69D430 (DynamicVectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const)
// VERIFIES 0x69D360 (VectorClass<PhoneEntryClass *>::GetItemIndex(PhoneEntryClass * const *) const)
// VERIFIES 0x69C690 (VectorClass<PhoneEntryClass *>::GetItemIndex(PhoneEntryClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x69C6B0 (VectorClass<PhoneEntryClass *>::GetItem(int) const)
// VERIFIES 0x6DCCD0 (VectorClass<ShadowControlClass *>::~VectorClass(), deleting)
// VERIFIES 0x6DCD20 (DynamicVectorClass<ShadowControlClass *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x6DC9D0 (VectorClass<ShadowControlClass *>::operator==(VectorClass<ShadowControlClass *> const &) const)
// VERIFIES 0x6DCA10 (VectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *))
// VERIFIES 0x6DCB50 (DynamicVectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *))
// VERIFIES 0x6DCAC0 (VectorClass<ShadowControlClass *>::Clear())
// VERIFIES 0x6DC580 (DynamicVectorClass<ShadowControlClass *>::Clear())
// VERIFIES 0x6DCAF0 (VectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const)
// VERIFIES 0x6DCC00 (DynamicVectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const)
// VERIFIES 0x6DCB30 (VectorClass<ShadowControlClass *>::GetItemIndex(ShadowControlClass * const *) const)
// VERIFIES 0x6DC5B0 (VectorClass<ShadowControlClass *>::GetItemIndex(ShadowControlClass * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x6DC5D0 (VectorClass<ShadowControlClass *>::GetItem(int) const)
// VERIFIES 0x7AD370 (VectorClass<tConnInfoStruct *>::~VectorClass(), deleting)
// VERIFIES 0x7AD3C0 (DynamicVectorClass<tConnInfoStruct *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x7AD090 (VectorClass<tConnInfoStruct *>::operator==(VectorClass<tConnInfoStruct *> const &) const)
// VERIFIES 0x7AD0D0 (VectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *))
// VERIFIES 0x7AD210 (DynamicVectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *))
// VERIFIES 0x7AD180 (VectorClass<tConnInfoStruct *>::Clear())
// VERIFIES 0x7AC970 (DynamicVectorClass<tConnInfoStruct *>::Clear())
// VERIFIES 0x7AD1B0 (VectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const)
// VERIFIES 0x7AD2C0 (DynamicVectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const)
// VERIFIES 0x7AD1F0 (VectorClass<tConnInfoStruct *>::GetItemIndex(tConnInfoStruct * const *) const)
// VERIFIES 0x7AC9A0 (VectorClass<tConnInfoStruct *>::GetItemIndex(tConnInfoStruct * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x7AC9C0 (VectorClass<tConnInfoStruct *>::GetItem(int) const)
// VERIFIES 0x54A7B0 (VectorClass<IsometricTileTypeClass::TileInsertType *>::~VectorClass(), deleting)
// VERIFIES 0x54A800 (DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::~DynamicVectorClass(), deleting)
// VERIFIES 0x54A4B0 (VectorClass<IsometricTileTypeClass::TileInsertType *>::operator==(VectorClass<IsometricTileTypeClass::TileInsertType *> const &) const)
// VERIFIES 0x54A4F0 (VectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *))
// VERIFIES 0x54A630 (DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *))
// VERIFIES 0x54A5A0 (VectorClass<IsometricTileTypeClass::TileInsertType *>::Clear())
// VERIFIES 0x54A1F0 (DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::Clear())
// VERIFIES 0x54A5D0 (VectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const)
// VERIFIES 0x54A6E0 (DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const)
// VERIFIES 0x54A610 (VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItemIndex(IsometricTileTypeClass::TileInsertType * const *) const)
// VERIFIES 0x54A220 (VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItemIndex(IsometricTileTypeClass::TileInsertType * const *) const, the DynamicVectorClass vtable copy)
// VERIFIES 0x54A240 (VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItem(int) const)
#include "w9v_vectors.h"

#include "base/baseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/waypointpathclass.h"
#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"
#include "runtime/fixes.h"

using w9v::Check;

namespace {

WaypointClass Point(int x, int y, int extra)
{
	WaypointClass point;
	point.X = x;
	point.Y = y;
	point.Unknown_08 = extra;
	return point;
}

void TestFind()
{
	DynamicVectorClass<WaypointClass> list;
	list.AddItem(Point(256, 512, 0));
	list.AddItem(Point(256, 512, 1));
	list.AddItem(Point(768, 512, 1));
	list.AddItem(Point(256, 512, 1));
	Check("FindItemIndex: the first equal item", list.FindItemIndex(Point(256, 512, 1)) == 1
		&& list.FindItemIndex(Point(256, 512, 0)) == 0 && list.FindItemIndex(Point(768, 512, 1)) == 2);
	// Two words alike are not enough: each word is compared.
	Check("FindItemIndex: X and Y alike, the third word not", list.FindItemIndex(Point(768, 512, 0)) == -1
		&& list.FindItemIndex(Point(768, 256, 1)) == -1 && list.FindItemIndex(Point(512, 512, 1)) == -1);
	// Only the first Count items: a match past Count is not found.
	list.Items[5] = Point(1, 2, 3);
	Check("FindItemIndex: past Count", list.Count == 4 && list.FindItemIndex(Point(1, 2, 3)) == -1);
	// No IsInitialized check in this body.
	list.IsInitialized = false;
	Check("FindItemIndex ignores IsInitialized", list.FindItemIndex(Point(768, 512, 1)) == 2);
	list.IsInitialized = true;
	list.Count = 0;
	Check("FindItemIndex of an empty list", list.FindItemIndex(Point(256, 512, 0)) == -1);
}


// BaseNodeClass's constructor (0x42FC40, from the disassembly): the
// caller's block when given one (not owned), else capacity * 16 raw bytes
// that count as owned; no block for capacity 0.
void TestBaseNodeConstructor()
{
	int const before = w9v::blocksAlive;
	{
		VectorClass<BaseNodeClass> owned(3, nullptr);
		Check("BaseNodeClass ctor: three owned nodes", owned.Items != nullptr && owned.Capacity == 3
			&& owned.IsAllocated && owned.IsInitialized && w9v::blocksAlive == before + 1);
		BaseNodeClass block[2];
		VectorClass<BaseNodeClass> lent(2, block);
		Check("BaseNodeClass ctor: a caller's block", lent.Items == block && lent.Capacity == 2 && !lent.IsAllocated
			&& lent.IsInitialized && w9v::blocksAlive == before + 1);
		VectorClass<BaseNodeClass> none(0, block);
		Check("BaseNodeClass ctor: capacity 0 takes no block", none.Items == nullptr && none.Capacity == 0
			&& !none.IsAllocated && none.IsInitialized);
	}
	Check("BaseNodeClass ctor: the owned block freed with the vector", w9v::blocksAlive == before);
}

} // namespace

int main()
{
	// FIX WaypointBufferCookie: by default a caller's block holds the count
	// in its first 4 bytes and the elements after it (checked in
	// w16u_waypointcap_test); the shared storage checks expect the block
	// itself.
	if constexpr (Fixes::Enabled) {
		w9v::TestVectorStorage<WaypointClass>("WaypointClass");
		w9v::TestDynamicStorage<WaypointClass>("WaypointClass");
	}
	TestFind();
	TestBaseNodeConstructor();
	w9v::TestVector<CoopCampaignClass *>("CoopCampaignClass *");
	w9v::TestDynamic<CoopCampaignClass *>("CoopCampaignClass *");
	w9v::TestVector<GlobalPacketType *>("GlobalPacketType *");
	w9v::TestDynamic<GlobalPacketType *>("GlobalPacketType *");
	w9v::TestVector<MapSelection *>("MapSelection *");
	w9v::TestDynamic<MapSelection *>("MapSelection *");
	w9v::TestVector<MapStage *>("MapStage *");
	w9v::TestDynamic<MapStage *>("MapStage *");
	w9v::TestVector<MPlayerScoreType *>("MPlayerScoreType *");
	w9v::TestDynamic<MPlayerScoreType *>("MPlayerScoreType *");
	w9v::TestVector<MSAnimEntry *>("MSAnimEntry *");
	w9v::TestDynamic<MSAnimEntry *>("MSAnimEntry *");
	w9v::TestVector<MSSfxEntry *>("MSSfxEntry *");
	w9v::TestDynamic<MSSfxEntry *>("MSSfxEntry *");
	w9v::TestVector<MSSfx *>("MSSfx *");
	w9v::TestDynamic<MSSfx *>("MSSfx *");
	w9v::TestVector<MSTextEntry *>("MSTextEntry *");
	w9v::TestDynamic<MSTextEntry *>("MSTextEntry *");
	w9v::TestVector<MultiMission const *>("MultiMission const *");
	w9v::TestDynamic<MultiMission const *>("MultiMission const *");
	w9v::TestVector<MultiMission *>("MultiMission *");
	w9v::TestDynamic<MultiMission *>("MultiMission *");
	w9v::TestVector<PhoneEntryClass *>("PhoneEntryClass *");
	w9v::TestDynamic<PhoneEntryClass *>("PhoneEntryClass *");
	w9v::TestVector<ShadowControlClass *>("ShadowControlClass *");
	w9v::TestDynamic<ShadowControlClass *>("ShadowControlClass *");
	w9v::TestVector<tConnInfoStruct *>("tConnInfoStruct *");
	w9v::TestDynamic<tConnInfoStruct *>("tConnInfoStruct *");
	w9v::TestVector<IsometricTileTypeClass::TileInsertType *>("IsometricTileTypeClass::TileInsertType *");
	w9v::TestDynamic<IsometricTileTypeClass::TileInsertType *>("IsometricTileTypeClass::TileInsertType *");
	return w9v::Finish();
}

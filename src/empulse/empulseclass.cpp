#include "empulse/empulseclass.h"

#include "aircraft/aircraftclass.h"
#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "trigger/triggerimage.h"
#include "types/technotypeclass.h" // ClassID
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// 0x8A3870; its initializer (0x4C5210) leaves the defaults: no storage,
// a growth step of 10.
// gamemd 0x4C5210 EMPulseClass::Array initializer (?)
// gamemd 0x4C5250 EMPulseClass::Array exit routine (?)
DynamicVectorClass<EMPulseClass *> EMPulseClass::Array; // 0x8A3870

// gamemd 0x4C52B0 EMPulseClass::EMPulseClass(CellStruct, int, int, TechnoClass*)
EMPulseClass::EMPulseClass(CellStruct cell, int spread, int duration, TechnoClass * generator)
	: AbstractClass()
	, BaseCoords(cell)
	, Spread(spread)
	, CreationTime(Unsorted::CurrentFrame) // 0xA8ED84
	, Duration(duration)
{
	Create_ID(); // 0x410230
	// DynamicVectorClass::AddItem inlined; a pulse the vector cannot take
	// is not listed but still goes off.
	Array.AddItem(this);
	Pulse(generator); // 0x4C54E0
}

// gamemd 0x4C5370 EMPulseClass::EMPulseClass() (?)
EMPulseClass::EMPulseClass()
	: AbstractClass()
	, BaseCoords{InitialValues::g_8a3838, InitialValues::g_8a383a} // the zero cell at 0x8A3838
	, Spread(0)
	, CreationTime(0)
	, Duration(0)
{
}

// gamemd 0x4C53B0 EMPulseClass::EMPulseClass(noinit_t) (?)
void EMPulseClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7E87A8 ..): nothing a field holds changes.
}

// gamemd 0x4C53E0 EMPulseClass::~EMPulseClass()
// gamemd 0x4C5AC0 EMPulseClass::~EMPulseClass()
EMPulseClass::~EMPulseClass()
{
	if (Game::IsActive) { // 0xA8E9A0
		ClearCells(); // 0x4C58C0
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The removal is inlined: the index through slot 4, and when it is
	// found (not -1, below Count) the items after it move down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x4C59F0 EMPulseClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL EMPulseClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0xB825CB22, 0x11D2200E, 0x6000A99F, 0x58D49A08.
	*id = ClassID{0xB825CB22, 0x200E, 0x11D2, {0x9F, 0xA9, 0x00, 0x60, 0x08, 0x9A, 0xD4, 0x58}};
	return 0;
}

// gamemd 0x4C5A30 EMPulseClass::Load(IStream *)
long OPENYR_SYSTEM_CALL EMPulseClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// Then the no-init constructor (0x4101C0) and the vtables: the
	// language's part.
	return 0;
}

// gamemd 0x4C5A80 EMPulseClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL EMPulseClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

// gamemd 0x4C5AB0 EMPulseClass::WhatAmI() const
AbstractType EMPulseClass::WhatAmI() const
{
	return AbstractType::EMPulse; // 0x37
}

// gamemd 0x4C5AA0 EMPulseClass::Size() const
int EMPulseClass::Size() const
{
	return 0x34;
}

// gamemd 0x4C59A0 EMPulseClass::ComputeCRC(CRCEngine &) const
void EMPulseClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc); // 0x410410
	crc(BaseCoords.X); // 0x4A1D30
	crc(BaseCoords.Y);
	crc(Spread); // 0x4A1D50
	crc(CreationTime);
	crc(Duration);
}

void EMPulseClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put16(image, 0x24, static_cast<unsigned short>(BaseCoords.X));
	Put16(image, 0x26, static_cast<unsigned short>(BaseCoords.Y));
	Put32(image, 0x28, static_cast<unsigned>(Spread));
	Put32(image, 0x2C, static_cast<unsigned>(CreationTime));
	Put32(image, 0x30, static_cast<unsigned>(Duration));
}

void EMPulseClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	BaseCoords.X = static_cast<short>(Get16(image, 0x24));
	BaseCoords.Y = static_cast<short>(Get16(image, 0x26));
	Spread = static_cast<int>(Get32(image, 0x28));
	CreationTime = static_cast<int>(Get32(image, 0x2C));
	Duration = static_cast<int>(Get32(image, 0x30));
}

// gamemd 0x4C5470 EMPulseClass::DeleteAll() (?)
void EMPulseClass::DeleteAll()
{
	// The first item is deleted (slot 8, which takes it out of Array)
	// until none is left; a null first item is only tested before the
	// call, so the loop goes round forever.
	while (Array.Count != 0) { // 0x8A3880
		EMPulseClass * const first = Array.Items[0]; // 0x8A3874
		if constexpr (Fixes::Enabled) {
			// FIX EMPulseDeleteAllNullSpin: the executable loops forever on
			// a null first entry (tested only before the delete); this
			// drops it.
			if (first == nullptr) {
				Array.RemoveItem(0);
				continue;
			}
		}
		if (first != nullptr) {
			delete first;
		}
	}
}

// gamemd 0x4C54A0 EMPulseClass::UpdateAll() (?)
void EMPulseClass::UpdateAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) {
		EMPulseClass * const pulse = Array.Items[i];
		// The fields are read before the null test, as in the original;
		// a null entry (never stored) would be read through there.
		if (pulse != nullptr && pulse->Duration + pulse->CreationTime <= Unsorted::CurrentFrame) {
			delete pulse; // slot 8
		}
	}
}

// gamemd 0x4C54E0 EMPulseClass::Pulse(TechnoClass *) (?)
void EMPulseClass::Pulse(TechnoClass * generator)
{
	if (CreationTime + Duration <= Unsorted::CurrentFrame) {
		return;
	}
	int const radiusSquared = Spread * Spread;
	// Aircraft on the ground near the centre crash.
	for (int i = 0; i < AircraftClass::Array.Count; ++i) {
		AircraftClass * const aircraft = AircraftClass::Array.Items[i];
		if (!aircraft->IsOnMap || aircraft->InLimbo || aircraft->IsInAir() || aircraft->Health <= 0) { // +0x74, +0x81, slot 21, +0x6C
			continue;
		}
		CoordStruct where;
		aircraft->GetCoords(&where); // slot 18
		Vector3D<int> const offset(where.X - (BaseCoords.X * 256 + 128), where.Y - (BaseCoords.Y * 256 + 128),
			where.Z); // 0x41C230
		if (Math::Length(offset) < Spread * 256) { // 0x41C380
			aircraft->Crash(generator); // slot 247
		}
	}
	for (int dy = -Spread; dy <= Spread; ++dy) {
		for (int dx = -Spread; dx <= Spread; ++dx) {
			CellStruct const cell{static_cast<short>(BaseCoords.X + dx), static_cast<short>(BaseCoords.Y + dy)};
			if (cell.X < 0 || cell.X >= 0x200 || cell.Y < 0 || cell.Y >= 0x200
				|| !MapClass::Instance.IsCellAllocated(cell)) { // 0x5657E0
				continue;
			}
			int const ox = cell.X - BaseCoords.X;
			int const oy = cell.Y - BaseCoords.Y;
			if (oy * oy + ox * ox > radiusSquared) {
				continue;
			}
			CellClass * const here = MapClass::Instance.GetCellAt(cell); // 0x5657A0
			ObjectClass * const object = here->GetBuilding(); // 0x47C520
			if (object != nullptr) {
				BuildingClass * const building = static_cast<BuildingClass *>(object);
				// Only from the cell under the building's centre (slot 18,
				// each coordinate divided by 256 toward zero), so once.
				CoordStruct centre;
				building->GetCoords(&centre);
				short const cx = static_cast<short>((centre.X + ((centre.X >> 31) & 0xFF)) >> 8);
				short const cy = static_cast<short>((centre.Y + ((centre.Y >> 31) & 0xFF)) >> 8);
				if (cx != cell.X || cy != cell.Y || building->Type->InvisibleInGame) { // +0x520, +0x1701
					continue;
				}
				building->DisableStuff(); // 0x452480
				building->EMPLockRemaining = static_cast<unsigned>(Duration); // +0x504
				if (building->Type->Radar) { // +0x16A4
					building->Owner->RecheckRadar = true; // +0x21C, +0x5779
				}
				continue;
			}
			ObjectClass * const nearest = here->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
			if (nearest == nullptr) {
				continue;
			}
			AbstractType const kind = nearest->WhatAmI(); // slot 11, asked again below
			if (kind != AbstractType::Unit && nearest->WhatAmI() != AbstractType::Infantry) {
				continue;
			}
			if ((nearest->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14
				continue;
			}
			FootClass * const foot = static_cast<FootClass *>(nearest);
			if (foot->Locomotor == nullptr) { // +0x674
				continue;
			}
			if (foot->WhatAmI() == AbstractType::Unit) {
				UnitTypeClass const * const type = static_cast<UnitClass *>(foot)->Type; // +0x6C4
				if (type->LargeVisceroid && type->SmallVisceroid) { // +0xE19, +0xE18
					continue;
				}
			}
			// (The original's E_POINTER checks around the three locomotor
			// calls cannot fire: the locomotor was tested above.)
			foot->Locomotor->Power_Off(); // ILocomotion slot 23
			if (foot->Locomotor->Is_Moving()) { // slot 4
				foot->Locomotor->Stop_Moving(); // slot 18
			}
			foot->EMPLockRemaining = static_cast<unsigned>(Duration);
			// operator new(0x1C8); the delay is drawn before the position
			// is asked.
			int const delay = ScenarioClass::Instance->Random.RandomRanged(0, 25); // +0x218; 0x65C7E0
			CoordStruct coords;
			foot->GetCoords(&coords);
			AnimClass * const sparkles = new AnimClass(RulesClass::Instance->EMPulseSparkles, coords, delay, 1, 0x600, 0,
				false); // +0x17F4; 0x421EA0
			if (sparkles != nullptr) {
				sparkles->SetOwnerObject(foot); // 0x424B50
			}
		}
	}
}

// gamemd 0x4C58C0 EMPulseClass::ClearCells() (?)
void EMPulseClass::ClearCells()
{
	int const radiusSquared = Spread * Spread;
	for (int dy = -Spread; dy <= Spread; ++dy) {
		for (int dx = -Spread; dx <= Spread; ++dx) {
			CellStruct const cell{static_cast<short>(BaseCoords.X + dx), static_cast<short>(BaseCoords.Y + dy)};
			if (cell.X < 0 || cell.X >= 0x200 || cell.Y < 0 || cell.Y >= 0x200
				|| !MapClass::Instance.IsCellAllocated(cell)) {
				continue;
			}
			int const ox = cell.X - BaseCoords.X;
			int const oy = cell.Y - BaseCoords.Y;
			if (oy * oy + ox * ox <= radiusSquared) {
				MapClass::Instance.GetCellAt(cell)->Flags &= ~static_cast<unsigned>(CellFlag::EMPPresent); // +0x140
			}
		}
	}
}

// The vector functions the executable holds for EMPulseClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4C5E20 VectorClass<EMPulseClass *>::~VectorClass() (deleting)
// gamemd 0x4C5E70 DynamicVectorClass<EMPulseClass *>::~DynamicVectorClass() (deleting)
template VectorClass<EMPulseClass *>::~VectorClass();
// gamemd 0x4C5BC0 VectorClass<EMPulseClass *>::operator==(VectorClass<EMPulseClass *> const &) const
template bool VectorClass<EMPulseClass *>::operator==(VectorClass<EMPulseClass *> const &) const;
// gamemd 0x4C5C00 VectorClass<EMPulseClass *>::SetCapacity(int, EMPulseClass * *)
template bool VectorClass<EMPulseClass *>::SetCapacity(int, EMPulseClass * *);
// gamemd 0x4C5D40 DynamicVectorClass<EMPulseClass *>::SetCapacity(int, EMPulseClass * *)
template bool DynamicVectorClass<EMPulseClass *>::SetCapacity(int, EMPulseClass * *);
// gamemd 0x4C5CB0 VectorClass<EMPulseClass *>::Clear()
template void VectorClass<EMPulseClass *>::Clear();
// gamemd 0x4C5B60 DynamicVectorClass<EMPulseClass *>::Clear()
template void DynamicVectorClass<EMPulseClass *>::Clear();
// gamemd 0x4C5CE0 VectorClass<EMPulseClass *>::FindItemIndex(EMPulseClass * const &) const
template int VectorClass<EMPulseClass *>::FindItemIndex(EMPulseClass * const &) const;
// gamemd 0x4C5DF0 DynamicVectorClass<EMPulseClass *>::FindItemIndex(EMPulseClass * const &) const
template int DynamicVectorClass<EMPulseClass *>::FindItemIndex(EMPulseClass * const &) const;
// gamemd 0x4C5D20 VectorClass<EMPulseClass *>::GetItemIndex(EMPulseClass * const *) const
// gamemd 0x4C5B90 VectorClass<EMPulseClass *>::GetItemIndex(EMPulseClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<EMPulseClass *>::GetItemIndex(EMPulseClass * const *) const;
// gamemd 0x4C5BB0 VectorClass<EMPulseClass *>::GetItem(int) const
template EMPulseClass * VectorClass<EMPulseClass *>::GetItem(int) const;

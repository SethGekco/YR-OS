#include "trigger/tactionclass.h"

#include "types/technotypeclass.h"

// gamemd 0x6E3B60 TActionClass::GetMode(int actionKind)
// __fastcall static: the kind arrives in ECX. The table is the executable's
// switch, kind by kind.
int TActionClass::GetMode(int actionKind)
{
	switch (actionKind) {
	case 0x01: case 0x02: case 0x03: case 0x06: case 0x09: case 0x0D: case 0x0E:
	case 0x24: case 0x25: case 0x26: case 0x4A: case 0x4B: case 0x71: case 0x77:
	case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7E: case 0x82:
		return 0x0D;
	case 0x04: case 0x05: case 0x07: case 0x69:
		return 0x0C;
	case 0x08: case 0x11: case 0x12: case 0x3B: case 0x3F: case 0x40: case 0x41:
	case 0x42: case 0x59: case 0x5A: case 0x5E: case 0x5F: case 0x60: case 0x65:
	case 0x66: case 0x6D: case 0x70: case 0x74: case 0x80: case 0x87: case 0x89:
	case 0x8C:
		return 0x09;
	case 0x0A: case 0x64: case 0x75:
		return 0x02;
	case 0x0B: case 0x67:
		return 0x27;
	case 0x0C: case 0x16: case 0x35: case 0x36:
		return 0x0B;
	case 0x13: case 0x62:
		return 0x03;
	case 0x14:
		return 0x01;
	case 0x15:
		return 0x04;
	case 0x19: case 0x1A: case 0x1B: case 0x27: case 0x2C: case 0x49: case 0x4C:
	case 0x4D: case 0x4E: case 0x4F: case 0x54: case 0x6E: case 0x72: case 0x7F:
	case 0x8B: case 0x8E: case 0x8F: case 0x90:
		return 0x0A;
	case 0x1C: case 0x1D:
		return 0x16;
	case 0x1E: case 0x55: case 0x56: case 0x57:
		return 0x10;
	case 0x21: case 0x22: case 0x86:
		return 0x11;
	case 0x23:
		return 0x0F;
	case 0x28:
		return 0x15;
	case 0x29:
		return 0x17;
	case 0x2A:
		return 0x18;
	case 0x2B:
		return 0x1B;
	case 0x30:
		return 0x1E;
	case 0x34:
		return 0x19;
	case 0x37:
		return 0x1C;
	case 0x38: case 0x39:
		return 0x1D;
	case 0x3A:
		return 0x1F;
	case 0x46:
		return 0x1A;
	case 0x47: case 0x48:
		return 0x21;
	case 0x50: case 0x6B:
		return 0x22;
	case 0x58:
		return 0x23;
	case 0x63:
		return 0x26;
	case 0x68:
		return 0x28;
	case 0x6A: case 0x73:
		return 0x2B;
	case 0x6C:
		return 0x2C;
	case 0x7D:
		return 0x2D;
	case 0x81: case 0x84: case 0x85:
		return 0x2E;
	case 0x83:
		return 0x2F;
	default:
		return 0;
	}
}

// gamemd 0x6E3EE0 TActionClass::GetFlags(int actionKind)
// __fastcall static: the kind arrives in ECX.
int TActionClass::GetFlags(int actionKind)
{
	switch (actionKind) {
	case 0x0E: case 0x20: case 0x3C: case 0x3D: case 0x3E: case 0x5B: case 0x6F:
		return 2;
	default:
		return 0;
	}
}

#include "object/pointerexpirednotification.h"
#include "object/pointerexpirednotification.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "trigger/tagclass.h"
#include "trigger/triggerclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "ionblast/ionblastclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "team/teamtypeclass.h"

#include <cstring>

DynamicVectorClass<TActionClass *> TActionClass::Array;

// gamemd 0x6E47F0 DynamicVectorClass<TActionClass *>::Clear()
template void DynamicVectorClass<TActionClass *>::Clear();

// gamemd 0x6DD000 TActionClass::TActionClass()
TActionClass::TActionClass()
	: AbstractClass()
{
	// The fields are zeroed (ArrayIndex to -1, TechnoID and Text to empty
	// strings), the four vtable pointers stored, and the object appended
	// to Array, NotifyInvalidType and NotifyInvalidActionOrEvent with
	// DynamicVectorClass::AddItem inlined; ArrayIndex is then the index
	// the search of Array finds, -1 when the append failed.
	ArrayIndex = -1;
	Array.AddItem(this);
	ArrayIndex = Array.FindItemIndex(this); // slot 4 of the vector
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(this);
	PointerExpiredNotification::NotifyInvalidActionOrEvent.Array.AddItem(this);
	Text[0] = '\0';
	Value = 0;
}

// gamemd 0x6E3B40 TActionClass::RadarBlackout(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RadarBlackout(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	house->CreateRadarOutage(Value);
	return true;
}

// gamemd 0x6E2A10 TActionClass::DeleteTrigger(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DeleteTrigger(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TriggerType != nullptr) {
		// From the last trigger down; the count is read once.
		for (int i = TriggerClass::Array.Count - 1; i >= 0; --i) {
			if (TriggerClass::Array.Items[i]->Type == TriggerType) {
				TriggerClass::Array.Items[i]->Destroy();
			}
		}
	}
	return true;
}

// gamemd 0x6E2A50 TActionClass::DeleteTag(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DeleteTag(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TagType != nullptr) {
		// The original reads the count once and walks up to it although
		// every deletion shortens the array: past the live count it reads
		// stale slots, which hold a live tag already examined or one just
		// deleted (a read of freed memory, then a second delete when the
		// freed tag still shows the type). Here the walk ends at the live
		// count, which examines every tag exactly once.
		for (int i = 0; i < TagClass::Array.Count; ++i) {
			TagClass * const tag = TagClass::Array.Items[i];
			if (tag->Type == TagType) {
				delete tag; // slot 8; takes itself out of Array
				--i;
			}
		}
	}
	return true;
}

// gamemd 0x6E02B0 TActionClass::WakeupAllIdle(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WakeupAllIdle(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	for (int i = 0; i < FootClass::Array.Count; ++i) { // 0x8B3DD0
		FootClass * const techno = FootClass::Array.Items[i]; // 0x8B3DC4
		if (techno->GetCurrentMission() == Mission::Sleep && techno->Health > 0 && techno->IsAlive
			&& techno->IsOnMap && !techno->InLimbo && techno->Owner != house) {
			techno->QueueMission(Mission::Guard, false); // slot 122
		}
	}
	return true;
}

// gamemd 0x6E0250 TActionClass::SetVeinGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetVeinGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->VeinGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E0270 TActionClass::SetTiberiumGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTiberiumGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->TiberiumGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E0290 TActionClass::SetIceGrowth(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetIceGrowth(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->IceGrowthEnabled = static_cast<unsigned char>(Value) != 0;
	return true;
}

// gamemd 0x6E3B20 TActionClass::ToggleTrainCrate(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ToggleTrainCrate(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass::Instance->TrainCrate = !ScenarioClass::Instance->TrainCrate;
	return true;
}

// gamemd 0x6E3D70 TActionClass::GetClassID(ClassID *) const
long TActionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4F0EC392, 0x11D20A55, 0x6000A7AC, 0xB55B0508.
	*id = ClassID{0x4F0EC392, 0x0A55, 0x11D2, {0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x6DD2C0 TActionClass::PointerExpired(AbstractClass *, bool)
void TActionClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	// The executable reads NextAction->NextAction whenever the two pointers
	// are equal, also when both are null (a read of address 0x28); nothing
	// announces a null object, so that case leaves the null in place here.
	if (NextAction != nullptr && static_cast<AbstractClass *>(NextAction) == object) {
		NextAction = NextAction->NextAction;
	}
	if (reinterpret_cast<AbstractClass *>(TeamType) == object) {
		TeamType = nullptr;
	}
	if (reinterpret_cast<AbstractClass *>(TriggerType) == object) {
		TriggerType = nullptr;
	}
	if (reinterpret_cast<AbstractClass *>(TagType) == object) {
		TagType = nullptr;
	}
}

#include "runtime/crc.h"
#include "team/teamtypeclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"

// gamemd 0x6E3E50 TActionClass::ComputeCRC(CRCEngine &) const
void TActionClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	if (NextAction != nullptr) {
		crc(NextAction->Fetch_ID());
	}
	crc(ActionKind);
	if (TeamType != nullptr) {
		crc(TeamType->Fetch_ID());
	}
	if (TagType != nullptr) {
		crc(TagType->Fetch_ID());
	}
	if (TriggerType != nullptr) {
		crc(TriggerType->Fetch_ID());
	}
	crc(Value);
}

// gamemd 0x6E4660 TActionClass::~TActionClass() (deleting)
TActionClass::~TActionClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true);
	// DynamicVectorClass::RemoveItem inlined three times, each after the
	// search (slot 4).
	AbstractClass * const self = this;
	DynamicVectorClass<AbstractClass *> & types = PointerExpiredNotification::NotifyInvalidType.Array;
	int index = types.FindItemIndex(self);
	if (index != -1 && index < types.Count) {
		types.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & actions = PointerExpiredNotification::NotifyInvalidActionOrEvent.Array;
	index = actions.FindItemIndex(self);
	if (index != -1 && index < actions.Count) {
		actions.RemoveItem(index);
	}
	TActionClass * const action = this;
	index = Array.FindItemIndex(action);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The original empties the text last, then AbstractClass's destructor
	// (0x4101F0) runs.
	Text[0] = '\0';
}

// gamemd 0x6E01C0 TActionClass::WakeupAttachedObjects(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WakeupAttachedObjects(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	for (int i = 0; i < FootClass::Array.Count; ++i) { // 0x8B3DD0
		FootClass * const techno = FootClass::Array.Items[i]; // 0x8B3DC4
		if (techno->WhatAmI() != AbstractType::Building && techno->IsAlive && techno->IsOnMap
			&& techno->AttachedTag != nullptr && techno->AttachedTag->ContainsTrigger(trigger)
			&& (techno->GetCurrentMission() == Mission::Sleep || techno->GetCurrentMission() == Mission::Harmless)) {
			techno->QueueMission(Mission::Guard, false); // slot 122
		}
	}
	return true;
}

// gamemd 0x6E0330 TActionClass::WakeupAllHarmless(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WakeupAllHarmless(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The feet only (FootClass::Array), and here the owner must be `house`
	// (WakeupAllIdle wakes everybody else's).
	for (int i = 0; i < FootClass::Array.Count; ++i) {
		FootClass * const foot = FootClass::Array.Items[i];
		if (foot->GetCurrentMission() == Mission::Harmless && foot->Health > 0 && foot->IsAlive
			&& foot->IsOnMap && !foot->InLimbo && foot->Owner == house) {
			foot->QueueMission(Mission::Guard, false);
		}
	}
	return true;
}

// gamemd 0x6E03B0 TActionClass::WakeupGroup(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::WakeupGroup(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	for (int i = 0; i < FootClass::Array.Count; ++i) { // 0x8B3DD0
		FootClass * const techno = FootClass::Array.Items[i]; // 0x8B3DC4
		if (techno->Group == Value
			&& (techno->GetCurrentMission() == Mission::Sleep || techno->GetCurrentMission() == Mission::Harmless)
			&& techno->Health > 0 && techno->IsAlive && techno->IsOnMap && !techno->InLimbo) {
			techno->QueueMission(Mission::Guard, false);
		}
	}
	return true;
}

// gamemd 0x6E08B0 TActionClass::SellAttachedBuildings(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SellAttachedBuildings(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	bool sold = false;
	// The count is read again each round: a sale that removes a building
	// at once shortens the walk (and skips the one that moved down).
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building->IsAlive && building->IsOnMap && !building->InLimbo
			&& building->AttachedTag != nullptr && building->AttachedTag->ContainsTrigger(trigger)) {
			building->Sell(1); // slot 104
			sold = true;
		}
	}
	return sold;
}

// gamemd 0x6E0930 TActionClass::BerserkAttachedInfantry(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::BerserkAttachedInfantry(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	bool found = false;
	DynamicVectorClass<InfantryClass *> & infantry = InitialValues::InfantryClass_Array; // 0xA83DE8
	for (int i = 0; i < infantry.Count; ++i) {
		InfantryClass * const soldier = infantry.Items[i];
		if (soldier->IsAlive && soldier->IsOnMap && !soldier->InLimbo
			&& soldier->AttachedTag != nullptr && soldier->AttachedTag->ContainsTrigger(trigger)) {
			soldier->GoBerzerk(); // slot 325
			found = true;
		}
	}
	return found;
}

// gamemd 0x6E0ED0 TActionClass::SetTargetCell(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTargetCell(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The name is the ledger's; what is written is the kind of target the
	// house prefers (+0x54EC), not a cell.
	if (house != nullptr) {
		house->PreferredTargetType = Value;
	}
	return true;
}

// gamemd 0x6E1F90 TActionClass::DestroyAllInstancesOfTeam(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::DestroyAllInstancesOfTeam(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (TeamType != nullptr) {
		TeamType->DestroyAllInstances();
	}
	return true;
}

// gamemd 0x6E2640 TActionClass::LightningStormStop(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::LightningStormStop(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (!LightningStorm::IsActive()) {
		return false;
	}
	LightningStorm::RequestStop();
	return true;
}

// gamemd 0x6E2E20 TActionClass::SetAmbientChangeStep(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetAmbientChangeStep(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// fld dword ptr [this+0x90]: the argument's bytes are a float here.
	float step;
	std::memcpy(&step, &Value, sizeof(step));
	RulesClass::Instance->AmbientChangeStep = static_cast<double>(step);
	return true;
}

// gamemd 0x6E2E40 TActionClass::SetAmbientChangeRate(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetAmbientChangeRate(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	float rate;
	std::memcpy(&rate, &Value, sizeof(rate));
	RulesClass::Instance->AmbientChangeRate = static_cast<double>(rate);
	return true;
}

// gamemd 0x6E2F4F TActionClass::SetAmbientLevel(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetAmbientLevel(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	ScenarioClass * const scenario = ScenarioClass::Instance;
	scenario->AmbientOriginal = Value;
	// A running lightning storm keeps its own target; the new level is
	// taken up when the storm ends.
	if (!LightningStorm::IsActive()) {
		scenario->AmbientTarget = scenario->AmbientOriginal;
	}
	return true;
}

// gamemd 0x6E3380 TActionClass::IonBlastAtWP(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::IonBlastAtWP(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	ScenarioClass::Instance->GetWaypointCoords(&cell, Waypoint);
	CoordStruct coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords);
	// The blast adds itself to IonBlastClass::Array; nothing else keeps
	// the pointer.
	new IonBlastClass(coords);
	return true;
}

// gamemd 0x6E37F0 TActionClass::SetTechLevelOfTechnoType(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetTechLevelOfTechnoType(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// From the last type down; the comparison is an inlined strcmp, so the
	// case must match.
	for (int i = TechnoTypeClass::Array.Count - 1; i >= 0; --i) {
		TechnoTypeClass * const type = TechnoTypeClass::Array.Items[i];
		if (std::strcmp(type->ID, TechnoID) == 0) {
			type->TechLevel = Value;
			break;
		}
	}
	for (int i = HouseClass::ArrayCount - 1; i >= 0; --i) {
		HouseClass::ArrayItems[i]->RecheckTechTree = true;
	}
	return true;
}

// gamemd 0x6E42D0 TActionClass::SetSWChargeLevel(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetSWChargeLevel(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Deliberate change: the original accepts Value == Count as well
	// (`jg`, not `jge`) and reads the pointer one past the last
	// superweapon; here that index is out of range.
	if (house == nullptr || Value < 0 || Value >= house->Supers.Count) {
		return false;
	}
	SuperClass * const super = house->Supers.Items[Value];
	if (!super->IsPresent || Value2 < 0 || Value2 > 100) {
		return false;
	}
	super->SetCharge(Value2);
	return true;
}

// gamemd 0x6E4320 TActionClass::SetSWRechargeTime(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetSWRechargeTime(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Deliberate change: Value == Count is out of range here (see
	// SetSWChargeLevel).
	if (house == nullptr || Value < 0 || Value >= house->Supers.Count) {
		return false;
	}
	house->Supers.Items[Value]->SetRechargeTime(Value2);
	return true;
}

// gamemd 0x6E4360 TActionClass::ResetSWRechargeTime(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResetSWRechargeTime(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Deliberate change: Value == Count is out of range here (see
	// SetSWChargeLevel).
	if (house == nullptr || Value < 0 || Value >= house->Supers.Count) {
		return false;
	}
	house->Supers.Items[Value]->ResetRechargeTime();
	return true;
}

namespace
{

// The waypoint's cell for the three Set...Cell handlers: false for the
// cell the executable keeps at 0xB0E680, which is (0, 0).
bool WaypointCell(int waypoint, CellStruct & cell)
{
	ScenarioClass::Instance->GetWaypointCoords(&cell, waypoint);
	return cell.X != InitialValues::g_b0e680 || cell.Y != InitialValues::g_b0e682;
}

} // namespace

// gamemd 0x6E43E0 TActionClass::SetPreferredTargetCell(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetPreferredTargetCell(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	if (house == nullptr || !WaypointCell(Waypoint, cell)) {
		return false;
	}
	house->SetPreferredTargetCell(cell);
	return true;
}

// gamemd 0x6E4440 TActionClass::ResetTargetCell(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResetTargetCell(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	house->ClearPreferredTargetCell();
	return true;
}

// gamemd 0x6E4460 TActionClass::SetDefenseCell(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetDefenseCell(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	if (house == nullptr || !WaypointCell(Waypoint, cell)) {
		return false;
	}
	house->SetPreferredDefensiveCell(cell);
	return true;
}

// gamemd 0x6E44C0 TActionClass::ResetDefenseCell(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResetDefenseCell(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	house->ClearPreferredDefensiveCell();
	return true;
}

// gamemd 0x6E44E0 TActionClass::SetBaseCenter(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetBaseCenter(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct cell;
	if (house == nullptr || !WaypointCell(Waypoint, cell)) {
		return false;
	}
	house->SetBaseCenter(cell);
	return true;
}

// gamemd 0x6E4540 TActionClass::ResetBaseCenter(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResetBaseCenter(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	house->ClearBaseCenter();
	return true;
}

// gamemd 0x6E4560 TActionClass::FlashBuildingsOfType(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::FlashBuildingsOfType(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	// From the last building down; an inlined strcmp (the case matters).
	for (int i = house->Buildings.Count - 1; i >= 0; --i) {
		BuildingClass * const building = house->Buildings.Items[i];
		if (std::strcmp(building->Type->ID, TechnoID) == 0) {
			building->Flashing.DurationRemaining = Value;
		}
	}
	return true;
}

// gamemd 0x6E1830 TActionClass::FindBuildingOrTerrainAt(CoordStruct const &) (?)
ObjectClass * TActionClass::FindBuildingOrTerrainAt(CoordStruct const & coords)
{
	// Leptons to cells, rounding toward zero (the signed divide by 256).
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	if (cell.X == InitialValues::g_b0e680 && cell.Y == InitialValues::g_b0e682) {
		return nullptr;
	}
	CellClass const * const there = MapClass::Instance.GetCellAt(cell);
	ObjectClass * found = there->GetBuilding();
	if (found == nullptr) {
		found = there->GetTerrain(false);
	}
	return found;
}

// gamemd 0x6E4790 ActionText::Set(char const *) (?)
void ActionText::Set(char const * text)
{
	if (text == nullptr) {
		Text[0] = '\0';
		return;
	}
	std::strncpy(Text, text, 0x1F);
	Text[0x1F] = '\0';
}

// gamemd 0x6E47C0 ActionText::Assign(ActionText *, ActionText const *) (?)
ActionText * ActionText::Assign(ActionText * result, ActionText const * source)
{
	if (source != this) {
		std::memcpy(Text, source->Text, sizeof(Text));
	}
	std::memcpy(result->Text, Text, sizeof(Text));
	// The pseudocode shows no return value; `result` as for every
	// by-value return of the executable.
	return result;
}

#include "buildinglight/buildinglightclass.h"
#include "particle/particlesystemclass.h"

// gamemd 0x6E3300 TActionClass::SetRatioAITeam(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetRatioAITeam(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house != nullptr) {
		house->RatioAITriggerTeam = Value;
	}
	return true;
}

// gamemd 0x6E3320 TActionClass::SetRatioAITeamAircraft(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetRatioAITeamAircraft(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house != nullptr) {
		house->RatioTeamAircraft = Value;
	}
	return true;
}

// gamemd 0x6E3340 TActionClass::SetRatioAITeamInfantry(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetRatioAITeamInfantry(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house != nullptr) {
		house->RatioTeamInfantry = Value;
	}
	return true;
}

// gamemd 0x6E3360 TActionClass::SetRatioAITeamUnits(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetRatioAITeamUnits(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house != nullptr) {
		house->RatioTeamBuildings = Value;
	}
	return true;
}

// gamemd 0x6E43A0 TActionClass::ResetSW(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::ResetSW(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// Deliberate change: Value == Count is out of range here (see
	// SetSWChargeLevel).
	if (house == nullptr || Value < 0 || Value >= house->Supers.Count) {
		return false;
	}
	house->Supers.Items[Value]->Reset();
	return true;
}

// gamemd 0x6E0080 TActionClass::RemoveParticleSystemsAt(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RemoveParticleSystemsAt(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	CellStruct where;
	ScenarioClass::Instance->GetWaypointCoords(&where, Waypoint);
	// The count is read again on every pass.
	for (int i = 0; i < ParticleSystemClass::Array.Count; ++i) {
		ParticleSystemClass * const system = ParticleSystemClass::Array.Items[i];
		if (system->IsAlive) {
			CellStruct at;
			CellStruct const * const cell = system->GetMapCoords(&at);
			if (cell->X == where.X && cell->Y == where.Y) {
				system->UnInit();
			}
		}
	}
	return true;
}

// gamemd 0x6E2970 TActionClass::SetAttachedSpotlightBehaviour(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SetAttachedSpotlightBehaviour(HouseClass *, ObjectClass *, TriggerClass * trigger, CellStruct const &)
{
	bool done = false;
	// The count is read again on every pass.
	for (int i = 0; i < BuildingClass::Array.Count; ++i) {
		BuildingClass * const building = BuildingClass::Array.Items[i];
		if (building->Health > 0 && building->IsAlive && building->IsOnMap && !building->InLimbo
			&& building->Type->HasSpotlight && building->Spotlight != nullptr
			&& building->AttachedTag != nullptr && building->AttachedTag->ContainsTrigger(trigger)) {
			building->Spotlight->SetBehaviour(static_cast<SpotlightBehaviour>(Value));
			done = true;
		}
	}
	return done;
}

// gamemd 0x6E4200 TActionClass::SpawnBuilding(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::SpawnBuilding(HouseClass * house, ObjectClass *, TriggerClass *, CellStruct const &)
{
	if (house == nullptr) {
		return false;
	}
	CellStruct where;
	ScenarioClass::Instance->GetWaypointCoords(&where, Waypoint);
	CoordStruct coords;
	MapClass::Instance.GetCellAt(where)->GetCoords(&coords);
	int const index = BuildingTypeClass::FindIndex(TechnoID);
	// The original accepts index == Count as well (`jg`) and reads the
	// pointer one past the last type; FindIndex never answers that.
	if (index < 0 || index >= BuildingTypeClass::ArrayCount) {
		return false;
	}
	BuildingTypeClass * const type = BuildingTypeClass::ArrayItems[index];
	if (type == nullptr) {
		return false;
	}
	// The new object is used as a building (slots 292 and 311).
	BuildingClass * const building = static_cast<BuildingClass *>(type->CreateObject(house));
	if (building == nullptr) {
		return false;
	}
	if (!building->ForceCreate(coords, 0)) {
		building->UnInit();
		return false;
	}
	building->Place(false);
	return true;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for TActionClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x6E4AB0 VectorClass<TActionClass *>::~VectorClass() (deleting)
// gamemd 0x6E4B00 DynamicVectorClass<TActionClass *>::~DynamicVectorClass() (deleting)
template VectorClass<TActionClass *>::~VectorClass();
// gamemd 0x6E4850 VectorClass<TActionClass *>::operator==(VectorClass<TActionClass *> const &) const
template bool VectorClass<TActionClass *>::operator==(VectorClass<TActionClass *> const &) const;
// gamemd 0x6E4890 VectorClass<TActionClass *>::SetCapacity(int, TActionClass * *)
template bool VectorClass<TActionClass *>::SetCapacity(int, TActionClass * *);
// gamemd 0x6E49D0 DynamicVectorClass<TActionClass *>::SetCapacity(int, TActionClass * *)
template bool DynamicVectorClass<TActionClass *>::SetCapacity(int, TActionClass * *);
// gamemd 0x6E4940 VectorClass<TActionClass *>::Clear()
template void VectorClass<TActionClass *>::Clear();
// gamemd 0x6E4970 VectorClass<TActionClass *>::FindItemIndex(TActionClass * const &) const
template int VectorClass<TActionClass *>::FindItemIndex(TActionClass * const &) const;
// gamemd 0x6E4A80 DynamicVectorClass<TActionClass *>::FindItemIndex(TActionClass * const &) const
template int DynamicVectorClass<TActionClass *>::FindItemIndex(TActionClass * const &) const;
// gamemd 0x6E49B0 VectorClass<TActionClass *>::GetItemIndex(TActionClass * const *) const
// gamemd 0x6E4820 VectorClass<TActionClass *>::GetItemIndex(TActionClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<TActionClass *>::GetItemIndex(TActionClass * const *) const;
// gamemd 0x6E4840 VectorClass<TActionClass *>::GetItem(int) const
template TActionClass * VectorClass<TActionClass *>::GetItem(int) const;

#include "game/initialvalues.h"

// gamemd 0x6E0FE0 TActionClass::RevealAroundWaypoint(HouseClass*, ObjectClass*, TriggerClass*, CellStruct const&)
bool TActionClass::RevealAroundWaypoint(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
{
	// The player (0xA83D4C) is read unchecked.
	if (HouseClass::CurrentPlayer->Visionary != 0) { // +0x240
		return true;
	}
	CellStruct at;
	ScenarioClass::Instance->GetWaypointCoords(&at, Value); // 0xA8B230; +0x90
	// The cell is looked up three times.
	int const bridge = (MapClass::Instance.GetCellAt(at)->Flags & 0x100) != 0 // +0x140
		|| (MapClass::Instance.GetCellAt(at)->Flags & 0x400) != 0 ? 4 : 0;
	int const level = static_cast<signed char>(MapClass::Instance.GetCellAt(at)->Level) + bridge; // +0x11B
	short const half = static_cast<short>(level / 2); // toward zero
	for (int pass = 0; pass < 2; ++pass) {
		// 16-bit differences, then the middle of the cell; the height is
		// the level times the word at 0xB0E6E0.
		CoordStruct where;
		where.X = static_cast<short>(at.X - half) * 256 + 128;
		where.Y = static_cast<short>(at.Y - half) * 256 + 128;
		where.Z = InitialValues::g_b0e6e0 * level;
		MapClass::Instance.RevealArea2(&where, RulesClass::Instance->RevealTriggerRadius, HouseClass::CurrentPlayer, // rules +0x62C
			false, false, false, true, pass == 1);
	}
	return true;
}

#include "library/beta1.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <cstring>

// Not game functions: library Beta 1's DropPod superweapon
// (NPatch_Docs_Adding_a_new_DropPod_SW.htm); beta1.h.

namespace Library {
namespace Beta1 {

namespace {

// A Type=DropPod superweapon's keys, by its ID.
struct PodKeys
{
	char ID[0x18 + 1];
	DynamicVectorClass<InfantryTypeClass *> Infantry; // DropInf=
	DynamicVectorClass<int> InfantryNumbers;          // DropInfNum=
	DynamicVectorClass<UnitTypeClass *> Units;        // DropUnits=
	DynamicVectorClass<int> UnitNumbers;              // DropUnitsNum=
};
DynamicVectorClass<PodKeys *> Pods;

int Pod_Index(char const * id)
{
	for (int index = 0; index < Pods.Count; ++index) {
		if (std::strcmp(Pods.Items[index]->ID, id) == 0) {
			return index;
		}
	}
	return -1;
}

void Read_Numbers(char * value, DynamicVectorClass<int> & numbers)
{
	numbers.Clear();
	for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
		numbers.AddItem(std::atoi(token));
	}
}

// Each kind as many times as its number; nothing from a list whose count
// is not its numbers' (as gamemd's paradrop lists).
template <typename Kind>
void Add_Kinds(DynamicVectorClass<Kind *> const & kinds, DynamicVectorClass<int> const & numbers,
	DynamicVectorClass<TechnoTypeClass *> & into)
{
	if (kinds.Count != numbers.Count) {
		return;
	}
	for (int index = 0; index < kinds.Count; ++index) {
		for (int made = 0; made < numbers.Items[index]; ++made) {
			into.AddItem(kinds.Items[index]);
		}
	}
}

CoordStruct Centre(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// One object of `kind` sent down by drop pod onto `at`, as gamemd lands a
// drop-pod team's objects (Reinforcements::Place): made, riding gamemd's
// drop pod (FootClass::RideDropPod), told to move to the cell (the pod
// starts DropPodHeight up and falls; DropPodLocomotionClass), its sight
// updated and the area about it revealed, in guard.
bool Drop_One(TechnoTypeClass * kind, HouseClass * house, CellStruct const & at)
{
	++Unsorted::ScenarioInit;
	ObjectClass * const made = kind->CreateObject(house);
	--Unsorted::ScenarioInit;
	if (made == nullptr) {
		return false;
	}
	FootClass * const object = static_cast<FootClass *>(made);
	object->IsInitiated = true;
	Ride_Down(object, at);
	return true;
}

} // namespace

void Ride_Down(FootClass * object, CellStruct const & at)
{
	object->RideDropPod();
	++Unsorted::ScenarioInit;
	object->SetLocation(Centre(at));
	object->SetDestination(MapClass::Instance.GetCellAt(at), true);
	if (object->Locomotor != nullptr) {
		object->Locomotor->Move_To(Centre(at));
	}
	object->UpdateSight(false, false, false, nullptr, 0);
	CoordStruct around = object->Location;
	MapClass::Instance.RevealArea3(&around, 0, object->LastSightRange + 3, false);
	object->QueueMission(Mission::Guard, false);
	object->NextMission();
	--Unsorted::ScenarioInit;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	int index = Pod_Index(section);
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		bool const pod = Platform_Stricmp(value, "DropPod") == 0;
		if (pod && index == -1) {
			PodKeys * const made = new PodKeys;
			std::memset(made->ID, 0, sizeof(made->ID));
			std::strncpy(made->ID, section, sizeof(made->ID) - 1);
			Pods.AddItem(made);
			index = Pods.Count - 1;
		} else if (!pod && index != -1) {
			delete Pods.Items[index];
			Pods.RemoveItem(index);
			index = -1;
		}
	}
	if (index == -1) {
		return;
	}
	PodKeys & keys = *Pods.Items[index];
	// As the executable's lists: a name that makes no type is passed over,
	// an empty piece ends the list.
	if (ini->ReadString(section, "DropInf", "", value, sizeof(value)) != 0) {
		keys.Infantry.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			if (InfantryTypeClass * const infantry = InfantryTypeClass::FindOrAllocate(token)) {
				keys.Infantry.AddItem(infantry);
			}
		}
	}
	if (ini->ReadString(section, "DropInfNum", "", value, sizeof(value)) != 0) {
		Read_Numbers(value, keys.InfantryNumbers);
	}
	if (ini->ReadString(section, "DropUnits", "", value, sizeof(value)) != 0) {
		keys.Units.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			if (UnitTypeClass * const unit = UnitTypeClass::FindOrAllocate(token)) {
				keys.Units.AddItem(unit);
			}
		}
	}
	if (ini->ReadString(section, "DropUnitsNum", "", value, sizeof(value)) != 0) {
		Read_Numbers(value, keys.UnitNumbers);
	}
}

bool Is_Drop_Pod_Clone(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && Pods.Count != 0 && Pod_Index(type->ID) != -1;
}

int Drop_Pod_Kinds(SuperWeaponTypeClass const * type, DynamicVectorClass<TechnoTypeClass *> & kinds)
{
	kinds.Clear();
	if (!Is_Drop_Pod_Clone(type)) {
		return 0;
	}
	PodKeys const & keys = *Pods.Items[Pod_Index(type->ID)];
	Add_Kinds(keys.Infantry, keys.InfantryNumbers, kinds);
	Add_Kinds(keys.Units, keys.UnitNumbers, kinds);
	return kinds.Count;
}

int Drop_Pods(SuperWeaponTypeClass const * type, HouseClass * house, CellStruct const & cell)
{
	DynamicVectorClass<TechnoTypeClass *> kinds;
	if (house == nullptr || Drop_Pod_Kinds(type, kinds) == 0) {
		return 0;
	}
	// The first pod on the cell nearest the target the first object can
	// stand on, each next one on the first neighbour of the last that is
	// on the map (gamemd's drop-pod team; none left: the rest stay up).
	CellStruct const none{0, 0};
	CellStruct const anywhere{0, 0};
	CellStruct found{0, 0};
	CellStruct at = *MapClass::Instance.NearByLocation(found, cell, kinds.Items[0]->SpeedType, -1,
		MovementZone::Normal, false, 1, 1, false, false, false, true, anywhere, false, false);
	int dropped = 0;
	for (int index = 0; index < kinds.Count; ++index) {
		if (at.X == none.X && at.Y == none.Y) {
			break;
		}
		if (!Drop_One(kinds.Items[index], house, at)) {
			continue;
		}
		++dropped;
		int step = 0;
		for (; step < 8; ++step) {
			CellStruct const & offset = Unsorted::AdjacentCell[step];
			CellStruct const next{static_cast<short>(at.X + offset.X), static_cast<short>(at.Y + offset.Y)};
			if (MapClass::Instance.CoordinatesLegal(next)) {
				at = next;
				break;
			}
		}
		if (step >= 8) {
			at = none;
		}
	}
	return dropped;
}

void Reset_Supers()
{
	for (int index = 0; index < Pods.Count; ++index) {
		delete Pods.Items[index];
	}
	Pods.Clear();
}

} // namespace Beta1
} // namespace Library

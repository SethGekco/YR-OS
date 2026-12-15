// Library Delta 1 (Phobos 0.1): a vehicle deploying into a building keeps
// its target (Deployed.RememberTarget=) and its mind control; delta1.h.
// Delta 3 notes the ring for an uncloak by the building; Delta 4 (Phobos
// 0.4) puts the ring over the building as a capture of a building does.

#include "library/delta1.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/initialvalues.h"
#include "library/delta3.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"

#include <unordered_map>

namespace Library {
namespace Delta1 {

namespace {

// A target as it was when noted: a cell, or a techno and its UniqueID.
struct Noted_Target
{
	AbstractClass * Target = nullptr;
	int Id = -1;
	bool Cell = false;
};

std::unordered_map<int, Noted_Target> Noted; // vehicles' UniqueIDs: their targets at the deploy
std::unordered_map<int, Noted_Target> Kept;  // buildings' UniqueIDs: the targets they keep

bool Remembers(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	return Remember_Target(techno->GetTechnoType());
}

// Whether a noted target is still one: a cell, or the same techno (pointer
// and UniqueID; the pointer is compared with the technos before it is
// read) still alive.
bool Still_There(Noted_Target const & noted)
{
	if (noted.Target == nullptr || noted.Cell) {
		return noted.Target != nullptr;
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (static_cast<AbstractClass *>(techno) == noted.Target) {
			return techno->UniqueID == noted.Id && techno->IsAlive;
		}
	}
	return false;
}

} // namespace

void Note_Deploy_Target(UnitClass const * unit)
{
	if (!Remembers(unit) || unit->Target == nullptr) {
		return;
	}
	AbstractClass * const target = unit->Target;
	Noted_Target & noted = Noted[unit->UniqueID];
	noted.Target = target;
	noted.Cell = target->WhatAmI() == AbstractType::Cell;
	noted.Id = target->UniqueID;
}

void Deployed(UnitClass * unit, BuildingClass * building)
{
	if (!In_Series() || unit == nullptr || building == nullptr) {
		return;
	}
	// The controller holds the building in the vehicle's place.
	TechnoClass * const controller = unit->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		CaptureManagerClass * const manager = controller->CaptureManager;
		bool moved = false;
		for (int i = 0; i < manager->ControlNodes.Count; ++i) {
			ControlNode * const node = manager->ControlNodes.Items[i];
			if (node != nullptr && node->Unit == unit) {
				node->Unit = building;
				moved = true;
			}
		}
		if (moved) {
			building->MindControlledBy = controller;
			building->MindControlledByAUnit = unit->MindControlledByAUnit;
			building->OriginallyOwnedByHouse = unit->OriginallyOwnedByHouse;
			if (unit->MindControlRingAnim != nullptr) {
				building->MindControlRingAnim = unit->MindControlRingAnim;
				unit->MindControlRingAnim = nullptr;
				building->MindControlRingAnim->SetOwnerObject(building);
				if (Delta_Series() >= 4 && building->Type != nullptr) {
					// Delta 4 (Phobos 0.4): the ring, its MindControl.Anim=,
					// over the building as CaptureUnit puts one: its Height=
					// in levels up, drawn nearer.
					building->MindControlRingAnim->SetLocation(
						CoordStruct{0, 0, building->Type->Height * InitialValues::g_89e178});
					building->MindControlRingAnim->ZAdjust = -1024;
				}
			}
			// Delta 3's note for an uncloak goes with it.
			Delta3::Move_Ring(unit, building);
			unit->MindControlledBy = nullptr;
			unit->MindControlledByAUnit = false;
		}
	}
	// The target noted as the deploy was queued.
	auto const found = Noted.find(unit->UniqueID);
	if (found == Noted.end()) {
		return;
	}
	Noted_Target const noted = found->second;
	Noted.erase(found);
	if (!Remembers(unit) || !Still_There(noted)) {
		return;
	}
	if (building->Target == nullptr) {
		building->SetTarget(noted.Target);
	}
	Kept[building->UniqueID] = noted;
}

void Construction_Done(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || Kept.empty()) {
		return;
	}
	auto const found = Kept.find(building->UniqueID);
	if (found == Kept.end()) {
		return;
	}
	Noted_Target const noted = found->second;
	Kept.erase(found);
	if (building->Target == nullptr && Still_There(noted)) {
		building->SetTarget(noted.Target);
	}
}

void Reset_Deploy()
{
	Noted.clear();
	Kept.clear();
}

} // namespace Delta1
} // namespace Library

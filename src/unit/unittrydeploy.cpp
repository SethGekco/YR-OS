#include "unit/unitclass.h"

#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma7.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

// gamemd 0x7393C0 UnitClass::TryToDeploy()
bool UnitClass::TryToDeploy()
{
	if (!CanDeploySlashUnload()) { // slot 197
		IsDeploying = false; // +0x68C
		return false;
	}
	if (Destination != nullptr) { // +0x5A4
		return false;
	}
	// A missing locomotor raises a COM error (E_POINTER) at each use.
	if constexpr (Fixes::Enabled) {
		// FIX UnitDeployNoLocomotor: the executable raises a COM error
		// (0x7DC720, E_POINTER) for a missing locomotor; this lets such a
		// vehicle not deploy (nothing changes).
		if (Locomotor == nullptr) { // +0x674
			return false;
		}
	}
	if (Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	if (Locomotor->Is_Moving()) { // ILocomotion slot 4
		return false;
	}
	BuildingTypeClass * const deploysInto = Type->DeploysInto; // +0x6C4; +0x404
	if (deploysInto == nullptr) {
		return false;
	}

	// Off the cells while the place is checked.
	Mark(MarkType::Up); // slot 73
	Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39
	CellStruct buffer;
	CellStruct const mapCoords = *GetMapCoords(&buffer); // slot 110
	// A building wider or deeper than two cells goes one cell up and left.
	CellStruct cell = mapCoords;
	if (deploysInto->GetFoundationWidth() > 2 || deploysInto->GetFoundationHeight(false) > 2) { // 0x45EC90; 0x45ECA0
		cell = mapCoords + Unsorted::AdjacentCell[7]; // 0x89F6A4
	}

	if (!deploysInto->CanPlaceHere(&cell, nullptr)) { // type slot 42
		if (Owner->IsControlledByCurrentPlayer() && !Type->ResourceGatherer) { // +0x21C; 0x50B6F0; +0x5EC
			VoxClass::Play("EVA_CannotDeployHere", -1, -1); // 0x82012C; 0x752700
		}
		if (!Owner->IsControlledByHuman()) { // 0x50B730
			deploysInto->FlushForPlacement(&cell, Owner); // 0x45EE70
		}
		Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
		Mark(MarkType::Down);
		IsDeploying = false;
		QueueMission(Mission::Guard, false); // slot 122
		return false;
	}

	Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
	Mark(MarkType::Down);
	// The body's facing as one of 256 against the type's deploy facing.
	int const deployFacing = deploysInto->GetDeployFacing(); // 0x465D70
	DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	if (static_cast<int>((((facing.Raw >> 7) + 1u) >> 1) & 0xFFu) != deployFacing) {
		if (!Locomotor->Is_Moving_Now()) { // ILocomotion slot 32
			DirStruct turn{};
			turn.Raw = static_cast<unsigned short>(deployFacing << 8);
			Locomotor->Do_Turn(turn); // ILocomotion slot 19
		}
		SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		IsDeploying = true;
		return true;
	}

	bool const wasSelected = IsSelected; // +0x83
	Mark(MarkType::Up);
	Locomotor->Mark_All_Occupation_Bits(MarkType::Up);
	BuildingClass * const building = GameNew<BuildingClass>(deploysInto, Owner); // 0x720 bytes; 0x43B740
	if (building == nullptr) {
		Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
		Mark(MarkType::Down);
		IsDeploying = false;
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 FactoryOwners= (Ares 0.9): the first owner kept.
		Library::Gamma7::Keep_Initial_Owner(this, building);
	}
	building->QueueMission(Mission::Construction, false); // slot 122
	CoordStruct const place{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	// LIBRARY Delta6 BuildingStartFacing=, StartFacing= (Phobos 0.5).
	if (!building->Unlimbo(place, Library::Points ? Library::Delta6::Building_Facing(building, static_cast<DirType>(0))
												  : static_cast<DirType>(0))) { // slot 54
		delete building; // slot 8 (deleting)
		Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
		Mark(MarkType::Down);
		IsDeploying = false;
		return false;
	}
	SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157

	// Whoever had the vehicle as a target (a living techno other than
	// these two) takes the building; for a construction yard a vehicle
	// thief drops its target instead. The count is read again each pass.
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC78
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		AbstractClass * const target = techno->Target; // +0x2B4
		if (target == nullptr || target->WhatAmI() != AbstractType::Unit || target != this) { // slot 11
			continue;
		}
		if (!techno->IsAlive || techno == this || techno == building) { // +0x90
			continue;
		}
		if (building->Type->ConstructionYard && techno->WhatAmI() == AbstractType::Infantry // +0x520; +0x16B9
			&& static_cast<InfantryTypeClass *>(techno->GetTechnoType())->VehicleThief) { // slot 33; +0xEC6
			techno->SetTarget(nullptr); // slot 242
		} else {
			techno->SetTarget(building);
		}
	}

	building->Group = Group; // +0x214
	building->Veterancy = Veterancy; // +0x150
	if (!building->Owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
		building->BeingProduced = true; // +0x6CA
		building->ShouldRebuild = true; // +0x6CB
	}
	if (building->Type->Artillary || building->Type->TickTank) { // +0x16CA; +0x16C4
		DirStruct east{};
		east.Raw = 0x4000;
		building->BarrelFacing.SetCurrent(east); // +0x370; 0x4C9300
	}
	building->SetTarget(Target); // slot 242
	building->DiscoveredBy(Owner); // slot 102
	building->IsReadyToCommence = true; // +0x6DD

	// A computer's construction yard in a skirmish starts its base here.
	if (!Owner->IsControlledByHuman() && building->Type->ConstructionYard && SessionClass::Instance.GameMode != 0) { // 0xA8B238
		// LIBRARY Delta6 [AI] AISetBaseCenter=, AIBiasSpawnCell= (Phobos
		// 0.5): the yard the base is centred on, or none (the centre kept).
		BuildingClass * yard = building;
		bool centred = true;
		if constexpr (Library::Points) {
			yard = Library::Delta6::Deployed_Base_Yard(building);
			centred = yard != nullptr;
			if (!centred) {
				yard = building;
			}
		}
		CoordStruct const & at = yard->Location; // +0x9C
		CellStruct const centre{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
		if (centred) {
			Owner->SetBaseSpawnCell(centre); // 0x50E000
		}
		Owner->PlanBaseOnDeploy(); // 0x505180
		// The first base node's cell, written as the original does whatever
		// the node count (only with a node array to write into here).
		if (centred && Owner->Base.BaseNodes.Items != nullptr) { // +0x5708
			Owner->Base.BaseNodes.Items[0].MapCoords = centre;
		}
		if (centred) {
			Owner->Base.Center = centre; // +0x5750
		}
		Owner->Production = true; // +0x1EE
		Owner->AITriggersActive = true; // +0x1F2
		Owner->AutoBaseBuilding = true; // +0x1F3
		// LIBRARY Delta4 [General] GatherWhenMCVDeploy= (Phobos 0.4).
		if (!(Library::Points && Library::Delta4::No_MCV_Gather())) {
			Owner->SendUnitsToBase(); // 0x50C920
		}
	}

	// The same share of health, truncated, at least 1.
	int health = FPU::Ftol(FPU::Chop_Multiply(GetHealthPercentage(), static_cast<double>(building->Type->Strength))); // 0x5F5C60; +0xA0
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): no point lost to the x87's
		// share.
		health = Library::Delta6::Share_Health(Health, Type->Strength, building->Type->Strength, health);
	}
	if (health < 1) {
		health = 1;
	}
	building->Health = health; // +0x6C
	building->EstimatedHealth = health; // +0x70

	if (SlaveManager != nullptr) { // +0x2D8
		SlaveManager->Deploy(); // 0x6B0D10
		SlaveManager->SetOwner(building); // 0x6AF580
	}

	// The voice queue goes over as its five words are; the vehicle's own
	// handle lets its event go.
	std::memcpy(static_cast<void *>(&building->QueuedVoiceSoundController),
		static_cast<void const *>(&QueuedVoiceSoundController), sizeof(AudioController)); // +0x4DC, 0x14 bytes
	building->QueuedVoiceIndex = QueuedVoiceIndex; // +0x4F0
	building->unknown_4F4 = unknown_4F4; // +0x4F4
	QueuedVoiceSoundController.SetEvent(nullptr, nullptr); // 0x4060F0
	QueuedVoiceIndex = static_cast<unsigned>(-1);
	unknown_4F4 = static_cast<unsigned>(-1);

	bool const feedback = TechnoClass::MoveFeedback; // 0x822CF2
	TechnoClass::MoveFeedback = false;
	if (wasSelected) {
		building->Select(); // slot 83
	}
	TechnoClass::MoveFeedback = feedback;

	Stun(); // slot 232
	if (AttachedTag != nullptr) { // +0x34
		building->AttachTrigger(AttachedTag); // 0x5F5B50
		--AttachedTag->InstanceCount; // +0x2C
		AttachedTag = nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 (Ares 0.2): an Ivan bomb goes along.
		Library::Gamma2::Move_Bomb(this, building);
		// LIBRARY Delta1 (Phobos 0.1): the mind control and, with
		// Deployed.RememberTarget=, the target go along.
		Library::Delta1::Deployed(this, building);
		// LIBRARY Delta3 (Phobos 0.3.0.1): a building the control cannot
		// hold is freed, with the MindClearedSound.
		Library::Delta3::Deployed_Control(building);
		// LIBRARY Delta2 shields (Phobos 0.2): the shield's share goes along.
		Library::Delta2::Convert_Shield(this, building);
		// LIBRARY Delta3 (Phobos 0.3): IronCurtain.KeptOnDeploy=.
		Library::Delta3::Keep_Iron_Curtain(this, building);
	}
	if (GetTechnoType()->DeploySound != -1) { // slot 33; +0x56C
		CoordStruct const here = Location;
		VocClass::PlayAt(GetTechnoType()->DeploySound, here, nullptr); // 0x7509E0
	}
	UnInit(); // slot 62
	return true;
}

// gamemd 0x73EFC0 UnitClass::Mission_Hunt()
int UnitClass::Mission_Hunt()
{
	BuildingTypeClass * const deploysInto = Type->DeploysInto; // +0x6C4; +0x404
	if (deploysInto == nullptr) {
		return FootClass::Mission_Hunt(); // 0x4D5350
	}
	RulesClass const & rules = *RulesClass::Instance;
	bool builds = false;
	for (int i = 0; i < rules.BuildConst.Count; ++i) { // +0x8AC
		if (rules.BuildConst.Items[i] == deploysInto) {
			builds = true;
			break;
		}
	}
	if (!builds && Target == nullptr && !Owner->IsControlledByHuman()) { // +0x2B4; 0x50B730
		return FootClass::Mission_Hunt();
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 [AI] AIAutoDeployMCV= (Phobos 0.5): a computer's
		// yard vehicle whose house has a yard hunts as any vehicle.
		if (builds && !Library::Delta6::MCV_Deploys(this)) {
			return FootClass::Mission_Hunt();
		}
	}
	switch (MissionStatus) { // +0xBC
	case 0:
		if (GotoClearSpot() && TryToDeploy()) { // 0x738D30; 0x7393C0
			MissionStatus = 1;
		}
		break;
	case 1:
		if (!IsDeploying) { // +0x68C
			MissionStatus = 0;
		}
		break;
	default:
		break;
	}
	int const rate = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10; 0x7E27F8
	return ScenarioClass::Instance->Random.RandomRanged(0, 2) + rate; // 0x65C7E0
}

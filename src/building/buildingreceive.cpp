// BuildingClass slot 101 and BeginMode: the building's radio and its state
// animation. Converted from the disassembly.
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/gamma12.h"
#include "library/gamma12a.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

namespace {

// fcomp against [AudioVisual] ConditionYellow with C0 | C3: damaged means
// "not above" (an unordered compare included).
bool Damaged(BuildingClass const * building)
{
	return !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // 0x5F5C60; +0x1700
}

// The distance between two positions as the executable inlines it: the
// int differences (from `to` to `from`, wrapping) squared and added as
// doubles (exact), Math::sqrt (0x4CAC40), truncated (_ftol).
int Distance(CoordStruct const & from, CoordStruct const & to)
{
	double const dx = static_cast<int>(static_cast<unsigned>(from.X) - static_cast<unsigned>(to.X));
	double const dy = static_cast<int>(static_cast<unsigned>(from.Y) - static_cast<unsigned>(to.Y));
	double const dz = static_cast<int>(static_cast<unsigned>(from.Z) - static_cast<unsigned>(to.Z));
	return FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x7C5F00
}

} // namespace

// gamemd 0x447780 BuildingClass::BeginMode(BStateType)
void BuildingClass::BeginMode(int state)
{
	QueueBState = state; // +0x538
	if (BState != -1 && state != 0 && Unsorted::ScenarioInit == 0) { // +0x534; 0xA8E7AC
		return;
	}
	QueueBState = -1;
	BState = state;
	auto const & frame = Type->BuildingAnimFrame[state]; // +0xF04, YRpp BuildingAnimFrame

	// During scenario setup the idle and the four active animations start
	// too; ScenarioInit is read again before each.
	static BuildingAnimSlot const Slots[5] = {BuildingAnimSlot::Idle, BuildingAnimSlot::Active,
		BuildingAnimSlot::ActiveTwo, BuildingAnimSlot::ActiveThree, BuildingAnimSlot::ActiveFour};
	for (BuildingAnimSlot const slot : Slots) {
		if (Unsorted::ScenarioInit == 0) {
			break;
		}
		bool const damaged = Damaged(this);
		bool const garrisoned = GetOccupantCount() > 0; // slot 258
		BuildingTypeClass::BuildingAnimData const & data = Type->BuildingAnim[static_cast<int>(slot)]; // +0xF4C
		char const * const name = damaged ? data.Damaged : garrisoned ? data.Garrisoned : data.Anim;
		if (name[0] != '\0') {
			PlayAnim(name, slot, damaged, garrisoned, 0); // 0x451890
		}
	}

	int rate = frame.Duration;
	if (Type->Normalized && state != 0) { // +0xD23
		rate = GameOptionsClass::Instance.GetAnimSpeed(rate); // 0xA8EB60; 0x5FB2E0
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 SellTime= (Ares 0.D): a sale's own pace.
		if (state == 0) {
			rate = Library::Gamma9::Buildup_Rate(this, rate);
		}
	}
	// The executable copies a timer built on its stack whose middle word
	// (the clock) it never set; the clock is left as it was here.
	Animation.Rate = rate;                                  // +0x10C
	Animation.Timer.StartTime = Unsorted::CurrentFrame;     // +0x100; 0xA8ED84
	Animation.Timer.TimeLeft = rate;                        // +0x108
	Animation.Value = frame.Start;                          // +0xF8
}

// gamemd 0x43C2D0 BuildingClass::ReceiveCommand(TechnoClass *, RadioCommand, AbstractClass *&)
RadioCommand BuildingClass::ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data)
{
	BuildingTypeClass const * type = Type; // +0x520
	switch (static_cast<int>(command)) {
	case static_cast<int>(RadioCommand::NotifyUnlink):
		BeginMode(1);
		TechnoClass::ReceiveCommand(from, command, data); // 0x6F4AB0
		return RadioCommand::AnswerPositive;

	case static_cast<int>(RadioCommand::NotifyUnloaded):
		if (type->UnitRepair || type->Bunker) { // +0x16A9; +0x16AB
			// A visitor still close by (under 1.5 cells) is acknowledged
			// without TechnoClass.
			CoordStruct there;
			CoordStruct here;
			CoordStruct const & visitor = *from->GetCoords(&there); // slot 18
			if (Distance(*GetCoords(&here), visitor) < 0x180) {
				return RadioCommand::AnswerPositive;
			}
		}
		TechnoClass::ReceiveCommand(from, command, data);
		type = Type;
		if (type->WeaponsFactory || type->UnitRepair || type->Bunker) { // +0x16BD
			return RadioCommand::AnswerLeave;
		}
		return RadioCommand::AnswerPositive;

	case static_cast<int>(RadioCommand::RequestBeginProduction):
		QueueMission(Mission::Repair, false); // slot 122
		TechnoClass::ReceiveCommand(from, command, data);
		return RadioCommand::AnswerPositive;

	case static_cast<int>(RadioCommand::RequestEndProduction):
		if (GetCurrentMission() != Mission::Selling) { // slot 97
			QueueMission(Mission::Guard, false);
			if (Type->ConstructionYard // +0x16B9
				// LIBRARY Delta6 (Phobos 0.5): any Factory=BuildingType one.
				|| (Library::Points && Library::Delta6::Builds_Production_Anim(this))) {
				DestroyNthAnim(BuildingAnimSlot::PreProduction);
				DestroyNthAnim(BuildingAnimSlot::Idle);
				bool const damaged = Damaged(this);
				BuildingTypeClass::BuildingAnimData const & data8 = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Production)];
				char const * const name = damaged ? data8.Damaged : data8.Anim; // +0x117C; +0x116C
				if (name[0] != '\0') {
					PlayAnim(name, BuildingAnimSlot::Production, damaged, false, 0);
				}
			}
		}
		TechnoClass::ReceiveCommand(from, command, data);
		return RadioCommand::AnswerPositive;

	case static_cast<int>(RadioCommand::RequestRedraw):
		if (type->WeaponsFactory) {
			return RadioCommand::AnswerPositive;
		}
		break;

	case static_cast<int>(RadioCommand::RequestLoading): {
		TechnoClass::ReceiveCommand(from, command, data); // the answer is dropped
		if (!HasPower) { // +0x660
			return RadioCommand::AnswerNegative;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): an absorber with no room left,
			// or a soldier bigger than SizeLimit=.
			if (Library::Delta4::Absorber_Full(this, from)) {
				return RadioCommand::AnswerNegative;
			}
		}
		type = Type;
		if (type->UnitRepair && ContainsLink(from) // 0x65AD50
			&& SendCommand(RadioCommand::QueryNeedRepair, from) == RadioCommand::AnswerNegative) { // slot 158
			return RadioCommand::AnswerNegative;
		}
		type = Type;
		if (type->Bunker && ContainsLink(from) && !from->CanEnterBunker()) { // 0x70FB50
			return RadioCommand::AnswerNegative;
		}
		type = Type;
		if (type->Hospital || type->Armory) { // +0x16C1; +0x16C2
			if (HasFreeLink(from)) { // 0x65ADF0
				// Sent onto the building's own cell.
				CoordStruct const location = Location; // +0x9C
				data = MapClass::Instance.GetTargetCell(Point2D{location.X, location.Y}); // 0x565730
				SendCommandWithData(RadioCommand::RequestMoveTo, data, from); // slot 159
				return RadioCommand::AnswerPositive;
			}
			// Full: every link that needs no healing is sent off (an empty
			// slot gives a null target, which the radio reads as the first
			// link); a slot freed this way is positive at once.
			for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8, read each time
				TechnoClass * const link = GetNthLink(i); // 0x65AD30
				if (SendCommand(RadioCommand::QueryNeedRepair, link) == RadioCommand::AnswerNegative) {
					SendCommand(RadioCommand::AnswerLeave, link);
				}
			}
			return HasFreeLink(from) ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative;
		}

		if (!ContainsLink(from) && HasFreeLink(from)) {
			SendCommand(RadioCommand::RequestLink, from);
			ContainsLink(from); // asked again, the answer unused
		}
		// Whether the docker must be (re)directed although it does not ask
		// to move: a refinery's or weeder's docker heading elsewhere than
		// the dock cell, or a repair bay's or bunker's first link more than
		// half a cell away.
		bool redirect = false;
		if (ContainsLink(from)) {
			type = Type;
			if (type->DockUnload || type->Weeder) { // +0x16B3; +0x16BC
				TechnoClass * const docker = from != nullptr
						&& (from->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
					? from : nullptr; // +0x14
				CoordStruct where;
				CoordStruct const & dock = *GetDockCoords(&where, docker); // slot 42
				CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{dock.X, dock.Y});
				// The executable reads the docker's Destination unchecked
				// (a non-foot sender would fault); none is read here.
				AbstractClass * const destination = docker != nullptr ? static_cast<FootClass *>(docker)->Destination : nullptr; // +0x5A4
				if (destination != nullptr && static_cast<AbstractClass *>(cell) != destination) {
					redirect = true;
				}
			}
		}
		TechnoClass * const first = GetNthLink(0);
		if (first != nullptr) {
			type = Type;
			if (type->UnitRepair || type->Bunker) {
				CoordStruct there;
				CoordStruct here;
				CoordStruct const & linked = *GetNthLink(0)->GetCoords(&there);
				if (Distance(*GetCoords(&here), linked) > 0x80) {
					redirect = true;
				}
			}
		}
		if (SendCommand(RadioCommand::QueryMoving, from) != RadioCommand::AnswerPositive && !redirect) {
			return RadioCommand::AnswerPositive;
		}
		data = this;
		type = Type;
		if (!type->DockUnload && !type->Weeder) {
			if (!type->Helipad) { // +0x16CB
				return RadioCommand::AnswerPositive;
			}
			// A helipad: onto the pad, then tethered to the first link.
			data = this;
			if (SendCommandWithData(RadioCommand::RequestMoveTo, data, from) == RadioCommand::AnswerAwaiting) {
				SendToFirstLink(RadioCommand::RequestTether); // slot 157
			}
			return RadioCommand::AnswerPositive;
		}
		// LIBRARY Delta4 (Phobos 0.4): a jumpjet harvester the dock is not
		// linked to is not sent onto the dock cell.
		if (Library::Points && Library::Delta4::Dock_Holds(this, from)) {
			return RadioCommand::AnswerNegative;
		}
		// A refinery or weeder: onto the dock cell, 3 east and 1 south of
		// the building's cell; there tethered and backed in, or scattered
		// when the dock refuses.
		CellStruct corner;
		CellStruct cell = *GetMapCoords(&corner); // slot 110
		cell.X = static_cast<short>(cell.X + 3);
		cell.Y = static_cast<short>(cell.Y + 1);
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 DockUnloadCell= (Ares 3.0).
			cell = Library::Gamma12::Dock_Cell(this, cell);
		}
		data = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		if (SendCommandWithData(RadioCommand::RequestMoveTo, data, from) != RadioCommand::AnswerAwaiting) {
			return RadioCommand::AnswerPositive;
		}
		SendCommand(RadioCommand::RequestTether, from);
		if (SendCommand(RadioCommand::RequestDockRefinery, from) == RadioCommand::AnswerPositive) {
			return RadioCommand::AnswerPositive;
		}
		CoordStruct const nowhere{0, 0, 0}; // 0x89C848
		from->Scatter(nowhere, true, true); // slot 93
		return RadioCommand::AnswerPositive;
	}

	case static_cast<int>(RadioCommand::QueryCanEnter): {
		TechnoClass::ReceiveCommand(from, command, data); // the answer is dropped
		if (!Owner->IsAlliedWith(from)) { // +0x21C; 0x4F9A90
			return RadioCommand::AnswerInvalid;
		}
		if (GetCurrentMission() == Mission::Construction || GetCurrentMission() == Mission::Selling || BState == 0) {
			return RadioCommand::AnswerNegative;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance answers for its
			// network.
			if (Library::Gamma10::Is_Tunnel(this)) {
				return Library::Gamma10::Tunnel_Can_Enter(this, from) ? RadioCommand::AnswerPositive
					: RadioCommand::AnswerNegative;
			}
			// LIBRARY Delta3 (Phobos 0.3): Grinding.AllowOwner=,
			// .AllowAllies=, .AllowTypes=, .DisallowTypes=.
			if (Type->Grinding && !Library::Delta3::Grinder_Accepts(this, from)) {
				return RadioCommand::AnswerNegative;
			}
		}
		if (Unsorted::ScenarioInit == 0 && !HasFreeLink(from) && !Type->UnitAbsorb && !Type->InfantryAbsorb) { // +0x16AE; +0x16AF
			return RadioCommand::AnswerNegative;
		}
		// Ships only into naval buildings and the rest only into land ones,
		// unless the visitor is amphibious (MovementZone 5). LIBRARY
		// Gamma12A (Antares) and Delta6 (Phobos 0.5's fix): the amphibious
		// crushers and destroyers too.
		if (from->GetTechnoType()->MovementZone != 5 // slot 33; +0x5B4
			&& !(Library::Points && (Library::Gamma12A::Amphibious_Enters(from->GetTechnoType()->MovementZone)
				|| Library::Delta6::Amphibious_Enters(from->GetTechnoType()->MovementZone)))) {
			bool const naval = GetTechnoType()->Naval; // +0xCCE
			if (naval != from->GetTechnoType()->Naval) {
				return RadioCommand::AnswerNegative;
			}
		}
		if (from->GetTechnoType()->BalloonHover || !HasPower) { // +0xD6A; +0x660
			return RadioCommand::AnswerNegative;
		}
		type = Type;
		if (type->UnitAbsorb || type->InfantryAbsorb) {
			if (from->WhatAmI() == AbstractType::Unit && !Type->UnitAbsorb) { // slot 11
				return RadioCommand::AnswerNegative;
			}
			if (from->WhatAmI() == AbstractType::Infantry && !Type->InfantryAbsorb) {
				return RadioCommand::AnswerNegative;
			}
			if (from->CaptureManager != nullptr && from->CaptureManager->IsControllingSomething()) { // +0x2BC; 0x4722C0
				return RadioCommand::AnswerNegative;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma11 Passengers.Allowed=, .Disallowed= on any
				// type (Ares 2.0; Gamma 7's lists).
				if (!Library::Gamma7::Passenger_Allowed(Type, from)) {
					return RadioCommand::AnswerNegative;
				}
			}
			type = Type;
			if (Passengers.NumPassengers + 1 <= type->Passengers // +0x114; +0x5E0
				&& !(from->GetTechnoType()->Size > type->SizeLimit)) { // +0x380; +0x388, fcomp C0 | C3
				return RadioCommand::AnswerPositive;
			}
		}
		if (type->Grinding) { // +0x16AD
			return RadioCommand::AnswerPositive;
		}
		if (type->Bunker) {
			if (!from->CanEnterBunker()) {
				return RadioCommand::AnswerNegative;
			}
			return SendCommand(RadioCommand::QueryOnBuilding, from) == RadioCommand::AnswerPositive ? RadioCommand::AnswerNegative
				: RadioCommand::AnswerPositive;
		}
		if (type->UnitRepair) {
			AbstractType const kind = from->WhatAmI();
			if (kind != AbstractType::Unit && from->WhatAmI() != AbstractType::Aircraft) {
				return RadioCommand::AnswerNegative;
			}
			if constexpr (Library::Points) {
				// LIBRARY Beta4 fix 31 (NPatch Extended): no shipyard repair
				// for a dolphin or a squid.
				if (Library::Beta4::Shipyard_Refuses(this, from)) {
					return RadioCommand::AnswerNegative;
				}
			}
			return SendCommand(RadioCommand::QueryOnBuilding, from) == RadioCommand::AnswerPositive ? RadioCommand::AnswerNegative
				: RadioCommand::AnswerPositive;
		}
		if ((type->Armory || type->Hospital) && from->WhatAmI() == AbstractType::Infantry) {
			// (The executable casts `from` to an infantry, asking its kind
			// again; it is one here.)
			if (from->CaptureManager != nullptr && from->CaptureManager->IsControllingSomething()) {
				return RadioCommand::AnswerNegative;
			}
			if (from->IsMindControlled()) { // 0x7105E0
				return RadioCommand::AnswerNegative;
			}
			// The building's own Ammo decides.
			return Ammo != 0 ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative; // +0x2FC
		}
		type = Type;
		if (type->Helipad) {
			// (The kind is asked through the second vtable, IRTTITypeInfo.)
			return from->WhatAmI() == AbstractType::Aircraft ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative;
		}
		// A refinery for harvesters and a weeder for weeders, when empty
		// (or during setup).
		if (type->DockUnload && from->WhatAmI() == AbstractType::Unit
			&& static_cast<UnitClass *>(from)->Type->Harvester) { // +0x6C4; +0xE0E
			if (Unsorted::ScenarioInit != 0 || Passengers.FirstPassenger == nullptr) { // +0x118
				return RadioCommand::AnswerPositive;
			}
		}
		type = Type;
		if (type->Weeder && from->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(from)->Type->Weeder) { // +0xE0F
			if (Unsorted::ScenarioInit != 0 || Passengers.FirstPassenger == nullptr) {
				return RadioCommand::AnswerPositive;
			}
		}
		return RadioCommand::AnswerInvalid;
	}

	case static_cast<int>(RadioCommand::QueryCanUnload):
		if (Passengers.FirstPassenger != nullptr || !HasFreeLink(from) || InLimbo // +0x118; +0x81
			|| Owner != from->GetOwningHouse()) { // slot 15
			return RadioCommand::AnswerNegative;
		}
		if (type->Refinery || type->UnitRepair || type->Weeder) { // +0x16BB
			return RadioCommand::AnswerPositive;
		}
		return RadioCommand::AnswerNegative;

	case static_cast<int>(RadioCommand::RequestCompleteEnter):
		if (GetCurrentMission() == Mission::Selling) {
			return RadioCommand::AnswerNegative;
		}
		// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance as an absorber.
		if (Library::Points ? (type->UnitAbsorb || type->InfantryAbsorb || Library::Gamma10::Is_Tunnel(this))
			: (type->UnitAbsorb || type->InfantryAbsorb)) {
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): not past Passengers= or
				// SizeLimit=.
				if (Library::Delta4::Absorber_Full(this, from)) {
					return RadioCommand::AnswerNegative;
				}
			}
			return RadioCommand::AnswerPositive;
		}
		if (type->UnitRepair || type->UnitReload || type->Hospital || type->Armory) { // +0x16AA
			IsReadyToCommence = true; // +0x6DD
			QueueMission(Mission::Repair, false);
			from->QueueMission(Mission::Sleep, false);
			return RadioCommand::AnswerPositive;
		}
		if (type->Bunker) {
			IsReadyToCommence = true;
			QueueMission(Mission::Repair, false);
			return RadioCommand::AnswerPositive;
		}
		if (type->DockUnload) {
			from->QueueMission(Mission::Unload, false);
			return RadioCommand::AnswerPositive;
		}
		break;

	default:
		break;
	}
	return TechnoClass::ReceiveCommand(from, command, data);
}

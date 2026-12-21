#include "unit/unitclass.h"

#include "anim/animclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x737C90 UnitClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState UnitClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	// Whether the player at this computer had the vehicle selected: what
	// comes out of it is selected again.
	bool const wasSelected = IsSelected && Owner->IsControlledByCurrentPlayer(); // +0x83; +0x21C; 0x50B6F0

	if constexpr (Library::Points) {
		// LIBRARY Gamma2 KillDriver= (Ares 0.2): the driver killed in
		// place of the damage.
		if (Library::Gamma2::Kill_Driver(this, *damage, warhead, attacker, wasSelected)) {
			return DamageState::Unaffected;
		}
	}

	// A vehicle still inside the weapons factory that is building it (its
	// first link, standing on the factory's cell) takes no damage.
	if (!ignoreDefenses) {
		TechnoClass * const link = GetNthLink(0); // 0x65AD30
		if (link != nullptr && link->WhatAmI() == AbstractType::Building // slot 11
			&& static_cast<BuildingClass *>(link)->Type->WeaponsFactory) { // +0x520; +0x16BD
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // +0x9C; 0x565730
			if (cell->GetBuilding() == link) { // 0x47C520
				if constexpr (Library::Points) {
					// LIBRARY Gamma6 (Ares 0.6): not on a shipyard that is
					// repairing it. Beta4 fix 8 (NPatch Extended): not on a
					// naval one.
					if (Library::Gamma6::Factory_Shelters(static_cast<BuildingClass *>(link))
						&& !Library::Beta4::Shipyard_Exposes(static_cast<BuildingClass *>(link))) {
						return DamageState::Unaffected;
					}
				} else {
					return DamageState::Unaffected;
				}
			}
		}
	}

	DamageState const result = FootClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse); // 0x4D7330
	if (result == DamageState::PostMortem) {
		return DamageState::PostMortem;
	}

	if (result != DamageState::NowDead) {
		// The player's ore miner under attack: a radar event at the cell it
		// heads for (or stands on) and, when the event was made, the
		// announcement.
		if (result != DamageState::Unaffected && Type->Harvester && Owner == HouseClass::CurrentPlayer) { // +0x6C4, +0xE0E; 0xA83D4C
			CoordStruct buffer;
			CoordStruct const * const at = GetDestination(&buffer, nullptr); // slot 19
			// Leptons to cells, rounding toward zero (255 added to a
			// negative value before the shift); 16 bits each.
			CellStruct const cell{static_cast<short>((at->X + ((at->X >> 31) & 0xFF)) >> 8),
				static_cast<short>((at->Y + ((at->Y >> 31) & 0xFF)) >> 8)};
			bool quiet = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Malicious= (Ares 0.2): no announcement.
				quiet = !Library::Gamma2::Malicious(warhead);
				// LIBRARY Delta4 Nonprovocative= (Phobos 0.4).
				quiet = quiet || Library::Delta4::Nonprovocative(warhead);
			}
			if (RadarEventClass::Create(4, cell) && !quiet) { // 0x65FA70
				VoxClass::Play("EVA_OreMinerUnderAttack", -1, -1); // 0x824784; 0x752700
			}
		}
		// A computer's vehicle that is not in a team, hit by an enemy while
		// free (not tethered), answers back.
		if (Team != nullptr || attacker == nullptr || IsTether) { // +0x5D4; +0x418
			return result;
		}
		if (Owner->IsAlliedWith(attacker) || Owner->IsControlledByHuman()) { // 0x4F9A90; 0x50B730
			return result;
		}
		// The attacker is passed on as a techno unchecked, as the original.
		if (ShouldCrashIt(static_cast<TechnoClass *>(attacker))) { // 0x7438F0
			// Run it over.
			SetDestination(attacker, true); // slot 288
			QueueMission(Mission::Move, false); // slot 122
			return result;
		}
		// A harvester or weeder carrying a load, at or below the yellow
		// health mark, goes home to unload: the nearest building of the
		// first of its Dock types that has one, unless already linked to
		// it, when the building takes it (RequestLink answered positive).
		if (!Type->Harvester && !Type->Weeder) { // +0xE0E, +0xE0F
			return result;
		}
		if (GetPipFillLevel() <= 0) { // slot 174
			return result;
		}
		// fcompl and C0 | C3: an unordered compare goes on, as "at or
		// below".
		if (GetHealthPercentage() > RulesClass::Instance->ConditionYellow) { // 0x5F5C60; 0x8871E0 +0x1700
			return result;
		}
		BuildingClass * dock = nullptr;
		for (int i = 0; i < Type->Dock.Count; ++i) { // +0x3E8
			dock = FindNearestDockBuilding(Type->Dock.Items[i], 0, 0); // slot 332
			if (dock != nullptr) {
				break;
			}
		}
		if (dock == nullptr || ContainsLink(dock)) { // 0x65AD50
			return result;
		}
		if (SendCommand(RadioCommand::RequestLink, dock) != RadioCommand::AnswerPositive) { // slot 158
			return result;
		}
		QueueMission(Mission::Enter, false); // slot 122
		return result;
	}

	// The vehicle is dead. A bunker it stood in lets it go: ClearBunker is
	// called on BunkerLinkedItem as a building, a null pointer when it is
	// no building.
	if (BunkerLinkedItem != nullptr) { // +0x2E4
		BuildingClass * const bunker = BunkerLinkedItem->WhatAmI() == AbstractType::Building // slot 11
			? static_cast<BuildingClass *>(BunkerLinkedItem)
			: nullptr;
		bool ask = true;
		if constexpr (Fixes::Enabled) {
			// FIX UnitDeathBunkerNotBuilding: the executable calls
			// ClearBunker through null when the vehicle's bunker link is no
			// building (a fault); this asks only a building.
			ask = bunker != nullptr;
		}
		if (ask) {
			bunker->ClearBunker(); // 0x459470
		}
	}

	UnitTypeClass * const type = Type; // +0x6C4
	if (type->DeathFrames > 0) { // +0xE20
		// A death sequence plays first: the vehicle stays alive at 1 point
		// while it runs; Destroyed is told once, when it starts.
		if (DeathFrameCounter == -1) { // +0x6D8
			DeathFrameCounter = 0;
			Destroyed(attacker); // slot 238
		}
		Health = 1; // +0x6C
		IsAlive = true; // +0x90
	} else if ((Library::Points && Library::Delta6::Sinkable(this) >= 0
			// LIBRARY Delta6 Sinkable= (Phobos 0.5): the type's answer.
			? Library::Delta6::Sinkable(this) == 1
			: type->Naval && !type->Underwater && !type->Organic // +0xCCE, +0xD69, +0xD97
				// fcompl with C0: an unordered compare does not sink.
				&& type->Weight >= RulesClass::Instance->ShipSinkingWeight) // +0x370; +0x630
		&& GetCell()->Land == LandType::Water // slot 111; +0xEC
		&& !WarpingOut // +0x271
		// LIBRARY Delta4 (Phobos 0.4): not one on a bridge over the water.
		&& !(Library::Points && Library::Delta4::Bridge_Wreck(this))
		// LIBRARY Delta6 (Phobos 0.5's fix): not one killed in the air.
		&& !(Library::Points && Library::Delta6::In_Series() && IsInAir())) {
		// A heavy ship on water sinks: alive at 1 point, sinking, stunned.
		Destroyed(attacker); // slot 238
		Health = 1;
		IsAlive = true;
		IsSinking = true; // +0x3CD
		Stun(); // slot 232
	} else {
		Destroyed(attacker); // slot 238
		bool splashed = false;
		if (GetHeight() <= 10 && IsABomb) { // slot 114; +0x8F
			// A vehicle dropped as a bomb that lands in water: a wake and
			// the last splash animation 5 leptons up, no explosion.
			CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
			if (cell->Land == LandType::Water) {
				CoordStruct const here = Location;
				// LIBRARY Delta4 Wake= (Phobos 0.4).
				GameNew<AnimClass>(Library::Points
						? Library::Delta4::Wake_Of(this, RulesClass::Instance->Wake, Library::Delta4::WakeMoving)
						: RulesClass::Instance->Wake,
					here, 0, 1, 0x600u, 0, false); // +0x94; 0x421EA0
				// The original reads SplashList.Items[Count - 1]
				// unchecked; an empty list makes no splash here.
				DynamicVectorClass<AnimTypeClass *> const & splashes = RulesClass::Instance->SplashList; // +0xBC0
				if (splashes.Count > 0) {
					CoordStruct const above{Location.X, Location.Y, Location.Z + 5};
					GameNew<AnimClass>(splashes.Items[splashes.Count - 1], above, 0, 1, 0x600u, 0, false);
				}
				splashed = true;
			}
		}
		if (!splashed) {
			if constexpr (Library::Points) {
				// LIBRARY Delta3 CreateUnit.Owner=Killer (Phobos 0.3).
				Library::Delta3::Note_Killer(this, attacker, attackingHouse);
			}
			Explode(); // 0x738680
		}
	}

	Mark(MarkType::Up); // slot 73
	if (Type->OpenTopped) { // +0x5E4
		MarkPassengersAsExited(); // 0x7104C0
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 PreventPassengerEscape= (Phobos 0.5): they die
		// with it (none left below).
		if (Library::Delta6::Escape_Prevented(warhead, Library::Delta6::EscapePassenger)) {
			KillPassengers(static_cast<TechnoClass *>(attacker)); // 0x707CB0
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Survivor.*PassengerChance= (Ares 0.1): each
		// passenger by its chance, around the wreck or by parachute; the
		// game's own below finds none left.
		if (!ignoreDefenses && !IsABomb) {
			Library::Gamma1::Passengers_Escape(this, attacker, wasSelected);
		}
	}
	if (GetHeight() > 0xD0) { // slot 114
		// Too high up for anyone to get out.
		KillPassengers(static_cast<TechnoClass *>(attacker)); // 0x707CB0
	}

	// The passengers get out where the vehicle was, unless the type
	// crashes (then they go down with it). LIBRARY Beta4 fix 29 (NPatch
	// Extended): one on the ground lets them out, unless Explodes=yes.
	if (!Type->Crashable || (Library::Points && Library::Beta4::Ground_Crash_Escape(this))) { // +0xD95
		while (Passengers.FirstPassenger != nullptr) { // +0x118
			FootClass * const passenger = RemoveFirstPassenger(); // 0x4DE710
			if (passenger == nullptr) {
				break;
			}
			CellClass * const here = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // 0x565730
			int const occupied = passenger->IsCellOccupied(here, static_cast<FacingType>(-1), -1, nullptr, true); // slot 107
			bool const free = occupied == 0 || occupied == 2;
			++Unsorted::ScenarioInit; // 0xA8E7AC
			passenger->OnBridge = OnBridge; // +0x8C
			// The position: X and Y of the vehicle, the height of the
			// cell's centre; on a bridge the vehicle's centre.
			CoordStruct place = Location;
			CoordStruct cellCenter;
			place.Z = GetCell()->GetCoords(&cellCenter)->Z; // slot 111; slot 18
			if (OnBridge) {
				CoordStruct center;
				place = *GetCenterCoords(&center); // slot 22
			}
			bool placed = false;
			if (!ignoreDefenses && !IsABomb && free) {
				// The vehicle's facing as one of 256 (the 16-bit direction
				// rounded to the nearest).
				DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
				DirType const direction = static_cast<DirType>((((facing.Raw >> 7) + 1u) >> 1) & 0xFFu);
				if (passenger->Unlimbo(place, direction)) { // slot 54
					placed = true;
					passenger->Transporter = nullptr; // +0x11C
					if (Type->OpenTopped && Owner != passenger->Owner) {
						passenger->SetTarget(nullptr); // slot 242
					}
					CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
					passenger->Scatter(nowhere, true, false); // slot 93
					if (!passenger->Owner->IsControlledByHuman()) { // 0x50B730
						if (Team != nullptr) {
							Team->AddMember(passenger, false); // 0x6EA500
						} else {
							passenger->QueueMission(Mission::Hunt, false); // slot 122
						}
					}
					if (wasSelected) {
						passenger->Select(); // slot 83
					}
				}
			}
			if (!placed) {
				passenger->RegisterDestruction(static_cast<TechnoClass *>(attacker)); // slot 56
				passenger->UnInit(); // slot 62
			}
			--Unsorted::ScenarioInit;
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta6 PreventCrewEscape= (Phobos 0.5): as the argument.
		if (Library::Delta6::Escape_Prevented(warhead, Library::Delta6::EscapeCrew)) {
			preventPassengerEscape = true;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Survivor.PilotCount=, Survivor.*PilotChance=,
		// Survivor.Side#= (Ares 0.1): its pilots in place of the crew.
		// Gamma 2 (0.2): a hijacked vehicle's pilots too, less those its
		// thief killed (VehicleThief.KillPilots=).
		if (!preventPassengerEscape && (HijackerInfantryType == -1 || Library::Gamma2::In_Series()) // +0x338
			&& Library::Gamma1::Pilots(this, attacker, wasSelected)) {
			preventPassengerEscape = true;
		}
	}
	// A crewman (or the hijacker, who always gets out) leaves the wreck.
	InfantryClass * survivor = nullptr;
	bool consumed = false; // the thief used up (Gamma 2)
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 VehicleThief.OneTime= (Ares 0.2): no thief; the
		// crew as an unhijacked vehicle's, unless the thief killed it
		// (VehicleThief.KillPilots=).
		consumed = Library::Gamma2::Thief_Consumed(this);
		if (consumed && Library::Gamma2::Pilots_Killed(this) != 0) {
			preventPassengerEscape = true;
		}
	}
	if (HijackerInfantryType != -1 && !consumed) { // +0x338
		survivor = GameNew<InfantryClass>(InfantryTypeClass::Array.Items[HijackerInfantryType], Owner); // 0xA8E34C; 0x517A50
	} else if (!preventPassengerEscape && Type->Crewed && Type->Passengers == 0) { // +0xCCD; +0x5E0
		// The draw scaled by 1 / 0x7FFFFFFE (the double at 0x7E3570),
		// chopped, against [General] CrewEscape (fcompl with C0: below).
		int const drawn = ScenarioClass::Instance->Random.RandomRanged(0, 0x7FFFFFFE); // +0x218; 0x65C7E0
		// LIBRARY Beta6 IsCrewed=, CrewEscape= (NPSE 2.0): the type's own.
		if (FPU::Chop_Multiply(static_cast<double>(drawn), 0x1.0000000400000p-31)
			< (Library::Points ? Library::Beta4::Crew_Escape(Type, RulesClass::Instance->CrewEscape)
							   : RulesClass::Instance->CrewEscape)) { // +0x5C0
			// (The original reads HijackerInfantryType again here; it is
			// still -1.)
			InfantryTypeClass * const crew = GetCrew(); // slot 195
			if (crew != nullptr) {
				survivor = GameNew<InfantryClass>(crew, Owner); // 0x517A50
			}
		}
	}
	if (survivor != nullptr) {
		survivor->OnBridge = OnBridge; // +0x8C
		CoordStruct const here = Location;
		if (survivor->Unlimbo(here, DirType::North)) { // slot 54
			// The survivor's health: 5 to half its type's Strength (a
			// signed halving).
			survivor->Health = ScenarioClass::Instance->Random.RandomRanged(5, survivor->Type->Strength / 2); // +0x6C0; +0xA0
			if constexpr (Library::Points) {
				// LIBRARY Gamma7 (Ares 0.A): a hijacker's own health and rank.
				Library::Gamma7::Hijacker_Returns(this, static_cast<InfantryClass *>(survivor));
			}
			CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
			survivor->Scatter(nowhere, true, false); // slot 93
			// The vehicle's owner (not the survivor's) decides.
			if (!Owner->IsControlledByHuman()) { // 0x50B730
				survivor->QueueMission(Mission::Hunt, false); // slot 122
			} else {
				survivor->QueueMission(Mission::Guard, false);
			}
			if (wasSelected) {
				survivor->Select(); // slot 83
			}
			if (AttachedTag != nullptr && AttachedTag->ShouldReplace()) { // +0x34; 0x6E57C0
				survivor->AttachTrigger(AttachedTag); // 0x5F5B50
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 VehicleThief.LeaveSound= (Ares 0.2), mind
				// control.
				Library::Gamma2::Thief_Left(this, survivor);
			}
		} else {
			delete survivor; // slot 8 (deleting)
		}
	}
	if constexpr (Library::Points) {
		Library::Gamma2::Forget_Hijack(this);
	}

	// A crate carrier leaves a crate (a random powerup, 0x14) in the
	// nearest free cell when the scenario wants one: TruckCrate for a
	// vehicle, TrainCrate for a train.
	if (Type->CarriesCrate // +0xE1A
		&& ((ScenarioClass::Instance->TruckCrate && !Type->IsTrain) // +0x34B1; +0xC94
			|| (ScenarioClass::Instance->TrainCrate && Type->IsTrain))) { // +0x34A5
		CellStruct mapCoords;
		CellStruct const closeTo{0, 0};
		CellStruct found;
		MapClass::Instance.NearByLocation(found, *GetMapCoords(&mapCoords), 1, -1, static_cast<MovementZone>(0), false,
			1, 1, true, false, false, true, closeTo, false, false); // slot 110; 0x56DC20
		CellStruct const none{InitialValues::g_b1cfb8, InitialValues::g_b1cfba}; // 0xB1CFB8
		if ((found.X != none.X || found.Y != none.Y) && Unsorted::Crates) { // 0xA8B261
			MapClass::Instance.PlacePowerupCrate(found, 0x14); // 0x56BEC0
		}
	}

	// Quirk kept: a vehicle with death frames (alive at 1 point above) is
	// UnInit here all the same, unless it crashes or sinks.
	if (Type->Crashable) { // +0xD95
		if (!Crash(nullptr)) { // slot 247
			UnInit(); // slot 62
		}
	} else if (!IsSinking) { // +0x3CD
		UnInit(); // slot 62
	}
	return result;
}

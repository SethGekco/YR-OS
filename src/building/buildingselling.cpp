#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma2.h"
#include "library/gamma3.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "spawn/slavemanagerclass.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

namespace {

// The facing word whose high byte is `value`'s low byte (the type's
// BarrelStartPitch and field_ED8 hold the start facings so); the upper
// word of the original's stack temporary is not set (0 here).
DirStruct High_Byte_Facing(int value)
{
	DirStruct facing{};
	facing.Raw = static_cast<unsigned short>((value & 0xFF) << 8);
	return facing;
}

// The foundation's end marker (0x7FFF, 0x7FFF).
bool Is_End(CellStruct const & offset)
{
	return offset.X == 0x7FFF && offset.Y == 0x7FFF;
}

} // namespace

// gamemd 0x449C30 BuildingClass::Mission_Selling()
int BuildingClass::Mission_Selling()
{
	SetRepairState(0); // slot 103
	bool const wasSelected = IsSelected; // +0x83

	if (MissionStatus == 0) { // +0xBC
		if constexpr (Library::Points) {
			// LIBRARY Beta4 fix 73 (NPatch Extended): the Gatling sound stops.
			Library::Beta4::Sold_Quiet(this);
		}
		// CanUndeploy is inlined twice; the second time the type's
		// UndeploysInto is asked once more.
		if (CanUndeploy() && (Type->Artillary || Type->TickTank)) { // +0x520; +0x16CA, +0x16C4
			SetTarget(nullptr); // slot 242
		}
		if (CanUndeploy() && Type->UndeploysInto != nullptr) { // +0x408
			VoiceDeploy(); // slot 219
			if (GetTechnoType()->DeploySound != -1) { // slot 33; +0x56C
				CoordStruct const here = Location; // +0x9C, copied
				VocClass::PlayAt(GetTechnoType()->DeploySound, here, nullptr); // 0x7509E0
			}
		}
		// A slave miner's base sent to an ore cell other than its own: the
		// manager moves on. The cell test is the abstract_cast pattern
		// (WhatAmI asked again for the cast).
		if (SlaveManager != nullptr && ArchiveTarget != GetCell() && ArchiveTarget != nullptr // +0x2D8; +0x218; slot 111
			&& ArchiveTarget->WhatAmI() == AbstractType::Cell // slot 11
			&& static_cast<CellClass *>(ArchiveTarget)->Land == LandType::Tiberium) { // +0xEC
			SlaveManager->Relocate(); // 0x6B0DB0
		}
		if (BunkerLinkedItem != nullptr) { // +0x2E4
			UnloadBunker(); // 0x4593A0
		}
		if (UpgradeLevel != 0) { // +0x702
			// Only the last upgrade is sold: an object of its type is made
			// for the owner to be asked its refund, then deleted. The level
			// is read as a signed byte.
			BuildingTypeClass * const upgrade = Upgrades[static_cast<signed char>(UpgradeLevel) - 1]; // +0x5EC
			ObjectClass * const object = upgrade->CreateObject(Owner); // type slot 35
			// The original asks the answer for its refund unchecked; a null
			// answer (out of memory) pays nothing here.
			if (object != nullptr) {
				Owner->GiveMoney(static_cast<TechnoClass *>(object)->GetRefund()); // slot 175; 0x4F9950
				delete object; // slot 8 (deleting)
			}
			RemoveLastUpgrade(); // 0x451690
			Owner->RecheckPower = true; // +0x5778
			Owner->RecheckRadar = true; // +0x5779
			if (IsOwnedByCurrentPlayer) { // +0x41A
				VoxClass::Play("EVA_StructureSold", -1, -1); // 0x819030; 0x752700
			}
			QueueMission(Mission::Guard, false); // slot 122
			return 1;
		}
		IsReadyToCommence = false; // +0x6DD
		SendToEachLink(RadioCommand::NotifyLeave); // slot 160 (23)
		if (Type->LaserFencePost) { // +0x16BE
			CreateEndPost(false); // 0x4533A0
		}
		for (AnimClass *& fire : DamageFireAnims) { // +0x5C8, 8 of them
			if (fire != nullptr) {
				fire->UnInit(); // slot 62
				fire = nullptr;
			}
		}
		MissionStatus = 1;
		return 1;
	}

	if (MissionStatus == 1) {
		SendToEachLink(RadioCommand::NotifyUnlink); // slot 160 (3)
		if (IsTether) { // +0x418
			return 1;
		}
		if (ArchiveTarget == nullptr || Type->UndeploysInto == nullptr) {
			// A sale (not a pack-up).
			int const crew = GetCrewCount(); // slot 180
			bool engineerOut = false;
			CellStruct const * const foundation = GetFoundationData(false); // slot 66
			int cells = 0;
			while (!Is_End(foundation[cells])) {
				++cells;
			}

			// A bio reactor's passengers come out where the building stands.
			// A place on the next foundation cell is worked out for each
			// passenger and never used (the cell's centre for a vehicle, a
			// free infantry spot otherwise, which may draw a random
			// number), stepping on past the list's end with more
			// passengers than cells.
			CellStruct hereBuffer;
			CellStruct const here = *GetMapCoords(&hereBuffer); // slot 110
			CellStruct const * offset = foundation;
			if constexpr (Library::Points) {
				// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance's occupants to
				// another entrance; the last one's evacuate as an absorber's.
				Library::Gamma10::Entrance_Lost(this);
			}
			if ((Library::Points ? (Type->UnitAbsorb || Type->InfantryAbsorb || Library::Gamma10::Is_Tunnel(this))
					: (Type->UnitAbsorb || Type->InfantryAbsorb))
				&& Passengers.NumPassengers > 0) { // +0x16AE, +0x16AF; +0x114
				for (FootClass * passenger = Passengers.RemoveFirstPassenger(); passenger != nullptr; // 0x473430
					passenger = Passengers.RemoveFirstPassenger()) {
					CellStruct const step = *offset;
					if constexpr (Fixes::Enabled) {
						// FIX BuildingSellFoundationBound: the executable
						// steps on past the foundation's end marker with
						// more passengers than cells and reads the place
						// to work out from past the list; this uses the
						// end entry again.
						if (!Is_End(step)) {
							++offset;
						}
					} else {
						++offset;
					}
					CoordStruct spot{(here.X + step.X) * 256 + 0x80, (here.Y + step.Y) * 256 + 0xA4, 0};
					if (passenger->WhatAmI() == AbstractType::Unit) { // slot 11
						CoordStruct centre;
						spot = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->GetCoords(&centre); // 0x565730; cell slot 18
					} else {
						CoordStruct free;
						spot = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})
									->FindInfantrySubposition(&free, spot, false, false, false); // 0x481180
					}
					(void)spot;
					++Unsorted::ScenarioInit; // 0xA8E7AC
					passenger->OnBridge = OnBridge; // +0x8C
					CoordStruct where = Location; // +0x9C
					CoordStruct centre;
					where.Z = GetCell()->GetCoords(&centre)->Z; // slot 111; cell slot 18
					bool placed = false;
					if (!NoCrew) { // +0x6E0
						// The facing as one of 256, rounded.
						DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
						DirType const dir = static_cast<DirType>((((facing.Raw >> 7) + 1u) >> 1) & 0xFFu);
						placed = passenger->Unlimbo(where, dir); // slot 54
					}
					if (placed) {
						if (!passenger->CountedAsOwnedSpecial) { // +0x438
							++passenger->Owner->OwnedInfantry; // +0x21C; +0x2F4
							passenger->CountedAsOwnedSpecial = true;
						}
						passenger->Absorbed = false; // +0x439
						CoordStruct const nowhere{InitialValues::g_89c848, InitialValues::g_89c84c, InitialValues::g_89c850}; // 0x89C848
						passenger->Scatter(nowhere, true, false); // slot 93
						if (!Owner->IsControlledByHuman()) { // 0x50B730
							passenger->QueueMission(Mission::Hunt, false); // slot 122
						}
					} else {
						passenger->RegisterDestruction(nullptr); // slot 56
						delete passenger; // slot 8 (deleting)
					}
					--Unsorted::ScenarioInit;
				}
			}

			// The foundation is asked again for the crew.
			CellStruct const * const cellsForCrew = GetFoundationData(false); // slot 66
			if (GetOccupantCount() > 0) { // slot 258
				EjectOccupants(false, true); // 0x457DE0
			}
			for (int left = crew; left != 0; --left) {
				// At most one Engineer: once one is out, an Engineer type is
				// asked again until another comes.
				// The original reads Engineer from each answer before its
				// null test; a null type makes nobody here.
				InfantryTypeClass * type = GetCrew(); // slot 195
				if (type != nullptr && type->Engineer) { // +0xEC3
					bool drawn = false;
					if constexpr (Library::Points) {
						// LIBRARY Gamma3 (0.3): a bounded draw (no freeze
						// when every crew type is an engineer).
						drawn = engineerOut && Library::Gamma3::Draw_Crew(this, &type);
					}
					if (drawn) {
					} else {
						while (engineerOut) {
							type = GetCrew();
							if (type == nullptr || !type->Engineer) {
								break;
							}
						}
					}
					if (type != nullptr && type->Engineer) {
						engineerOut = true;
					}
				}
				if (type == nullptr) {
					continue;
				}
				InfantryClass * const soldier = GameNew<InfantryClass>(type, Owner); // 0x6F0 bytes; 0x517A50
				if (soldier == nullptr) {
					continue;
				}
				++Unsorted::ScenarioInit;
				int const pick = ScenarioClass::Instance->Random.RandomRanged(0, cells - 1); // 0xA8B230, +0x218; 0x65C7E0
				// A building always has a foundation cell; an empty list
				// would read past it in the original.
				CellStruct const offset = (pick >= 0 && pick < cells) ? cellsForCrew[pick] : CellStruct{0x7FFF, 0x7FFF};
				CellStruct here;
				CellStruct const base = *GetMapCoords(&here); // slot 110
				// The cell's middle across, 164 leptons down (not 128); the
				// sums are cell numbers as 16-bit words.
				CoordStruct const spot{static_cast<short>(offset.X + base.X) * 256 + 0x80,
					static_cast<short>(offset.Y + base.Y) * 256 + 0xA4, 0};
				CoordStruct found;
				CoordStruct const where = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}) // 0x565730
					->FindInfantrySubposition(&found, spot, false, false, false); // 0x481180
				CoordStruct const nowhere{InitialValues::g_89c848, InitialValues::g_89c84c, InitialValues::g_89c850}; // 0x89C848
				if (where == nowhere || !soldier->Unlimbo(where, static_cast<DirType>(0))) { // slot 54
					delete soldier; // slot 8 (deleting)
				} else {
					if (soldier->Type->Nominal) { // +0x6C0; +0xC9E
						soldier->Technician = true; // +0x6D9
					}
					--Unsorted::ScenarioInit;
					soldier->Scatter(nowhere, true, false); // slot 93
					++Unsorted::ScenarioInit;
					soldier->QueueMission(Mission::Move, false); // slot 122
				}
				--Unsorted::ScenarioInit;
			}
		}

		if (Owner->IsControlledByCurrentPlayer() && !IsStrange()) { // 0x50B6F0; slot 32
			if (!CanUndeploy()) { // inlined
				CoordStruct const here = Location;
				// LIBRARY Delta3 SellSound= (Phobos 0.3): the type's.
				VocClass::PlayAt(Library::Points ? Library::Delta3::Sell_Sound(Type, RulesClass::Instance->SellSound)
					: RulesClass::Instance->SellSound, here, nullptr); // 0x8871E0, +0x6A4
			}
			if (Type->PackupSound != -1) { // +0xE70
				CoordStruct const here = Location;
				VocClass::PlayAt(Type->PackupSound, here, &Audio7); // +0x6A0
			}
		}
		MissionStatus = 2;
		BeginMode(0); // 0x447780
		IsReadyToCommence = false;
		if (wasSelected) {
			Select(); // slot 83
		}
		return 1;
	}

	if (MissionStatus == 2) {
		CoordStruct const where = Location;
		VocClass::UpdateAt(where, &Audio7); // 0x750D40
		if (!IsReadyToCommence) {
			return 1;
		}
		Owner->RecheckTechTree = true; // +0x1FC
		SetTarget(nullptr); // slot 242
		// LIBRARY Delta4 (Phobos 0.4): also for a sold UndeploysInto one.
		if (IsOwnedByCurrentPlayer && (Type->UndeploysInto == nullptr || (Library::Points && Library::Delta4::Sale_Eva(this)))) {
			// LIBRARY Delta3 EVA.Sold= (Phobos 0.3): the type's.
			VoxClass::Play(Library::Points ? Library::Delta3::Sold_Eva(Type, "EVA_StructureSold") : "EVA_StructureSold", -1, -1);
		}

		if (CanUndeploy()) { // inlined
			// An Artillary turns barrel and body to their start facings
			// first (the 16-bit facings compared).
			if (Type->Artillary) {
				DirStruct const barrel = High_Byte_Facing(Type->BarrelStartPitch); // +0x1710
				DirStruct const body = High_Byte_Facing(Type->field_ED8); // +0xED8
				if (BarrelFacing.Current().Raw != barrel.Raw || PrimaryFacing.Current().Raw != body.Raw) { // +0x370, +0x388
					BarrelFacing.SetDesired(barrel); // 0x4C9220
					PrimaryFacing.SetDesired(body);
					return 1;
				}
			}
			++Unsorted::ScenarioInit;
			UnitClass * const unit = GameNew<UnitClass>(Type->UndeploysInto, Owner); // 0x8E8 bytes; 0x7353C0
			--Unsorted::ScenarioInit;
			if (unit == nullptr) {
				Owner->GiveMoney(GetRefund()); // slot 175
			} else {
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 FactoryOwners= (Ares 0.9): the first
					// owner kept.
					Library::Gamma7::Keep_Initial_Owner(this, unit);
				}
				double const health = GetHealthPercentage(); // 0x5F5C60
				int const refund = GetRefund();
				AbstractClass * const archive = ArchiveTarget;
				// Wider or taller than 2: the middle of the cell one down and
				// right of the location's cell (AdjacentCoord[3], divided
				// toward zero).
				CoordStruct place = Location;
				if (Type->GetFoundationWidth() > 2 || Type->GetFoundationHeight(false) > 2) { // 0x45EC90, 0x45ECA0
					place.X = (Location.X + Unsorted::AdjacentCoord[3].X) / 256 * 256 + 128; // 0x89F6F0
					place.Y = (Location.Y + Unsorted::AdjacentCoord[3].Y) / 256 * 256 + 128;
				}
				if (LightSource != nullptr) { // +0x614
					LightSource->Deactivate(false); // 0x554A80
				}
				// Whoever has the building as its target (a living techno
				// other than these two) is noted; the count is read again
				// each pass.
				DynamicVectorClass<TechnoClass *> attackers;
				for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC78
					TechnoClass * const techno = TechnoClass::Array.Items[i];
					AbstractClass * const target = techno->Target; // +0x2B4
					if (target != nullptr && target->WhatAmI() == AbstractType::Building && target == this // slot 11
						&& techno->IsAlive && techno != this && techno != unit) { // +0x90
						attackers.AddItem(techno);
					}
				}
				Limbo(); // slot 53
				if (!unit->Unlimbo(place, static_cast<DirType>(Type->GetDeployFacing()))) { // slot 54; 0x465D70
					// Quirk kept: the vehicle that could not be put down is
					// neither deleted nor put anywhere (it stays in limbo).
					Owner->GiveMoney(refund);
					if constexpr (Library::Points) {
						// LIBRARY Gamma7 (Ares 0.A): out of the game.
						Library::Gamma7::Drop_Unplaced(unit);
					}
				} else {
					if constexpr (Library::Points) {
						// LIBRARY Delta2 shields (Phobos 0.2): the shield's share goes along.
						Library::Delta2::Convert_Shield(this, unit);
						// LIBRARY Delta3 (Phobos 0.3): IronCurtain.KeptOnDeploy=.
						Library::Delta3::Keep_Iron_Curtain(this, unit);
					}
					// The same share of health, truncated, at least 1.
					int share = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(unit->GetType()->Strength), health)); // slot 34; +0xA0
					if constexpr (Library::Points) {
						// LIBRARY Delta6 (Phobos 0.5's fix): no point lost to
						// the x87's share.
						share = Library::Delta6::Share_Health(Health, Type->Strength, unit->GetType()->Strength, share);
					}
					if (share < 1) {
						share = 1;
					}
					unit->Health = share; // +0x6C
					unit->EstimatedHealth = share; // +0x70
					if (SlaveManager != nullptr) {
						SlaveManager->SetOwner(unit); // 0x6AF580
					}
					unit->Group = Group; // +0x214
					unit->Veterancy = Veterancy; // +0x150
					if (Type->Artillary) {
						unit->BarrelFacing.SetCurrent(High_Byte_Facing(Type->BarrelStartPitch)); // 0x4C9300
					}
					if (archive != nullptr) {
						unit->SetDestination(archive, true); // slot 288
						unit->QueueMission(Mission::Move, false); // slot 122
					}
					if (AttachedTag != nullptr) { // +0x34
						unit->AttachTrigger(AttachedTag); // 0x5F5B50
						--AttachedTag->InstanceCount; // +0x2C
						AttachedTag = nullptr;
					}
					if constexpr (Library::Points) {
						// LIBRARY Gamma2 (Ares 0.2): an Ivan bomb goes along.
						Library::Gamma2::Move_Bomb(this, unit);
					}
					// The voice queue goes over as its five words are; the
					// building's own handle lets its event go.
					std::memcpy(static_cast<void *>(&unit->QueuedVoiceSoundController),
						static_cast<void const *>(&QueuedVoiceSoundController), sizeof(AudioController)); // +0x4DC, 0x14 bytes
					unit->QueuedVoiceIndex = QueuedVoiceIndex; // +0x4F0
					unit->unknown_4F4 = unknown_4F4; // +0x4F4
					QueuedVoiceSoundController.SetEvent(nullptr, nullptr); // 0x4060F0
					QueuedVoiceIndex = static_cast<unsigned>(-1);
					unknown_4F4 = static_cast<unsigned>(-1);
					if (wasSelected) {
						bool const feedback = TechnoClass::MoveFeedback; // 0x822CF2
						TechnoClass::MoveFeedback = false;
						unit->Select(); // slot 83
						TechnoClass::MoveFeedback = feedback;
					}
					for (int i = 0; i < attackers.Count; ++i) {
						attackers.Items[i]->SetTarget(unit); // slot 242
					}
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): a Hospital's or Armory's infantry out.
				Library::Gamma1::Eject_Trainees(this);
			}
			Disappear(true); // slot 55
			Audio7.EndLooping(); // 0x406060
			UnInit(); // slot 62
			return 1;
		}

		// The sale is done.
		OwnerCountryIndex = -1; // +0x53C
		RegisterDestruction(nullptr); // slot 56
		if (LightSource != nullptr) {
			LightSource->Deactivate(false);
		}
		Owner->GiveMoney(GetRefund()); // slot 175
		Limbo(); // slot 53
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): a Hospital's or Armory's infantry out.
			Library::Gamma1::Eject_Trainees(this);
			// LIBRARY Gamma2 (Ares 0.2): an Ivan bomb on it goes off.
			Library::Gamma2::Sold_Bomb(this);
		}
		// The stored ore goes to the house, slot by slot, in whole units
		// (the amount taken out truncated).
		for (int slot = Tiberium.FirstUsedSlot(); slot != -1; slot = Tiberium.FirstUsedSlot()) { // +0x33C; 0x6C9820
			float const removed = Tiberium.RemoveAmount(Tiberium.GetAmount(slot), slot); // 0x6C9680, 0x6C96B0
			int const amount = FPU::Ftol(static_cast<double>(removed));
			Owner->GiveTiberium(static_cast<float>(amount), slot); // 0x4F9610
		}
		UnInit(); // slot 62
		if (Type->CloakGenerator) { // +0x16C7
			HasCloakingData = -1; // +0x6EB
			if (CloakRadius == 0) { // +0x6EC
				CloakRadius = Type->CloakRadiusInCells; // +0x1707
			}
			NeedsRedraw = true;
			// Quirk kept: the radius just noted is overwritten with 1.
			CloakRadius = 1;
			UpdateCloak(true); // slot 260
			return 1;
		}
	}
	return 1;
}

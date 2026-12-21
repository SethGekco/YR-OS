// BuildingClass slot 311: a building takes its place on the map. Converted
// from the disassembly (the pseudocode loses the arguments of several
// calls).
#include "building/buildingclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/alpha4.h"
#include "library/alpha7.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>

namespace {

// fcomp against [AudioVisual] ConditionYellow with C0 | C3: damaged means
// "not above" (an unordered compare included).
bool Damaged(BuildingClass const * building)
{
	return !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // +0x1700
}

// The turret picture's frame for each of the 32 facings: the table at
// 0x7F4890.
int const TurretFrames[32] = {
	28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13,
	12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 31, 30, 29,
};

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// The centre of a cell on the ground.
CoordStruct CentreOf(short x, short y)
{
	return CoordStruct{x * 256 + 0x80, y * 256 + 0x80, 0};
}

bool IsZero(CellStruct const & cell)
{
	return cell.X == 0 && cell.Y == 0; // the zero cell at 0x89C818
}

} // namespace

// gamemd 0x445F80 BuildingClass::Place(bool)
void BuildingClass::Place(bool captured)
{
	if (ActuallyPlacedOnMap && !captured) { // +0x6E4
		return;
	}
	if (Type->ProduceCashDelay != 0) { // +0x1560
		CashProductionTimer.StartTime = Unsorted::CurrentFrame; // +0x6D0; 0xA8ED84
		// (The executable stores an uninitialized stack word in the
		// timer's clock word; it is left alone here.)
		CashProductionTimer.TimeLeft = Type->ProduceCashDelay;
	}

	if (!ActuallyPlacedOnMap) {
		// The state animations (PlayAnimOfSlot inlined each time: the name
		// by health and, where asked, by occupants, slot 258).
		if (Type->Refinery) { // +0x16BB
			// How full the refinery is, in four steps of its Storage (the
			// total truncated to a 64-bit number, its low word used; a
			// Storage of 0 faults in the executable as here).
			int fill = 0;
			if (static_cast<int>(static_cast<long long>(Tiberium.GetTotalAmount())) != 0) { // +0x33C
				fill = (static_cast<int>(static_cast<long long>(Tiberium.GetTotalAmount())) << 2) / Type->Storage; // +0x800
			}
			StorageFilledSlots = fill; // +0x6F0
			if (fill >= 3) {
				PlayAnimOfSlot(BuildingAnimSlot::ActiveFour, Damaged(this), false, 0);
			} else if (fill >= 2) {
				PlayAnimOfSlot(BuildingAnimSlot::ActiveThree, Damaged(this), false, 0);
			} else if (fill >= 1) {
				PlayAnimOfSlot(BuildingAnimSlot::ActiveTwo, Damaged(this), false, 0);
			} else if (fill >= 0) {
				PlayAnimOfSlot(BuildingAnimSlot::Active, Damaged(this), false, 0);
			}
		} else {
			bool damaged = Damaged(this);
			PlayAnimOfSlot(BuildingAnimSlot::Idle, damaged, GetOccupantCount() > 0, 0);
			damaged = Damaged(this);
			PlayAnimOfSlot(BuildingAnimSlot::Active, damaged, GetOccupantCount() > 0, 0);
			PlayAnimOfSlot(BuildingAnimSlot::ActiveTwo, Damaged(this), false, 0);
			PlayAnimOfSlot(BuildingAnimSlot::ActiveThree, Damaged(this), false, 0);
			PlayAnimOfSlot(BuildingAnimSlot::ActiveFour, Damaged(this), false, 0);
		}

		if (Type->OrePurifier) { // +0x16CC
			++Owner->NumOrePurifiers; // +0x21C; +0x538C
		}
		if (Type->InfantryGainSelfHeal != 0) { // +0x1564
			Owner->InfantrySelfHeal += Type->InfantryGainSelfHeal; // +0x164
		}
		if (Type->UnitsGainSelfHeal != 0) { // +0x1568
			Owner->UnitsSelfHeal += Type->UnitsGainSelfHeal; // +0x168
		}
		if (Type->Helipad) { // +0x16CB
			Owner->AirportDocks += Type->NumberOfDocks; // +0x2D4; +0x1780
			TabClass::Instance.RepaintSidebarSoon(3); // 0x6A60E0 on 0x87F7E8
		}

		// LIBRARY Gamma7 (Ares 0.9): a SuperWeapons= one without SuperWeapon=.
		if ((Library::Points ? Library::Gamma7::Anim_Super(this) : Type->SuperWeapon) != -1) { // +0x16F0
			for (int i = 0; i < Owner->Supers.Count; ++i) { // +0x264
				SuperClass * const super = Owner->Supers.Items[i]; // +0x258
				// Quirk kept: the building's superweapon (a type index) is
				// compared with the kind of each super's type.
				if constexpr (Library::Points) {
					// LIBRARY Alpha4 SuperAnims (1.07): a clone by its index;
					// Gamma1 (Ares 0.1): any weapon by its index alone.
					if (!Library::Gamma1::Super_Anim_Of(super->Type, Library::Gamma7::Anim_Super(this))) {
						continue;
					}
				} else {
					if (super->Type->Type != Type->SuperWeapon) { // +0x28; +0xB4
						continue;
					}
				}
				int const left = super->RechargeTimer.GetTimeLeft(); // +0x30, inlined
				bool const damaged = Damaged(this);
				// LIBRARY Delta4 (Phobos 0.4): not while the map places it.
				// LIBRARY Delta4 UseWeeds.ReadinessAnimationPercentage= (Phobos 0.4).
				if ((Library::Points ? Library::Delta4::Weeds_Near(super, (left / 15) * 60 < 5) : (left / 15) * 60 < 5)
					&& !(Library::Points && Library::Delta4::Map_Placing())) {
					PlayAnimOfSlot(BuildingAnimSlot::SuperThree, damaged, GetOccupantCount() > 0, 0);
				} else {
					PlayAnimOfSlot(BuildingAnimSlot::Super, damaged, GetOccupantCount() > 0, 0);
				}
			}
		}

		if (HasTurret() && !Type->TurretAnimIsVoxel) { // slot 255; +0x16C5
			int const turret = WallTowerTurret; // +0x5FC
			if (turret == -1) {
				char const * const name = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Anim; // +0x11B0
				if (name[0] != '\0') {
					PlayAnim(name, BuildingAnimSlot::Turret, false, false, 0);
				}
			} else {
				// A wall tower's turret: the image's name, "_" and the
				// letter after 'A' of its turret (byte arithmetic).
				WallTowerTurret = -1;
				if (!Type->TurretAnimIsVoxel) { // read again
					DestroyNthAnim(BuildingAnimSlot::Turret);
					char name[64];
					std::strcpy(name, Type->ImageFile); // +0x1F8
					std::strcat(name, "_");             // the string at 0x818D7C
					std::size_t const length = std::strlen(name);
					name[length] = static_cast<char>(static_cast<unsigned char>(turret) + 'B');
					name[length + 1] = '\0';
					PlayAnim(name, BuildingAnimSlot::Turret, false, false, 0);
					WallTowerTurret = turret;
				}
			}
			AnimClass * const picture = Anims[static_cast<int>(BuildingAnimSlot::Turret)]; // +0x580
			if (HasTurret() && picture != nullptr) {
				// The picture stands still on the frame of the building's
				// facing (32 steps).
				unsigned const raw = PrimaryFacing.Current().Raw; // +0x388
				picture->Animation.Value = TurretFrames[(((raw >> 10) + 1) >> 1) & 0x1F]; // +0xAC
				picture->Animation.Step = 0;                                            // +0xC4
			}
		}

		if (Type->LightIntensity != 0) { // +0xE34
			if (LightSource == nullptr) { // +0x614
				CoordStruct where;
				GetCoords(&where); // slot 18
				LightSource = GameNew<LightSourceClass>(where.X, where.Y, where.Z, Type->LightVisibility, // +0xE30
					Type->LightIntensity, Type->LightRedTint, Type->LightGreenTint, Type->LightBlueTint); // +0xE38..+0xE40
			}
			// Activated unchecked: a failed allocation is called through.
			bool lit = true;
			if constexpr (Fixes::Enabled) {
				// FIX PlaceLightAllocFailed: the executable activates a light
				// source whose allocation failed (a call through null); this
				// activates nothing then.
				lit = LightSource != nullptr;
			}
			if (lit) {
				LightSource->Activate(false); // 0x554A60 with 0
			}
		}
		if (Type->LaserFencePost) { // +0x16BE
			CreateEndPost(false);
		}
		if (Type->SensorArray) { // +0x16C8
			SensorArrayActivate(CellStruct{0, 0}); // slot 317 with the zero cell
		}
		if (Type->DetectDisguise) { // +0xD31
			DisguiseDetectorActivate(CellStruct{0, 0}); // slot 319
		}
		IsReadyToCommence = true; // +0x6DD
	}

	if (Type->Powered) { // +0x1573
		PowerDownAnims();
	}

	if (Type->RevealToAll && !Owner->IsControlledByCurrentPlayer()) { // +0x5EE
		if (!captured) {
			// LIBRARY Delta6 RevealToAll.Radius= (Phobos 0.5).
			int const radius = Library::Points ? Library::Delta6::Reveal_Radius(this) : 0;
			UpdateSight(false, false, true, HouseClass::CurrentPlayer, radius); // slot 290; 0xA83D4C
			CoordStruct at = Location; // +0x9C
			MapClass::Instance.RevealArea3(&at, 0, (radius > 0 ? radius : LastSightRange) + 3, false); // +0x260
		}
		RadarEventClass::Create(12, CellUnder(Location)); // SuperweaponDetected
	}

	// EVA tells the player about another house's superweapon.
	if (!Owner->IsControlledByCurrentPlayer() && !Owner->IsAlliedWith(HouseClass::CurrentPlayer)
		&& HouseClass::MuteSWLaunches == 0 && SessionClass::Instance.GameMode != 0) { // 0xA8B538; 0xA8B238
		// LIBRARY Gamma7 (Ares 0.9): the first one the owner may have.
		int const index = Library::Points ? Library::Gamma7::Detected_Super(this, Type->SuperWeapon) : Type->SuperWeapon;
		bool announce = true;
		if (index != -1) {
			// SuperClass::Array at the type's index (the first house's
			// superweapons come first, one per type in order): its type's
			// AuxBuilding must be one the owner has working. The index is
			// not checked against the array (past it the executable reads
			// whatever follows).
			BuildingTypeClass const * aux = nullptr;
			bool inside = true;
			if constexpr (Fixes::Enabled) {
				// FIX PlaceSuperWeaponIndexBound: the executable reads the
				// superweapon at the type's index past the end of
				// SuperClass::Array (garbage C++ cannot reproduce); this
				// counts an index past it as no AuxBuilding.
				inside = index < SuperClass::Array.Count; // 0xA83CBC
			}
			if (inside) {
				aux = SuperClass::Array.Items[index]->Type->AuxBuilding; // +0x28; +0xC8
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): an upgrade in place will do;
				// Gamma7 (Ares 0.9): no longer.
				if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0
					&& !(Library::Gamma7::Upgrade_Aux_Counts() && Library::Gamma1::Has_Upgrade(Owner, aux))) {
					announce = false;
				}
			} else {
				if (aux != nullptr && Owner->ActiveBuildingTypes.GetItemCount(aux->ArrayIndex) == 0) { // +0x5550; +0xDF8
					announce = false;
				}
			}
		}
		if (announce) {
			char const * speech = nullptr;
			switch (index) {
			case 0: speech = "EVA_NuclearSiloDetected"; break;      // 0x818F00
			case 1: speech = "EVA_IronCurtainDetected"; break;      // 0x818EE8
			case 2: speech = "EVA_WeatherDeviceReady"; break;       // 0x818ED0
			case 3: speech = "EVA_ChronosphereDetected"; break;     // 0x818E78
			case 7: speech = "EVA_PsychicDominatorDetected"; break; // 0x818EB0
			case 9: speech = "EVA_GeneticMutatorDetected"; break;   // 0x818E94
			default: break;
			}
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 EvaDetected (1.05): a clone's own line.
				// Alpha2 NewDominator (1.05): a Dominator clone's is the
				// Psychic Dominator's.
				if (index >= 0 && index < SuperWeaponTypeClass::ArrayCount) {
					SuperWeaponTypeClass const * const super = SuperWeaponTypeClass::ArrayItems[index];
					// Alpha7 (CE): the executable's own types are clones;
					// where gamemd has a line (the six places it names) it is
					// kept unless the Eva keys say others.
					bool const kind = speech == nullptr || !Library::Alpha7::Renamed();
					if (kind && Library::Alpha2::Is_Dominator_Clone(super)) {
						speech = "EVA_PsychicDominatorDetected";
					}
					// Alpha2 NewNuke (1.05b): a nuke clone's, the silo's.
					if (kind && Library::Alpha2::Is_Nuke_Clone(super)) {
						speech = "EVA_NuclearSiloDetected";
					}
					// Alpha5 NewLightningStorm (1.08): a storm clone's, the
					// weather device's.
					if (kind && Library::Alpha5::Is_Storm_Clone(super)) {
						speech = "EVA_WeatherDeviceReady";
					}
					speech = Library::Alpha2::Eva_Detected(super, speech);
				}
			}
			if (speech != nullptr) {
				VoxClass::Play(speech, -1, -1);
			}
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Message.Detected= (Ares 0.2): to every player.
		Library::Gamma2::Detected_Messages(Type, Owner);
	}

	// A naval factory without a rally point sends one out onto the water:
	// two cells on (south-east) from a free 5 x 5 place near it.
	if (Type->WeaponsFactory && Type->Naval && ArchiveTarget == nullptr) { // +0x16BD; +0xCCE; +0x218
		CellStruct own;
		GetMapCoords(&own); // slot 110
		CellStruct const anywhere{0, 0};
		CellStruct found;
		MapClass::Instance.NearByLocation(found, own, 5, -1, MovementZone::Water, false, 5, 5, false, false, false, true,
			anywhere, false, false); // Float
		CellStruct rally{static_cast<short>(found.X + 2), static_cast<short>(found.Y + 2)};
		if (!IsZero(rally)) {
			SetRallypoint(&rally, false);
		}
	}

	Owner->RecheckTechTree = true; // +0x1FC
	ActuallyPlacedOnMap = true;
	Owner->RecheckPower = true;  // +0x5778
	Owner->RecheckRadar = true;  // +0x5779
	if (GetTechnoType()->GapGenerator) { // slot 33; +0xCD1
		CreateGap(); // slot 261
	}

	// The free unit (a refinery's harvester).
	UnitTypeClass * const freeType = Type->FreeUnit; // +0xEA0
	if (freeType != nullptr && Unsorted::ScenarioInit == 0 && !captured && !Unsorted::ArmageddonMode) { // 0xA8E7AC; 0xA8ED6B
		// A human's building comes with it only when it cost more than
		// the type's price (Value, slot 43).
		bool const give = !(Owner->IsControlledByHuman() && Value != 0 && Value <= Type->GetCost()); // +0x300
		if (give) {
			CoordStruct centre;
			GetCoords(&centre); // slot 18
			CellStruct const under = CellUnder(centre);
			CellStruct const & south = Unsorted::AdjacentCell[4]; // 0x89F698
			short const x = static_cast<short>(under.X + south.X);
			short const y = static_cast<short>(under.Y + south.Y);
			UnitClass * const unit = GameNew<UnitClass>(freeType, Owner); // operator new(0x8E8), 0x7353C0
			if (unit == nullptr) {
				Owner->GiveMoney(freeType->GetRefund(Owner, true)); // slot 46
			} else {
				bool placed = unit->Unlimbo(CentreOf(x, y), static_cast<DirType>(0xC0)); // slot 54
				if (!placed) {
					// A free cell near the building's own: first one without
					// an overlay, then any; both on the same level.
					MovementZone const zone = static_cast<MovementZone>(unit->Type->MovementZone); // +0x6C4; +0x5B4
					CellStruct const anywhere{0, 0};
					for (int pass = 0; pass < 2 && !placed; ++pass) {
						CellStruct const own = CellUnder(Location); // +0x9C
						CellStruct found;
						// LIBRARY Delta4 (Phobos 0.4): the unit's own SpeedType.
						MapClass::Instance.NearByLocation(found, own, Library::Points ? Library::Delta4::Free_Unit_Speed(unit) : 2,
							MapClass::Instance.GetMovementZoneType(own, zone, false), zone, false, 1, 1, pass == 0, true, false, false,
							anywhere, false, false); // Wheel
						if (!IsZero(found)) {
							placed = unit->Unlimbo(CentreOf(found.X, found.Y), static_cast<DirType>(0xA0));
						}
					}
				}
				if (placed) {
					// LIBRARY Gamma12 "Free Unit Initial Mission" (Ares 3.0):
					// Area Guard for one that does not harvest.
					unit->QueueMission(Library::Points && !Library::Gamma12::Free_Unit_Harvests(unit) ? Mission::Area_Guard
																									: Mission::Harvest,
						false); // slot 122
					unit->NextMission();                         // slot 123
				} else {
					Owner->GiveMoney(unit->Type->GetRefund(Owner, true));
					delete unit; // slot 8 with 1
				}
			}
		}
	}

	// A helicopter pad comes with its aircraft.
	if (!RulesClass::Instance->SeparateAircraft && Type->HoverPad && !captured) { // +0x17E8; +0x154E
		++Unsorted::ScenarioInit;
		// The list's first entry is read regardless of its count.
		DynamicVectorClass<AircraftTypeClass *> const & pads = RulesClass::Instance->PadAircraft; // +0xB58
		bool listed = true;
		if constexpr (Fixes::Enabled) {
			// FIX PadAircraftEmptyList: the executable reads the first entry
			// of an empty PadAircraft list (+0xB5C, its storage or null);
			// this makes no aircraft then.
			listed = pads.Count > 0;
		}
		AircraftClass * const aircraft = listed ? GameNew<AircraftClass>(pads.Items[0], Owner) : nullptr; // operator new(0x6D8), 0x413D20
		if (aircraft != nullptr) {
			aircraft->SetHeight(0); // slot 115
			int const pose = AircraftClass::GetPoseDir();
			CoordStruct where;
			GetCoords(&where);
			// (An aircraft that cannot be put down stays as it is.)
			if (aircraft->Unlimbo(where, static_cast<DirType>(pose))) {
				aircraft->QueueMission(Mission::Guard, false);
				aircraft->SendCommand(RadioCommand::RequestLink, this); // slot 158
				SendCommand(RadioCommand::RequestTether, aircraft);
			}
		}
		--Unsorted::ScenarioInit;
	}
}

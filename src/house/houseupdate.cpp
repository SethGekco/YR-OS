// HouseClass::Update, the house's logic for one frame, and the seams it
// calls into the unconverted AI (wave 18a).

#include "house/houseclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha4.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma5.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mission/missioncontrolclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/teamtypeclass.h"
#include "text/stringtable.h"
#include "trigger/tagclass.h"
#include "unittype/unittypeclass.h"

int HouseClass::LowPowerSpoken = 0;      // 0xA8F040
int HouseClass::BurnCorner = 0;          // 0xA8EFE8
bool HouseClass::BurnCornerPicked = false; // 0xA8F03C bit 1

namespace {

char const HouseUpdateSource[] = "D:\\ra2mdpost\\House.CPP"; // 0x824724

// Waits for the announcer: up to 120 ticks of the system timer (a
// CDTimerClass on the stack, its arithmetic inlined), Game::CallBack
// between the polls, while VoxClass::IsBusy says it still speaks.
void WaitForAnnouncer()
{
	CDTimerClass wait;
	wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	wait.TimeLeft = 0x78;
	while (VoxClass::IsBusy() && wait.GetSystemTimeLeft() != 0) { // 0x7529E0
		Game::CallBack(); // 0x48D080
	}
}

// The rules' SpeakDelay minutes in frames at the game speed: SpeakDelay x
// 900.0 (0x7E27F8) truncated, through GameOptionsClass::GetAnimSpeed.
int SpeechDelay()
{
	int const frames = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->SpeakDelay, 900.0)); // +0x16A8; 0x7C5F00
	return GameOptionsClass::Instance.GetAnimSpeed(frames); // 0xA8EB60; 0x5FB2E0
}

// How many of entry `index` of a type list the counter holds. The entry
// is read whatever the list's Count (BuildConst and BaseUnit name the
// three sides'): past the count a word of the list's storage (garbage, or
// null: a fault; through null for a list without storage).
template<class Type>
int CountOf(CounterClass & counter, DynamicVectorClass<Type *> const & list, int index)
{
	if constexpr (Fixes::Enabled) {
		// FIX HouseUpdateSideEntries: the executable reads entries 0 to 2
		// of BuildConst (low power) and BaseUnit (a short game's defeat)
		// whatever the list's Count, past it a word of the list's storage
		// (garbage, or null: a fault); this counts none for an entry past
		// the count.
		if (index >= list.Count) {
			return 0;
		}
	}
	return counter.GetItemCount(list.Items[index]->ArrayIndex); // +0xDF8; 0x49FAE0
}

} // namespace

// gamemd 0x4F8440 HouseClass::Update()
void HouseClass::Update()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	int const frame = Unsorted::CurrentFrame;        // 0xA8ED84

	// A blackout's last frame: the timer stopped at 0 and a recheck asked.
	if (PowerBlackoutTimer.GetTimeLeft() == 1) { // +0x2A4
		PowerBlackoutTimer.Start(0);
		RecheckPower = true; // +0x5778
	}
	if (RadarBlackoutTimer.GetTimeLeft() == 1) { // +0x2B0
		RadarBlackoutTimer.Start(0);
		RecheckRadar = true; // +0x5779
	}
	if (RecheckPower) {
		UpdatePower(); // 0x508C30
		RecheckRadar = true;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3.0.1): AutoDeath= of the buildings
		// delivered to limbo.
		Library::Delta3::Limbo_Update(this);
		// LIBRARY Gamma2 RadarJamRadius= (Ares 0.2): a change in what is
		// jammed asks for the recount.
		if (Library::Gamma2::Jam_Changed(this)) {
			RecheckRadar = true;
		}
	}
	if (RecheckRadar) {
		if (session.MultiplayerObserver == 0) { // 0xA8B538
			UpdateRadar(); // 0x508DF0
		}
		UpdateSpySat(); // 0x508F60
	}

	// Every 100 frames the anger towards each house cools by one, not
	// below 1.
	if (frame % 100 == 0) {
		for (int i = 0; i < AngerNodes.Count; ++i) { // +0x5614
			int & level = AngerNodes.Items[i].AngerLevel; // +0x5608, +0x04
			if (level > 1) {
				--level;
			}
		}
	}

	if (AIGeneral != nullptr) { // +0x57E0
		int result = 0;
		AIGeneral->AI(&result); // slot 4 (+0x10)
	}

	// A computer house at the rules' IQ for production builds its base.
	if (!IsControlledByHuman() && (AutoBaseBuilding || IQLevel2 >= RulesClass::Instance->IQProduction)) { // +0x1F3, +0x24C, +0x143C
		AutoBaseBuilding = true;   // +0x1F3
		Production = true;         // +0x1EE
		AutocreateAllowed = true;  // +0x1EF
	}

	// The end of the game, once BorrowedTime has run out. A campaign's win
	// waits for AllowWinBlocks to be gone.
	if (IsWinner && BorrowedTime.GetTimeLeft() == 0 && (session.GameMode != 0 || AllowWinBlocks < 1)) { // +0x1F7, +0x298, +0x27C
		WaitForAnnouncer();
		IsWinner = false;
		if (session.GameMode == 0) {
			if (IsControlledByHuman()) {
				Game::PlayerWon = true; // 0xA83D49
			} else {
				Game::PlayerLost = true; // 0xA8ECD0
			}
		} else if (this == CurrentPlayer) { // 0xA83D4C
			Game::PlayerWon = true;
		} else if ((session.GameMode == 3 || session.GameMode == 4) && session.MPGameMode != nullptr // 0xA8B23C
			&& session.MPGameMode->vt_entry_04() && session.MPGameMode->vt_entry_08() // slots 1, 2
			&& IsControlledByHuman()) {
			Game::PlayerWon = true;
		} else {
			Game::PlayerLost = true;
		}
	}
	// Quirk kept: IsLoser is not cleared, so the wait and the verdict come
	// again every frame.
	if (IsLoser && BorrowedTime.GetTimeLeft() == 0) { // +0x1F8
		WaitForAnnouncer();
		if (session.GameMode == 0) {
			if (IsControlledByHuman()) {
				Game::PlayerLost = true;
			} else {
				Game::PlayerWon = true;
			}
		} else if (this == CurrentPlayer) {
			Game::PlayerLost = true;
		} else {
			Game::PlayerWon = true;
		}
	}
	if (IsGameOver && BorrowedTime.GetTimeLeft() == 0) { // +0x1F6
		IsGameOver = false;
		DestroyAll(); // 0x4FC6D0
	}

	PowerOutput = PowerOutput < 1 ? 0 : PowerOutput; // +0x53A4
	PowerDrain = PowerDrain < 1 ? 0 : PowerDrain;    // +0x53A8

	// (?) A guard against a revealed map: in a multiplayer game of mode 3
	// or 4 whose mode's slot 1 says no, one frame in three the player's
	// house looks at one fixed cell near a corner of the map (picked once
	// per run by the game-wide generator); revealed there (not covered by
	// exactly one shroud, or mapped or fog-free) the scenario's generator
	// gives a number that nobody uses, which takes this computer out of
	// step with the others. The player's ArrayIndex is read without a
	// check, as the executable does. Cell (13, Width + 11) or (Height + 13,
	// Height + Width - 15); an index outside the cell array is no cell here
	// (the executable reads past it).
	if (CurrentPlayer->ArrayIndex == ArrayIndex // +0x30
		&& (session.GameMode == 3 || session.GameMode == 4) && session.MPGameMode != nullptr
		&& !session.MPGameMode->vt_entry_04()) {
		if (!BurnCornerPicked) { // 0xA8F03C bit 1
			BurnCornerPicked = true;
			BurnCorner = Randomizer::Global.RandomRanged(0, 1); // 0x886B88; 0x65C7E0
		}
		if (Randomizer::Global.RandomRanged(0, 2) == 0) {
			MapClass & map = MapClass::Instance; // 0x87F7E8
			int const width = map.MapRect.Width;   // +0xF4, 0x87F8DC
			int const height = map.MapRect.Height; // +0xF8, 0x87F8E0
			int const index = BurnCorner != 0 ? width * 0x200 + 0x160D : (height + width) * 0x200 + height - 0x1DF3;
			CellClass const * const cell = index >= 0 && index < map.Cells.Capacity ? map.Cells.Items[index] : nullptr; // +0x13C
			if (cell != nullptr
				&& (cell->ShroudCounter != 1 // +0x130
					|| (cell->AltFlags & (static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog))) != 0)) { // +0x12C, 0x18
				ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0xA8B230, +0x218
			}
		}
	}

	// Every 15 frames the flag's home cell is cleared: the object nearest
	// its corner scatters and, unless it is a foot object on its way
	// somewhere, then takes its health as C4Warhead damage until it is
	// gone (five tries at most).
	if (!(OurFlagCoords.X == 0 && OurFlagCoords.Y == 0) && frame % 15 == 0) { // +0x53E0 against 0xA8EF98
		ObjectClass * const object
			= MapClass::Instance.GetCellAt(OurFlagCoords)->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x5657A0, 0x47C3D0
		if (object != nullptr) {
			FootClass * const foot = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0 // +0x14
				? static_cast<FootClass *>(object)
				: nullptr;
			if (foot == nullptr || foot->Destination == nullptr) { // +0x5A4
				CoordStruct const zero{}; // 0xA8EFF8
				object->Scatter(zero, true, true); // slot 93
				if (foot == nullptr || foot->Destination == nullptr) { // read again after the scatter
					for (int tries = 0; !object->InLimbo && tries < 5; ++tries) { // +0x81
						int damage = object->Health; // +0x6C
						object->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr); // slot 91; +0xFA8
					}
				}
			}
		}
	}

	// New AI teams once TeamDelayTimer has run out.
	if (TeamDelayTimer.GetTimeLeft() == 0 && !IsControlledByHuman() && !Type->MultiplayPassive) { // +0x5798; +0x34, +0x1A6
		// The executable gets the list by value (a hidden result pointer
		// in ECX, the house in EDX), copies it (0x50E830), clears the
		// first (0x50F830) and walks the copy; one list here.
		DynamicVectorClass<TeamTypeClass *> teams;
		TeamTypeClass::SuggestedTeams(&teams, this, false); // 0x6F0AB0
		for (int i = 0; i < teams.Count; ++i) {
			bool over = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 (Ares 0.2): no team that would break a
				// BuildLimit=.
				over = Library::Gamma2::Team_Over_Limit(this, teams.Items[i]);
			}
			if (!over) {
				teams.Items[i]->CreateTeam(this); // 0x6F09C0
			}
		}
		// LIBRARY Delta6 trigger action 610's TeamDelays (Phobos 0.5).
		TeamDelayTimer.Start(Library::Points
				? Library::Delta6::Team_Delay(this, RulesClass::Instance->TeamDelays.Items[AIDifficulty])
				: RulesClass::Instance->TeamDelays.Items[AIDifficulty]); // +0x115C, +0x184
	}

	if (this == CurrentPlayer) {
		if (OwnedBuildings == 0 && DisplayClass::Instance.SellMode) { // +0x2F0; 0x880999
			DisplayClass::Instance.SetSellMode(0); // 0x4AC660
		}
		// Too little money with a factory to spend it in. (Modelling: the
		// executable stores this timer's clock word, +0x57D8, from an
		// uninitialized stack slot, [esp+0x1C], in both starts below.)
		if (SpeakMaxedDelayTimer.GetTimeLeft() == 0 && Available_Money() < 100 // +0x57D4; IHouse slot 6
			&& NumShipyards + NumConYards + NumWarFactories + NumBarracks > 0) { // +0x5388, +0x5384, +0x5380, +0x537C
			VoxClass::Play("EVA_InsufficientFunds"); // 0x819044; 0x752700
			TabClass::Instance.StartFundsBlink();   // 0x6D0EC0
			SpeakMaxedDelayTimer.Start(SpeechDelay());
		}
		// The silos nearly full: the timer only (no announcement here).
		if (SpeakMaxedDelayTimer.GetTimeLeft() == 0
			&& TotalStorage - FPU::Ftol(static_cast<double>(OwnedTiberium.GetTotalAmount())) < 30 // +0x310, +0x2FC; 0x6C9650
			&& TotalStorage > 50) {
			if constexpr (Library::Points) {
				// LIBRARY Gamma5 (Ares 0.5): EVA_SilosNeeded.
				Library::Gamma5::Silos_Needed();
			}
			SpeakMaxedDelayTimer.Start(SpeechDelay());
		}
		// Low power: drain above output. The executable also asks output /
		// drain < 1.0 (fidiv, 0x7E1718), true whenever output is below
		// drain.
		int const output = PowerOutput;
		int const drain = PowerDrain;
		bool const lowPower = output < drain && drain != 0
			&& (output == 0 || FPU::Chop_Divide(static_cast<double>(output), static_cast<double>(drain)) < 1.0);
		if (!lowPower) {
			LowPowerSpoken = 0;
		} else {
			DynamicVectorClass<BuildingTypeClass *> const & yards = RulesClass::Instance->BuildConst; // +0x8AC
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 (Ares 0.1): any building of the list.
				Library::Gamma1::Low_Power_Past_Three(this);
			}
			if (CountOf(ActiveBuildingTypes, yards, 0) > 0 || CountOf(ActiveBuildingTypes, yards, 1) > 0
				|| CountOf(ActiveBuildingTypes, yards, 2) > 0) { // +0x5550
				if (LowPowerSpoken == 0) {
					VoxClass::Play("EVA_LowPower"); // 0x82473C
					int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0
					WideChar const * const text = StringTable::LoadString("TXT_LOW_POWER", nullptr, HouseUpdateSource, 0x949); // 0x734E60
					MessageListClass::Instance.AddMessage(nullptr, 0, text, ColorSchemeIndex, 0x4046, timeout, false); // +0x16054; 0x5D3BA0
					LowPowerSpoken = 1;
				}
				SpeakPowerDelayTimer.Start(SpeechDelay()); // +0x57BC
			}
		}
	}

	// A vehicle carrying the flag is redrawn.
	if (OurFlagCarrier != nullptr && OurFlagCarrier->WhatAmI() == AbstractType::Unit) { // +0x53DC; slot 11
		static_cast<ObjectClass *>(OurFlagCarrier)->Mark(MarkType::Change); // slot 73
	}

	if (TriggerDelayTimer.GetTimeLeft() == 0 || IsBuiltSomething) { // +0x57A4, +0x246
		// Modelling: the executable stores the timer's clock word (+0x57A8)
		// from an uninitialized stack slot ([esp+0x1C]); it carries no data.
		TriggerDelayTimer.Start(0x5A);
		IsBuiltSomething = false;
	}

	// A charged step of the player's superweapons redraws their cameo.
	for (int i = 0; i < Supers.Count; ++i) { // +0x264, read each time
		SuperClass * const super = Supers.Items[i]; // +0x258
		if (super->HasChargeProgressed(this == CurrentPlayer) && this == CurrentPlayer) { // 0x6CBCA0
			int const index = super->Type->GetArrayIndex(); // +0x28; slot 16
			TabClass::Instance.RepaintSidebar(SidebarClass::GetObjectTabIdx(AbstractType::Super, index, 0)); // 0x6ABC60, 0x6A60A0
		}
		if constexpr (Library::Points) {
			// LIBRARY Alpha4 AutoFire (1.07): a charged weapon fires itself.
			Library::Alpha4::Auto_Fire(this, super);
			// LIBRARY Gamma2 SW.AutoFire= (Ares 0.2): a human's too.
			Library::Gamma2::Auto_Fire(this, super);
			// Money.DrainAmount= while it drains.
			Library::Gamma2::Drain_Money(this, super);
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): the firestorm follows its weapon.
		Library::Gamma1::Firestorm_Update(this);
		// Type=SonarPulse's hold, Type=UnitDelivery's deliveries.
		Library::Gamma1::Super_Types_Update(this);
		// LIBRARY Gamma12 Type=Battery (Ares 3.0): follows its weapon.
		Library::Gamma12::Battery_Update(this);
		// LIBRARY Gamma6 Toggle Power (Ares 0.8): the computer's.
		Library::Gamma6::Power_Update(this);
		// LIBRARY Gamma7 Trivial Structure Damage (Ares 0.A).
		Library::Gamma7::Degrade_Update(this);
	}

	// Defeat when nothing is left: in a short game no buildings and none
	// of the three construction vehicles; otherwise no buildings and no
	// active units, infantry or aircraft, nor (?) the third side's
	// deployed refinery (the rules' third BuildRefinery, when set).
	if (session.GameMode != 0 && !Defeated && frame > 0 && !Type->MultiplayPassive) { // +0x1F5
		bool beaten = false;
		if (session.Config.ShortGame) { // 0xA8B262
			DynamicVectorClass<UnitTypeClass *> const & mcvs = RulesClass::Instance->BaseUnit; // +0xB20
			int vehicles = CountOf(OwnedUnitTypes, mcvs, 1) + CountOf(OwnedUnitTypes, mcvs, 2)
				+ CountOf(OwnedUnitTypes, mcvs, 0); // +0x5514
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 BaseUnit (1.05): every entry counts, past
				// the three sides' too. Gamma1 (Ares 0.1) likewise.
				if (Library::Alpha_Series() >= 2 || Library::Gamma1::Whole_Base_Lists()) {
					vehicles = 0;
					for (int index = 0; index < mcvs.Count; ++index) {
						vehicles += CountOf(OwnedUnitTypes, mcvs, index);
					}
				}
			}
			// LIBRARY Gamma12 KeepAlive= (Ares 3.0): given anywhere, the
			// KeepAlive objects instead of the buildings.
			beaten = (Library::Points && Library::Gamma12::Keep_Alive_Given() ? !Library::Gamma12::Kept_Alive(this, false)
						  : OwnedBuildings < 1)
				&& vehicles < 1;
		} else {
			int total = OwnedBuildings + ActiveUnitTypes.GetTotal() + ActiveInfantryTypes.GetTotal()
				+ ActiveAircraftTypes.GetTotal(); // +0x5564, +0x5578, +0x558C; 0x49FB60
			DynamicVectorClass<BuildingTypeClass *> const & refineries = RulesClass::Instance->BuildRefinery; // +0x8E4
			// The third entry read whatever the Count (see CountOf).
			BuildingTypeClass const * third = nullptr;
			if constexpr (Fixes::Enabled) {
				// FIX HouseUpdateThirdRefinery: the executable reads
				// BuildRefinery's third entry whatever the list's Count
				// (past it a word of the list's storage, garbage counted
				// as a type; through null for a list without storage, a
				// fault); this counts none past the count.
				third = refineries.Count > 2 ? refineries.Items[2] : nullptr;
			} else {
				third = refineries.Items[2];
			}
			if (third != nullptr) {
				total += ActiveBuildingTypes.GetItemCount(third->ArrayIndex);
			}
			// LIBRARY Beta4 fix 57 (NPatch Extended): a garrison counts.
			beaten = total == 0 && !(Library::Points && Library::Beta4::Garrison_Alive(this));
		}
		if (beaten) {
			DestroyAll();
			AcceptDefeat(); // 0x4FC0B0
		}
	}

	// Every 8 frames the tags of this house hear event 8 (YRpp AnyEvent),
	// from the last; the count is read once.
	if (frame % 8 == 0) {
		for (int i = RelatedTags.Count - 1; i >= 0; --i) { // +0x48
			RelatedTags.Items[i]->RaiseEvent(8, nullptr, CellStruct{0, 0}, false, nullptr); // +0x3C; 0x6E53A0
		}
	}

	if (AITimer.GetTimeLeft() == 0 && !IsControlledByHuman() && !Type->MultiplayPassive) { // +0x5634
		// Modelling: the executable stores the timer's clock word (+0x5638)
		// from the same uninitialized stack slot ([esp+0x1C], 0x4F9028).
		AITimer.Start(AI_Think()); // 0x4FD500
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 AISuperWeaponDelay= (Phobos 0.4).
		Library::Delta4::AI_Super_Weapons(this);
	}

	// The computer player's production, every 8 frames, by its money
	// state (AIState_1E4): 0 (or a campaign) every pick; 1 the buildings,
	// the rest when the building being made has no factory; 2 the
	// vehicles, the infantry and aircraft unless a harvester of the
	// country is being made, and the buildings when nothing is being made
	// or something being made has no factory. Other states nothing.
	if (!IsControlledByHuman() && !Type->MultiplayPassive && frame % 8 == 0) {
		if (AIState_1E4 == 0 || session.GameMode == 0) { // +0x1E4
			AI_BaseConstructionUpdate();     // 0x4FE3E0
			AI_VehicleConstructionUpdate();  // 0x4FEA60
			AI_InfantryConstructionUpdate(); // 0x4FEEE0
			AI_AircraftConstructionUpdate(); // 0x4FF210
		} else if (AIState_1E4 == 1) {
			AI_BaseConstructionUpdate();
			if (ProducingBuildingTypeIndex == -1 // +0x564C
				|| BuildingTypeClass::ArrayItems[ProducingBuildingTypeIndex]->FindFactory(true, true, true, this) == nullptr) { // 0xA83C6C; slot 37
				AI_VehicleConstructionUpdate();
				AI_InfantryConstructionUpdate();
				AI_AircraftConstructionUpdate();
			}
		} else if (AIState_1E4 == 2) {
			AI_VehicleConstructionUpdate();
			// The country's bit: shl by the index's low five bits, as the
			// executable shifts (-1 gives bit 31).
			int const country = HouseTypeClass::FindIndexOfName(Type->ParentCountry); // +0x98; 0x5117D0
			unsigned const bit = 1u << (static_cast<unsigned>(country) & 31u);
			// The first harvester the country may own. The executable
			// searches twice, the same search both times.
			DynamicVectorClass<UnitTypeClass *> const & harvesters = RulesClass::Instance->HarvesterUnit; // +0xB3C
			UnitTypeClass const * harvester = nullptr;
			for (int i = 0; i < harvesters.Count; ++i) { // +0xB4C
				if ((harvesters.Items[i]->OwnerFlags & bit) != 0) { // +0xB40; +0x6CC
					harvester = harvesters.Items[i];
					break;
				}
			}
			if (harvester == nullptr || ProducingUnitTypeIndex != harvester->ArrayIndex) { // +0x5650; +0xDF8
				AI_InfantryConstructionUpdate();
				AI_AircraftConstructionUpdate();
			}
			bool stuck = ProducingUnitTypeIndex == -1 && ProducingInfantryTypeIndex == -1
				&& ProducingAircraftTypeIndex == -1; // +0x5654, +0x5658
			if (ProducingUnitTypeIndex != -1
				&& UnitTypeClass::Array.Items[ProducingUnitTypeIndex]->FindFactory(true, true, true, this) == nullptr) { // 0xA83CE4
				stuck = true;
			}
			if (ProducingInfantryTypeIndex != -1
				&& InfantryTypeClass::Array.Items[ProducingInfantryTypeIndex]->FindFactory(true, true, true, this) == nullptr) { // 0xA8E34C
				stuck = true;
			}
			if (ProducingAircraftTypeIndex != -1
				&& AircraftTypeClass::Array.Items[ProducingAircraftTypeIndex]->FindFactory(true, true, true, this) == nullptr) { // 0xA8B21C
				stuck = true;
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): the naval choice too.
				if (Library::Delta4::Naval_Stuck(this)) {
					stuck = true;
				}
			}
			if (stuck) {
				AI_BaseConstructionUpdate();
			}
		}
	}

	// The tech tree rechecked: for the player each of its buildings alive
	// and not being sold puts up its cameos again and the sidebar's strips
	// recheck; for any house the superweapons are looked at again.
	if (this == CurrentPlayer) {
		if (RecheckTechTree) { // +0x1FC
			RecheckTechTree = false;
			int const count = Buildings.Count; // +0x78, read once
			for (int i = 0; i < count; ++i) {
				BuildingClass * const building = Buildings.Items[i]; // +0x6C
				if (building != nullptr && building->IsAlive && building->Health > 0 // +0x90, +0x6C
					&& building->GetCurrentMission() != Mission::Selling // slot 97
					&& building->QueuedMission != Mission::Selling // +0xB4
					&& building->Owner == CurrentPlayer) { // +0x21C
					building->UpdateConstructionOptions(); // slot 312
				}
			}
			TabClass::Instance.Recalc(); // 0x6A7D20
			UpdateSuperWeaponsUnavailable(); // 0x50AF10
			AISupers();                      // 0x50B1D0
		}
	} else if (RecheckTechTree) {
		RecheckTechTree = false;
		UpdateSuperWeaponsUnavailable();
		AISupers();
	}

	if (Repairing && RepairTimer.GetTimeLeft() == 0) { // +0x245, +0x280
		Repairing = false;
	}

	if (this == CurrentPlayer && IsToLook) { // +0x24B
		IsToLook = false;
		DisplayClass::Instance.UpdateAllSight(false, false); // 0x4ADCD0
	}
}

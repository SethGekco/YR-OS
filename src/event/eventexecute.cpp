// EventClass::Execute (wave 19a, network pass): an event of DoList
// carried out.

#include "event/eventclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma4.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "planning/planningtokenclass.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "spawn/slavemanagerclass.h"
#include "spawn/spawnmanagerclass.h"
#include "target/targetclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "ui/wwmessagebox.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdarg>
#include <cstring>
#include <new>

int EventClass::TimingFrame = 0;          // 0xA8B1F8
int EventClass::TimingDeferFrame = 0;     // 0xA8B1DC
unsigned EventClass::SpecialFlags = 0;    // 0xA8E960

namespace {

// The source file name the string table lookups pass (0x820E44).
char const EventSource[] = "D:\\ra2mdpost\\Event.CPP";

// A TargetClass with the five bytes an event carries.
TargetClass Held(EventTarget const & target)
{
	TargetClass held(static_cast<AbstractClass *>(nullptr));
	held.m_ID = target.ID;
	held.m_RTTI = target.RTTI;
	return held;
}

// HouseClass::ArrayItems[index], which the executable reads unchecked: an
// index outside the houses reads the memory around the vector's block.
HouseClass * HouseAt(int index)
{
	if constexpr (Fixes::Enabled) {
		// FIX EventHouseBound: the executable reads the house of an
		// event's index unchecked (outside the houses: the memory around
		// the list's block) and calls through it; this takes such an
		// index as no house, and an event that would call through it does
		// nothing (Has_House).
		if (index < 0 || index >= HouseClass::ArrayCount) { // 0xA80238
			return nullptr;
		}
	}
	return HouseClass::ArrayItems[index]; // 0xA8022C
}

// Whether an event goes on with the house HouseAt gave: always in the
// executable, which calls through whatever it read; only with a house
// under FIX EventHouseBound.
bool Has_House(HouseClass const * house)
{
	return !Fixes::Enabled || house != nullptr;
}

bool IsFoot(AbstractClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0; // +0x14 bit 2
}

// swprintf (0x7CA564) into `out`, unbounded: the executable does not pass
// its size, so a long text (the string table's, with a house's name) runs
// on past the stack buffer.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	// FIX EventMessageFormatBound: the executable formats the message
	// unbounded into its stack buffer (256 characters for a house's
	// change, 80 for TXT_SPECIAL_WARNING; a longer text runs on over the
	// frame); this cuts it at `capacity` characters with the terminator.
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, Fixes::Enabled ? capacity : static_cast<std::size_t>(-1) / 2, format, args);
	va_end(args);
}

// A line "<house> changed ..." for another player's house: the text of
// `label` with the house's name, put into the message list for
// RulesClass::MessageDelay minutes (900 frames a minute) in the house's
// colour, unless the text is empty (GameSpeed and LatencyFudge).
void Announce_Change(HouseClass const * house, char const * label, int line)
{
	if (house == HouseClass::CurrentPlayer || house == nullptr) { // 0xA83D4C
		return;
	}
	WideChar const * const text = StringTable::LoadString(label, nullptr, EventSource, line); // 0x734E60
	if (text == nullptr || text[0] == 0) { // wcslen 0x7CA405
		return;
	}
	WideChar buffer[256]; // 0x200 bytes at esp+0x180
	Format(buffer, 256, text, house->UIName); // +0x1602A
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
	MessageListClass::Instance.AddMessage(nullptr, 0, buffer, house->ColorSchemeIndex, 0x4046, timeout,
		false); // 0xA8BC60; 0x5D3BA0; +0x16054
}

// Whether a ground object off a bridge stands where it may not be told
// anything (Idle, Deploy): on a flat cell (SlopeIndex 0) when its slot 172
// (vt_entry_2B0) says so.
bool Is_Held_On_Flat_Cell(TechnoClass * techno)
{
	if (techno->OnBridge) { // +0x8C
		return false;
	}
	CoordStruct const & where = techno->Location; // +0x9C
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x87F7E8; 0x565730
	return cell->SlopeIndex == 0 && techno->vt_entry_2B0(); // +0x11C; slot 172
}

} // namespace

// gamemd 0x4C6CB0 EventClass::Execute() (?)
void EventClass::Execute()
{
	int const houseIndex = HouseIndex; // +0x02, sign extended
	HouseClass * const house = HouseAt(houseIndex);
	switch (Type) {
	case EventType::PowerOn:
	case EventType::PowerOff: {
		BuildingClass * const building = Held(Target.Whom).As_Building(); // +0x07; 0x6E7A80
		TechnoClass::ClearPlanningTokens(building, nullptr); // 0x6386E0
		if (building != nullptr && building->IsAlive && !building->InLimbo // +0x90, +0x81
			&& !building->Type->FirestormWall) { // +0x520 +0x16C0
			if (Type == EventType::PowerOn) {
				building->GoOnline(); // 0x452260
			} else {
				building->GoOffline(); // 0x452360
			}
		}
		return;
	}
	case EventType::Ally: {
		// The event's own house and the house with the index in the event,
		// both read from HouseClass::ArrayItems unchecked (past the houses:
		// the memory around the vector's block), and called through.
		if constexpr (Fixes::Enabled) {
			// FIX EventAllyHouseBound: the executable reads both houses
			// of an Ally event with no check of the indexes and calls
			// through the event's own (outside the houses: the memory
			// around the list's block, a fault in practice); this skips
			// such an event.
			if (house == nullptr || HouseAt(Ally.HouseID) == nullptr) {
				return;
			}
		}
		HouseClass * const own = HouseClass::ArrayItems[houseIndex]; // 0xA8022C
		if (own->IsAlliedWith(HouseClass::ArrayItems[Ally.HouseID])) { // +0x07; 0x4F9A50
			own->MakeEnemy(Ally.HouseID, true); // 0x4F9F70
		} else {
			own->MakeAlly(Ally.HouseID, true); // 0x4F9B50
		}
		return;
	}
	case EventType::MegaMission:
	case EventType::MegaMissionF: {
		// Quirk kept: MegaMissionF is read with MegaMission's layout (its
		// targets sit one byte earlier, at +0x0D and +0x12).
		TechnoClass * const techno = Held(MegaMission.Whom).As_Techno(); // +0x07; 0x6E6F20
		if (MegaMission.IsPlanningEvent == 1) { // +0x1D, compared with 1
			Planning::ExecuteEvent(this); // 0x637E00
			return;
		}
		TechnoClass::ClearPlanningTokens(techno, this);
		if (techno == nullptr || !techno->IsAlive || techno->Health <= 0 || techno->InLimbo) { // +0x6C
			return;
		}
		// The object to flash: the target's object, replaced by the
		// destination's whenever the destination is set (even when that
		// is no object: quirk kept). A dead, unhurt-to-zero or limbo one
		// stops the event.
		ObjectClass * flash = nullptr;
		if (MegaMission.Target.RTTI != 0) { // +0x12
			flash = Held(MegaMission.Target).As_Object(); // +0x0E; 0x6E6FF0
			if (flash != nullptr && (!flash->IsAlive || flash->Health == 0 || flash->InLimbo)) {
				return;
			}
		}
		if (MegaMission.Destination.RTTI != 0) { // +0x17
			flash = Held(MegaMission.Destination).As_Object(); // +0x13
			if (flash != nullptr && (!flash->IsAlive || flash->Health == 0 || flash->InLimbo)) {
				return;
			}
		}
		Mission const ordered = static_cast<Mission>(MegaMission.Mission); // +0x0C, a byte
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 IsTrench= (Ares 0.1): a garrison's occupants
			// move to the neighbouring segment.
			if (ordered == Mission::Enter && Library::Gamma1::Traverse_Trench(techno, Held(MegaMission.Target).As_Object())) {
				return;
			}
		}
		// Told to enter the building it is already entering: nothing.
		if (ordered == Mission::Enter && techno->CurrentMission == Mission::Enter && IsFoot(techno)) { // +0xAC
			AbstractClass * const destination = Held(MegaMission.Destination).As_Abstract(); // 0x6E6E20
			if (destination != nullptr && destination->WhatAmI() == AbstractType::Building // slot 11
				&& techno->GetNthLink(0) == destination) { // 0x65AD30
				return;
			}
		}
		if (!techno->IsTether) { // +0x418
			techno->SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
		} else {
			TechnoClass * const link = techno->GetNthLink(0);
			if (link != nullptr && link->IsAlive && link->WhatAmI() == AbstractType::Building
				&& static_cast<BuildingClass *>(link)->Type->DockUnload) { // +0x520 +0x16B3
				techno->SendToFirstLink(RadioCommand::NotifyUnlink);
				techno->IsTether = false;
			}
		}
		if (techno->QueueUpToEnter != nullptr) { // +0x500
			techno->QueueUpToEnter = nullptr;
		}
		if (IsFoot(techno)) {
			FootClass * const foot = static_cast<FootClass *>(techno);
			if (foot->Team != nullptr && ordered != Mission::Unload) { // +0x5D4
				foot->Team->LiberateMember(foot, -1, true); // 0x6EA870
			}
		}
		if (flash != nullptr && HouseClass::CurrentPlayer->IsAlliedWith(techno)) { // 0x4F9A90
			flash->Flash(7); // slot 82
		}
		Mission const mission = techno->RespondMegaEventMission(this); // slot 297
		techno->QueueMission(mission, false); // slot 122
		FootClass * foot = nullptr;
		if (IsFoot(techno)) {
			foot = static_cast<FootClass *>(techno);
			foot->LastDestination = nullptr; // +0x5A8
		}
		techno->LastTarget = nullptr; // +0x2B8
		if (techno->SlaveManager != nullptr && mission != Mission::Attack) { // +0x2D8
			techno->SlaveManager->AllGuard(); // 0x6B0C80
		}
		if (ordered == Mission::Area_Guard && IsFoot(techno)) {
			// The target (+0x0E) becomes the destination and the archive.
			techno->SetTarget(nullptr); // slot 242
			techno->SetDestination(Held(MegaMission.Target).As_Abstract(), true); // slot 288
			techno->SetArchiveTarget(Held(MegaMission.Target).As_Abstract()); // 0x70C610
			return;
		}
		if (foot != nullptr) {
			foot->SetArchiveTarget(nullptr);
			foot->ClearNavigationList(); // 0x4DA1C0
		}
		AbstractClass * const target = Held(MegaMission.Target).As_Abstract();
		techno->SetTarget(target);
		techno->SetDestination(Held(MegaMission.Destination).As_Abstract(), true);
		if (techno->GetTechnoType()->OpenTopped && target != nullptr) { // slot 33; +0x5E4
			techno->SetTargetForPassengers(target); // 0x710550
		}
		if (MegaMission.Follow.RTTI != 0) { // +0x1C
			techno->vt_entry_47C(Held(MegaMission.Follow).As_Abstract()); // +0x18; slot 287
		}
		return;
	}
	case EventType::Idle: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->IsTether
			|| techno->CurrentMission == Mission::Construction || techno->CurrentMission == Mission::Selling) {
			return;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 chaos gas and the stop command (Ares 0.4): a
			// berserk techno takes no stop.
			if (Library::Gamma4::Stop_Refused(techno)) {
				return;
			}
		}
		if (Is_Held_On_Flat_Cell(techno)) {
			return;
		}
		if (IsFoot(techno)) {
			FootClass * const foot = static_cast<FootClass *>(techno);
			foot->NavQueue.Clear(); // +0x5AC, slot 3
			foot->ClearNavigationList();
			foot->PlanningPathIdx = -1;                        // +0x520
			foot->WaypointIndex = 0;                           // +0x686
			foot->WaypointNearbyAccessibleCellDelta = CellStruct{0, 0}; // +0x524
			foot->WaypointCell = CellStruct{0, 0};             // +0x528
		}
		techno->SendToEachLink(RadioCommand::NotifyUnlink); // slot 160
		techno->SetDestination(nullptr, true);
		techno->SetTarget(nullptr);
		if constexpr (Library::Points) {
			// LIBRARY Beta4 fix 74 (NPatch Extended): a Magnetron drops what
			// it holds.
			if (Library::Beta4::Stop_Drops(techno)) {
				techno->ReleaseLocomotor(true); // 0x70FEE0
			}
		}
		if (techno->GetTechnoType()->BalloonHover) { // +0xD6A: the same again
			techno->SetDestination(nullptr, true);
			techno->SetTarget(nullptr);
		}
		if (techno->SpawnManager != nullptr) { // +0x2D0
			techno->SpawnManager->ResetTarget(); // 0x6B7BB0
		}
		if (techno->GetTechnoType()->OpenTopped) {
			techno->SetTargetForPassengers(nullptr);
		}
		if (techno->WhatAmI() != AbstractType::Unit) {
			return;
		}
		UnitClass * const unit = static_cast<UnitClass *>(techno);
		if (unit->Type->Harvester // +0x6C4 +0xE0E
			&& (unit->CurrentMission == Mission::Harvest || unit->CurrentMission == Mission::Return)) {
			unit->QueueMission(Mission::Guard, false);
			unit->NextMission(); // slot 123
		}
		if (unit->SlaveManager != nullptr) {
			unit->SlaveManager->AllGuard();
		}
		return;
	}
	case EventType::Scatter: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno != nullptr && IsFoot(techno) && techno->IsAlive && !techno->InLimbo && !techno->IsTether) {
			static_cast<FootClass *>(techno)->unknown_bool_6B2 = true; // +0x6B2
			// The zero coordinate (InitialValues::g_8a39b8, 0x8A39B8).
			techno->Scatter(CoordStruct{0, 0, 0}, true, false); // slot 93
		}
		return;
	}
	case EventType::Destruct:
		if (Has_House(house)) { // called through unchecked in the executable
			house->MarkGameOver(); // 0x4FC980
		}
		return;
	case EventType::Deploy: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->IsTether
			|| techno->EMPLockRemaining != 0) { // +0x504
			return;
		}
		if (Is_Held_On_Flat_Cell(techno)) {
			return;
		}
		if (techno->CurrentMission == Mission::Construction || techno->CurrentMission == Mission::Selling
			|| techno->WhatAmI() == AbstractType::Aircraft) {
			return;
		}
		CellStruct where;
		techno->GetMapCoords(&where); // slot 110
		// Not at the zero cell (InitialValues::g_8a3998, 0x8A3998): standing
		// in a war factory, nothing.
		if (where.X != 0 || where.Y != 0) {
			BuildingClass const * const building = static_cast<BuildingClass const *>(
				MapClass::Instance.GetCellAt(where)->GetBuilding()); // 0x5657A0; 0x47C520
			if (building != nullptr && building->Type->WeaponsFactory) { // +0x16BD
				return;
			}
		}
		techno->SendToFirstLink(RadioCommand::NotifyUnlink);
		techno->SetDestination(nullptr, true);
		techno->SetTarget(nullptr);
		techno->QueueMission(Mission::Unload, false);
		return;
	}
	case EventType::Detonate: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno != nullptr && techno->AttachedBomb != nullptr) { // +0x38
			techno->AttachedBomb->Detonate(); // 0x438720
		}
		return;
	}
	case EventType::Place:
		if (Has_House(house)) { // called through unchecked in the executable
			CellStruct const cell = Place.Location; // +0x13, copied to the stack
			house->Place_Object(static_cast<AbstractType>(Place.RTTIType), Place.HeapID, Place.IsNaval != 0, &cell); // 0x4FB0E0
		}
		return;
	case EventType::Options:
		if ((Unsorted::RecordingFlag & 2) == 0) { // 0xA8D5F8: not while a recording plays
			Game::SpecialDialog = 1; // 0xA8EDA0
		}
		return;
	case EventType::GameSpeed:
		GameOptionsClass::Instance.GameSpeed = GameSpeed.GameSpeed; // 0xA8EB60
		// The house read again (the same entry).
		Announce_Change(HouseAt(HouseIndex), "TXT_PLAYER_CHANGED_SPEED", 0x593); // 0x820DF0
		return;
	case EventType::Produce:
		if (Has_House(house)) {
			house->Begin_Production(static_cast<AbstractType>(Produce.RTTIType), Produce.HeapID, Produce.IsNaval != 0,
				false); // 0x4FA350
		}
		return;
	case EventType::Suspend:
		if (Has_House(house)) {
			house->Suspend_Production(static_cast<AbstractType>(Produce.RTTIType), Produce.HeapID,
				Produce.IsNaval != 0); // 0x4FA910
		}
		return;
	case EventType::Abandon:
	case EventType::AbandonAll:
		if (Has_House(house)) {
			house->AbandonProduction(static_cast<AbstractType>(Produce.RTTIType), Produce.HeapID,
				Produce.IsNaval != 0, Type == EventType::AbandonAll); // 0x4FAA10
		}
		return;
	case EventType::Primary: {
		BuildingClass * const building = Held(Target.Whom).As_Building();
		TechnoClass::ClearPlanningTokens(building, nullptr);
		if (building != nullptr && building->IsAlive) {
			building->TogglePrimaryFactory(); // slot 316
		}
		return;
	}
	case EventType::SpecialPlace:
		if (Has_House(house)) {
			CellStruct const cell = SpecialPlace.Location; // +0x0B
			if constexpr (Library::Points) {
				// LIBRARY Gamma12 SW.UseAITargeting= (Ares 3.0): the AI's aim
				// worked out now, on every computer.
				if (Library::Gamma12::AI_Aimed(house, SpecialPlace.ID, cell)) {
					return;
				}
			}
			house->Fire_SW(SpecialPlace.ID, cell); // 0x4FAE50
		}
		return;
	case EventType::Exit:
		// "Processing EXIT event on frame %d" (0x820E0C) goes to the
		// compiled-out log.
		Game::ExitRequested = true; // 0xA83D48
		return;
	case EventType::Animation: {
		CoordStruct where{Animation.Location.X, Animation.Location.Y, 0}; // +0x0F, +0x13
		where.Z = MapClass::Instance.GetZPos(where); // 0x578080
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
		if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140 bit 0x100
			where.Z += InitialValues::g_8a39ec; // 0x8A39EC: a bridge's height
		}
		AnimTypeClass * const type = Animation.AnimID == -1
			? RulesClass::Instance->MoveFlash // +0xBB4
			: AnimTypeClass::ArrayItems[Animation.AnimID]; // 0x8B4154, unchecked
		// operator new(0x1C8), checked: no animation, and nothing more,
		// without a block.
		AnimClass * const anim = new (std::nothrow) AnimClass(type, where, 0, 1, 0x600, 0, false); // 0x421EA0
		if (anim == nullptr) {
			return;
		}
		if (Animation.HouseID != -1) { // +0x0B
			HouseClass const * const owner = HouseAt(Animation.HouseID); // unchecked there
			if (Has_House(owner) && !owner->IsControlledByCurrentPlayer()) { // 0x50B6F0
				anim->Invisible = true; // +0x19D
			}
		}
		return;
	}
	case EventType::Repair: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno != nullptr && techno->IsAlive) {
			techno->SetRepairState(-1); // slot 103
		}
		return;
	}
	case EventType::Sell: {
		TechnoClass * const techno = Held(Target.Whom).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if (techno == nullptr || !techno->IsAlive || techno->Owner->ArrayIndex != houseIndex) { // +0x21C +0x30
			return;
		}
		if (techno->WhatAmI() != AbstractType::Building) {
			// A unit or aircraft is sold only standing on a building.
			AbstractType const kind = techno->WhatAmI();
			if (kind != AbstractType::Unit && techno->WhatAmI() != AbstractType::Aircraft) { // asked again
				return;
			}
			CoordStruct where;
			techno->GetCoords(&where); // slot 18
			if (MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->GetBuilding() == nullptr) {
				return;
			}
		}
		techno->Sell(-1); // slot 104
		return;
	}
	case EventType::SellCell:
		if (Has_House(house)) {
			CellStruct const cell = SellCell.Location; // +0x07
			house->SellWall(cell, false); // 0x4FCE80
		}
		return;
	case EventType::Special:
		if (Has_House(house)) {
			SpecialFlags = static_cast<unsigned>(Special.SpecialFlags); // 0xA8E960
			ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(Special.SpecialFlags); // 0xA8B230, +0x00
			WideChar buffer[80]; // esp+0xE0
			Format(buffer, 80, StringTable::LoadString("TXT_SPECIAL_WARNING", nullptr, EventSource, 0x3B9),
				house->UIName); // 0x820E30
			MessageListClass::Instance.AddMessage(nullptr, 0, buffer, house->ColorSchemeIndex, 0x4046, 0x4B0, false);
			MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
		}
		return;
	case EventType::ResponseTime:
		// The byte at +0x0D (where FrameInfo keeps its Delay; YRpp puts the
		// event's one char at +0x07).
		Game::Network::MaxAhead = FrameInfo.Delay; // 0xA8B550
		return;
	case EventType::SaveGame: {
		WideChar const * description = nullptr;
		if (Game::SpecialDialog == 0) {
			// A countdown of 60 ticks on the system clock started, the
			// "saving" box shown (its caption 0x82083C), the game saved,
			// then the game's idle work until the countdown runs out (its
			// arithmetic in line), the hidden surface cleared (slot 6,
			// Fill(0)), the sidebar redrawn (2) and the screen drawn.
			CDTimerClass countdown;
			countdown.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
			countdown.TimeLeft = 60;
			WWMessageBox box(u" ");
			box.Process(StringTable::LoadString("TXT_SAVING_GAME", nullptr, EventSource, 0x5B4),
				StringTable::LoadString("TXT_NONE", nullptr, EventSource, 0x5B4), nullptr, nullptr,
				false); // 0x820DD4, 0x820DE4; 0x5D3490
			description = StringTable::LoadString("TXT_MULTIPLAYER_GAME", nullptr, EventSource, 0x5B6); // 0x820DBC
			ScenarioClass::SaveGame("SAVEGAME.NET", description, false); // 0x820DAC; 0x67CEF0
			while (countdown.GetSystemTimeLeft() > 0) {
				Game::CallBack(); // 0x48D080
			}
			DSurface::Hidden->Fill(0); // 0x88730C
			MapClass::Instance.RedrawSidebar(2);
			MapClass::Instance.Render(); // GScreenClass::Render 0x4F4480
			return;
		}
		description = StringTable::LoadString("TXT_MULTIPLAYER_GAME", nullptr, EventSource, 0x5C1);
		ScenarioClass::SaveGame("SAVEGAME.NET", description, false);
		return;
	}
	case EventType::Archive: {
		TechnoClass * const techno = Held(Archive.Whom1).As_Techno();
		TechnoClass::ClearPlanningTokens(techno, nullptr);
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.A): a sale is not made a pack-up.
			if (Library::Gamma7::Sale_Kept(techno)) {
				return;
			}
		}
		if (techno != nullptr && techno->IsAlive) {
			techno->SetArchiveTarget(Held(Archive.Whom2).As_Abstract()); // +0x0C
		}
		return;
	}
	case EventType::AddPlayer:
		// Another computer's event: the executable deletes the pointer the
		// event carries (operator delete 0x7C8B3D), memory of the sender's
		// address space; nothing observable is freed here.
		return;
	case EventType::Timing: {
		// The event's own MaxAhead is lowered by 10 under fog of war
		// (written back into the event).
		if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0) {
			Timing.MaxAhead = static_cast<unsigned short>(Timing.MaxAhead - 10);
		}
		if (Timing.MaxAhead > static_cast<unsigned>(Game::Network::MaxAhead) // unsigned compares
			|| Timing.FrameSendRate > static_cast<unsigned>(Game::Network::FrameSendRate)) { // 0xA8B554
			int const rate = Timing.FrameSendRate;
			TimingFrame = static_cast<int>(Frame); // 0xA8B1F8
			// Signed division: a rate of 0 divides by zero.
			int const sum = Timing.MaxAhead + rate - 1 + static_cast<int>(Frame);
			bool divide = true;
			if constexpr (Fixes::Enabled) {
				// FIX EventTimingZeroRate: the executable divides by the
				// event's FrameSendRate unchecked (0: a divide fault);
				// this defers to frame 0 then.
				divide = rate != 0;
			}
			TimingDeferFrame = divide ? sum / rate * rate : 0; // 0xA8B1DC
		} else {
			TimingDeferFrame = 0;
			TimingFrame = 0;
		}
		Game::Network::RequestedFPS = Timing.RequestedFPS; // 0xA8B558
		Game::Network::MaxAhead = Timing.MaxAhead;
		SessionClass & session = SessionClass::Instance;
		if (static_cast<unsigned>(session.MaxMaxAhead) <= static_cast<unsigned>(Game::Network::MaxAhead)) { // +0x330
			session.MaxMaxAhead = Game::Network::MaxAhead;
		}
		Game::Network::FrameSendRate = Timing.FrameSendRate;
		return;
	}
	case EventType::ProcessTime:
		for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
			NodeNameType * const node = NodeNameType::Array.Items[i]; // 0xA8DA78
			if (node->HouseIndex == houseIndex) { // +0x6F
				node->Time = ProcessTime.Time; // +0x73
				return;
			}
		}
		return;
	case EventType::PageUser:
		if ((Unsorted::RecordingFlag & 2) == 0) {
			Game::SpecialDialog = 7;
		}
		return;
	case EventType::RemovePlayer: {
		// "Executing REMOVEPLAYER event. Frame is %d" (0x820D80) to the
		// compiled-out log.
		int const id = RemovePlayer.HouseID;
		HouseClass * const removed = HouseAt(id); // unchecked there
		SessionClass const & session = SessionClass::Instance;
		if (!Has_House(removed)) { // called through in the executable
			return;
		}
		if (session.GameMode == 4) {
			bool tournament = true;
			if (Game::Network::UseRouteServer) { // 0xA8DBA0
				if (removed->IsControlledByHuman()) { // 0x50B730
					OwnerTalkClass::Instance.Remove_Player(id); // 0xB052D0; 0x6646C0
				}
				tournament = session.GameMode == 4; // read again
			}
			if (tournament && WOL::Tournament != 0) { // 0xB779C4
				removed->MarkGameOver();
				return;
			}
		}
		if (removed->IsControlledByHuman()) {
			removed->MarkGameOver();
		}
		return;
	}
	case EventType::LatencyFudge:
		// Two compiled-out log lines (0x820C68, 0x820C54).
		Game::Network::LatencyFudge = LatencyFudge.LatencyFudge; // 0xA8DB9C
		Announce_Change(HouseAt(HouseIndex), "TXT_PLAYER_CHANGED_LATENCY", 0x6D0); // 0x820C38
		return;
	case EventType::AboutToExit: {
		SessionClass & session = SessionClass::Instance; // 0xA8B238
		if (session.Am_I_Master(nullptr)) { // 0x697E70
			// An Exit event of this computer's house for this frame (the
			// constructor in line; "Adding event %s" to the compiled-out
			// log), queued on OutList unless it is full.
			EventClass const leaving(HouseClass::CurrentPlayer->ArrayIndex, EventType::Exit);
			OutList.Add(leaving);
			session.unknown_3078 = true; // 0xA8E2B0
		}
		session.ChoosingHost = true; // 0xA8E2D0
		int const host = OwnerTalkClass::Instance.Choose_Host(); // 0x664440
		if (host != -1) {
			HouseClass const * const hostHouse = HouseAt(host); // unchecked there
			if (hostHouse != nullptr) {
				if (NodeNameType::Array.Count > 2) { // 0xA8DA84
					IPXAddressClass const * address = nullptr;
					for (int i = 0; i < NodeNameType::Array.Count; ++i) {
						if (NodeNameType::Array.Items[i]->HouseIndex == host) {
							address = reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[i]->Address); // +0x28
							RouteServer::OwnPort = (RouteServer::OwnPort & ~0xFFFF) | session.Ports[i]; // 0xA8DBBC; 0xA8E2B2
							break;
						}
					}
					// With no node of the host's index the executable reads
					// the address through null (a fault).
					bool get = true;
					if constexpr (Fixes::Enabled) {
						// FIX EventHostNoNode: the executable reads the
						// address of the new host's node through null when
						// no node has the host's index (a fault); this
						// leaves the route server's address as it is.
						get = address != nullptr;
					}
					if (get) {
						unsigned char network[4];
						unsigned char node[6];
						address->Get(network, node);                // 0x53EDA0
						RouteServer::Address.Set(network, node, 0); // 0xA8DBA4; 0x53ED20
					}
					// Two compiled-out log lines (the address, AsString
					// 0x53F0E0; the port).
					if (!session.Am_I_Master(nullptr)) {
						IPXManagerClass::Instance.Set_Second_Address(&RouteServer::Address); // 0x543050
					}
				}
				// wcscpy (0x7CA489) to 0xA8E258, unbounded. Modelling: it is
				// cut at the name's 21 units here; the executable's runs on
				// only for a name with no terminator in them, which no game
				// gives its host (a human player, whose 21st unit
				// AssignHouses 0x687F10 and Make_Computer clear and a saved
				// game keeps), and would copy on from the house fields after
				// UIName (ColorSchemeIndex on) into the session's padding
				// and PortProbeTimes (+0x304A on), fields the model does not
				// lay out as the executable does.
				for (int i = 0; i < 21; ++i) {
					session.MasterPlayerName[i] = hostHouse->UIName[i];
					if (hostHouse->UIName[i] == 0) {
						break;
					}
				}
				session.MasterPlayerID = host; // 0xA8E2AC
				if (session.Am_I_Master(nullptr)) {
					OwnerTalkClass::Instance.Send_Player_List(); // 0x6639D0
				}
			}
			// The window in which the leaving host's events are moved
			// (Execute_DoList): from this frame to the first multiple of 10
			// at least 10 frames past MaxAhead (unsigned division).
			session.unknown_30A0 = Unsorted::CurrentFrame; // 0xA8E2D8
			session.unknown_30A8 = host;                   // 0xA8E2E0
			session.unknown_3094 = -1;                     // 0xA8E2CC
			unsigned const until = static_cast<unsigned>(Game::Network::MaxAhead) + 10u
				+ static_cast<unsigned>(Unsorted::CurrentFrame);
			session.unknown_30A4 = static_cast<int>(until / 10u * 10u); // 0xA8E2DC
		}
		session.ChoosingHost = false;
		return;
	}
	case EventType::FallbackHost:
		// "Received FALLBACKHOST event" (0x820D60) to the compiled-out log.
		SessionClass::Instance.unknown_3094 = FallbackHost.FallbackHost; // 0xA8E2CC
		return;
	case EventType::AddressChange: {
		// The player's new address: no network number, the four bytes of
		// the event and two zero bytes as the node, port 0 (0x53ECE0).
		int const player = AddressChange.PlayerID; // +0x07, sign extended
		unsigned char const network[4] = {};
		unsigned char bytes[6] = {};
		unsigned const sent = AddressChange.Address; // +0x08
		std::memcpy(bytes, &sent, 4);
		IPXAddressClass const address(network, bytes, 0);
		// Two compiled-out log lines (0x820D30; the address, AsString).
		IPXManagerClass::Instance.Set_Connection_Address(player, &address); // 0x542280
		OwnerTalkClass::Instance.Set_Address(player, &address);              // 0x664240
		for (int i = 0; i < NodeNameType::Array.Count; ++i) {
			NodeNameType * const node = NodeNameType::Array.Items[i];
			if (node->HouseIndex == player) {
				// Twelve bytes copied in the executable: the ten of the
				// address and two of the stack behind it; those two are
				// left as they are here.
				std::memcpy(node->Address, address.NetworkNumber, sizeof(address.NetworkNumber)); // +0x28
				std::memcpy(node->Address + 4, address.NodeAddress, sizeof(address.NodeAddress));
				return;
			}
		}
		return;
	}
	case EventType::PlanConnect:
	case EventType::PlanCommit:
	case EventType::PlanNodeDelete:
		Planning::ExecuteEvent(this); // 0x637E00
		return;
	case EventType::AllCheer:
		if (Has_House(house)) {
			house->Cheer(); // 0x50C8C0
		}
		return;
	default:
		// Empty and the kinds 0x19, 0x1A, 0x1C, 0x25 and 0x26, and any kind
		// beyond 0x2E (the jump table covers 1 to 0x2E): nothing.
		return;
	}
}

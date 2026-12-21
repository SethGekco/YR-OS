// HouseClass: alliances, the "all to hunt" order and the other house-wide
// orders the map actions give.

#include "house/houseclass.h"

#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "layer/logicclass.h"
#include "library/beta4.h"
#include "library/delta6.h"
#include "library/alpha3.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "pending/seams_execute.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "target/targetclass.h"
#include "team/teamclass.h"
#include "temporal/temporalclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>

int & HouseClass::MuteSWLaunches = SessionClass::Instance.MultiplayerObserver; // 0xA8B538 (+0x300)

namespace {

// The source file the functions name to the string table.
char const HouseSource[] = "D:\\ra2mdpost\\House.CPP"; // 0x824724

// swprintf 0x7CA564 into the 160-byte (80-character) stack buffer both
// alliance messages use, unbounded: two 20-character house names and the
// table's text can run past the buffer, on over the rest of the caller's
// frame (an overrun C++ cannot reproduce), and the message gets the whole
// line. The default buffer holds the longest line (LineRoom characters),
// so the message shows it whole as the executable's does; the fixes cut it
// at 79 characters (FIX HouseWarLineBound, see MakeEnemy, and FIX
// HouseAllyLineBound, see MakeAlly).
constexpr std::size_t LineRoom = Fixes::Enabled ? 80 : 0x400;

void Format_Line(WideChar (&line)[LineRoom], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(line, LineRoom, format, args);
	va_end(args);
}

// The message both functions put into the message list: the house's colour,
// style 0x4046, shown for the rules' MessageDelay minutes (x 900 frames,
// chopped).
void Announce(HouseClass const * house, WideChar const * line)
{
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
	MessageListClass::Instance.AddMessage(nullptr, 0, line, house->Type->ColorSchemeIndex, 0x4046, timeout, false); // 0xA8BC60; type +0xC0
}

// The cell of a position in leptons, each part divided by 256 toward zero.
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

} // namespace

// gamemd 0x4F9F90 HouseClass::MakeEnemy(HouseClass*, bool)
void HouseClass::MakeEnemy(HouseClass * other, bool announce)
{
	bool mutual = false;
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		// A country that takes no part in a multiplayer game keeps its
		// alliances.
		if (other->Type->MultiplayPassive || Type->MultiplayPassive) { // +0x34; +0x1A6
			return;
		}
	}
	DisplayClass::Instance.RemoveAllSight(false, false); // 0x4ADEE0 on 0x87F7E8
	UpdateAngerNodes(1, other);
	if (IsAlliedWith(other)) { // inlined 0x4F9A50, null test included
		Allies &= ~(1u << (other->ArrayIndex & 0x1F)); // +0x5788
		if (Unsorted::ScenarioInit != 0) { // 0xA8E7AC
			// Quirk kept: the mask here is "the bit is zero" (neg / sbb /
			// inc: a logical not where a bitwise one was meant), and a bit
			// is never zero: the whole word is cleared.
			AltAllies &= ((1u << (other->ArrayIndex & 0x1F)) == 0) ? 1u : 0u; // +0x1D8
		}
		AdjustThreats();
		if (other->IsAlliedWith(this)) {
			mutual = true;
			other->Allies &= ~(1u << (ArrayIndex & 0x1F));
			if (Unsorted::ScenarioInit != 0) {
				// Quirk kept: this house's own bit in its own word, not
				// the other house's word.
				AltAllies &= ~(1u << (ArrayIndex & 0x1F));
			}
			other->AdjustThreats();
			// Quirk kept: the other house grows angry at itself.
			other->UpdateAngerNodes(1, other);
		}
		if (SessionClass::Instance.GameMode != 0 && Unsorted::ScenarioInit == 0 && IsHumanPlayer) { // +0x1EC
			// FIX HouseWarLineBound: the executable formats the line into
			// its 80-character stack buffer unbounded (long house names and
			// table text run on over its frame); this cuts it at 79
			// characters (LineRoom).
			WideChar line[LineRoom];
			Format_Line(line, StringTable::LoadString("TXT_AT_WAR", nullptr, HouseSource, 0xD98), UIName, other->UIName); // 0x82481C; +0x1602A
			Announce(this, line);
			MapClass::Instance.RedrawSidebar(0);
			if (announce && mutual) {
				bool speak;
				if (SessionClass::Instance.GameMode == 0) {
					// Unreachable (the mode was just tested), kept.
					speak = IsHumanPlayer || IsInPlayerControl || other->IsHumanPlayer || other->IsInPlayerControl; // +0x1ED
				} else {
					speak = this == CurrentPlayer || other == CurrentPlayer; // 0xA83D4C
				}
				if (speak) {
					VoxClass::Play("EVA_AllianceBroken", -1, -1); // 0x824808
				}
			}
		}
	}
	DisplayClass::Instance.UpdateAllSight(false, false); // 0x4ADCD0
}

// gamemd 0x501640 HouseClass::AllyAIHouses()
void HouseClass::AllyAIHouses()
{
	// The rules' flag is read before the game mode is asked.
	bool const alliesAllowed = RulesClass::Instance->AlliesAllowed; // +0x14B5
	MPGameModeClass * const mode = SessionClass::Instance.MPGameMode; // 0xA8B23C
	if (!((mode != nullptr && mode->vt_entry_04()) || alliesAllowed)) { // slot 1
		return;
	}
	if (ScenarioClass::Instance->TeamsPresent) { // +0x11E0
		return;
	}
	// The count is read again after every step, as the original does.
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238
		HouseClass * const computer = ArrayItems[i]; // 0xA8022C
		if (computer == nullptr || computer->Defeated) { // +0x1F5
			continue;
		}
		if (computer->IsControlledByHuman()) { // inlined 0x50B730
			continue;
		}
		computer->IsParanoid = true; // +0x24A
		for (int j = 0; j < ArrayCount; ++j) {
			HouseClass * const house = ArrayItems[j];
			if (house == nullptr || house->Defeated) {
				continue;
			}
			if (house->IsControlledByHuman()) {
				computer->MakeEnemy(house, false);
			} else {
				computer->MakeAlly(house, false);
			}
		}
	}
}

// gamemd 0x4F9B70 HouseClass::MakeAlly(HouseClass*, bool)
void HouseClass::MakeAlly(HouseClass * other, bool announce)
{
	if (!CanAlly(other)) { // 0x501540
		return;
	}
	DisplayClass::Instance.RemoveAllSight(false, false);
	Allies |= 1u << (other->ArrayIndex & 0x1F); // +0x5788
	AdjustThreats();
	// The anger at the new ally is taken back.
	for (int i = 0; i < AngerNodes.Count; ++i) { // +0x5614
		if (AngerNodes.Items[i].House == other) { // +0x5608
			UpdateAngerNodes(-AngerNodes.Items[i].AngerLevel, other);
			break;
		}
	}
	if (EnemyHouseIndex == other->ArrayIndex) { // +0x5600
		EnemyHouseIndex = -1;
	}
	if (Unsorted::ScenarioInit != 0) {
		AltAllies |= 1u << (other->ArrayIndex & 0x1F); // +0x1D8
	}
	// While a scenario is being set up only the cooperative campaign
	// (mode 4) goes on.
	if (SessionClass::Instance.GameMode == 4 || Unsorted::ScenarioInit == 0) {
		if (IsControlledByHuman() && RulesClass::Instance->Paranoid && !other->Type->MultiplayPassive // +0x17E0; +0x1A6
			&& SessionClass::Instance.GameMode != 0) {
			AllyAIHouses();
		}
		// Whatever of this house's aims at the new ally, or at an ally of
		// it, lets go. The list's count is read again after every step.
		for (int i = 0; i < LogicClass::Instance.Count; ++i) { // 0x87F788
			ObjectClass * const object = LogicClass::Instance.Items[i]; // 0x87F77C
			if (object == nullptr || AbstractClass::AsTechno(object) == nullptr) { // 0x40DD70
				continue;
			}
			if (object->InLimbo || object->GetOwningHouseIndex() != ArrayIndex) { // +0x81; slot 14
				continue;
			}
			TechnoClass * const techno = static_cast<TechnoClass *>(object);
			TargetClass const target(techno->Target); // +0x2B4
			if (target.m_RTTI == 0 || target.As_Techno() == nullptr) {
				continue;
			}
			TechnoClass * const aimedAt = target.As_Techno(); // asked twice
			if (aimedAt == nullptr) {
				continue;
			}
			HouseClass * const owner = aimedAt->GetOwningHouse(); // slot 15
			if (owner == nullptr) {
				continue;
			}
			if (owner == this || IsAlliedWith(owner->ArrayIndex)) {
				techno->SetTarget(nullptr); // slot 242
			}
		}
		if (IsControlledByHuman() && SessionClass::Instance.GameMode != 0 && !other->Type->MultiplayPassive) {
			// FIX HouseAllyLineBound: the executable formats the line into
			// its 80-character stack buffer unbounded (long house names and
			// table text run on over its frame); this cuts it at 79
			// characters (LineRoom).
			WideChar line[LineRoom];
			Format_Line(line, StringTable::LoadString("TXT_HAS_ALLIED", nullptr, HouseSource, 0xD1D), UIName, other->UIName); // 0x8247F8
			Announce(this, line);
			if (announce) {
				char const * voice = nullptr;
				if (other->IsAlliedWith(this)) {
					// The alliance is mutual now.
					if (MuteSWLaunches == 0) { // 0xA8B538
						HouseClass const * const player = CurrentPlayer; // 0xA83D4C
						bool present = true;
						if constexpr (Fixes::Enabled) {
							// FIX HouseAllyVoiceNoPlayer: the executable asks
							// the player's house without a null test (a read
							// through null without one: a fault); this
							// counts no player as not allied.
							present = player != nullptr;
						}
						bool const ours = present && player->IsAlliedWith(other) && player->IsAlliedWith(this);
						voice = ours ? "EVA_AllianceFormed" : "EVA_EnemyAllianceFormed"; // 0x8247E4, 0x8247CC
					}
				} else if (SessionClass::Instance.GameMode == 0) {
					// Unreachable (the mode was just tested), kept.
					if (IsHumanPlayer || IsInPlayerControl) {
						voice = "EVA_RequestingAlliance"; // 0x8247B4
					} else if (other->IsHumanPlayer || other->IsInPlayerControl) {
						voice = "EVA_AllianceRequested"; // 0x82479C
					}
				} else if (this == CurrentPlayer) {
					voice = "EVA_RequestingAlliance";
				} else if (other == CurrentPlayer) {
					voice = "EVA_AllianceRequested";
				}
				if (voice != nullptr) {
					VoxClass::Play(voice, -1, -1);
				}
			}
		}
		MapClass::Instance.RedrawSidebar(0);
	}
	DisplayClass::Instance.UpdateAllSight(false, false);
}

// gamemd 0x501400 HouseClass::All_To_Hunt()
long OPENYR_SYSTEM_CALL HouseClass::All_To_Hunt()
{
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (techno->Owner != this || !techno->IsOnMap || techno->InLimbo) { // +0x21C, +0x74, +0x81
			continue;
		}
		// An Insignificant thing a unit holds under mind control dies when
		// its house is the computer's.
		if (techno->MindControlledByAUnit && techno->GetTechnoType()->Insignificant && !IsHumanPlayer) { // +0x2C4; slot 33, +0x232; +0x1EC
			int damage = techno->GetTechnoType()->Strength; // +0xA0
			techno->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; rules +0xFA8
			continue;
		}
		if ((techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) { // +0x14 bit 4
			// A building with occupants (slot 258) sends them out to hunt.
			if (techno->WhatAmI() == AbstractType::Building && techno->GetOccupantCount() > 0) { // slot 11; +0x408
				static_cast<BuildingClass *>(techno)->EjectOccupants(true, false); // 0x457DE0
			}
		} else {
			FootClass * const foot = static_cast<FootClass *>(techno);
			if (foot->Team != nullptr) { // +0x5D4
				foot->Team->LiberateMember(foot, -1, false); // 0x6EA870
			}
			foot->QueueMission(Mission::Hunt, false); // slot 122; 0xF
		}
	}
	AllToHunt = true; // +0x249 (+0x225 from the interface pointer)
	return 0;
}

// gamemd 0x4FC6D0 HouseClass::DestroyAll()
void HouseClass::DestroyAll()
{
	TechnoClass * previous = nullptr;
	for (int i = 0; i < TechnoClass::Array.Count;) { // 0xA8EC88
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		HouseClass * const original = techno->GetOriginalOwner(); // 0x70F820
		bool spared = false;
		if (original != techno->Owner) { // +0x21C
			// Held by another house: it is spared when it is not this
			// house's, or when its controller's capture manager gives it
			// away (0x472330, SetOriginalOwnerToCivilian). The manager
			// pointer is passed unchecked, as the original does.
			if (original != this) {
				spared = true;
			} else if (techno->MindControlledBy != nullptr // +0x2C0
				&& techno->MindControlledBy->CaptureManager->SetOriginalOwnerToCivilian(techno)) { // +0x2BC; 0x472330
				spared = true;
			}
		}
		if (spared || original != this || techno == previous) {
			++i;
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma6 ReturnStructures= (Ares 0.6): a building first
			// owned by a MultiplayPassive house goes back to it; the walk
			// then spares it.
			if (Library::Gamma6::Return_Building(techno, this)) {
				continue;
			}
			// LIBRARY Beta4 fix 56 (NPatch Extended): to the civilians.
			HouseClass * const civilians = Library::Beta4::Neutral_Owner(techno, this);
			if (civilians != nullptr) {
				Library::Beta4::Give_Building(techno, civilians);
				continue;
			}
		}
		// Its own health as damage; the walk stays on the index (the
		// object is expected to leave the list) and moves on only when
		// the same object comes up again.
		int damage = techno->Health; // +0x6C
		if (techno->TemporalTargetingMe != nullptr) { // +0x278
			techno->TemporalTargetingMe->JustLetGo(); // 0x71AD40
		}
		techno->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91
		previous = techno;
	}
}

// gamemd 0x50D6D0 HouseClass::ChronoWarpForcesTo(CellStruct) (?)
void HouseClass::ChronoWarpForcesTo(CellStruct cell)
{
	if (cell.X == 0 && cell.Y == 0) { // the zero cell at 0xA8EF98
		return;
	}
	// The place in the spread table goes on from one object to the next:
	// every refused cell and every warp that worked steps it. Entries 0 to
	// 0x15E are used; past them the whole walk ends.
	int spread = 0;
	for (int i = FootClass::Array.Count - 1; i >= 0; --i) { // 0x8B3DD0
		FootClass * const foot = FootClass::Array.Items[i]; // 0x8B3DC4
		CellStruct candidate{static_cast<short>(cell.X + Unsorted::CellSpreadTable[spread].X), // 0xABD490
			static_cast<short>(cell.Y + Unsorted::CellSpreadTable[spread].Y)};
		if (foot->Owner != this) { // +0x21C
			continue;
		}
		AbstractType const kind = foot->WhatAmI(); // slot 11
		if ((kind != AbstractType::Unit && kind != AbstractType::Infantry) || foot->Transporter != nullptr) { // +0x11C
			continue;
		}
		// The first cell from here on the object may enter (slot 107).
		while (foot->IsCellOccupied(MapClass::Instance.GetCellAt(candidate), static_cast<FacingType>(-1), -1, nullptr, true) != 0) {
			++spread;
			if (spread > 0x15E) {
				return;
			}
			candidate = CellStruct{static_cast<short>(cell.X + Unsorted::CellSpreadTable[spread].X),
				static_cast<short>(cell.Y + Unsorted::CellSpreadTable[spread].Y)};
		}
		CellClass * const place = MapClass::Instance.GetCellAt(candidate); // 0x5657A0
		CoordStruct centre;
		place->GetCoords(&centre); // slot 18
		bool warped;
		if (kind == AbstractType::Unit) {
			// FootClass slot 322 (+0x508), ChronoWarpTo: 0x4DF7F0 for a
			// vehicle.
			warped = foot->ChronoWarpTo(centre);
		} else {
			// Infantry stands on a free spot of the cell (0x481180); its
			// own slot 322 body is 0x522FE0.
			CoordStruct spot;
			MapClass::Instance.GetCellAt(candidate)->FindInfantrySubposition(&spot, centre, false, false, false);
			warped = foot->ChronoWarpTo(spot); // slot 322
		}
		if (warped) {
			++spread;
			if (spread > 0x15E) {
				return;
			}
		}
	}
}

// gamemd 0x50DB00 HouseClass::UpdateEdgeFromBase(BuildingClass *) (?)
int HouseClass::UpdateEdgeFromBase(BuildingClass * building)
{
	// "No position" is the zero CoordStruct at 0xA8EFF8.
	auto const unset = [](CoordStruct const & coords) { return coords.X == 0 && coords.Y == 0 && coords.Z == 0; };
	CoordStruct place{0, 0, 0};
	if (building != nullptr && building->IsPrimaryFactory && building->Type->Factory == AbstractType::BuildingType) { // +0x3D3; +0x520, +0xEB8 == 7
		building->GetCoords(&place); // slot 18
	} else if (OwnedBuildings != 0) { // +0x2F0
		// The primary construction yard, else the last construction yard
		// on the map, else the first building on it.
		CoordStruct first{0, 0, 0};
		for (int i = 0; i < Buildings.Count; ++i) { // +0x78
			BuildingClass * const owned = Buildings.Items[i]; // +0x6C
			if (owned == nullptr || owned->InLimbo) { // +0x81
				continue;
			}
			if (!owned->Type->ConstructionYard) { // +0x16B9
				if (unset(first)) {
					owned->GetCoords(&first);
				}
			} else {
				owned->GetCoords(&place);
				if (owned->IsPrimaryFactory) {
					break;
				}
			}
		}
		if (unset(place)) {
			place = first;
		}
	}
	if (unset(place)) {
		return GetEdge(); // the stored edge, clamped to 0..3
	}

	// The nearest of the four edge midpoints of the visible map, each
	// distance the game's square root of the squared cell distance,
	// truncated; on a tie north, east, south win in that order.
	CellStruct const cell = MapClass::Instance.GetTargetCell(Point2D{place.X, place.Y})->MapCoords; // 0x565730; +0x24
	int const width = MapClass::Instance.VisibleRect.Width;   // 0x87F8EC
	int const height = MapClass::Instance.VisibleRect.Height; // 0x87F8F0
	auto const distance = [&cell](int x, int y) {
		Point2D const visible{x, y};
		Point2D edge;
		MapClass::Instance.GetCellFromVisibleCoords(&edge, &visible); // 0x5654A0
		int const dx = cell.X - edge.X;
		int const dy = cell.Y - edge.Y;
		return FPU::Ftol(Math::sqrt(static_cast<double>(dy) * static_cast<double>(dy)
			+ static_cast<double>(dx) * static_cast<double>(dx))); // 0x4CAC40
	};
	int const north = distance(width / 2, 1);
	int const east = distance(width, height);
	int const south = distance(width / 2, height * 2);
	int const west = distance(0, height);
	if (east < north || south < north || west < north) {
		if (south < east || west < east) {
			Edge = west < south ? 3 : 2; // +0x577C
		} else {
			Edge = 1;
		}
	} else {
		Edge = 0;
	}
	return GetEdge();
}

namespace {

// The rules' per-difficulty base defence count of a side (0 Allied,
// 1 Soviet, 2 Third); any other side plans no defence gap.
int BaseDefenseCountOf(RulesClass const * rules, int side, int difficulty)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 FourthBaseDefenseCounts (1.06): the fourth side's
		// (gamemd's: none); Beta3 (NPatch AE) any side's own section's;
		// Gamma1 (Ares 0.1) any side's own AI.BaseDefenseCounts=.
		if (Library::Alpha3::Fourth_Counts_Answer(side)) {
			return Library::Alpha3::Fourth_Base_Defense_Count(side, difficulty);
		}
	}
	switch (side) {
	case 0:
		return rules->AlliedBaseDefenseCounts.Items[difficulty]; // +0xD84
	case 1:
		return rules->SovietBaseDefenseCounts.Items[difficulty]; // +0xDA0
	case 2:
		return rules->ThirdBaseDefenseCounts.Items[difficulty];  // +0xDBC
	default:
		return 0;
	}
}

// The gap the plan leaves for a base defence: the word -1 among the types.
BuildingTypeClass * const DefenseGap = reinterpret_cast<BuildingTypeClass *>(static_cast<std::intptr_t>(-1));

// Puts `item` after the entry at `position`: AddItem's growth test,
// inlined, then the entries behind moved up one (memmove, 0x7CA090).
// Quirk kept: a full vector that cannot grow takes nothing. A position
// past the last entry has the item written past the new end, the end entry
// left stale (a word nobody wrote; the fix HouseBaseInsertPastEnd, noted
// in GenerateBaseNodes, puts the item at the end).
void InsertAfter(DynamicVectorClass<BuildingTypeClass *> & list, int position, BuildingTypeClass * item)
{
	if constexpr (Fixes::Enabled) {
		int const count = list.Count;
		if (!list.AddItem(item)) {
			return;
		}
		if (position < count - 1) {
			std::memmove(&list.Items[position + 2], &list.Items[position + 1],
				static_cast<std::size_t>(count - (position + 1)) * sizeof(BuildingTypeClass *));
			list.Items[position + 1] = item;
		}
	} else {
		list.InsertAfter(item, position); // the same steps, inlined
	}
}

} // namespace

// gamemd 0x510920 VectorClass<bool>::VectorClass(int, bool *)
template VectorClass<bool>::VectorClass(int, bool *);

// gamemd 0x5054B0 HouseClass::GenerateBaseNodes() (?)
void HouseClass::GenerateBaseNodes()
{
	int const side = Type->SideIndex; // +0x34, +0xBC
	Base.BaseNodes.Clear(); // +0x5704, slot 3
	// shl by cl: only the low five bits of the index count.
	int const country = HouseTypeClass::FindIndexOfName(Type->ParentCountry); // 0x5117D0, +0x98
	unsigned const parentBit = 1u << (static_cast<unsigned>(country) & 31u);

	// The building types the house could plan, each with a flag: placed
	// in the order yet.
	DynamicVectorClass<BuildingTypeClass *> candidates; // 0x5105A0; growth 10
	DynamicVectorClass<bool> placed;                    // 0x510920; growth 10
	for (int i = 0; i < BuildingTypeClass::Array.Count; ++i) { // 0xA83C6C, 0xA83C78
		BuildingTypeClass * const type = BuildingTypeClass::Array.Items[i];
		if ((type->OwnerFlags & parentBit) == 0) { // +0x6CC
			continue;
		}
		if (type->AIBasePlanningSide != Type->SideIndex && type->AIBasePlanningSide != -1) { // +0x6D0
			continue;
		}
		if (!type->AIBuildThis) { // +0x1705
			continue;
		}
		if (type->TechLevel > TechLevel) { // +0x634, +0x1D4
			continue;
		}
		unsigned const ownBit = 1u << (static_cast<unsigned>(Type->ArrayIndex) & 31u); // +0xB8
		if (type->RequiredHouses != 0xFFFFFFFFu && (type->RequiredHouses & ownBit) == 0) { // +0xDA0
			continue;
		}
		if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & ownBit) != 0) { // +0xDA4
			continue;
		}
		// A superweapon building the game options may switch off is left
		// out unless superweapons are allowed or the rules list it under
		// BuildTech (the house's super of that type, unchecked).
		// LIBRARY Gamma6 (Ares 0.8): campaigns keep their super weapons.
		if (!(Library::Points ? Library::Gamma6::Super_Weapons_Allowed() || Library::Beta4::Campaign_Super_Weapons() : Unsorted::SWAllowed) && type->SuperWeapon != -1) { // 0xA8B263, +0x16F0
			bool tech = false;
			for (int t = 0; t < RulesClass::Instance->BuildTech.Count; ++t) { // +0x920, +0x92C
				if (RulesClass::Instance->BuildTech.Items[t] == type) {
					tech = true;
					break;
				}
			}
			if (!tech && Supers.Items[type->SuperWeapon]->Type->DisableableFromShell) { // +0x258, +0x28, +0xE7
				continue;
			}
		}
		candidates.AddItem(type);
		placed.AddItem(false);
	}
	int const count = candidates.Count;
	int remaining = count;

	// The order: the construction yard (when it is a candidate), the
	// power plant (always, even none), ...
	DynamicVectorClass<BuildingTypeClass *> order; // growth 10
	BuildingTypeClass * const yard = FirstBuildableFromArray(RulesClass::Instance->BuildConst); // +0x8AC
	for (int i = 0; i < count; ++i) {
		if (candidates.Items[i] == yard) {
			placed.Items[i] = true;
			order.AddItem(yard);
			break;
		}
	}
	order.AddItem(FirstBuildableFromArray(RulesClass::Instance->BuildPower)); // +0x8C8
	// ... with the barracks moved to the first candidate's place and the
	// war factory to the second's (each swapped with what was there; the
	// one swapped in is not placed).
	BuildingTypeClass * const barracks = FirstBuildableFromArray(RulesClass::Instance->BuildBarracks); // +0x900
	for (int i = 0; i < candidates.Count; ++i) {
		if (candidates.Items[i] == barracks) {
			BuildingTypeClass * const first = candidates.Items[0];
			candidates.Items[0] = barracks;
			placed.Items[i] = placed.Items[0];
			placed.Items[0] = false;
			candidates.Items[i] = first;
			break;
		}
	}
	BuildingTypeClass * const factory = FirstBuildableFromArray(RulesClass::Instance->BuildWeapons); // +0x938
	for (int i = 0; i < candidates.Count; ++i) {
		if (candidates.Items[i] == factory) {
			BuildingTypeClass * const second = candidates.Items[1];
			candidates.Items[1] = factory;
			placed.Items[i] = placed.Items[1];
			placed.Items[1] = false;
			candidates.Items[i] = second;
			break;
		}
	}

	// Then in passes: each unplaced candidate whose prerequisites the
	// order so far (as it stood when the pass began) gives joins it; a
	// pass that places none places the last unplaced GAPLUG (the only
	// kind remembered), or ends the planning. One fewer than the
	// candidates are placed this way at most.
	remaining = remaining - 1;
	while (remaining > 0) {
		bool progress = false;
		int last = -1;
		int const known = order.Count;
		if (count < 1) {
			break;
		}
		for (int i = 0; i < count; ++i) {
			if (placed.Items[i]) {
				continue;
			}
			BuildingTypeClass * const type = candidates.Items[i];
			if (Game_stricmp(type->ID, "GAPLUG") == 0) { // 0x7C8D20, 0x824EB8
				last = i;
				continue;
			}
			if (AllPrerequisitesAvailable(type, order, known)) { // 0x505360
				placed.Items[i] = true;
				order.AddItem(type);
				progress = true;
				--remaining;
			}
		}
		if (!progress) {
			if (last == -1) {
				break;
			}
			placed.Items[last] = true;
			order.AddItem(candidates.Items[last]);
			--remaining;
		}
	}

	// Extra refineries after the first one in the order (not the last
	// entry), each at a random place behind it: AIExtraRefineries for a
	// country that can build one of the HarvesterUnit types, else
	// AISlaveMinerNumber less one.
	BuildingTypeClass * const refinery = FirstBuildableFromArray(RulesClass::Instance->BuildRefinery); // +0x8E4
	int const parentAgain = HouseTypeClass::FindIndexOfName(Type->ParentCountry);
	unsigned const harvesterBit = 1u << (static_cast<unsigned>(parentAgain) & 31u);
	bool harvester = false;
	DynamicVectorClass<UnitTypeClass *> const & harvesters = RulesClass::Instance->HarvesterUnit; // +0xB3C
	for (int i = 0; i < harvesters.Count; ++i) {
		if ((harvesters.Items[i]->OwnerFlags & harvesterBit) != 0) {
			// The entry is tested for null after it was read.
			harvester = harvesters.Items[i] != nullptr;
			break;
		}
	}
	int extra = harvester ? RulesClass::Instance->AIExtraRefineries.Items[AIDifficulty] // +0x1378, +0x184
						  : RulesClass::Instance->AISlaveMinerNumber.Items[AIDifficulty] - 1; // +0x1340
	for (int at = 0; at < order.Count - 1; ++at) {
		if (order.Items[at] == refinery) {
			for (; extra > 0; --extra) {
				int const position = ScenarioClass::Instance->Random.RandomRanged(at, order.Count - 1); // 0x65C7E0
				InsertAfter(order, position, refinery);
			}
			break;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 AIBuildCounts=, AIExtraCounts= (Ares 0.D, 0.Dp1).
		Library::Gamma9::Add_Build_Counts(this, order);
		// LIBRARY Beta4 AIBasePlanningCount= (NPatch Extended),
		// AIPlanningCount= (NPSE 2.0).
		Library::Beta4::Add_Planning_Counts(this, order);
	}

	// The plan: the order copied, then the defence gaps of the house's side
	// (AlliedBaseDefenseCounts, SovietBaseDefenseCounts or
	// ThirdBaseDefenseCounts for side 0, 1, 2; none for another) each
	// after a random entry from the fourth on.
	DynamicVectorClass<BuildingTypeClass *> plan; // growth 10
	// The first three are copied whatever the order's count.
	// FIX HouseBaseOrderFirstThree: the executable copies the order's
	// first three words even when it holds fewer (words past its end, never
	// written, or through null storage); this copies only those within it.
	int const first = Fixes::Enabled && order.Count < 3 ? order.Count : 3;
	for (int i = 0; i < first; ++i) {
		plan.AddItem(order.Items[i]);
	}
	for (int i = 3; i < order.Count; ++i) {
		plan.AddItem(order.Items[i]);
	}
	int gaps = BaseDefenseCountOf(RulesClass::Instance, side, AIDifficulty);
	for (; gaps > 0; --gaps) {
		int const position = ScenarioClass::Instance->Random.RandomRanged(3, plan.Count - 1);
		// FIX HouseBaseInsertPastEnd: for a plan of fewer than four entries
		// the executable writes the gap past the new end (beyond the
		// storage when it is full) and counts the end entry, a word nobody
		// wrote; this puts the gap at the end.
		InsertAfter(plan, position, DefenseGap);
	}

	// One node each: a gap (-1 .. -4) as itself, a type by its index, no
	// cell, not placed, no attempts.
	for (int i = 0; i < plan.Count; ++i) {
		BuildingTypeClass * const entry = plan.Items[i];
		int index;
		if (entry == DefenseGap) {
			index = -1;
		} else if (Fixes::Enabled && entry == nullptr) {
			// FIX HouseBaseNodeNullType: the executable reads the index
			// (+0xDF8) of a null entry (no power plant buildable) and
			// faults; this gives the entry no node.
			continue;
		} else {
			index = entry->ArrayIndex; // +0xDF8
		}
		Base.BaseNodes.AddItem(BaseNodeClass{index, CellStruct{0, 0}, false, 0});
	}
}

// gamemd 0x50C210 HouseClass::RestartBaseAtConYard() (?)
void HouseClass::RestartBaseAtConYard()
{
	for (int i = Buildings.Count - 1; i >= 0; --i) { // +0x78
		BuildingClass * const building = Buildings.Items[i]; // +0x6C
		// The last building of one of the rules' BuildConst types decides:
		// one in limbo is passed over.
		bool listed = false;
		for (int k = 0; k < RulesClass::Instance->BuildConst.Count; ++k) { // +0x8BC
			if (RulesClass::Instance->BuildConst.Items[k] == building->Type) { // +0x8B0; +0x520
				listed = true;
				break;
			}
		}
		if (!listed || building->InLimbo) { // +0x81
			continue;
		}
		// LIBRARY Delta6 [AI] AIBiasSpawnCell= (Phobos 0.5): the yard
		// nearest the house's start position.
		BuildingClass * const yard = Library::Points ? Library::Delta6::Base_Yard(this, building) : building;
		CellStruct const cell = CellOf(yard->Location); // +0x9C
		BaseSpawnCell = cell; // +0x5490
		if (!IsControlledByHuman() && SessionClass::Instance.GameMode != 0) {
			AllyAIHouses();
		}
		// A base plan is made when there is none, as in a running game
		// (Unsorted::ScenarioInit is cleared for the call).
		int const saved = Unsorted::ScenarioInit; // 0xA8E7AC
		if (Base.BaseNodes.Count == 0) { // +0x5714
			Unsorted::ScenarioInit = 0;
			GenerateBaseNodes(); // 0x5054B0
		}
		Unsorted::ScenarioInit = saved;
		// The plan's first node moves to the yard: written through the
		// list's pointer whatever it holds (+0x5708; into storage past the
		// count too).
		bool write = true;
		if constexpr (Fixes::Enabled) {
			// FIX HouseRestartBaseNoNodes: the executable writes the first
			// node's cell through the list's pointer unchecked (through
			// null for a list without storage: a fault); this leaves such
			// a list alone.
			write = Base.BaseNodes.Items != nullptr && Base.BaseNodes.Capacity > 0;
		}
		if (write) {
			Base.BaseNodes.Items[0].MapCoords = cell; // +0x04 of the node
		}
		Base.Center = cell; // +0x5750
		return;
	}
}

#include "trigger/tagclass.h"

namespace {

// DynamicVectorClass::Remove in line, or through the vector's own member
// (0x45AE10): the first entry equal to `item` (slot 4) leaves.
template<class T>
void RemoveFirst(DynamicVectorClass<T> & vector, T item)
{
	int const index = vector.FindItemIndex(item); // slot 4
	if (index != -1) {
		vector.RemoveItem(index);
	}
}

} // namespace

// gamemd 0x4FB9B0 HouseClass::PointerExpired(AbstractClass *, bool)
void HouseClass::PointerExpired(AbstractClass * object, bool removed)
{
	if (ToCapture == object) { // +0x54E0
		ToCapture = nullptr;
	}
	if (TagClass * const tag = dynamic_cast<TagClass *>(object)) { // 0x7CAAE4
		RemoveFirst(RelatedTags, tag); // +0x38
	}
	if (object->WhatAmI() == AbstractType::Building && removed) { // slot 11
		BuildingClass * const building = static_cast<BuildingClass *>(object);
		RemoveFirst(ConYards, building);                  // +0x50
		RemoveFirst(UnitRepairStations, building);        // +0x80
		RemoveFirst(Grinders, building);                  // +0x98
		RemoveFirst(Absorbers, building);                 // +0xB0
		RemoveFirst(Bunkers, building);                   // +0xC8
		RemoveFirst(Occupiables, building);               // +0xE0
		RemoveFirst(CloningVats, building);               // +0xF8
		RemoveFirst(SecretLabs, building);                // +0x110
		RemoveFirst(PsychicDetectionBuildings, building); // +0x128
		RemoveFirst(FactoryPlants, building);             // +0x140
		RemoveFirst(Buildings, building);                 // +0x68
		CalculateCostMultipliers(); // 0x50BF60
	}
	for (WaypointPathClass *& path : PlanningPaths) { // +0x210
		if (static_cast<void *>(path) == static_cast<void *>(object)) { // the addresses compared
			path = nullptr;
		}
	}
	FactoryClass ** const primaries[] = {
		&Primary_ForAircraft, &Primary_ForInfantry, &Primary_ForVehicles, &Primary_ForShips, // +0x53AC..
		&Primary_ForBuildings, &Primary_Unused1, &Primary_Unused2, &Primary_Unused3, &Primary_ForDefenses, // ..+0x53CC
	};
	for (FactoryClass ** const primary : primaries) {
		if (static_cast<void *>(*primary) == static_cast<void *>(object)) {
			*primary = nullptr;
		}
	}
}

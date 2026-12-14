// HouseClass: the IHouse power answers and the AI's task-force, base-plan,
// superweapon and production helpers (wave 12b, middle range).

#include "house/houseclass.h"

#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "library/gamma12.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"

// The two IHouse entries are reached through the interface at +0x24: the
// executable reads +0x5380 and +0x5384 from it, the house's +0x53A4 and
// +0x53A8.
// gamemd 0x4F6A00 HouseClass::Power_Output() const
long OPENYR_SYSTEM_CALL HouseClass::Power_Output() const
{
	return PowerOutput; // +0x53A4
}

// gamemd 0x4F6A10 HouseClass::Power_Drain() const
long OPENYR_SYSTEM_CALL HouseClass::Power_Drain() const
{
	return PowerDrain; // +0x53A8
}

// gamemd 0x509610 HouseClass::CanFillTaskForce(TeamTypeClass *)
bool HouseClass::CanFillTaskForce(TeamTypeClass * type) const
{
	if (type == nullptr || type->TaskForce == nullptr) { // +0xE4
		return false;
	}
	// The count is read anew after every entry.
	for (int i = 0; i < type->TaskForce->CountEntries; ++i) { // +0x9C
		TechnoTypeClass * const entry = type->TaskForce->Entries[i].Type; // +0xA4 + 8i + 4
		if (entry != nullptr
			&& entry->FindFactory(true, true, false, this) != nullptr) { // slot 37
			continue;
		}
		// No factory (or no type): a foot of the house must be recruited,
		// and only in the campaign. A null type is compared as it is.
		if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
			return false;
		}
		bool found = false;
		for (int index = FootClass::Array.Count - 1; index >= 0; --index) {
			FootClass * const foot = FootClass::Array.Items[index];
			if (foot->Owner == this && foot->GetTechnoType() == entry // +0x21C, slot 33
				&& type->CanRecruitUnit(foot, const_cast<HouseClass *>(this))) { // 0x6F1E20
				found = true;
				break;
			}
		}
		if (!found) {
			return false;
		}
	}
	return true;
}

namespace {

bool IsZeroCell(CellStruct const & cell)
{
	// CellStruct's operator== 0x50E470 against the zero cell at 0xA8EF98.
	return cell.X == 0 && cell.Y == 0;
}

} // namespace

// gamemd 0x4FAE50 HouseClass::Fire_SW(int, const CellStruct&)
bool HouseClass::Fire_SW(int index, CellStruct const & cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 (Ares 0.9): the AI's requirements and extras.
		if (Library::Gamma7::AI_Refuses(this, index, cell)) {
			return false;
		}
		// LIBRARY Gamma12 SW.UseAITargeting= (Ares 3.0): the aim only noted.
		if (Library::Gamma12::Aim_Taken(this, cell)) {
			return false;
		}
	}
	// The weapon is read from Supers unchecked, as the original.
	SuperClass * const super = Supers.Items[index]; // +0x258
	SuperClass * dependent = nullptr;
	if (super->Type->PostClick) { // +0x28, +0xEE
		bool chosen = false;
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 (Ares 0.2): the chronosphere aimed first, not
			// PreDependent=.
			chosen = Library::Gamma2::Pre_Dependent(this, dependent);
		}
		if (chosen) {
		} else {
			dependent = Supers.Items[super->Type->PreDependent]; // +0xF0
		}
		if (dependent != nullptr) {
			super->ChronoMapCoords = dependent->ChronoMapCoords; // +0x62
		}
	}
	bool held = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.8): the houses defend only against a
		// weapon launched.
		int const launches = Library::Gamma6::Launches();
		super->ClickFire(this == CurrentPlayer, cell);
		held = !Library::Gamma6::Defend_After(launches);
	} else {
		super->ClickFire(this == CurrentPlayer, cell); // 0x6CB920, its answer unused
	}
	// The type is asked again after the launch.
	if (super->Type->PostClick && dependent != nullptr) {
		dependent->SetReadiness(false);                       // 0x6CB820
		dependent->StopPreclickAnim(this == CurrentPlayer);   // 0x6CB830
	}
	if (held) {
	} else {
		for (int i = ArrayCount - 1; i >= 0; --i) {
			HouseClass * const house = ArrayItems[i];
			if (house != nullptr) {
				house->DefendAgainstSuperWeapon(super, cell); // 0x4FAF00
			}
		}
	}
	return true;
}

// gamemd 0x4FAF00 HouseClass::DefendAgainstSuperWeapon(SuperClass *, CellStruct const &) (?)
void HouseClass::DefendAgainstSuperWeapon(SuperClass * super, CellStruct const & cell)
{
	if (Type->MultiplayPassive || IsHumanPlayer || super == nullptr // +0x34 +0x1A6, +0x1EC
		|| !super->Type->AIDefendAgainst) { // +0x28, +0xEC
		return;
	}
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	CellStruct const base = IsZeroCell(BaseCenter) ? BaseSpawnCell : BaseCenter; // +0x5494, +0x5490
	CoordStruct baseCoords{0, 0, 0}; // the zero coordinate at 0xA8EFF8
	if (!IsZeroCell(base)) {
		MapClass::Instance.GetCellAt(base)->GetCoords(&baseCoords); // slot 18
	}
	CoordStruct targetCoords;
	target->GetCoords(&targetCoords); // slot 18
	Vector3D<int> const offset(baseCoords.X - targetCoords.X, baseCoords.Y - targetCoords.Y,
		baseCoords.Z - targetCoords.Z); // 0x41C230
	int const distance = Math::Length(offset); // 0x41C380
	if (distance > RulesClass::Instance->AISuperDefenseDistance) { // +0xEE4, signed
		return;
	}
	int const probability = RulesClass::Instance->AISuperDefenseProbability.Items[AIDifficulty]; // +0xEC8[+0x184]
	if (ScenarioClass::Instance->Random.RandomRanged(0, 99) > probability) { // 0x65C7E0
		return;
	}
	CellStruct defend;
	if (ConYards.Count > 0) { // +0x60
		// The first construction yard's centre (slot 18), its leptons over
		// 256 rounded toward zero.
		CoordStruct yard;
		ConYards.Items[0]->GetCoords(&yard);
		defend.X = static_cast<short>(yard.X / 256);
		defend.Y = static_cast<short>(yard.Y / 256);
	} else {
		defend = IsZeroCell(BaseCenter) ? BaseSpawnCell : BaseCenter;
	}
	PreferredDefensiveCell = defend;                         // +0x54F4
	PreferredDefensiveCellStartTime = Unsorted::CurrentFrame; // +0x54FC, 0xA8ED84
}

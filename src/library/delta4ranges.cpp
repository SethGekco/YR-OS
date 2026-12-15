// Library Delta 4 (Phobos 0.4): designator and inhibitor ranges shown
// while a super weapon is aimed (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// While the player aims a super weapon (DisplayClass's CurrentSWTypeIndex;
// Draw_Designator_Ranges in TacticalClass::DrawRadialIndicators), each of
// the player's live technos of a type the weapon lists in Ares'
// SW.Designators= (or any, SW.AnyDesignator=yes; Gamma 6's keys) shows a
// circle of its DesignatorRange= (default Sight=), in its house's colour;
// each enemy's (not allied) of a type in SW.Inhibitors= (SW.AnyInhibitor=;
// Gamma 7's) one of its InhibitorRange= (default Sight=), in its house's
// colour. [AudioVisual] ShowDesignatorRange= (yes) and [SuperWeaponType]
// ShowDesignatorRange= (yes) let a mod turn them off; RA2MD.INI [Phobos]
// ShowDesignatorRange= (no) is the player's choice, flipped in the game by
// the "Toggle Designator Range" hotkey (Interface; TXT_DESIGNATOR_RANGE,
// TXT_DESIGNATOR_RANGE_DESC). Modelled: an enemy's circle only when the
// player sees it (its cell mapped, Text_Hidden's test); the hotkey's
// choice lasts the session, RA2MD.INI not written; the circles drawn as
// the game's radial indicator (Game::DrawRadialIndicator, whole cells).

#include "library/delta4.h"

#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "shell/radialindicator.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

bool rulesShown = true;   // [AudioVisual] ShowDesignatorRange=
bool playerShown = false; // RA2MD.INI [Phobos] ShowDesignatorRange=, the hotkey
std::unordered_set<SuperWeaponTypeClass const *> unshown; // ShowDesignatorRange=no

void Draw_Circle(CoordStruct const & where, ColorStruct const & color, int radius)
{
	Game::DrawRadialIndicator(false, true, where, color, static_cast<float>(radius), false, true);
}

void Toggle_Designator_Range()
{
	playerShown = !playerShown;
}

// Whether the player at this computer sees `techno` where it stands.
bool Seen(TechnoClass const * techno)
{
	if (Text_Hidden(techno)) {
		return false;
	}
	CoordStruct where;
	techno->GetCoords(&where);
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
	return cell != nullptr && (cell->AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0;
}

} // namespace

// Where a circle is drawn (a test may watch it).
void (*Range_Circle)(CoordStruct const &, ColorStruct const &, int) = &Draw_Circle;

void Read_Designator_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	rulesShown = ini->ReadBool("AudioVisual", "ShowDesignatorRange", rulesShown);
	playerShown = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowDesignatorRange", false);
}

void Read_Designator_Shown(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ShowDesignatorRange")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ShowDesignatorRange", true)) {
		unshown.erase(type);
	} else {
		unshown.insert(type);
	}
}

void Draw_Designator_Ranges()
{
	if (!In_Series() || !rulesShown || !playerShown) {
		return;
	}
	int const index = DisplayClass::Instance.CurrentSWTypeIndex;
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (index < 0 || index >= SuperWeaponTypeClass::Array.Count || player == nullptr) {
		return;
	}
	SuperWeaponTypeClass const * const type = SuperWeaponTypeClass::Array.Items[index];
	if (type == nullptr || unshown.count(type) != 0) {
		return;
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Owner == nullptr) {
			continue;
		}
		TechnoTypeClass const * const kind = techno->GetTechnoType();
		if (kind == nullptr) {
			continue;
		}
		int radius = 0;
		if (techno->Owner == player) {
			if (Gamma6::Designates(type, kind)) {
				radius = Gamma6::Designator_Range(kind);
			}
		} else if (!player->IsAlliedWith(techno->Owner) && Gamma7::Inhibits(type, kind) && Seen(techno)) {
			radius = Gamma7::Inhibitor_Range(kind);
		}
		if (radius <= 0) {
			continue;
		}
		CoordStruct where;
		techno->GetCoords(&where);
		Range_Circle(where, techno->Owner->Color, radius);
	}
}

void Add_Commands()
{
	if (!In_Series()) {
		return;
	}
	Add_Variable_Commands();
	Add_Digit_Command();
	Delta2::Add_Command("ToggleDesignatorRange", "TXT_DESIGNATOR_RANGE", u"Toggle Designator Range",
		"TXT_DESIGNATOR_RANGE_DESC", u"Shows the designator and inhibitor ranges while a super weapon is aimed.",
		Toggle_Designator_Range);
}

bool Designator_Range_Shown()
{
	return In_Series() && rulesShown && playerShown;
}

void Reset_Designators()
{
	rulesShown = true;
	playerShown = false;
	unshown.clear();
}

} // namespace Delta4
} // namespace Library

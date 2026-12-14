// Library Gamma 2 (Ares 0.2): Type=PsychicDominator's own keys (SW.Range=,
// SW.Damage=, SW.Warhead=, Dominator.*), run as Alpha 2's Dominator
// clones.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestDominator()
{
	RulesClass & rules = *RulesClass::Instance;
	int const savedRange = rules.DominatorCaptureRange;
	int const savedDamage = rules.DominatorDamage;
	rules.DominatorCaptureRange = 3;
	rules.DominatorDamage = 100;
	SuperWeaponTypeClass & dominator = *new SuperWeaponTypeClass("G2DOM"); // kept, as the other tests' types
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2PLAINDOM");
	dominator.Type = 7;
	plain.Type = 7;
	CCINIClass ini;
	ini.WriteString("G2DOM", "SW.Range", "4.5");
	ini.WriteString("G2DOM", "SW.Damage", "0");
	ini.WriteString("G2DOM", "SW.AffectsHouse", "enemies");
	ini.WriteString("G2DOM", "Dominator.FirstAnimHeight", "300");
	ini.WriteString("G2DOM", "Dominator.SecondAnimHeight", "40");
	ini.WriteString("G2DOM", "Dominator.ControlAnim", "G2RING");
	ini.WriteString("G2DOM", "Dominator.Ripple", "no");
	ini.WriteString("G2DOM", "Dominator.CaptureMindControlled", "no");
	ini.WriteString("G2DOM", "Dominator.CaptureImmuneToPsionics", "yes");
	ini.WriteString("G2DOM", "Dominator.PermanentCapture", "no");
	ini.WriteString("G2PLAINDOM", "Dominator.Capture", "no");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&dominator, &plain}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 6;
	foe.ArrayIndex = 7;
	HouseClass * const savedOwner = PsyDom::Owner;
	PsyDom::Owner = &firer;
	UnitTypeClass & immune = *new UnitTypeClass("G2DIMMUNE"); // kept
	immune.ImmuneToPsionics = true;
	FakeTechno victim(AbstractType::Unit);
	FakeTechno friendly(AbstractType::Unit);
	Place(victim, Centre(4, 4));
	Place(friendly, Centre(5, 4));
	victim.TypePtr = &immune;
	friendly.TypePtr = &immune;
	victim.Owner = &foe;
	friendly.Owner = &firer;
	AnimTypeClass * const ring = AnimTypeClass::FindOrAllocate("G2RULESRING");
	using namespace Library::Alpha2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Start_Dominator(&dominator);
	Check("gamma1: no clone", !Ares_Dominator() && Dominator_Anim_Height(false, 750) == 750
		&& Dominator_Catches(&victim, false) == false);
	Swap_Dominator_Rules(false);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("gamma2: every PsychicDominator a clone", Is_Dominator_Clone(&dominator) && Is_Dominator_Clone(&plain));
	Start_Dominator(&dominator);
	Swap_Dominator_Rules(true);
	Check("SW.Range=, SW.Damage= in the rules' place", rules.DominatorCaptureRange == 4 && rules.DominatorDamage == 0);
	Check("the heights", Ares_Dominator() && Dominator_Anim_Height(false, 750) == 300
		&& Dominator_Anim_Height(true, 0) == 40);
	Check("Dominator.ControlAnim=", Dominator_Control_Anim(ring) == AnimTypeClass::FindOrAllocate("G2RING"));
	Check("no ripple, no damage, not permanent, captures", !Dominator_Ripple() && !Dominator_Damages()
		&& !Dominator_Permanent() && Dominator_Captures());
	Check("the psionic-immune enemy caught; the own house not (enemies)", Dominator_Catches(&victim, false)
		&& !Dominator_Catches(&friendly, true));
	victim.MindControlledBy = &friendly;
	Check("CaptureMindControlled=no: a controlled one left", !Dominator_Catches(&victim, true));
	victim.MindControlledBy = nullptr;
	victim.MindControlledByAUnit = true;
	Check("permanently controlled: caught (CapturePermaMindControlled= yes)", Dominator_Catches(&victim, false));
	victim.MindControlledByAUnit = false;
	Swap_Dominator_Rules(false);
	Check("the rules' own back", rules.DominatorCaptureRange == 3 && rules.DominatorDamage == 100);

	Start_Dominator(&plain);
	Check("no keys: gamemd's heights and ring, ripple and damage; Capture=no", Ares_Dominator()
		&& Dominator_Anim_Height(false, 750) == 750 && Dominator_Anim_Height(true, 0) == 0
		&& Dominator_Ripple() && Dominator_Damages() && Dominator_Permanent() && !Dominator_Captures()
		&& Dominator_Control_Anim(ring) == rules.PermaControlledAnimationType);
	Check("the psionic-immune: not caught (CaptureImmuneToPsionics= no)", !Dominator_Catches(&victim, true));
	Swap_Dominator_Rules(false);

	Library::Clear();
	PsyDom::Owner = savedOwner;
	rules.DominatorCaptureRange = savedRange;
	rules.DominatorDamage = savedDamage;
}

} // namespace

int main()
{
	static World world;
	TestDominator();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

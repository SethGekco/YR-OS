// Library Gamma 2 (Ares 0.2): Type=IronCurtain and Type=ForceShield
// (Protect.Duration=, .PowerOutage=, .PlayFadeSoundTime=, SW.Range=,
// SW.AffectsHouse=, SW.AffectsTarget=) and the per-type animation
// (Own_Anim, Type_Anim).

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void Link(World & world, int x, int y, std::initializer_list<ObjectClass *> objects)
{
	ObjectClass * next = nullptr;
	for (auto it = objects.end(); it != objects.begin();) {
		--it;
		(*it)->NextObject = next;
		next = *it;
	}
	world.At(x, y).FirstObject = next;
}

void Clear_Curtain(std::initializer_list<FakeTechno *> technos)
{
	for (FakeTechno * techno : technos) {
		techno->IronCurtainTimer.TimeLeft = 0;
		techno->ForceShielded = 0;
	}
}

void TestProtect(World & world)
{
	RulesClass & rules = *RulesClass::Instance;
	int const saved[6] = {rules.IronCurtainDuration, rules.ForceShieldDuration, rules.ForceShieldBlackoutDuration,
		rules.ForceShieldPlayFadeSoundTime, rules.ForceShieldRadius, 0};
	rules.IronCurtainDuration = 50;
	rules.ForceShieldDuration = 60;
	rules.ForceShieldBlackoutDuration = 20;
	rules.ForceShieldPlayFadeSoundTime = 15;
	rules.ForceShieldRadius = 2;
	SuperWeaponTypeClass & curtain = *new SuperWeaponTypeClass("G2CURTAIN"); // kept, as the other tests' types
	SuperWeaponTypeClass & wide = *new SuperWeaponTypeClass("G2WIDECURTAIN");
	SuperWeaponTypeClass & shield = *new SuperWeaponTypeClass("G2SHIELD");
	SuperWeaponTypeClass & animated = *new SuperWeaponTypeClass("G2ANIMSHIELD");
	curtain.Type = 1;
	wide.Type = 1;
	shield.Type = 10;
	animated.Type = 10;
	CCINIClass ini;
	ini.WriteString("G2WIDECURTAIN", "SW.Range", "2.5");
	ini.WriteString("G2WIDECURTAIN", "SW.AffectsHouse", "enemies");
	ini.WriteString("G2WIDECURTAIN", "Protect.Duration", "77");
	ini.WriteString("G2WIDECURTAIN", "Protect.PowerOutage", "30");
	ini.WriteString("G2WIDECURTAIN", "Protect.PlayFadeSoundTime", "7");
	ini.WriteString("G2ANIMSHIELD", "SW.AnimationHeight", "40");
	ini.WriteString("G2ANIMSHIELD", "SW.AffectsTarget", "units");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&curtain, &wide, &shield, &animated}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 10;
	foe.ArrayIndex = 11;
	FakeTechno own(AbstractType::Unit);      // the centre cell
	FakeTechno enemy(AbstractType::Unit);    // next to it
	FakeTechno stuck(AbstractType::Unit);    // next to it, immobilized
	FakeTechno far(AbstractType::Unit);      // two cells off
	FakeTechno depot(AbstractType::Building); // an own building, next to it
	Place(own, Centre(5, 5));
	Place(enemy, Centre(6, 5));
	Place(stuck, Centre(5, 6));
	Place(far, Centre(7, 5));
	Place(depot, Centre(4, 5));
	own.Owner = &firer;
	enemy.Owner = &foe;
	stuck.Owner = &foe;
	far.Owner = &foe;
	depot.Owner = &firer;
	stuck.IsImmobilized = true;
	stuck.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot); // a foot, as a real unit is
	Link(world, 5, 5, {&own});
	Link(world, 6, 5, {&enemy});
	Link(world, 5, 6, {&stuck});
	Link(world, 7, 5, {&far});
	Link(world, 4, 5, {&depot});
	auto const all = {&own, &enemy, &stuck, &far, &depot};
	TechnoClass * listed[5] = {&own, &enemy, &stuck, &far, &depot};
	LentArray<TechnoClass *> lent(TechnoClass::Array, listed, 5);
	SuperClass super{};
	super.Owner = &firer;
	super.SpecialSoundDuration = -1;
	CellStruct const cell{5, 5};
	CoordStruct const centre = Centre(5, 5);

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	super.Type = &curtain;
	Check("gamma1: gamemd's iron curtain", !Library::Gamma2::Protect(&super, cell, centre));

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Clear_Curtain(all);
	Check("the iron curtain: answered", Library::Gamma2::Protect(&super, cell, centre));
	Check("no keys: the nine cells, every house, IronCurtainDuration", own.IronCurtainTimer.TimeLeft == 50
		&& enemy.IronCurtainTimer.TimeLeft == 50 && depot.IronCurtainTimer.TimeLeft == 50
		&& far.IronCurtainTimer.TimeLeft == 0 && depot.ForceShielded == 0);
	Check("an immobilized foot left out", stuck.IronCurtainTimer.TimeLeft == 0);
	Check("no outage, no fading sound", firer.PowerBlackoutTimer.TimeLeft == 0 && super.SpecialSoundDuration == -1);

	super.Type = &wide;
	Clear_Curtain(all);
	Library::Gamma2::Protect(&super, cell, centre);
	Check("SW.Range=2.5, enemies, Protect.Duration=77", far.IronCurtainTimer.TimeLeft == 77
		&& enemy.IronCurtainTimer.TimeLeft == 77 && own.IronCurtainTimer.TimeLeft == 0
		&& depot.IronCurtainTimer.TimeLeft == 0);
	Check("Protect.PowerOutage=, .PlayFadeSoundTime=", firer.PowerBlackoutTimer.TimeLeft == 30
		&& super.SpecialSoundDuration == 70);
	firer.PowerBlackoutTimer.TimeLeft = 0;

	super.Type = &shield;
	super.SpecialSoundDuration = -1;
	Clear_Curtain(all);
	Library::Gamma2::Protect(&super, cell, centre);
	Check("the force shield: team buildings within ForceShieldRadius, its colour", depot.IronCurtainTimer.TimeLeft == 60
		&& depot.ForceShielded == 1 && own.IronCurtainTimer.TimeLeft == 0 && enemy.IronCurtainTimer.TimeLeft == 0);
	Check("the force shield: its outage and fading sound", firer.PowerBlackoutTimer.TimeLeft == 20
		&& super.SpecialSoundDuration == 45);
	firer.PowerBlackoutTimer.TimeLeft = 0;

	super.Type = &animated;
	Clear_Curtain(all);
	Library::Gamma2::Protect(&super, cell, centre);
	Check("SW.AffectsTarget=units: the own vehicle, not the building", own.IronCurtainTimer.TimeLeft == 60
		&& own.ForceShielded == 0 && depot.IronCurtainTimer.TimeLeft == 0);

	using Library::Gamma2::Own_Anim;
	Check("own animation only with a key", !Own_Anim(&shield) && !Own_Anim(&curtain) && Own_Anim(&animated));
	AnimTypeClass * const invoke = AnimTypeClass::FindOrAllocate("G2INVOKE");
	AnimTypeClass * const savedInvoke = rules.ForceShieldInvokeAnim;
	rules.ForceShieldInvokeAnim = invoke;
	int height = 0;
	Check("SW.AnimationHeight= alone: the invoke animation, the given height kept",
		Library::Gamma2::Type_Anim(&super, nullptr, true, height) == invoke && height == 0);
	height = 0;
	Check("no height given: 5", Library::Gamma2::Type_Anim(&super, nullptr, false, height) == invoke && height == 5);
	super.Type = &shield;
	height = 3;
	Check("no key: Gamma 1's own", Library::Gamma2::Type_Anim(&super, nullptr, false, height) == nullptr && height == 3);
	rules.ForceShieldInvokeAnim = savedInvoke;

	Library::Clear();
	for (int x : {4, 5, 6, 7}) {
		world.At(x, 5).FirstObject = nullptr;
	}
	world.At(5, 6).FirstObject = nullptr;
	rules.IronCurtainDuration = saved[0];
	rules.ForceShieldDuration = saved[1];
	rules.ForceShieldBlackoutDuration = saved[2];
	rules.ForceShieldPlayFadeSoundTime = saved[3];
	rules.ForceShieldRadius = saved[4];
}

} // namespace

int main()
{
	static World world;
	TestProtect(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

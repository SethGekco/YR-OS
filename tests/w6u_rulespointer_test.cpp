// VERIFIES 0x678850
// VERIFIES 0x67C360
// VERIFIES 0x67C3F0
// VERIFIES 0x733160
// VERIFIES 0x678850 (RulesClass::PointerGotInvalid), 0x67C360 and 0x67C3F0
// (the two DynamicVectorClass<T>::RemoveItem copies it calls) and 0x733160
// (Game::RemoveFromCommandSelection). Expected values by hand from the
// pseudocode: each of the 107 pointer compares and 50 list removals is
// exercised by name, in the executable's order; the two compares that
// clear a different field are checked on their own.
#include "animtype/animtypeclass.h"
#include "game/typeselecting.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The 105 pointer fields that are compared and cleared themselves, and the
// 50 lists, in the order of the executable.
#define W6U_POINTERS(X) \
	X(LargeVisceroid) X(SmallVisceroid) X(VeinAttack) X(Wake) X(OreTwinkle) X(FlamingInfantry) \
	X(NukeTakeOff) X(InfantryHeadPop) X(InfantryNuked) X(InfantryVirus) X(InfantryBrute) \
	X(InfantryMutate) X(Behind) X(DropPodWeapon) X(FlameDamage) X(FlameDamage2) X(NukeWarhead) \
	X(MutateWarhead) X(MutateExplosionWarhead) X(EMPulseWarhead) X(C4Warhead) X(V3Warhead) \
	X(DMislWarhead) X(V3EliteWarhead) X(DMislEliteWarhead) X(CMislWarhead) X(CMislEliteWarhead) \
	X(V3Rocket.Type) X(DMisl.Type) X(CMisl.Type) X(IvanWarhead) X(DeathWeapon) X(IonCannonWarhead) \
	X(EMPulseSparkles) X(DefaultLargeGreySmokeSystem) X(DefaultSmallGreySmokeSystem) \
	X(DefaultSparkSystem) X(DefaultLargeRedSmokeSystem) X(DefaultSmallRedSmokeSystem) \
	X(DefaultDebrisSmokeSystem) X(DefaultFireStreamSystem) X(DefaultTestParticleSystem) \
	X(DefaultRepairParticleSystem) X(VeinholeTypeClass) X(WeatherConBoltExplosion) \
	X(DominatorFirstAnim) X(DominatorSecondAnim) X(DrainAnimationType) X(ControlledAnimationType) \
	X(PermaControlledAnimationType) X(Smoke) X(Smoke_) X(MoveFlash) X(BombParachute) X(Parachute) \
	X(SmallFire) X(LargeFire) X(DropZoneAnim) X(UnitCrateType) X(Paratrooper) X(AlliedDisguise) \
	X(SovietDisguise) X(ThirdDisguise) X(Technician) X(Engineer) X(Pilot) X(AlliedCrew) X(SovietCrew) \
	X(ThirdCrew) X(GDIGateOne) X(GDIGateTwo) X(NodGateOne) X(NodGateTwo) X(WallTower) X(GDIPowerPlant) \
	X(NodRegularPower) X(NodAdvancedPower) X(ThirdPowerPlant) X(NukeProjectile) X(NukeDown) \
	X(EMPulseProjectile) X(TireVoxelDebris) X(ScrapVoxelDebris) X(AtmosphereEntry) X(InfantryExplode) \
	X(IonBlast) X(IonBeam) X(ChronoBlast) X(ChronoBlastDest) X(ChronoPlacement) X(ChronoBeam) \
	X(WarpIn) X(WarpOut) X(WarpAway) X(ChronoSparkle1) X(IronCurtainInvokeAnim) \
	X(ForceShieldInvokeAnim) X(WeaponNullifyAnim) X(Dig) X(BarrelExplode) X(BarrelParticle) \
	X(DropPodPuff) X(LightningWarhead) X(DominatorWarhead) X(RadSiteWarhead)

#define W6U_LISTS(X) \
	X(BarrelDebris) X(OnFire) X(TreeFire) X(SplashList) X(Scorches) X(Scorches1) X(Scorches2) \
	X(Scorches3) X(Scorches4) X(BaseUnit) X(DefaultMirageDisguises) X(HarvesterUnit) X(SecretInfantry) \
	X(SecretUnits) X(SecretBuildings) X(RepairBay) X(Shipyard) X(BuildConst) X(BuildPower) \
	X(BuildRefinery) X(BuildBarracks) X(BuildTech) X(BuildWeapons) X(AlliedBaseDefenses) \
	X(SovietBaseDefenses) X(ThirdBaseDefenses) X(BuildDefense) X(BuildPDefense) X(BuildAA) \
	X(BuildHelipad) X(BuildRadar) X(ConcreteWalls) X(NSGates) X(EWGates) X(BuildNavalYard) \
	X(BuildDummy) X(NeutralTechBuildings) X(PadAircraft) X(DeadBodies) X(DropPod) X(MetallicDebris) \
	X(BridgeExplosions) X(WeatherConClouds) X(WeatherConBolts) X(AmerParaDropInf) X(AllyParaDropInf) \
	X(SovParaDropInf) X(YuriParaDropInf) X(AnimToInfantry) X(DamageFireTypes)

// A field of any pointer type set to an address (the executable compares
// addresses only).
template<class T>
void Point(T *& field, void * address)
{
	field = static_cast<T *>(address);
}

template<class T>
void Fill(DynamicVectorClass<T *> & list, void * first, void * second, void * third)
{
	list.Clear();
	list.AddItem(static_cast<T *>(first));
	list.AddItem(static_cast<T *>(second));
	list.AddItem(static_cast<T *>(third));
}

template<class T>
bool Holds(DynamicVectorClass<T *> const & list, void * first, void * second)
{
	return list.Count == 2 && list.Items[0] == first && list.Items[1] == second;
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	// Three type objects: the one that expires and two that stay.
	AnimTypeClass gone;
	AnimTypeClass stays;
	UnitTypeClass other;
	void * const goneAddress = static_cast<AbstractClass *>(&gone);
	void * const staysAddress = static_cast<AbstractClass *>(&stays);
	void * const otherAddress = static_cast<AbstractClass *>(&other);

	auto rulesOwner = std::make_unique<RulesClass>();
	RulesClass & rules = *rulesOwner;

	// Every pointer field holds the expiring object: each is cleared.
#define X(F) Point(rules.F, goneAddress);
	W6U_POINTERS(X)
#undef X
	rules.PointerGotInvalid(&gone, true);
#define X(F) Check(#F " cleared", rules.F == nullptr);
	W6U_POINTERS(X)
#undef X

	// Every pointer field holds another object: none is touched.
#define X(F) Point(rules.F, staysAddress);
	W6U_POINTERS(X)
#undef X
	Point(rules.CrushWarhead, staysAddress);
	Point(rules.PrerequisiteProcAlternate, staysAddress);
	rules.PointerGotInvalid(&gone, false);
#define X(F) Check(#F " kept", static_cast<void *>(rules.F) == staysAddress);
	W6U_POINTERS(X)
#undef X
	Check("CrushWarhead kept", static_cast<void *>(rules.CrushWarhead) == staysAddress);
	Check("PrerequisiteProcAlternate kept", static_cast<void *>(rules.PrerequisiteProcAlternate) == staysAddress);

	// QUIRK: a match of CrushWarhead clears C4Warhead and leaves
	// CrushWarhead pointing at the deleted object; a match of
	// PrerequisiteProcAlternate clears ThirdPowerPlant likewise.
	Point(rules.CrushWarhead, goneAddress);
	Point(rules.C4Warhead, otherAddress);
	Point(rules.PrerequisiteProcAlternate, goneAddress);
	Point(rules.ThirdPowerPlant, otherAddress);
	rules.PointerGotInvalid(&gone, true);
	Check("CrushWarhead match clears C4Warhead", rules.C4Warhead == nullptr);
	Check("CrushWarhead itself stays", static_cast<void *>(rules.CrushWarhead) == goneAddress);
	Check("PrerequisiteProcAlternate match clears ThirdPowerPlant", rules.ThirdPowerPlant == nullptr);
	Check("PrerequisiteProcAlternate itself stays", static_cast<void *>(rules.PrerequisiteProcAlternate) == goneAddress);
	Point(rules.CrushWarhead, staysAddress);
	Point(rules.PrerequisiteProcAlternate, staysAddress);

	// Every list holds the expiring object between two others: it is
	// taken out and the tail moves down.
#define X(F) Fill(rules.F, staysAddress, goneAddress, otherAddress);
	W6U_LISTS(X)
#undef X
	rules.PointerGotInvalid(&gone, true);
#define X(F) Check(#F " entry removed", Holds(rules.F, staysAddress, otherAddress));
	W6U_LISTS(X)
#undef X
	// Without the object the lists stay as they are.
	rules.PointerGotInvalid(&gone, true);
#define X(F) Check(#F " untouched", Holds(rules.F, staysAddress, otherAddress));
	W6U_LISTS(X)
#undef X
	// Only the first entry of a list is removed per call (FindItemIndex
	// gives the first match): both an inline list and one that goes
	// through each RemoveItem copy.
	Fill(rules.OnFire, goneAddress, staysAddress, goneAddress);
	Fill(rules.MetallicDebris, goneAddress, staysAddress, goneAddress);
	Fill(rules.AmerParaDropInf, goneAddress, staysAddress, goneAddress);
	rules.PointerGotInvalid(&gone, true);
	Check("inline: first match only", Holds(rules.OnFire, staysAddress, goneAddress));
	Check("0x67C360: first match only", Holds(rules.MetallicDebris, staysAddress, goneAddress));
	Check("0x67C3F0: first match only", Holds(rules.AmerParaDropInf, staysAddress, goneAddress));
	rules.PointerGotInvalid(&gone, true);
	Check("second call takes the other", rules.OnFire.Count == 1 && rules.OnFire.Items[0] == staysAddress
		&& rules.MetallicDebris.Count == 1 && rules.AmerParaDropInf.Count == 1);

	// The two RemoveItem copies on their own.
	{
		AnimTypeClass a, b, c;
		DynamicVectorClass<AnimTypeClass *> list;
		list.AddItem(&a);
		list.AddItem(&b);
		list.AddItem(&c);
		Check("0x67C360: an index at the count is refused", !list.RemoveItem(3) && list.Count == 3);
		Check("0x67C360: the first removed", list.RemoveItem(0) && list.Count == 2
			&& list.Items[0] == &b && list.Items[1] == &c);
		Check("0x67C360: the last removed", list.RemoveItem(1) && list.Count == 1 && list.Items[0] == &b);
		Check("0x67C360: down to empty", list.RemoveItem(0) && list.Count == 0 && !list.RemoveItem(0));
	}
	{
		InfantryTypeClass a, b, c;
		DynamicVectorClass<InfantryTypeClass *> list;
		list.AddItem(&a);
		list.AddItem(&b);
		list.AddItem(&c);
		Check("0x67C3F0: an index past the count is refused", !list.RemoveItem(7) && list.Count == 3);
		Check("0x67C3F0: the middle removed", list.RemoveItem(1) && list.Count == 2
			&& list.Items[0] == &a && list.Items[1] == &c);
	}

	// Game::RemoveFromCommandSelection.
	{
		ObjectClass * const one = reinterpret_cast<ObjectClass *>(goneAddress);
		ObjectClass * const two = reinterpret_cast<ObjectClass *>(staysAddress);
		ObjectClass * const three = reinterpret_cast<ObjectClass *>(otherAddress);
		Check("no list at start", Game::CommandSelection == nullptr);
		Game::RemoveFromCommandSelection(one);  // nothing to do without a list
		DynamicVectorClass<ObjectClass *> list;
		list.AddItem(one);
		list.AddItem(two);
		list.AddItem(one);
		list.AddItem(three);
		Game::CommandSelection = &list;
		Game::RemoveFromCommandSelection(one);
		Check("the last match is removed, and only it", list.Count == 3
			&& list.Items[0] == one && list.Items[1] == two && list.Items[2] == three);
		Game::RemoveFromCommandSelection(one);
		Check("then the first", list.Count == 2 && list.Items[0] == two && list.Items[1] == three);
		Game::RemoveFromCommandSelection(one);
		Check("an object not in the list changes nothing", list.Count == 2);
		Game::RemoveFromCommandSelection(three);
		Check("the last entry", list.Count == 1 && list.Items[0] == two);
		Game::CommandSelection = nullptr;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

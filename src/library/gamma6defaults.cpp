#include "library/gamma6.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"

#include <vector>

// Not game functions: library Gamma 6, the 25 defaults Ares 0.6 made their
// source's last read value (migration, "From Ares 0.5 and below";
// gamma6.h).

namespace Library {
namespace Gamma6 {

namespace {

// The values rulesmd.ini's read left, and the first series whose key
// takes each as its default.
struct FirstRead
{
	bool Taken = false;
	int Ints[FirstIntCount] = {};
	bool Bools[FirstBoolCount] = {};
	AnimTypeClass * Anims[FirstAnimCount] = {};
	std::vector<InfantryTypeClass *> ParaTypes[3]; // Allied, Soviet, Yuri's
	std::vector<int> ParaNums[3];
	BuildingTypeClass * Plants[4] = {}; // GDIPowerPlant, NodRegularPower, NodAdvancedPower, ThirdPowerPlant
};

FirstRead & First()
{
	static FirstRead first;
	return first;
}

int const IntSince[FirstIntCount] = {
	2, 2, 2, 2, 2, 2, 2, 2, // the storm's
	2, 2, 2,                // the dominator's
	2, 2, 2,                // the reveal's radius, the mutator's and the reveal's sounds
	1, 2,                   // DigSound (Gamma 1's nuke sound), the dominator's sound
};
int const BoolSince[FirstBoolCount] = {2, 2};
int const AnimSince[FirstAnimCount] = {2, 2, 1, 1, 1, 2, 2, 2, 2};

template <typename T>
std::vector<T> Copied(TypeList<T> const & list)
{
	return std::vector<T>(list.Items, list.Items + list.Count);
}

bool Applies(int since)
{
	int const series = Gamma_Series();
	return First().Taken && series >= since && series < 6;
}

} // namespace

void Rules_Read(RulesClass const * rules, CCINIClass const * ini)
{
	if (rules == nullptr || ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	FirstRead & first = First();
	first.Taken = true;
	int * const ints = first.Ints;
	ints[FirstLightningDeferment] = rules->LightningDeferment;
	ints[FirstLightningDamage] = rules->LightningDamage;
	ints[FirstLightningDuration] = rules->LightningStormDuration;
	ints[FirstLightningHitDelay] = rules->LightningHitDelay;
	ints[FirstLightningScatterDelay] = rules->LightningScatterDelay;
	ints[FirstLightningCellSpread] = rules->LightningCellSpread;
	ints[FirstLightningSeparation] = rules->LightningSeparation;
	ints[FirstStormSound] = rules->StormSound;
	ints[FirstDominatorFireAt] = rules->DominatorFireAtPercentage;
	ints[FirstDominatorRange] = rules->DominatorCaptureRange;
	ints[FirstDominatorDamage] = rules->DominatorDamage;
	ints[FirstRevealRadius] = rules->PsychicRevealRadius;
	ints[FirstMutatorSound] = rules->GeneticMutatorActivateSound;
	ints[FirstRevealSound] = rules->PsychicRevealActivateSound;
	ints[FirstDigSound] = rules->DigSound;
	ints[FirstDominatorSound] = rules->PsychicDominatorActivateSound;
	first.Bools[FirstLightningPrintText] = rules->LightningPrintText;
	first.Bools[FirstMutateExplosion] = rules->MutateExplosion;
	AnimTypeClass ** const anims = first.Anims;
	anims[FirstParachute] = rules->Parachute;
	anims[FirstBoltExplosion] = rules->WeatherConBoltExplosion;
	anims[FirstCurtainAnim] = rules->IronCurtainInvokeAnim;
	anims[FirstIonBlast] = rules->IonBlast;
	anims[FirstShieldAnim] = rules->ForceShieldInvokeAnim;
	anims[FirstChronoPlacement] = rules->ChronoPlacement;
	anims[FirstChronoBlast] = rules->ChronoBlast;
	anims[FirstChronoBlastDest] = rules->ChronoBlastDest;
	anims[FirstNukeTakeOff] = rules->NukeTakeOff;
	first.ParaTypes[0] = Copied(rules->AllyParaDropInf);
	first.ParaTypes[1] = Copied(rules->SovParaDropInf);
	first.ParaTypes[2] = Copied(rules->YuriParaDropInf);
	first.ParaNums[0] = Copied(rules->AllyParaDropNum);
	first.ParaNums[1] = Copied(rules->SovParaDropNum);
	first.ParaNums[2] = Copied(rules->YuriParaDropNum);
	first.Plants[0] = rules->GDIPowerPlant;
	first.Plants[1] = rules->NodRegularPower;
	first.Plants[2] = rules->NodAdvancedPower;
	first.Plants[3] = rules->ThirdPowerPlant;
}

int First_Int(int which, int live)
{
	if (which < 0 || which >= FirstIntCount || !Applies(IntSince[which])) {
		return live;
	}
	return First().Ints[which];
}

bool First_Bool(int which, bool live)
{
	if (which < 0 || which >= FirstBoolCount || !Applies(BoolSince[which])) {
		return live;
	}
	return First().Bools[which];
}

AnimTypeClass * First_Anim(int which, AnimTypeClass * live)
{
	if (which < 0 || which >= FirstAnimCount || !Applies(AnimSince[which])) {
		return live;
	}
	return First().Anims[which];
}

std::vector<InfantryTypeClass *> const * First_Para_Types(int side)
{
	if (!Applies(1)) {
		return nullptr;
	}
	return &First().ParaTypes[side == 0 ? 0 : side == 2 ? 2 : 1];
}

std::vector<int> const * First_Para_Nums(int side)
{
	if (!Applies(1)) {
		return nullptr;
	}
	return &First().ParaNums[side == 0 ? 0 : side == 2 ? 2 : 1];
}

BuildingTypeClass * First_Power_Plant(BuildingTypeClass * live)
{
	RulesClass const * const rules = RulesClass::Instance;
	if (!Applies(1) || rules == nullptr || live == nullptr) {
		return live;
	}
	// The global `live` was taken from (housebaseplan.cpp's choice by side).
	BuildingTypeClass * const globals[4] = {rules->GDIPowerPlant, rules->NodRegularPower, rules->NodAdvancedPower,
		rules->ThirdPowerPlant};
	for (int i = 0; i < 4; ++i) {
		if (globals[i] == live) {
			return First().Plants[i];
		}
	}
	return live;
}

void Reset_Defaults()
{
	FirstRead & first = First();
	first = FirstRead{};
}

} // namespace Gamma6
} // namespace Library

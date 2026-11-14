#include "rules/rulesclass.h"

#include "abstract/abstractclass.h"

RulesClass * RulesClass::Instance = nullptr;

// The executable stores every field in turn (about 900 constant stores) and
// builds each type list in place: the vector constructor of its element
// type with (0, null) (0x477BE0, 0x5105A0, 0x5138F0, 0x513940, 0x513990,
// 0x525680, 0x67C310, 0x67C3A0, 0x67C430; 0x477DB0 for two of them), then
// Count 0, CapacityIncrement 10 and the TypeList vtable; the ColorAdd table
// is cleared twice (16 x 3 bytes). Each store is the member initializer of
// its field in rulesclass.h, and each list's own constructor does the
// rest; the order of the stores is not observable.
// gamemd 0x665650 RulesClass::RulesClass()
RulesClass::RulesClass() = default;

// The executable destroys the 106 lists from the highest offset down, each
// either through its type's destructor (0x477D20 for the int lists,
// 0x50EA00, 0x512D30, 0x513100, 0x5134D0, 0x5251C0, 0x67B2E0) or with
// VectorClass's destructor inlined (owned storage freed, 0x7C8B3D; the
// flags and capacity cleared). The members' own destructors do the same
// here; the order (the declaration's, reversed) is not observable.
// gamemd 0x667A30 RulesClass::~RulesClass()
RulesClass::~RulesClass() = default;

// The executable keeps two copies of DynamicVectorClass<T>::RemoveItem of
// its own next to RulesClass, byte for byte the template body converted at
// 0x45ADD0 (runtime/vectorclass.h): a count check, the count lowered, the
// tail moved down one place. PointerGotInvalid calls the first for three of
// its animation lists and the second for three of its infantry lists; the
// other 44 lists got the same body inline.
// gamemd 0x67C360 DynamicVectorClass<AnimTypeClass *>::RemoveItem(int)
template bool DynamicVectorClass<AnimTypeClass *>::RemoveItem(int);
// gamemd 0x67C3F0 DynamicVectorClass<InfantryTypeClass *>::RemoveItem(int)
template bool DynamicVectorClass<InfantryTypeClass *>::RemoveItem(int);

namespace {

// The executable compares the address of the expiring object with the
// stored pointer; every type class has AbstractClass as its first base, so
// the two addresses are the same number.
template<class T>
bool Same(T const * field, void const * address)
{
	return static_cast<void const *>(field) == address;
}

// One type list: the index from FindItemIndex (vtable slot 4), and when it
// is not -1 the entry is removed. Inline the executable also asks
// "index < Count" before lowering the count, which is RemoveItem's own
// check.
template<class T>
void Forget(DynamicVectorClass<T *> & list, void * address)
{
	T * const item = static_cast<T *>(address);
	int const index = list.FindItemIndex(item);
	if (index != -1) {
		list.RemoveItem(index);
	}
}

} // namespace

// gamemd 0x678850 RulesClass::PointerGotInvalid(AbstractClass *, bool)
void RulesClass::PointerGotInvalid(AbstractClass * ptr, bool /*removed*/)
{
	// The second argument is taken (ret 8) and never read. The fields are
	// visited in the executable's order.
	void * const address = ptr;
	if (Same(LargeVisceroid, address)) {
		LargeVisceroid = nullptr;
	}
	if (Same(SmallVisceroid, address)) {
		SmallVisceroid = nullptr;
	}
	if (Same(VeinAttack, address)) {
		VeinAttack = nullptr;
	}
	if (Same(Wake, address)) {
		Wake = nullptr;
	}
	if (Same(OreTwinkle, address)) {
		OreTwinkle = nullptr;
	}
	if (Same(FlamingInfantry, address)) {
		FlamingInfantry = nullptr;
	}
	if (Same(NukeTakeOff, address)) {
		NukeTakeOff = nullptr;
	}
	if (Same(InfantryHeadPop, address)) {
		InfantryHeadPop = nullptr;
	}
	if (Same(InfantryNuked, address)) {
		InfantryNuked = nullptr;
	}
	if (Same(InfantryVirus, address)) {
		InfantryVirus = nullptr;
	}
	if (Same(InfantryBrute, address)) {
		InfantryBrute = nullptr;
	}
	if (Same(InfantryMutate, address)) {
		InfantryMutate = nullptr;
	}
	if (Same(Behind, address)) {
		Behind = nullptr;
	}
	if (Same(DropPodWeapon, address)) {
		DropPodWeapon = nullptr;
	}
	if (Same(FlameDamage, address)) {
		FlameDamage = nullptr;
	}
	if (Same(FlameDamage2, address)) {
		FlameDamage2 = nullptr;
	}
	if (Same(NukeWarhead, address)) {
		NukeWarhead = nullptr;
	}
	if (Same(MutateWarhead, address)) {
		MutateWarhead = nullptr;
	}
	if (Same(MutateExplosionWarhead, address)) {
		MutateExplosionWarhead = nullptr;
	}
	if (Same(EMPulseWarhead, address)) {
		EMPulseWarhead = nullptr;
	}
	if (Same(C4Warhead, address)) {
		C4Warhead = nullptr;
	}
	// QUIRK: a match of CrushWarhead (+0xFAC) clears C4Warhead (+0xFA8), not itself.
	if (Same(CrushWarhead, address)) {
		C4Warhead = nullptr;
	}
	if (Same(V3Warhead, address)) {
		V3Warhead = nullptr;
	}
	if (Same(DMislWarhead, address)) {
		DMislWarhead = nullptr;
	}
	if (Same(V3EliteWarhead, address)) {
		V3EliteWarhead = nullptr;
	}
	if (Same(DMislEliteWarhead, address)) {
		DMislEliteWarhead = nullptr;
	}
	if (Same(CMislWarhead, address)) {
		CMislWarhead = nullptr;
	}
	if (Same(CMislEliteWarhead, address)) {
		CMislEliteWarhead = nullptr;
	}
	if (Same(V3Rocket.Type, address)) {
		V3Rocket.Type = nullptr;
	}
	if (Same(DMisl.Type, address)) {
		DMisl.Type = nullptr;
	}
	if (Same(CMisl.Type, address)) {
		CMisl.Type = nullptr;
	}
	if (Same(IvanWarhead, address)) {
		IvanWarhead = nullptr;
	}
	if (Same(DeathWeapon, address)) {
		DeathWeapon = nullptr;
	}
	if (Same(IonCannonWarhead, address)) {
		IonCannonWarhead = nullptr;
	}
	if (Same(EMPulseSparkles, address)) {
		EMPulseSparkles = nullptr;
	}
	if (Same(DefaultLargeGreySmokeSystem, address)) {
		DefaultLargeGreySmokeSystem = nullptr;
	}
	if (Same(DefaultSmallGreySmokeSystem, address)) {
		DefaultSmallGreySmokeSystem = nullptr;
	}
	if (Same(DefaultSparkSystem, address)) {
		DefaultSparkSystem = nullptr;
	}
	if (Same(DefaultLargeRedSmokeSystem, address)) {
		DefaultLargeRedSmokeSystem = nullptr;
	}
	if (Same(DefaultSmallRedSmokeSystem, address)) {
		DefaultSmallRedSmokeSystem = nullptr;
	}
	if (Same(DefaultDebrisSmokeSystem, address)) {
		DefaultDebrisSmokeSystem = nullptr;
	}
	if (Same(DefaultFireStreamSystem, address)) {
		DefaultFireStreamSystem = nullptr;
	}
	if (Same(DefaultTestParticleSystem, address)) {
		DefaultTestParticleSystem = nullptr;
	}
	if (Same(DefaultRepairParticleSystem, address)) {
		DefaultRepairParticleSystem = nullptr;
	}
	if (Same(VeinholeTypeClass, address)) {
		VeinholeTypeClass = nullptr;
	}
	if (Same(WeatherConBoltExplosion, address)) {
		WeatherConBoltExplosion = nullptr;
	}
	if (Same(DominatorFirstAnim, address)) {
		DominatorFirstAnim = nullptr;
	}
	if (Same(DominatorSecondAnim, address)) {
		DominatorSecondAnim = nullptr;
	}
	if (Same(DrainAnimationType, address)) {
		DrainAnimationType = nullptr;
	}
	if (Same(ControlledAnimationType, address)) {
		ControlledAnimationType = nullptr;
	}
	if (Same(PermaControlledAnimationType, address)) {
		PermaControlledAnimationType = nullptr;
	}
	if (Same(Smoke, address)) {
		Smoke = nullptr;
	}
	if (Same(Smoke_, address)) {
		Smoke_ = nullptr;
	}
	if (Same(MoveFlash, address)) {
		MoveFlash = nullptr;
	}
	if (Same(BombParachute, address)) {
		BombParachute = nullptr;
	}
	if (Same(Parachute, address)) {
		Parachute = nullptr;
	}
	if (Same(SmallFire, address)) {
		SmallFire = nullptr;
	}
	if (Same(LargeFire, address)) {
		LargeFire = nullptr;
	}
	if (Same(DropZoneAnim, address)) {
		DropZoneAnim = nullptr;
	}
	if (Same(UnitCrateType, address)) {
		UnitCrateType = nullptr;
	}
	if (Same(Paratrooper, address)) {
		Paratrooper = nullptr;
	}
	if (Same(AlliedDisguise, address)) {
		AlliedDisguise = nullptr;
	}
	if (Same(SovietDisguise, address)) {
		SovietDisguise = nullptr;
	}
	if (Same(ThirdDisguise, address)) {
		ThirdDisguise = nullptr;
	}
	if (Same(Technician, address)) {
		Technician = nullptr;
	}
	if (Same(Engineer, address)) {
		Engineer = nullptr;
	}
	if (Same(Pilot, address)) {
		Pilot = nullptr;
	}
	if (Same(AlliedCrew, address)) {
		AlliedCrew = nullptr;
	}
	if (Same(SovietCrew, address)) {
		SovietCrew = nullptr;
	}
	if (Same(ThirdCrew, address)) {
		ThirdCrew = nullptr;
	}
	if (Same(GDIGateOne, address)) {
		GDIGateOne = nullptr;
	}
	if (Same(GDIGateTwo, address)) {
		GDIGateTwo = nullptr;
	}
	if (Same(NodGateOne, address)) {
		NodGateOne = nullptr;
	}
	if (Same(NodGateTwo, address)) {
		NodGateTwo = nullptr;
	}
	if (Same(WallTower, address)) {
		WallTower = nullptr;
	}
	if (Same(GDIPowerPlant, address)) {
		GDIPowerPlant = nullptr;
	}
	if (Same(NodRegularPower, address)) {
		NodRegularPower = nullptr;
	}
	if (Same(NodAdvancedPower, address)) {
		NodAdvancedPower = nullptr;
	}
	if (Same(ThirdPowerPlant, address)) {
		ThirdPowerPlant = nullptr;
	}
	// QUIRK: a match of PrerequisiteProcAlternate (+0x400) clears ThirdPowerPlant (+0x8A8), not itself.
	if (Same(PrerequisiteProcAlternate, address)) {
		ThirdPowerPlant = nullptr;
	}
	if (Same(NukeProjectile, address)) {
		NukeProjectile = nullptr;
	}
	if (Same(NukeDown, address)) {
		NukeDown = nullptr;
	}
	if (Same(EMPulseProjectile, address)) {
		EMPulseProjectile = nullptr;
	}
	if (Same(TireVoxelDebris, address)) {
		TireVoxelDebris = nullptr;
	}
	if (Same(ScrapVoxelDebris, address)) {
		ScrapVoxelDebris = nullptr;
	}
	if (Same(AtmosphereEntry, address)) {
		AtmosphereEntry = nullptr;
	}
	if (Same(InfantryExplode, address)) {
		InfantryExplode = nullptr;
	}
	if (Same(IonBlast, address)) {
		IonBlast = nullptr;
	}
	if (Same(IonBeam, address)) {
		IonBeam = nullptr;
	}
	if (Same(ChronoBlast, address)) {
		ChronoBlast = nullptr;
	}
	if (Same(ChronoBlastDest, address)) {
		ChronoBlastDest = nullptr;
	}
	if (Same(ChronoPlacement, address)) {
		ChronoPlacement = nullptr;
	}
	if (Same(ChronoBeam, address)) {
		ChronoBeam = nullptr;
	}
	if (Same(WarpIn, address)) {
		WarpIn = nullptr;
	}
	if (Same(WarpOut, address)) {
		WarpOut = nullptr;
	}
	if (Same(WarpAway, address)) {
		WarpAway = nullptr;
	}
	if (Same(ChronoSparkle1, address)) {
		ChronoSparkle1 = nullptr;
	}
	if (Same(IronCurtainInvokeAnim, address)) {
		IronCurtainInvokeAnim = nullptr;
	}
	if (Same(ForceShieldInvokeAnim, address)) {
		ForceShieldInvokeAnim = nullptr;
	}
	if (Same(WeaponNullifyAnim, address)) {
		WeaponNullifyAnim = nullptr;
	}
	if (Same(Dig, address)) {
		Dig = nullptr;
	}
	if (Same(BarrelExplode, address)) {
		BarrelExplode = nullptr;
	}
	if (Same(BarrelParticle, address)) {
		BarrelParticle = nullptr;
	}
	if (Same(DropPodPuff, address)) {
		DropPodPuff = nullptr;
	}
	if (Same(LightningWarhead, address)) {
		LightningWarhead = nullptr;
	}
	if (Same(DominatorWarhead, address)) {
		DominatorWarhead = nullptr;
	}
	if (Same(RadSiteWarhead, address)) {
		RadSiteWarhead = nullptr;
	}
	Forget(BarrelDebris, address);
	Forget(OnFire, address);
	Forget(TreeFire, address);
	Forget(SplashList, address);
	Forget(Scorches, address);
	Forget(Scorches1, address);
	Forget(Scorches2, address);
	Forget(Scorches3, address);
	Forget(Scorches4, address);
	Forget(BaseUnit, address);
	Forget(DefaultMirageDisguises, address);
	Forget(HarvesterUnit, address);
	Forget(SecretInfantry, address);
	Forget(SecretUnits, address);
	Forget(SecretBuildings, address);
	Forget(RepairBay, address);
	Forget(Shipyard, address);
	Forget(BuildConst, address);
	Forget(BuildPower, address);
	Forget(BuildRefinery, address);
	Forget(BuildBarracks, address);
	Forget(BuildTech, address);
	Forget(BuildWeapons, address);
	Forget(AlliedBaseDefenses, address);
	Forget(SovietBaseDefenses, address);
	Forget(ThirdBaseDefenses, address);
	Forget(BuildDefense, address);
	Forget(BuildPDefense, address);
	Forget(BuildAA, address);
	Forget(BuildHelipad, address);
	Forget(BuildRadar, address);
	Forget(ConcreteWalls, address);
	Forget(NSGates, address);
	Forget(EWGates, address);
	Forget(BuildNavalYard, address);
	Forget(BuildDummy, address);
	Forget(NeutralTechBuildings, address);
	Forget(PadAircraft, address);
	Forget(DeadBodies, address);
	Forget(DropPod, address);
	Forget(MetallicDebris, address);  // through 0x67C360
	Forget(BridgeExplosions, address);
	Forget(WeatherConClouds, address);  // through 0x67C360
	Forget(WeatherConBolts, address);
	Forget(AmerParaDropInf, address);  // through 0x67C3F0
	Forget(AllyParaDropInf, address);
	Forget(SovParaDropInf, address);  // through 0x67C3F0
	Forget(YuriParaDropInf, address);  // through 0x67C3F0
	Forget(AnimToInfantry, address);
	Forget(DamageFireTypes, address);  // through 0x67C360
}

// The INI constructors of the warhead, weapon and ore types and the two
// FindOrAllocates (wave 14a): every stored default, the lists the type
// joins, the lookup by name; the ore type's CRC. Expected values by hand
// from the pseudocode and the disassembly.
// VERIFIES 0x75CEC0
// VERIFIES 0x75E3B0
// VERIFIES 0x771C70
// VERIFIES 0x772FA0
// VERIFIES 0x7216C0
// VERIFIES 0x721DC0
#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestConstructor()
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const before = WarheadTypeClass::Array.Count;
	int const listenersBefore = listeners.Count;
	WarheadTypeClass * const ap = new WarheadTypeClass("AP");
	Check("ctor: the name", std::strcmp(ap->ID, "AP") == 0);
	Check("ctor: appended to Array", WarheadTypeClass::Array.Count == before + 1
		&& WarheadTypeClass::Array.Items[before] == ap);
	Check("ctor: appended to the invalid-type list", listeners.Count == listenersBefore + 1
		&& listeners.Items[listenersBefore] == ap);

	bool verses = true;
	for (double const v : ap->Verses) {
		verses = verses && v == 1.0;
	}
	Check("ctor: all eleven Verses 1.0", verses);
	Check("ctor: doubles", ap->Deform == 0.0 && ap->ProneDamage == 1.0);
	Check("ctor: the delay kill", !ap->CausesDelayKill && ap->DelayKillFrames == 5 && ap->DelayKillAtMax == 1.0f);
	Check("ctor: the blast", ap->DeformTreshold == 0 && ap->InfDeath == 0 && ap->CellSpread == 0.0f
		&& ap->CellInset == 0.0f && ap->PercentAtMax == 1.0f && ap->CombatLightSize == 0.0f && ap->Particle == nullptr);
	Check("ctor: the flags off", !ap->Wall && !ap->WallAbsoluteDestroyer && !ap->PenetratesBunker && !ap->Wood
		&& !ap->Tiberium && !ap->unknown_bool_149 && !ap->Sparky && !ap->Sonic && !ap->Fire && !ap->Conventional
		&& !ap->Rocker && !ap->DirectRocker && !ap->Bright && !ap->CLDisableRed && !ap->CLDisableGreen
		&& !ap->CLDisableBlue && !ap->EMEffect && !ap->MindControl && !ap->Poison && !ap->IvanBomb
		&& !ap->ElectricAssault && !ap->Parasite && !ap->Temporal && !ap->IsLocomotor && !ap->Airstrike
		&& !ap->Psychedelic && !ap->BombDisarm && ap->Paralyzes == 0 && !ap->Culling && !ap->MakesDisguise
		&& !ap->NukeMaker && !ap->Radiation && !ap->PsychicDamage && !ap->Bullets && !ap->Veinhole);
	Check("ctor: allies affected", ap->AffectsAllies);
	unsigned char const locomotor[16] = {0x47, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11,
		0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1};
	Check("ctor: the locomotor id's bytes", std::memcmp(&ap->Locomotor, locomotor, 16) == 0);
	Check("ctor: no shake", ap->ShakeXlo == 0 && ap->ShakeXhi == 0 && ap->ShakeYlo == 0 && ap->ShakeYhi == 0);
	Check("ctor: empty lists", ap->AnimList.Count == 0 && ap->AnimList.Items == nullptr && ap->AnimList.CapacityIncrement == 10
		&& ap->DebrisTypes.Count == 0 && ap->DebrisTypes.Items == nullptr && ap->DebrisTypes.CapacityIncrement == 10
		&& ap->DebrisMaximums.Count == 0 && ap->DebrisMaximums.Items == nullptr && ap->DebrisMaximums.CapacityIncrement == 10);
	Check("ctor: no debris", ap->MaxDebris == 0 && ap->MinDebris == 0);

	// The destructor takes it out of both lists again.
	delete ap;
	Check("dtor: out of both lists", WarheadTypeClass::Array.Count == before && listeners.Count == listenersBefore);
}

void TestFindOrAllocate()
{
	int const before = WarheadTypeClass::Array.Count;
	Check("none: null", WarheadTypeClass::FindOrAllocate("none") == nullptr);
	Check("<NONE>: null, case ignored", WarheadTypeClass::FindOrAllocate("<NONE>") == nullptr);
	Check("none: nothing made", WarheadTypeClass::Array.Count == before);

	WarheadTypeClass * const he = WarheadTypeClass::FindOrAllocate("HE");
	Check("made: named, appended", he != nullptr && std::strcmp(he->ID, "HE") == 0
		&& WarheadTypeClass::Array.Count == before + 1 && WarheadTypeClass::Array.Items[before] == he);
	Check("made: the INI defaults", he != nullptr && he->AffectsAllies && he->Verses[10] == 1.0);
	Check("found: case ignored", WarheadTypeClass::FindOrAllocate("he") == he
		&& WarheadTypeClass::Array.Count == before + 1);
	WarheadTypeClass * const fire = WarheadTypeClass::FindOrAllocate("Fire");
	Check("another: made after", fire != nullptr && fire != he && WarheadTypeClass::Array.Count == before + 2
		&& WarheadTypeClass::FindOrAllocate("FIRE") == fire);
	delete fire;
	delete he;
	Check("both gone", WarheadTypeClass::Array.Count == before);
}

void TestWeapon()
{
	int const before = WeaponTypeClass::Array.Count;
	int const listenersBefore = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	WeaponTypeClass * const gun = new WeaponTypeClass("105mm");
	Check("weapon: the name, appended to Array only", std::strcmp(gun->ID, "105mm") == 0
		&& WeaponTypeClass::Array.Count == before + 1 && WeaponTypeClass::Array.Items[before] == gun
		&& PointerExpiredNotification::NotifyInvalidType.Array.Count == listenersBefore);
	Check("weapon: one shot a salvo", gun->Burst == 1);
	Check("weapon: the true flags", gun->DecloakToFire && gun->RevealOnFire && gun->FireWhileMoving
		&& gun->FireInTransport);
	Check("weapon: a 10-frame laser", gun->LaserDuration == 10);
	Check("weapon: the numbers zero", gun->AmbientDamage == 0 && gun->Damage == 0 && gun->Speed == 0
		&& gun->ROF == 0 && gun->Range == 0 && gun->MinimumRange == 0 && gun->DisguiseFakeBlinkTime == 0
		&& gun->RadLevel == 0);
	Check("weapon: the pointers null", gun->Projectile == nullptr && gun->Warhead == nullptr
		&& gun->OccupantAnim == nullptr && gun->AssaultAnim == nullptr && gun->OpenToppedAnim == nullptr
		&& gun->AttachedParticleSystem == nullptr);
	Check("weapon: black lasers", gun->LaserInnerColor.R == 0 && gun->LaserInnerColor.G == 0
		&& gun->LaserInnerColor.B == 0 && gun->LaserOuterColor.R == 0 && gun->LaserOuterColor.G == 0
		&& gun->LaserOuterColor.B == 0 && gun->LaserOuterSpread.R == 0 && gun->LaserOuterSpread.G == 0
		&& gun->LaserOuterSpread.B == 0);
	Check("weapon: the other flags off", !gun->UseFireParticles && !gun->UseSparkParticles && !gun->OmniFire
		&& !gun->DistributedWeaponFire && !gun->IsRailgun && !gun->Lobber && !gun->Bright && !gun->IsSonic
		&& !gun->Spawner && !gun->LimboLaunch && !gun->CellRangefinding && !gun->FireOnce && !gun->NeverUse
		&& !gun->TerrainFire && !gun->SabotageCursor && !gun->MigAttackCursor && !gun->DisguiseFireOnly
		&& !gun->InfiniteMindControl && !gun->DrainWeapon && !gun->Suicide && !gun->TurboBoost && !gun->Supress
		&& !gun->Camera && !gun->Charges && !gun->IsLaser && !gun->DiskLaser && !gun->IsLine && !gun->IsBigLaser
		&& !gun->IsHouseColor && !gun->IonSensitive && !gun->AreaFire && !gun->IsElectricBolt
		&& !gun->DrawBoltAsLaser && !gun->IsAlternateColor && !gun->IsRadBeam && !gun->IsRadEruption
		&& !gun->IsMagBeam);
	Check("weapon: empty lists", gun->Report.Count == 0 && gun->Report.CapacityIncrement == 10
		&& gun->DownReport.Count == 0 && gun->DownReport.CapacityIncrement == 10 && gun->Anim.Count == 0
		&& gun->Anim.CapacityIncrement == 10);

	Check("weapon: none is null", WeaponTypeClass::FindOrAllocate("NONE") == nullptr
		&& WeaponTypeClass::FindOrAllocate("<none>") == nullptr);
	Check("weapon: found by name, case ignored", WeaponTypeClass::FindOrAllocate("105MM") == gun
		&& WeaponTypeClass::Array.Count == before + 1);
	WeaponTypeClass * const laser = WeaponTypeClass::FindOrAllocate("Laser");
	Check("weapon: made when missing", laser != nullptr && laser != gun && std::strcmp(laser->ID, "Laser") == 0
		&& WeaponTypeClass::Array.Count == before + 2 && WeaponTypeClass::Array.Items[before + 1] == laser
		&& laser->Burst == 1);
	delete laser;
	delete gun;
	Check("weapon: both gone", WeaponTypeClass::Array.Count == before);
}

void TestTiberium()
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const before = TiberiumClass::Array.Count;
	int const listenersBefore = listeners.Count;
	Unsorted::CurrentFrame = 1234;
	TiberiumClass * const ore = new TiberiumClass("Riparius");
	TiberiumClass * const gems = new TiberiumClass("Cruentus");
	Check("ore: the name", std::strcmp(ore->ID, "Riparius") == 0);
	Check("ore: indexed by the count before", ore->ArrayIndex == before && gems->ArrayIndex == before + 1
		&& TiberiumClass::Array.Count == before + 2 && TiberiumClass::Array.Items[before] == ore
		&& TiberiumClass::Array.Items[before + 1] == gems);
	Check("ore: in the invalid-type list", listeners.Count == listenersBefore + 2
		&& listeners.Items[listenersBefore] == ore && listeners.Items[listenersBefore + 1] == gems);
	Check("ore: both percentages 0.1", ore->SpreadPercentage == 0.1 && ore->GrowthPercentage == 0.1);
	Check("ore: the numbers zero", ore->Spread == 0 && ore->Growth == 0 && ore->Value == 0 && ore->Power == 0
		&& ore->Color == 0 && ore->Image == nullptr && ore->NumFrames == 0 && ore->NumImages == 0
		&& ore->NumSlopes == 0 && ore->Debris.Count == 0 && ore->Debris.CapacityIncrement == 10);
	Check("ore: the logics empty", ore->SpreadLogic.Count == 0 && ore->SpreadLogic.Queue == nullptr
		&& ore->SpreadLogic.CellIndexesWithTiberium == nullptr && ore->SpreadLogic.Nodes == nullptr
		&& ore->GrowthLogic.Count == 0 && ore->GrowthLogic.Queue == nullptr
		&& ore->GrowthLogic.CellIndexesWithTiberium == nullptr && ore->GrowthLogic.Nodes == nullptr);
	Check("ore: the timers started now with nothing left", ore->SpreadLogic.Timer.StartTime == 1234
		&& ore->SpreadLogic.Timer.TimeLeft == 0 && ore->GrowthLogic.Timer.StartTime == 1234
		&& ore->GrowthLogic.Timer.TimeLeft == 0);

	// The CRC: AbstractTypeClass's part, then seven ints in this order.
	ore->Spread = 3;
	ore->Growth = 5;
	ore->Value = 25;
	ore->Power = 7;
	ore->Color = 11;
	ore->NumFrames = 12;
	ore->NumImages = 4;
	ore->NumSlopes = 99;          // not in the CRC
	ore->SpreadPercentage = 0.25; // not in the CRC
	CRCEngine got;
	ore->ComputeCRC(got);
	CRCEngine want;
	ore->AbstractTypeClass::ComputeCRC(want);
	for (int const v : {3, 5, 25, 7, 11, 12, 4}) {
		want(v);
	}
	Check("ore: the CRC", got() == want());
	CRCEngine other;
	ore->NumSlopes = 1;
	ore->SpreadPercentage = 0.5;
	ore->ComputeCRC(other);
	Check("ore: slopes and percentages not counted", other() == got());

	// The destructor (wave 18b) takes both out of both lists.
	delete gems;
	delete ore;
	Check("ore: the lists put back by the destructors", TiberiumClass::Array.Count == before
		&& listeners.Count == listenersBefore);
	Unsorted::CurrentFrame = 0;
}

} // namespace

int main()
{
	// The destructors announce the expired pointer, which the rules hear.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestConstructor();
	TestFindOrAllocate();
	TestWeapon();
	TestTiberium();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

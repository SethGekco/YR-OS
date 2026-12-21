// BuildingClass::ReceiveDamage (slot 91). Converted from the disassembly:
// the pseudocode loses the switch's fall-through from NowYellow into
// NowRed and mixes up the stack slots of the docked units' damage.
#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <new>

namespace {

// fcomp against [AudioVisual] ConditionYellow with C0 | C3: damaged means
// "not above" (an unordered compare included).
bool Damaged(BuildingClass const * building)
{
	return !(building->GetHealthPercentage() > RulesClass::Instance->ConditionYellow); // +0x1700
}

// A Sparky hit on one foundation cell: a roll of 0 to the foundation's
// width + height + 5 (the scenario's random numbers); 1 to 5 sets the
// first [AudioVisual] OnFire animation looping 1 to 3 times, 6 to 8 the
// second, 9 the third once; other rolls nothing. The animation stands
// 0x60 leptons from the cell's centre in a random direction and follows
// the building.
void SetOnFire(BuildingClass * building, CoordStruct const & centre)
{
	BuildingTypeClass const * const type = building->Type; // +0x520
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230; +0x218
	int const roll = random.RandomRanged(0, type->GetFoundationHeight(false) + type->GetFoundationWidth() + 5);
	int fire = 0;
	if (roll >= 1 && roll <= 5) {
		fire = 0;
	} else if (roll >= 6 && roll <= 8) {
		fire = 1;
	} else if (roll == 9) {
		fire = 2;
	} else {
		return;
	}
	// The memory comes first (0x7C8E17); a failed allocation draws no
	// more random numbers.
	void * const memory = ::operator new(sizeof(AnimClass), std::nothrow);
	if (memory == nullptr) {
		return;
	}
	int const loops = fire == 2 ? 1 : random.RandomRanged(1, 3);
	AnimTypeClass * const fireType = RulesClass::Instance->OnFire.Items[fire]; // +0xB78, read unchecked
	CoordStruct near;
	MapClass::GetRandomCoordsNear(near, centre, 0x60, false); // 0x49F420
	AnimClass * const anim = new (memory) AnimClass(fireType, near, 0, loops, 0x600, 0, false); // 0x421EA0
	anim->SetOwnerObject(building); // 0x424B50
}

} // namespace

// gamemd 0x442230 BuildingClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
// (Ghidra's FUN_00442230; slot 91 of BuildingClass's vtable.)
DamageState BuildingClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	// A building hitting itself does nothing unless the type may.
	// LIBRARY Delta3 AllowDamageOnSelf= (Phobos 0.3): unless the warhead may.
	if (this == attacker && !attacker->GetTechnoType()->DamageSelf
		&& !(Library::Points && Library::Delta3::Damages_Self(warhead))) { // slot 33; +0xCA0
		return DamageState::Unaffected;
	}
	(void)GetHealthPercentage(); // asked; the answer is popped (fstp)
	int const oldShape = GetShapeNumber(); // 0x43EF90

	// The owner hears of the attack.
	// LIBRARY Delta6 (Phobos 0.5's fix): not of an ally's hit, nor of one
	// that deals nothing.
	if (attacker != nullptr && !IsStrange() // slot 32
		&& !(Library::Points && Library::Delta6::Quiet_Hit(Owner, attacker, *damage))) {
		Owner->LATime = Unsorted::CurrentFrame;                   // +0x21C; +0x54D8; 0xA8ED84
		Owner->LAEnemy = attacker->GetOwningHouse()->ArrayIndex;  // slot 15, read unchecked; +0x54DC
		// The attacker is passed as it is, whatever it is (TechnoClass's
		// body, called directly).
		TechnoClass::BaseIsAttacked(static_cast<TechnoClass *>(attacker)); // 0x708080
	}

	CellStruct const * cells = GetFoundationData(false); // slot 66

	// The radio contacts, collected in a DynamicVectorClass on the stack
	// (AddItem inlined).
	DynamicVectorClass<TechnoClass *> contacts;
	for (int i = 0; i < RadioLinks.Capacity; ++i) { // +0xE8
		TechnoClass * const contact = static_cast<RadioClass const *>(this)->GetNthLink(i); // 0x65AD30
		if (contact != nullptr) {
			contacts.AddItem(contact);
		}
	}

	if (Type->LaserFence && !ignoreDefenses) { // +0x520; +0x16BF
		return DamageState::Unaffected;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 Firestorm (Ares 0.A): a burning section takes
		// none; its weapon's drain is shortened.
		if (!ignoreDefenses && Library::Gamma7::Firestorm_Absorbs(this, damage)) {
			return DamageState::Unaffected;
		}
	}
	if (Type->BridgeRepairHut && Type->Immune) { // +0x16B6, +0x233
		return DamageState::Unaffected;
	}

	if constexpr (Library::Points) {
		// LIBRARY Gamma1 UC.PassThrough= (Ares 0.1): the shot hits an
		// occupant instead.
		if (Library::Gamma1::Pass_Through(this, damage, warhead, attacker, ignoreDefenses, attackingHouse)) {
			return DamageState::Unaffected;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 LightningRod.Modifier= (Ares 0.2).
		Library::Gamma2::Rod_Damage(this, damage);
	}
	DamageState result = DamageState::Unaffected;
	if (Health != 0) { // +0x6C
		// TechnoClass's body, called directly.
		result = TechnoClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses, preventPassengerEscape,
			attackingHouse); // 0x701900
		if (!IsAlive) { // +0x90
			return result;
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta4 BunkerPenetrationLevel= (NPatch Extended).
			if (result != DamageState::Unaffected) {
				Library::Beta4::Penetrate(this, warhead, attacker);
			}
			// LIBRARY Beta4 fix 65 (NPatch Extended): exactly half is yellow.
			if (result == DamageState::Unchanged && Library::Beta4::Reaches_Half(this, *damage)) {
				result = DamageState::NowYellow;
			}
		}
		switch (result) {
		case DamageState::NowYellow:
			// The smoke of the natural particle system thickens: its spawn
			// interval half as long again (the float 1.5 at 0x7E4460; the
			// product is exact).
			if (NaturalParticleSystem != nullptr) { // +0x30C
				NaturalParticleSystem->SpawnFrames = FPU::Chop_To_Float(NaturalParticleSystem->SpawnFrames * 1.5); // +0xE8
			}
			[[fallthrough]];
		case DamageState::NowRed:
			// LIBRARY Delta6 DisableDamageSound= (Phobos 0.5): not this either.
			if (GetTechnoType()->DamageSound == -1 && !(Library::Points && Library::Delta6::Quiet_Damage(this))) { // slot 33; +0x538
				CoordStruct const where = Location; // +0x9C, copied
				VocClass::PlayAtPos(RulesClass::Instance->BuildingDamageSound, where, 0); // +0x714; 0x750E20
			}
			// Each foundation cell's centre on the ground; a Sparky warhead
			// may set it on fire.
			for (; !(cells->X == 0x7FFF && cells->Y == 0x7FFF); ++cells) {
				CellStruct const offset = *cells;
				CellStruct origin;
				CellStruct const * const at = GetMapCoords(&origin); // slot 110
				short const x = static_cast<short>(offset.X + at->X);
				short const y = static_cast<short>(at->Y + offset.Y);
				CoordStruct centre{x * 256 + 0x80, y * 256 + 0x80, 0};
				centre.Z = MapClass::Instance.GetZPos(centre); // 0x87F7E8; 0x578080
				if (warhead->Sparky) { // +0x14A
					SetOnFire(this, centre);
				}
			}
			break;
		case DamageState::NowDead: {
			// The bunkered unit leaves the list and the bunker.
			if (BunkerLinkedItem != nullptr) { // +0x2E4
				int const index = contacts.FindItemIndex(BunkerLinkedItem); // vector slot 4
				if (index != -1 && index < contacts.Count) {
					contacts.RemoveItem(index); // inlined
				}
				UnloadBunker(); // 0x4593A0
			}
			if (CaptureManager != nullptr) { // +0x2BC
				CaptureManager->FreeAll(); // 0x472140
			}
			if (LocomotorTarget != nullptr) { // +0x2AC
				ReleaseLocomotor(true); // 0x70FEE0
			}
			// A docked unit within a cell's width of the building (or any,
			// on a helipad) dies with it: ten times its Strength of
			// C4Warhead; the others are told to leave and stop queueing.
			for (int i = 0; i < contacts.Count; ++i) {
				TechnoClass * const contact = contacts.Items[i];
				CoordStruct theirs;
				CoordStruct const * const from = contact->GetCoords(&theirs); // slot 18
				CoordStruct ours;
				CoordStruct const * const to = GetCoords(&ours);
				int const apart = Math::Length(Vector3D<int>(to->X - from->X, to->Y - from->Y, to->Z - from->Z)); // 0x41C230, 0x41C380
				if (apart < 0x100 || Type->Helipad) { // +0x16CB
					int kill = contact->GetTechnoType()->Strength * 10; // slot 33; +0xA0
					contact->ReceiveDamage(&kill, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; +0xFA8
				} else {
					SendCommand(RadioCommand::NotifyLeave, contact); // slot 158
					contact->QueueUpToEnter = nullptr;                // +0x500
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta6 PreventOccupantEscape=,
				// PreventPassengerEscape=, PreventCrewEscape= (Phobos 0.5):
				// the occupants and passengers die here; no survivors.
				Library::Delta6::Begin_Dying(this, warhead, attacker);
			}
			// The list is cleared and given its old capacity back (vector
			// slots 3 and 2) before it goes: memory only.
			if (Type->CanBeOccupied) { // +0x157B
				EjectOccupants(false, false); // 0x457DE0
			}
			if (LightSource != nullptr) { // +0x614
				LightSource->Deactivate(false); // 0x554A80
			}
			Destory(0, static_cast<TechnoClass *>(attacker), ignoreDefenses, *cells); // slot 315
			if constexpr (Library::Points) {
				Library::Delta6::End_Dying(this);
			}
			// A planted C4 with time left finishes the building (the timer
			// read inlined).
			if (C4Timer.GetTimeLeft() > 0) { // +0x528
				UnInit();          // slot 62
				AfterDestruction(); // 0x441F60
			}
			break;
		}
		case DamageState::PostMortem:
			if constexpr (Library::Points) {
				// LIBRARY Beta4 fix 81 (NPatch Extended): a planted C4.
				if (Library::Beta4::C4_Alarm(this, attacker)) {
					Owner->BuildingUnderAttack(this); // 0x4F93E0
				}
			}
			return result;
		default:
			break;
		}
	}

	// A building that is no longer alive answers NowDead, whatever the
	// damage did.
	if (!IsAlive) {
		return DamageState::NowDead;
	}

	if (attacker != nullptr && result != DamageState::Unaffected) {
		// LIBRARY Delta4 Nonprovocative= (Phobos 0.4): no announcement.
		if (!Type->Insignificant && !IsStrange() // +0x232; slot 32
			&& !(Library::Points && Library::Delta4::Nonprovocative(warhead))) {
			WarheadTypeClass const * hitBefore = nullptr;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Malicious= (Ares 0.2): the warhead, for a
				// deployed ore miner's announcement.
				hitBefore = Library::Gamma2::Hit_By(warhead);
			}
			Owner->BuildingUnderAttack(this); // 0x4F93E0
			if constexpr (Library::Points) {
				Library::Gamma2::Hit_By(hitBefore);
			}
		}
		// The attacker's house goes into the field YRpp names
		// OwnerCountryIndex.
		OwnerCountryIndex = attacker->GetOwningHouse()->ArrayIndex; // slot 15; +0x30; +0x53C
		// Not being sold, not hit by an ally, with a weapon 0 whose
		// projectile is not AA (asked twice) and no target in reach: an
		// aircraft attacker, or one of a human owner without
		// PlayerReturnFire, only turns the building (powered, not turning
		// already) to a random facing; any other is taken as the target.
		if (CurrentMission != Mission::Selling && !Owner->IsAlliedWith(attacker) // +0xAC; 0x4F9A90
			&& GetWeapon(0)->WeaponType != nullptr                              // slot 254
			&& !GetWeapon(0)->WeaponType->Projectile->AA                        // +0xA0; +0x2A4
			&& (Target == nullptr || !IsCloseEnoughToAttack(Target))) {         // +0x2B4; slot 235
			if (attacker->WhatAmI() == AbstractType::Aircraft                   // slot 11
				|| (Owner->IsControlledByHuman() && !RulesClass::Instance->PlayerReturnFire)) { // 0x50B730; +0x17EC
				if (!PrimaryFacing.IsRotating() && IsPowerOnline()) { // +0x388; 0x4C9480; slot 212
					// The random byte is the facing's high byte. The
					// padding half carries a stale stack half-word in the
					// original; it is 0 here.
					unsigned char const turn = static_cast<unsigned char>(ScenarioClass::Instance->Random.Random()); // 0x65C780
					PrimaryFacing.SetDesired(DirStruct{static_cast<unsigned short>(turn << 8), 0}); // 0x4C9220
				}
			} else if constexpr (Library::Points) {
				// LIBRARY Gamma6 (Ares 0.6): the open-topped transport a
				// passenger fired from.
				SetTarget(Library::Gamma6::Retaliation_Target(attacker));
			} else {
				SetTarget(attacker); // slot 242
			}
		}
	}

	// The damaged animations follow the health (ToggleDamagedAnims,
	// 0x451EE0, inlined), after a hit that did something and when the
	// building's picture changed (then redrawn too).
	if (result != DamageState::Unaffected) {
		ToggleDamagedAnims(Damaged(this));
	}
	if (oldShape != GetShapeNumber()) {
		NeedsRedraw = true; // +0x80
		ToggleDamagedAnims(Damaged(this));
	}
	return result;
}

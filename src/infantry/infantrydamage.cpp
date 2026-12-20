// InfantryClass::ReceiveDamage (slot 91, wave 20b, lower range), read in
// the disassembly of 0x517FA0.
#include "infantry/infantryclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"
#include "library/alpha5.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "spawn/slavemanagerclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

namespace {

// The zero position (this file's copy at 0xA8F200).
bool IsZero(CoordStruct const & coords)
{
	return coords.X == InitialValues::g_a8f200 && coords.Y == InitialValues::g_a8f204
		&& coords.Z == InitialValues::g_a8f208;
}

// An animation of `type` at `where` as every one of this function is
// made (0x421EA0): no loop delay, one loop, flags 0x600, no Z
// adjustment, not reversed. Null only when the block cannot be had; the
// callers that use the animation afterwards skip that (the original reads
// through the null pointer).
AnimClass * Animate(AnimTypeClass * type, CoordStruct const & where)
{
	return GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false);
}

// The InfantryVirus animation is made at `where`, the particle its type
// spawns (SpawnsParticle) let out of the scenario's particle system at
// `where`, and the animation deleted again (slot 8 with 1). The
// animation's type, the particle type at that index and the particle
// system are read unchecked.
void LetOutVirus(CoordStruct const & where)
{
	AnimTypeClass * const type = RulesClass::Instance->InfantryVirus; // 0x8871E0 +0xAC
	if constexpr (Fixes::Enabled) {
		// FIX InfantryVirusUnchecked (see ReceiveDamage: nothing without
		// the type)
		if (type == nullptr) {
			return;
		}
	}
	AnimClass * const anim = Animate(type, where);
	if constexpr (Fixes::Enabled) {
		if (anim == nullptr) { // FIX InfantryVirusUnchecked
			return;
		}
	}
	int const index = anim->Type->SpawnsParticle; // +0xC8; +0x2CC
	ParticleSystemClass * const system = static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem); // 0xA8ED78
	bool spawn = true;
	if constexpr (Fixes::Enabled) {
		spawn = system != nullptr && index >= 0 && index < ParticleTypeClass::Array.Count; // FIX InfantryVirusUnchecked
	}
	if (spawn) {
		CoordStruct const here = where;
		system->SpawnParticle(ParticleTypeClass::Array.Items[index], &here); // 0xA83D9C; 0x62E430
	}
	if (anim != nullptr) {
		delete anim;
	}
}

// Whether a GroundType speed factor stops a walker: fcomp with 0.0
// (0x7E1748) and C3, so equal or unordered.
bool Unwalkable(float cost)
{
	return !(cost < 0.0f || cost > 0.0f);
}

// The killer whose house colours the animation: the attacker read as a
// techno (its Owner at +0x21C), whatever it is.
TechnoClass * AsKiller(ObjectClass * attacker)
{
	if constexpr (Fixes::Enabled) {
		// FIX InfantryKillerNotTechno (see ReceiveDamage: another attacker
		// counts as none)
		if (attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
			return nullptr;
		}
	}
	return static_cast<TechnoClass *>(attacker);
}

} // namespace

// gamemd 0x517FA0 InfantryClass::ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *)
DamageState InfantryClass::ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse)
{
	// A crawling soldier takes the warhead's prone share of a hit (fild,
	// fmul, _ftol), at least 1; the warhead read unchecked.
	bool prone = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullWarhead: the executable reads ProneDamage and
		// InfDeath through a null warhead (a fault); this leaves the hit as
		// it is and takes death 0.
		prone = warhead != nullptr;
	}
	if (Crawling && *damage > 0 && !ignoreDefenses && prone) { // +0x6DB
		*damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*damage), warhead->ProneDamage)); // +0xF8; 0x7C5F00
		if (*damage < 1) {
			*damage = 1;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Deployed.Damage= (Ares 0.1): a deployed soldier's
		// share.
		if (*damage > 0 && !ignoreDefenses && warhead != nullptr) {
			*damage = Library::Gamma1::Deployed_Damage(this, warhead, *damage);
		}
	}
	// An InfDeath 9 warhead does nothing to a soldier above the ground
	// (LIBRARY Delta4, Phobos 0.4: it does from Delta 4).
	if (warhead != nullptr && warhead->InfDeath == 9 && GetHeight() > 0 // +0x120; slot 114
		&& !(Library::Points && Library::Delta4::Air_Mutations())) {
		*damage = 0;
	}

	DamageState const result = FootClass::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
		preventPassengerEscape, attackingHouse); // 0x4D7330
	if (result == DamageState::PostMortem) {
		return DamageState::PostMortem;
	}
	if (result == DamageState::Unaffected) {
		return DamageState::Unaffected;
	}

	if (result != DamageState::NowDead) {
		// A computer player's engineer guarding goes hunting.
		if (!Owner->IsControlledByHuman() && Type->Engineer) { // +0x21C; 0x50B730; +0x6C0, +0xEC3
			Mission const mission = GetCurrentMission(); // slot 97, asked again for the second compare
			if (mission == Mission::Guard || GetCurrentMission() == Mission::Area_Guard) {
				QueueMission(Mission::Hunt, false); // slot 122
			}
		}
		if (attacker != nullptr) {
			// The attacker's position (the zero position, 0xA8F200, were
			// there none; only read with an attacker).
			CoordStruct const from = attacker->Location; // +0x9C
			bool held = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 PreventScatter= (Ares 0.7).
				held = Library::Gamma6::Prevent_Scatter(warhead);
			}
			if (held) {
			} else {
				Scatter(from, false, false); // slot 93
			}
			if (PanicDurationLeft < 100) { // +0x6D4
				if (Type->Fraidycat) { // +0xEBF
					PanicDurationLeft = 300;
					return result;
				}
				if (!Type->Fearless && !HasAbility(13)) { // +0xEBC; 0x70D0D0
					PanicDurationLeft = 100;
				}
				return result;
			}
		}
		if (!Type->Fearless && !HasAbility(13)) {
			// fcomp with C0 | C3: an unordered compare counts as "at or
			// below" both marks. The halving divides toward zero.
			int more = 50;
			if (GetHealthPercentage() > RulesClass::Instance->ConditionRed) { // 0x5F5C60; +0x1708
				more = 25;
			}
			if (GetHealthPercentage() > RulesClass::Instance->ConditionYellow) { // +0x1700
				more /= 2;
			}
			int const panic = PanicDurationLeft + more;
			PanicDurationLeft = panic < 300 ? panic : 300;
		}
		return result;
	}

	// The soldier is dead.
	if (SlaveOwner != nullptr && SlaveOwner->SlaveManager != nullptr) { // +0x2DC; +0x2D8
		SlaveOwner->SlaveManager->LostSlave(this); // 0x6B0A20
	}
	// The vehicle it manned as a gunner lets it go.
	if (Transporter != nullptr && Transporter->WhatAmI() == AbstractType::Unit // +0x11C; slot 11
		&& Transporter->GetTechnoType()->Gunner) { // slot 33; +0x805
		static_cast<FootClass *>(Transporter)->RemoveGunner(this); // slot 310
	}
	Destroyed(attacker);                  // slot 238
	StopMoving();                         // slot 320
	Stun();                               // slot 232
	QueueMission(Mission::None, false);   // slot 122
	QueueMission(Mission::Guard, false);
	NextMission();                        // slot 123
	KillPassengers(static_cast<TechnoClass *>(attacker)); // 0x707CB0; passed on unchecked, as the original

	// A Cyborg killed with the defenses ignored leaves no body behind; one
	// that was dropped as a bomb explodes.
	bool bodyless = false;
	if (ignoreDefenses && Type->Cyborg) { // +0xEAC
		bodyless = true;
		if (IsABomb) { // +0x8F
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 MakeInfantryOwner= on the generic deaths
				// (Ares 0.7), here and below.
				Library::Gamma6::Own_Death_Anim(Animate(RulesClass::Instance->InfantryExplode, Location), attacker,
					attackingHouse, Owner);
			} else {
				Animate(RulesClass::Instance->InfantryExplode, Location); // +0x9C
			}
		}
	}

	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Whether a death sequence plays (the body stays); false when an
	// animation stands for the soldier, who then goes.
	auto const dies = [&]() -> bool {
		RulesClass & rules = *RulesClass::Instance; // 0x8871E0
		if (GetHeight() <= 10 // slot 114
			&& map.GetTargetCell(Point2D{Location.X, Location.Y})->Land == LandType::Water && IsABomb) { // 0x565730; +0xEC
			// Dropped as a bomb into water: a wake and a splash 3 leptons
			// up. The original reads SplashList.Items[0] unchecked; an
			// empty list makes no splash here.
			Animate(rules.Wake, Location); // +0x94
			if (rules.SplashList.Count > 0) { // +0xBC0
				CoordStruct const above{Location.X, Location.Y, Location.Z + 3};
				Animate(rules.SplashList.Items[0], above); // +0xBC4
			}
			return false;
		}
		if (Type->Cyborg && Crawling) { // +0xEAC; +0x6DB
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryExplode, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryExplode, Location); // +0x9C
			}
			return false;
		}
		if (Type->JumpJet) { // +0xD94
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryExplode, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryExplode, Location);
			}
			return false;
		}

		// InfDeath read unchecked (FIX InfantryNullWarhead: 0 for none).
		int death = 0;
		if constexpr (Fixes::Enabled) {
			death = warhead != nullptr ? warhead->InfDeath : 0; // +0x120
		} else {
			death = warhead->InfDeath;
		}
		if constexpr (Library::Points) {
			// LIBRARY Beta6 FlyingDeath= (NPSE 2.0): always flung.
			if (Library::Beta4::Flying_Death(Type)) {
				death = 3;
			}
		}
		if (SequenceAnim == Sequence::Paradrop) { // +0x6C4
			if (death == 8) {
				// FIX InfantryVirusUnchecked: the executable makes the animation
				// of a null InfantryVirus type and reads its type, the particle
				// type at its SpawnsParticle index and the scenario's particle
				// system unchecked (faults for a null type or system, a read
				// outside the list for another index); this makes nothing
				// without the type and lets no particle out for an index
				// outside the list or without a particle system (LetOutVirus).
				LetOutVirus(Location);
			}
			death = 3;
		}
		// A laser fence fries.
		if (attacker != nullptr && attacker->WhatAmI() == AbstractType::Building // slot 11
			&& static_cast<BuildingClass *>(attacker)->Type->LaserFence) { // +0x520; +0x16BF
			death = 5;
		}

		DynamicVectorClass<AnimTypeClass *> const & deathAnims = Type->DeathAnims; // +0xE6C
		if (deathAnims.Count > 0) { // +0xE7C
			if (death < 0 || death >= deathAnims.Count || deathAnims.Items[death] == nullptr) { // +0xE70
				death = 0;
			}
			if (deathAnims.Items[death] != nullptr) {
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 MakeInfantryOwner= (Ares 0.1): one that
					// makes infantry, the victim its invoker.
					TechnoClass * const killer = AsKiller(attacker);
					Library::Gamma1::Own_Mutation(Animate(deathAnims.Items[death], Location), Owner,
						killer != nullptr ? killer->Owner : attackingHouse, Owner);
				} else {
					Animate(deathAnims.Items[death], Location);
				}
			}
			return false;
		}
		// LIBRARY Delta6 (Phobos 0.5's fix): a NotHuman soldier killed under
		// its parachute that may not crash explodes as any paratrooper
		// does (gamemd plays Die1, and the body falls to the ground).
		if (Type->NotHuman // +0xEAD
			&& !(Library::Points && Library::Delta6::In_Series() && SequenceAnim == Sequence::Paradrop
				&& !Type->Crashable)) { // +0xD95
			// LIBRARY Delta3 NotHuman.DeathSequence=, NotHuman.RandomDeathSequence= (Phobos 0.3).
			PlayAnim(Library::Points ? static_cast<Sequence>(Library::Delta3::Infantry_Death(Type, warhead, static_cast<int>(Sequence::Die1)))
				: Sequence::Die1, true, false); // slot 342
			if (death == 8) {
				LetOutVirus(Location);
			}
			return true;
		}

		// LIBRARY Alpha1 NewInfMutations: the mutant a new mutation makes
		// (null: the game's InfantryMutate).
		AnimTypeClass * newMutant = nullptr;
		if constexpr (Library::Points) {
			// LIBRARY Alpha1 NewInfDeaths: InfDeath 100 and up plays the
			// listed animation as the soldier's death, as 3 plays
			// InfantryExplode; 11 to 99 mutate as 9 does, into the listed
			// mutant.
			//
			// LIBRARY Alpha5 InfDeathAnim (1.08): the warhead's own
			// animation in their place, a mutation when it makes infantry.
			//
			// LIBRARY Gamma1 InfDeathAnim (Ares 0.1): the same, first.
			AnimTypeClass * own = Library::Gamma1::Inf_Death_Anim(warhead, death);
			if (own == nullptr) {
				own = Library::Alpha5::Inf_Death_Anim(warhead, death);
			}
			if (own != nullptr) {
				if (own->MakeInfantry == -1) { // +0x34C
					Animate(own, Location);
					return false;
				}
				newMutant = own;
				death = 9;
			} else if (AnimTypeClass * const type = Library::Alpha1::New_Infantry_Death(death)) {
				Animate(type, Location);
				return false;
			} else {
				newMutant = Library::Alpha1::New_Infantry_Mutation(death);
				if (newMutant != nullptr) {
					death = 9;
				}
			}
		}
		switch (death) {
		case 1:
			PlayAnim(Sequence::Die1, true, false);
			return true;
		case 2:
			PlayAnim(Sequence::Die2, true, false);
			return true;
		case 3:
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryExplode, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryExplode, Location); // +0x9C
			}
			return false;
		case 4:
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.FlamingInfantry, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.FlamingInfantry, Location); // +0xA0
			}
			return false;
		case 5:
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 InfantryElectrocuted (0.1): the rules'
				// animation, else ELECTRO.
				if (AnimTypeClass * const electro = Library::Gamma1::Infantry_Electrocuted()) {
					Library::Gamma6::Own_Death_Anim(Animate(electro, Location), attacker, attackingHouse, Owner);
					return false;
				}
			}
			// The second animation type of the list (0x8B4154, item 1),
			// read unchecked.
			if constexpr (Fixes::Enabled) {
				// FIX InfantryDeathAnimBound: the executable reads the second
				// animation type with no look at the count (past the list
				// with fewer than two); this makes nothing then.
				if (AnimTypeClass::Array.Count <= 1) {
					return false;
				}
			}
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(AnimTypeClass::Array.Items[1], Location), attacker,
					attackingHouse, Owner);
			} else {
				Animate(AnimTypeClass::Array.Items[1], Location);
			}
			return false;
		case 6:
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryHeadPop, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryHeadPop, Location); // +0xA4
			}
			return false;
		case 7:
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryNuked, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryNuked, Location); // +0xA8
			}
			return false;
		case 8: {
			AnimClass * const anim = Animate(rules.InfantryVirus, Location); // +0xAC
			if (anim != nullptr) {
				// FIX InfantryKillerNotTechno: the executable reads +0x21C of
				// any attacker as its owner; only a techno has that field
				// (another object's word there, or memory past a smaller one,
				// cannot be reproduced); this counts another attacker as none
				// (the attacking house is used; AsKiller).
				if (TechnoClass * const killer = AsKiller(attacker)) {
					anim->SetOwnerHouse(killer->Owner); // +0x21C; 0x424CA0
				} else if (attackingHouse != nullptr) {
					anim->SetOwnerHouse(attackingHouse);
				}
				if constexpr (Library::Points) {
					Library::Gamma6::Own_Death_Anim(anim, attacker, attackingHouse, Owner);
				}
			}
			return false;
		}
		case 9: {
			// Mutated: the soldier gives up its spot first.
			CoordStruct const here = Location;
			UnmarkAllOccupationBits(here); // slot 61
			CoordStruct at;
			GetCoords(&at); // slot 18
			CellClass * const cell = map.GetCellAt(CellStruct{static_cast<short>(at.X / 256),
				static_cast<short>(at.Y / 256)}); // 0x5657A0
			bool building = false;
			for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) { // +0xE4; +0x30
				if (object->WhatAmI() == AbstractType::Building) {
					building = true;
				}
			}
			// The foot column (0) of the cell's ground kind; a cell a
			// walker cannot cross takes a mutant only on a bridge.
			bool room = false;
			if (!Unwalkable(GroundType::Array[static_cast<int>(cell->Land)].Cost[0]) || OnBridge) { // 0x89EA40; +0x8C
				CoordStruct const where = Location;
				CoordStruct spot;
				map.GetTargetCell(Point2D{where.X, where.Y})
					->FindInfantrySubposition(&spot, where, false, false, false); // 0x481180
				room = !IsZero(spot) && !building;
			}
			if (!room) {
				PlayAnim(Sequence::Die2, true, false);
				return true;
			}
			MarkAllOccupationBits(Location); // slot 60
			AnimClass * mutant = nullptr;
			if constexpr (Library::Points) {
				mutant = Animate(newMutant != nullptr ? newMutant : rules.InfantryMutate, Location);
			} else {
				mutant = Animate(rules.InfantryMutate, Location); // +0xB4
			}
			if (mutant != nullptr) {
				// The killer's house, else the attacking house; the
				// mutant takes its colours (the colour scheme at the
				// house's index, unchecked); a killer's owner read unchecked.
				TechnoClass * const killer = AsKiller(attacker);
				HouseClass * house = killer != nullptr ? killer->Owner : attackingHouse; // +0x21C
				bool coloured = killer != nullptr || house != nullptr;
				if constexpr (Fixes::Enabled) {
					// FIX InfantryMutantNullOwner: the executable reads the
					// colour scheme index of a killer without an owner through
					// null; this leaves such a mutant with no house and no
					// colours.
					coloured = house != nullptr;
				}
				if constexpr (Library::Points) {
					// LIBRARY Gamma1 MakeInfantryOwner= (Ares 0.1): an
					// InfDeathAnim mutation's house, the killer its invoker.
					if (Library::Gamma1::Is_Death_Anim(warhead, newMutant)) {
						house = Library::Gamma1::Infantry_Owner(newMutant, house, house, Owner);
						coloured = house != nullptr;
					}
				}
				if (coloured) {
					mutant->SetOwnerHouse(house); // 0x424CA0
					mutant->LightConvert = ColorScheme::Array.Items[house->ColorSchemeIndex]->LightConvert; // 0xB054D4; +0x16054; +0x30C; +0xD4
				}
				if constexpr (Library::Points) {
					// The generic mutation (an InfDeathAnim one is Gamma 1's).
					if (!Library::Gamma1::Is_Death_Anim(warhead, newMutant)) {
						Library::Gamma6::Own_Death_Anim(mutant, attacker, attackingHouse, Owner);
					}
				}
				CoordStruct const spot = mutant->Location;
				mutant->MarkAllOccupationBits(spot); // slot 60 of the animation
			}
			return false;
		}
		case 10:
			if constexpr (Library::Points) {
				Library::Gamma6::Own_Death_Anim(Animate(rules.InfantryBrute, Location), attacker, attackingHouse, Owner);
			} else {
				Animate(rules.InfantryBrute, Location); // +0xB0
			}
			return false;
		default:
			return false;
		}
	};

	if (dies() && !bodyless) {
		return DamageState::NowDead;
	}
	// The soldier goes, unless its type crashes and the crash took it.
	if (!Type->Crashable || !Crash(nullptr)) { // +0xD95; slot 247
		UnInit(); // slot 62
	}
	return DamageState::NowDead;
}

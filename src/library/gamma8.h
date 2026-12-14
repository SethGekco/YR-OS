#pragma once

// Not game functions: library Gamma 8, Ares 0.C and 0.Cp1 (series A8;
// docs/LIBRARIES.md, "Gamma 8"; the survey re/survey/ares-0.C-changes.md).
// Gamma 8 carries Gamma 7 to 1: what 0.C changed asks for the series here
// (In_Series: Library::Gamma_Series() >= 8). Sources
// src/library/gamma8*.cpp.

class BuildingClass;
class CCINIClass;
class FootClass;
class INIClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma8 {

bool In_Series();

// The readers, from library.cpp's dispatch for the series: the techno
// types' keys, the warheads' and rules' [General], [AudioVisual] and
// [CrateRules] (the general ones from every INI read, the map's too).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_General(CCINIClass * ini);
void Reset();

// The economy (gamma8economy.cpp).
// - Bounty (new/bounty): [General] BountyEnablers= (BuildingTypes; none:
//   always), [AudioVisual] BountyDisplay= (no); [TechnoType] Bounty= (no;
//   the killer earns), Bounty.Display= (BountyDisplay), Bounty.Value= (0;
//   given, it sets the three below, those of an earlier INI too),
//   Bounty.RookieValue=, .VeteranValue=, .EliteValue= (the victim's worth
//   at its veterancy; negative takes money). Give_Bounty (TechnoClass::
//   RegisterDestruction, beside RockPatch's, so for kills by fire and by
//   crushing): a Bounty=yes destroyer of a house that is not the victim's
//   ally and owns an enabler (OwnedBuildingTypes) or none is listed earns
//   the victim's value; shown, Gamma 7's rising cash text at the victim.
//   Modelled: enemies only; the text Gamma 7's.
// - SlamSound= (BuildingSlam): Slam_Sound (HouseClass's placing, gamemd's
//   BuildingSlam for the placed building).
// - [CrateRules] RandomCrateMoney= (900; below 0 read as 0): Crate_Money_
//   Spread (CellClass's money crate, gamemd's 900).
// - FactoryPlant.Multiplier= (1.0): Plant_Bonus (TechnoTypeClass::
//   GetActualCost and GetRefund, over the house's FactoryPlant
//   multiplier): 1 - (1 - bonus) * multiplier.
// - [Warhead] UnitLost.Suppress= (no): Killed_By (FootClass::
//   ReceiveDamage, a death) notes the warhead; Unit_Lost_Suppressed
//   (FootClass::Destroyed, before the radar event and EVA_UnitLost): that
//   victim killed this frame by such a warhead.
void Give_Bounty(TechnoClass * victim, TechnoClass * destroyer);
int Slam_Sound(TechnoClass const * building, int stock);
int Crate_Money_Spread(int stock);
double Plant_Bonus(TechnoTypeClass const * type, double bonus);
void Killed_By(FootClass const * victim, WarheadTypeClass const * warhead);
bool Unit_Lost_Suppressed(FootClass const * victim);
void Read_Economy_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Economy_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Economy_General(CCINIClass * ini);
void Reset_Economy();

// Weapons (gamma8weapons.cpp).
// - NoAmmoWeapon= (-1), NoAmmoAmount= (0): No_Ammo_Weapon (the start of
//   TechnoClass::SelectWeapon, so after a unit's DeployFireWeapon): with
//   the ammo at or below the amount, only that weapon (-1: gamemd's
//   choice). Modelled: only a type with Ammo= above 0; an infantry type
//   with DeployFire=yes keeps gamemd's choice (InfantryClass's does not
//   ask TechnoClass's).
// - AttachEffect.InitialDelay= (0 frames): Initial_Effect_Delay (Gamma 4's
//   Update_Effects): the type's own effect first after that many frames.
// - [Projectile] SubjectToFirestorm= removed (IgnoresFirestorm, 0.A):
//   Projectile_Unshielded (Gamma 1's Firestorm_Stops) answers Gamma 1's
//   list before the series, no projectile from it on.
void Read_Weapon_Keys(TechnoTypeClass const * type, INIClass * ini);
int No_Ammo_Weapon(TechnoClass const * techno);
int Initial_Effect_Delay(TechnoTypeClass const * type);
bool Projectile_Unshielded(bool listed);
void Reset_Weapons();

// Promotion (gamma8promote.cpp), at TechnoClass::Update's promotion:
// Promote.VeteranSound=, .EliteSound= (UpgradeVeteranSound,
// UpgradeEliteSound; none silent): Promote_Sound; EVA.VeteranPromoted=,
// EVA.ElitePromoted= (EVA_UnitPromoted; none: null, silent): Promote_Eva;
// Promote.EliteFlash= (EliteFlashTimer) and Promote.VeteranFlash=
// ([AudioVisual] VeteranFlashTimer=, 0): Promote_Flash, the veteran's
// for any owner as gamemd's elite flash (gamemd: none). `elite` picks the
// level; `stock` is gamemd's value (the veteran flash's 0).
void Read_Promote_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Promote_General(CCINIClass * ini);
int Promote_Sound(TechnoClass const * techno, bool elite, int stock);
int Promote_Flash(TechnoClass const * techno, bool elite, int stock);
char const * Promote_Eva(TechnoClass const * techno, bool elite, char const * stock);
void Reset_Promote();

} // namespace Gamma8
} // namespace Library

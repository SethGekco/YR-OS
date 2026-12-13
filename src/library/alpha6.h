#pragma once

// Library Alpha 6: RockPatch 1.08 SE ("Second Edition", RP-6), as its
// help pages (RockPatch_1.08_Help, the rows marked 1.08 SE) describe it.
// Every change of Alpha 5 stays; docs/LIBRARIES.md lists what each
// reproduces and how. Not game functions.

class AbstractClass;
class AircraftClass;
class CaptureManagerClass;
class INIClass;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;

namespace Library {
namespace Alpha6 {

// Important_Changes.htm: "DomActivateSound is deprecated. Use
// ActivateSound instead." True in series 6, where a Psychic Dominator
// clone's start sound is ActivateSound= and DomActivateSound= no longer
// counts (as 1.08's renamed keys).
bool Sound_Renamed();

// Psychic Dominator clones (Adding_a_new_Psychic_Dominator.htm, "New Tags
// (RP 1.08 SE)"): DomCaptureAll=yes captures ImmuneToPsionics units too,
// DomCaptureBuildings=yes buildings too. Note_Dominator takes the keys of
// the clone a run starts with (Alpha2::Start_Dominator; none for the
// original); Dominator_Catchable answers for a techno in the run's capture
// range, `catchable` being gamemd's answer: gamemd's unless the clone has
// either key. Modelled: a building on several cells in range is caught
// once; the other tests (the iron curtain, BalloonHover, the air) stay.
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);
void Note_Dominator(SuperWeaponTypeClass const * type);
bool Dominator_Catchable(TechnoClass * techno, bool catchable);

// Customizing_the_Dropdown_Colors.htm: since 1.08 SE "you must list all
// 8" [MenuColors] entries. Menu_Color_Default gives the colour an entry
// left out reads as: black in series 6 (modelled: the help says only that
// a single entry no longer changes a single colour), else `current`.
int Menu_Color_Default(int current);

// Using_AACombat_tag.htm: "allow you to set aircraft target to another
// flying unit" with AACombat=yes on the AircraftType, Fighter=yes and a
// projectile with AA=yes. Read_Techno_Type takes the key (aircraft types
// only); Air_To_Air is true for an aircraft of such a type in series 6
// with a weapon (primary or secondary, elite when elite) whose projectile
// is AA: AircraftClass::Update then keeps a target in the air that gamemd
// drops every frame. Gamemd's mouse already offers Attack over a flyer to
// such a weapon (TechnoClass::GetFireError passes AA projectiles).
// Modelled: the computer's own target picking is unchanged (the help
// speaks of the player's mouse only). Sources: alpha6air.cpp.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
bool Air_To_Air(AircraftClass * aircraft);
void Reset_Air();

// Using_IsPermaControlled_tag.htm: a MindControl=yes warhead with
// IsPermaControlled=true controls "permanent", like the Psychic Dominator,
// with no line from the controller. Arm_Perma (BulletClass::Detonate,
// right before its CaptureUnit) arms the one capture that follows for
// such a warhead in series 6; CaptureManagerClass::CaptureUnit then hands
// it to Perma_Capture: CanCapture's tests (the controller's room
// included), the house change announced, MindControlledByAUnit with no
// node and no controller (the controller's death frees nothing),
// CaptureUnit's stop and DecideUnitFate, and the
// PermaControlledAnimationType ring placed as CaptureUnit places its own.
// Modelled: a one-unit controller keeps its linked unit (no node is
// taken). Sources: alpha6control.cpp.
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Arm_Perma(WarheadTypeClass const * warhead);
bool Perma_Armed();
bool Perma_Capture(CaptureManagerClass * manager, AbstractClass * target);
// Perma_Capture's taking once its tests pass (Gamma 1's permanent capture
// shares it): the controller's house, no controller, the mission, the
// unit's fate and the ring.
bool Perma_Take(CaptureManagerClass * manager, TechnoClass * techno);

// Using_the_new_Upgrade_System.htm: UseNewUpgradeSystem=yes and
// NextStage= (a type of the same kind) on a TechnoType: "when E1 will be
// promoted" it becomes the NextStage type (its weapons; "you can not
// change all parameters", the locomotor for one). Read_Upgrade_Type takes
// the keys (Read_Techno_Type calls it); Promoted is told of a rank change
// in TechnoClass::Update (`was` and `now` remaining levels: rookie 2,
// veteran 1, elite 0) and, in series 6, on a promotion swaps the type:
// the owner's counts move as an owner change moves them (RegisterLoss,
// RemoveTracking, then AddTracking, RegisterGain), the tech tree is
// rechecked, the health kept up to the new Strength. Modelled: each
// promotion follows the current type's NextStage (a veteran stage may
// name an elite one); a NextStage of another kind or unknown changes
// nothing; an object made with a rank (no promotion seen) keeps its type.
void Read_Upgrade_Type(TechnoTypeClass const * type, INIClass * ini);
void Promoted(TechnoClass * techno, int was, int now);
void Reset_Control();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha6
} // namespace Library

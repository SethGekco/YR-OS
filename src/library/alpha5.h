#pragma once

// Not a game function: library Alpha 5, RockPatch 1.08 (series RP-5;
// docs/LIBRARIES.md), what the series added to Alpha 4's changes
// (src/library/alpha4.h), which it kept but for the names 1.08 changed
// and the lists it withdrew. Written from RockPatch's own 1.08 help (the
// ModEnc RockPatch pages it shipped: RockPatch_Docs_Reference.htm gives
// each key's version, RockPatch_Docs_Important_Changes.htm the renames).

class AircraftTypeClass;
class AnimTypeClass;
class CCINIClass;
class EBolt;
class HouseClass;
class INIClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class SuperWeaponTypeClass;
struct LightingStruct;
class WeaponTypeClass;
struct RocketStruct;
template <class T>
class TypeList;

namespace Library {
namespace Alpha5 {

// The keys 1.08 renamed (Important_Changes.htm, v1.08), read where the
// earlier series read the old names, which series 5 no longer reads:
// - Dominator clones' lighting (alpha2.cpp): DomAmbient, DomRed,
//   DomGreen, DomBlue, DomGround, DomLevel, DomAmbientChangeRate and
//   DomLight become LightAmbient, LightRed, LightGreen, LightBlue,
//   LightGround, LightLevel, LightAmbientChangeRate and Lighting.
// - UseRadColor becomes IsCustomColor (alpha4radiation.cpp).
// Withdrawn: [NewInfDeaths] and [NewInfMutations] (Alpha 1;
// "abolished"), for InfDeathAnim= below.
bool Renamed();

// Warhead InfDeathAnim= (Adding_new_infantry_death_animations.htm), read
// at the end of WarheadTypeClass::LoadFromINI: the animation a soldier
// the warhead kills plays. Inf_Death_Anim gives it in series 5 while the
// death is still the warhead's InfDeath (`death`: a paradropping soldier
// or a laser fence's victim keeps gamemd's), else null. "The patch
// auto-recognizes whether the specified animation is a mutation": one that
// makes infantry (artmd MakeInfantry=) plays as InfDeath 9's
// InfantryMutate does (the mutant at the soldier's spot, or the second
// death where none fits), another as InfDeath 3's InfantryExplode.
// Modelled: its place among gamemd's choices, after the infantry type's
// own DeathAnims and NotHuman, as Alpha 1's lists stood.
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death);

// Techno DontSayUnitLost= (Reference.htm), read at the end of
// TechnoTypeClass::LoadFromINI: the owner hears no "Unit lost" and sees
// no radar event when the unit dies (FootClass::Destroyed).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
bool Dont_Say_Unit_Lost(TechnoTypeClass const * type);

// The Immunity logic (Immunity.htm): [ImmunityTypes] declares names (a
// list section, read with [General]; the help: "up to 200 should work
// flawlessly", no limit here), warhead ImmunityType= takes one, techno
// ImmuneTo=, VeteranImmuneTo= and EliteImmuneTo= lists of them, each
// rank's own ("When it gets elite, it will be immune to Fire and Shock,
// but not to ice anymore"). Immune, in TechnoClass::ReceiveDamage where
// gamemd's TypeImmune leaves an object alone (not for healing, nor for
// damage that ignores defences): a unit hit by a warhead it is immune to
// at its rank takes nothing ("nothing will happen"). Modelled: a rank
// without a list of its own keeps the rank below's; a name [ImmunityTypes]
// lacks is no immunity.
bool Immune(TechnoClass * techno, WarheadTypeClass const * warhead);

// The Bounty logic (Bounty.htm), "money for kills": [CombatDamage]
// BountyCostMult=, VeteranBountyCostMult=, EliteBountyCostMult= (0) and
// BountyAnim=; techno GetsBounty=, VeteranGetsBounty=, EliteGetsBounty=
// (no; GetsBounty=yes sets the other two) and the killed unit's
// overrides Bounty=, VeteranBounty=, EliteBounty=. Give_Bounty, in
// TechnoClass::RegisterDestruction with the victim's cost as gamemd
// prices it there: a destroyer whose type gets a bounty at its rank earns
// its owner the victim's bounty at the victim's rank (the override when
// given, else the cost times the rank's multiplier, truncated), and
// BountyAnim plays over the destroyer. Modelled: nothing for one's own or
// an ally's unit, nor a bounty of 0 or less; a rank's own GetsBounty key
// wins over GetsBounty's.
void Give_Bounty(TechnoClass * victim, TechnoClass * destroyer, int cost);

// [General] ScreenshotFileName= (Changing_the_screenshot_file_names.htm):
// the screenshot command's file name, a printf form taking the picture's
// number (gamemd's SCRN%04d.pcx when not given); a subfolder must exist.
// Screenshot_Name writes the name for `number` into `name` and is true in
// series 5 with a usable form. Modelled: a form with anything but one
// %d (flags and a width allowed; %% for a percent sign), or a name longer
// than the buffer, keeps gamemd's name (the help: "Don't play with
// this"). Not with Beta 1 (NPatch 1.00's help: "not work").
void Read_General(CCINIClass * ini);
bool Screenshot_Name(char * name, int size, int number);

// Weapon EBoltColor1=, EBoltColor2= and EBoltColor3= (R,G,B) with
// IsCustomColor=yes (Coloring_ElectricBolts.htm), read with the weapon:
// an electric bolt the weapon fires (TechnoClass::CreateEBolt, a unit's
// own and a shrapnel's) draws its first side line in EBoltColor1
// (gamemd's blue, yellow with IsAlternateColor), its middle line in
// EBoltColor2 (white) and its second side line in EBoltColor3.
// Color_Bolt records a bolt's colours as it is fired; Bolt_Color gives
// line `line`'s (0 the first side line, 1 the middle, 2 the second side
// line) as the surface's pixel value; Forget_Bolt drops them with the
// bolt. Modelled: a colour not given keeps gamemd's for its line.
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Color_Bolt(EBolt const * bolt, WeaponTypeClass const * weapon);
bool Bolt_Color(EBolt const * bolt, int line, unsigned * color);
void Forget_Bolt(EBolt const * bolt);

// Cloakable= "fixed to work with any TechnoType (buildings and aircraft,
// too)" (Reference.htm): gamemd copies the type's Cloakable into the
// object in the vehicle's and the soldier's constructors only;
// Cloakable_Any has the aircraft's and the building's take it too in
// series 5. Modelled: only the flag; gamemd's own cloaking takes it from
// there for those kinds.
bool Cloakable_Any();

// Aircraft IsCustomMissile= (Reference.htm) with MissileAcceleration=,
// MissileAltitude=, MissileBodyLength=, MissileDamage=,
// MissileEliteDamage=, MissileWarhead= and MissileEliteWarhead=, read with
// the type. Custom_Rocket, in RocketLocomotionClass's choice among the
// rules' V3Rocket, CMisl and DMisl: a custom missile's own flight values,
// the rocket gamemd uses for the type with the keys given over it;
// Missile_Warhead, in RocketLocomotionClass::Explode: its warhead (the
// elite one for an elite spawner), the key given, else gamemd's for the
// type. Null for another type or outside series 5. Modelled: an elite
// spawner's missile without MissileEliteWarhead= takes MissileWarhead=.
RocketStruct const * Custom_Rocket(AircraftTypeClass const * type);
WarheadTypeClass * Missile_Warhead(AircraftTypeClass const * type, bool elite);

// Lightning Storm clones (Adding_a_new_Lightning_Storm.htm): a super
// weapon with Type=NewLightningStorm launches the lightning storm with
// its own LightningDeferment=, LightningDamage=, LightningStormDuration=,
// LightningHitDelay=, LightningScatterDelay=, LightningCellSpread=,
// LightningSeparation=, LightningPrintText=, LightningWarhead=,
// LightningSounds=, WeatherConClouds=, WeatherConBolts=,
// WeatherConBoltExplosion= and ActivateSound= (the page's StormSound=),
// the rules' for a key not given, prints LightningText= (a CSF label) in
// TXT_LIGHTNING_STORM's place, and lights the map with LightAmbient=,
// LightRed=, LightGreen=, LightBlue=, LightGround= and LightLevel= (the
// map's storm lighting for a key not given; Lighting=no leaves the map's
// own light). Is_Storm_Clone is true for one in series 5. Start_Storm
// takes a clone's values for its launch unless a storm rages or is
// booked (that storm keeps its own); Swap_Storm_Rules puts them in the
// rules' place (in) and back (out) around the launch and the storm's
// step, the run ending when the storm is over. Storm_Text gives the
// clone's label, else `label`. Storm_Lit is false while a clone's storm
// lights nothing; Storm_Lighting gives a running clone's lighting (the
// one the readers take after the storm's when it lights nothing), else
// null; Storm_Ambient its LightAmbient=, else `ambient`. Modelled: the
// run's values are not saved with a game (a loaded storm runs with the
// rules'); LightAmbientChangeRate= does not apply (the reference: "Does
// not work on LightningStorm clones").
void Read_Storm_Type(SuperWeaponTypeClass const * type, INIClass * ini);
bool Is_Storm_Clone(SuperWeaponTypeClass const * type);
bool Is_Clone(SuperWeaponTypeClass const * type);
void Start_Storm(SuperWeaponTypeClass const * type);
void Swap_Storm_Rules(bool in);
char const * Storm_Text(char const * label);
// CE's LStormText2 (Alpha 7): the running clone's text for the approaching
// storm's warning, `label` (TXT_LIGHTNING_STORM_APPROACHING) without one.
char const * Storm_Text2(char const * label);
bool Storm_Lit();
LightingStruct const * Storm_Lighting();
int Storm_Ambient(int ambient);
// Gamma 2 (Ares 0.2): Read_Ares_Storm makes each Type=LightningStorm
// weapon a clone with its own SW.Range= (the diameter: LightningCellSpread),
// SW.Damage=, SW.Warhead=, SW.Deferment=, SW.ActivationSound= and
// Lightning.Duration= (-1: on until stopped), .HitDelay=, .ScatterDelay=,
// .Separation=, .PrintText=, .BoltExplosion=, .Sounds=, .Clouds=, .Bolts=;
// its launch (SuperClass::ClickFire's case 2) and steps run it as a
// clone's. Its own: Storm_Outage (LightningStorm::Start) jams the radars
// of Lightning.RadarOutageAffects= (enemies) for Lightning.RadarOutage=
// frames ([General] LightningStormDuration); Storm_Scatter_More (Update's
// scatter) adds the Lightning.ScatterCount= clouds past the first; a delay
// or count of 0 or lower strikes none of those; Storm_Without_Clouds
// (Strike): an empty Lightning.Clouds= forms none; Storm_Cloud_Z:
// Lightning.CloudHeight= (leptons; on the ground with no bolts); Storm_
// Without_Bolts (Strike2): an empty Lightning.Bolts= strikes unseen;
// Storm_Debris_Range, Storm_Debris: Lightning.DebrisMin=, .DebrisMax=,
// .Debris= (MetallicDebris); Storm_Ignores_Rods:
// Lightning.IgnoreLightningRod= (Gamma 2's rods neither draw the clouds
// nor change the damage). Light.* is Gamma 2's (Storm_Lighting and the
// rest hand it on while no Alpha 5 clone runs).
void Read_Ares_Storm(SuperWeaponTypeClass const * type, INIClass * ini);
bool Storm_Outage(HouseClass * owner);
bool Storm_Without_Clouds();
bool Storm_Without_Bolts();
bool Storm_Cloud_Z(int * z);
void Storm_Debris_Range(int * fewest, int * most);
TypeList<AnimTypeClass *> const * Storm_Debris(TypeList<AnimTypeClass *> const * list);
void Storm_Scatter_More();
bool Storm_Ignores_Rods();
void Reset_Storms();

// [General] ShowTechLevelSlider=yes (Adding_Tech_Level_Slider.htm): the
// skirmish menu gets a tech level slider, 1 to [MultiplayerDialogSettings]
// TechLevel=, its position kept in RA2MD.INI ([Skirmish] TechLevel=); the
// level chosen is the game's (Unsorted::TechLevel, which every house
// takes). Dialog_Template gives the menu's template (Resource 0x102) with
// the row added under the check boxes, a "GUI:TechLevel" label (the stock
// CSF's "Tech Level") and a slider as the units slider, else null;
// Tooltip_Label the stock "STT:SkirmishSliderTech" for it;
// Prepare_Tech_Slider sets its range and position as the menu opens and
// Apply_Tech_Slider puts its level in force as the menu closes;
// Restore_Tech_Level puts back the level it replaced when the main menu
// comes back (so a later network game keeps the rules' level, the same
// for every player). Read_Tech_Level and Write_Tech_Level read and write
// the kept position with the skirmish options. Modelled: the row's place
// (17 dialog units under the units row's, as the rows above are spaced)
// and its ids (0x7F0, 0x7F1) are this library's.
void Read_Slider(CCINIClass * ini);
bool Slider_Shown();
void const * Dialog_Template(int id, void const * original);
char const * Tooltip_Label(int dialog, int control);
void Prepare_Tech_Slider(void * dialog);
void Apply_Tech_Slider(void * dialog);
void Restore_Tech_Level();
void Read_Tech_Level(INIClass * ini, char const * section);
void Write_Tech_Level(INIClass * ini, char const * section);
void Reset_Slider();

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha5
} // namespace Library

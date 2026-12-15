#pragma once

// Not game functions: library Delta 1, Phobos 0.1 and 0.1.1 (series P1;
// docs/LIBRARIES.md, "Delta 1"; the survey re/survey/phobos.md). The first
// Phobos library: In_Series asks Library::Delta_Series() >= 1, so later
// Delta series carry what they keep. Phobos is a family of its own, chosen
// beside an Ares (Gamma) series or alone. Sources src/library/delta1*.cpp.

#include "core/basicstructures.h"
#include "runtime/structures.h"

struct RectangleStruct;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TacticalClass;
class TechnoClass;
class TechnoTypeClass;
class UnitClass;
class WarheadTypeClass;
class WeaponTypeClass;
class AnimTypeClass;
class SuperWeaponTypeClass;
struct ToolTipManagerData;
class Surface;
enum class AbstractType : int;

namespace Library {
namespace Delta1 {

bool In_Series();

// Keys (delta1.cpp). Read_Techno_Type: [TechnoType] LowSelectionPriority=
// (no), HealthBar.Hide= (no), Deployed.RememberTarget= (no); [BuildingType]
// PowersUp.Owner= (Self; any of Self, Ally, Enemy), PowersUp.Buildings=
// (none: PowersUpBuilding= alone). Read_Warhead_Type: TransactMoney= (0),
// SpySat= (no), BigGap= (no). Read_Weapon_Type: DiskLaser.Radius= (38.2).
// Read_General: RA2MD.INI [Phobos] PrioritySelectionFiltering= (yes), the
// player's own setting.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Read_General(CCINIClass * ini);

// Warheads (delta1.cpp). Detonated (BulletClass::Detonate, beside Ares'
// warhead effects): the firer's house gets TransactMoney= (a negative
// amount takes, down to nothing), SpySat=yes reveals the whole map to it
// (MapClass::Reveal) and BigGap=yes covers it again for each of its
// enemies (HouseClass::ReshroudMap: a house with a spy satellite keeps
// its view). Modelled: a bullet whose firer is gone has no house and does
// nothing.
void Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer);

// DiskLaser.Radius= (delta1.cpp): Disk_Point (DiskLaserClass::Update, each
// of the ring's sixteen points) scales gamemd's ring of 240 leptons to
// the radius times 2 pi (38.2 makes about 240); a weapon without the key
// keeps the ring. Delta 3 (0.3): the radius itself, in leptons (240).
CoordStruct Disk_Point(WeaponTypeClass const * weapon, CoordStruct const & point);

// Box selection (delta1.cpp; TacticalClass::SelectInRect, both the type
// selection and the plain band): Band_Has_Normal, whether the band holds
// one of the player's selectable objects whose type is not
// LowSelectionPriority=yes; then Skipped (true for a low priority object
// while it does). PrioritySelectionFiltering=no turns it off.
bool Band_Has_Normal(TacticalClass const * tactical, RectangleStruct const * rect);
bool Skipped(ObjectClass const * object, bool hasNormal);

// HealthBar.Hide= (delta1.cpp; TechnoClass::DrawHealthBar): neither the
// bar nor its pips.
bool Health_Bar_Hidden(TechnoClass const * techno);

// SHP debris shadows (delta1.cpp; AnimClass's drawing of a tumbling
// Bouncer= or IsMeteor= animation): the ground picture only for Shadow=yes.
bool Debris_Shadow(AnimTypeClass const * type);

// Building upgrades (delta1.cpp; BuildingClass::CanTakeUpgrade, the
// placement cursor's test, and BuildingClass::Unlimbo): Upgrade_Owner,
// whether `house` may put `upgrade` on a building of `owner` (PowersUp.
// Owner=); Upgrade_Fits, whether `upgrade` goes on a `building` type
// (PowersUp.Buildings=, else PowersUpBuilding=); Upgrade_Placed (the
// upgrade went on): another house's building's owner gets the rechecks
// gamemd gives the placing house (power, radar, tech tree, supers, threat
// node). Modelled: Ares' upgrade build limits are not asked (as the page
// says); the computer places upgrades on its own buildings as before.
bool Upgrade_Owner(BuildingTypeClass const * upgrade, HouseClass const * house, HouseClass const * owner);
bool Upgrade_Fits(BuildingTypeClass const * upgrade, BuildingTypeClass const * building);
void Upgrade_Placed(BuildingClass const * upgrade, BuildingClass * target);

// Deploying into a building (delta1deploy.cpp). Remember_Target: the
// type's Deployed.RememberTarget= (delta1.cpp). Note_Deploy_Target
// (UnitClass::UpdateFiring, as it queues the deploy): the target is noted
// for a Deployed.RememberTarget=yes vehicle. Deployed (UnitClass::
// TryToDeploy, before the vehicle goes): a mind-controlled vehicle's
// controller holds the building instead (its node and ring move over;
// gamemd's building stayed the controller's for good); the building takes
// the noted target when it has none. Construction_Done (BuildingClass::
// Mission_Construction, built): the building takes it again when it lost
// it. Modelled: a super weapon of the building is not told (the page says
// so for 0.1); the target is kept only while it is alive (or a cell).
bool Remember_Target(TechnoTypeClass const * type);
void Note_Deploy_Target(UnitClass const * unit);
void Deployed(UnitClass * unit, BuildingClass * building);
void Construction_Done(BuildingClass * building);
void Reset_Deploy();

// The score screens' themes (delta1ui.cpp): [Side] IngameScore.WinTheme=,
// IngameScore.LoseTheme= (theme IDs; Read_Side_Keys, from Read_General).
// Score_Theme (the multiplayer and the campaign score screen, over Ares'
// choice): the player's side's theme for a won or lost game, else
// `fallback`. Modelled: the campaign's screen too, won or not as the
// player's house says (IsWinner).
void Read_Side_Keys(CCINIClass * ini);
int Score_Theme(int fallback);

// [Side] Sidebar.GDIPositions= (delta1ui.cpp; yes for the first side, no
// for the others: gamemd's own): GDI_Positions (SidebarClass's layout and
// the strips' rows, where gamemd asks whether the player's side is the
// first) answers for the player's side; `fallback` when not given.
bool GDI_Positions(bool fallback);

// Extended sidebar tooltips (delta1ui.cpp). Read_UI_Keys (uimd.ini, read
// once when a key is first asked for): [ToolTips] ExtendedToolTips= (no), CostLabel=,
// PowerLabel=, TimeLabel= (string table labels; none: $, U+26A1, U+231A),
// MaxWidth= (0: none); RA2MD.INI [Phobos] ToolTipDescriptions= (yes).
// Read_Description (Read_Techno_Type, Read_Super_Weapon_Type):
// UIDescription= (a string table label). Extended_Tip (StripClass::GetTip):
// a techno's name, cost, a building's power (signed) and description; a
// super weapon's name, cost (Ares' Money.Amount=), recharge time (m:ss),
// from Delta 4 (Phobos 0.4) the player's shots left of Ares' SW.Shots=
// ([ToolTips] SWShotsFormat=, a CSF label; none: "Shots: %d", the second
// %d SW.Shots=) and description; up to 1023 characters. Keep_Tip (ToolTipManager::
// Process, as it copies the 256 units it has room for) keeps the whole
// text, Tip_Text gives it back for the same tip (CCToolTip::Update and
// DrawText); Tip_Width is MaxWidth= for the text's width; Tip_Area lets a
// sidebar tip reach into the view (CCToolTip::Update), and
// Draw_Straddling draws one that crosses into it on both surfaces
// (CCToolTip::DrawText). Tab_Switched (the four tab hotkeys): the tip on
// show is taken away (gamemd left it). Modelled: the line layout; the
// recharge time at 15 frames a second.
void Read_UI_Keys(CCINIClass * ui);
void Read_Description(void const * type, char const * section, INIClass * ini);
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);
bool Extended_Tips();
WideChar const * Extended_Tip(AbstractType kind, int index);
void Keep_Tip(WideChar const * text);
WideChar const * Tip_Text(WideChar const * shown);
int Tip_Width(int fallback);
RectangleStruct const * Tip_Area(RectangleStruct const * fallback);
bool Draw_Straddling(ToolTipManagerData const & from, bool fullRedraw);
// Delta 4 (Phobos 0.4) [ToolTips] AnchoredToolTips= (no; read with the
// keys above): Anchor_Tip (the end of CCToolTip::Update; true, Update's
// answer) puts a sidebar tip (`area` Tip_Area's answer for one) beside the
// sidebar on the view's side, its height as placed. Modelled: a sidebar
// on the left puts it to the sidebar's right.
bool Anchor_Tip(ToolTipManagerData & from, RectangleStruct const * area);
void Tab_Switched();

// uimd.ini [LoadingScreen] DisableEmptySpawnPositions= (no; delta1ui.cpp,
// Read_UI_Keys; PreviewClass::DrawMap): the black squares gamemd puts on
// the preview's starts left off (a house's marker still drawn on its own).
bool Spawn_Dots_Hidden();
void Reset_UI();

// -icon <file> (delta1media.cpp): Start_Up (Library::Start_Up) keeps the
// argument after -icon as given (a path absolute or relative to the game's
// folder); Window_Icon (MainWindow::Create) is that .ico file's icon, else
// (none given, or it cannot be loaded) gamemd's own.
void Start_Up(int argc, char const * const * argv);
void * Window_Icon(void * instance);

// Full-colour PCX (delta1media.cpp). Full_Colour_Planes (Read_PCX_File):
// a picture of four 8-bit planes is read as one of three is, to 16-bit
// pixels (the fourth plane, alpha, dropped). Full_Colour_Surface
// (PCX::ForceLoadFile): a picture the reader made 16-bit is kept as it
// is, not mapped through a palette (mode 2) or remapped (mode 1).
// Modelled: "of any bitness" as 24 and 32 bits.
bool Full_Colour_Planes(int planes);
bool Full_Colour_Surface(Surface const * surface);

// PCX loading screens (delta1media.cpp; LoadProgressManager::Draw): a
// background named *.pcx (File.LoadScreen=, a country's own, a co-op
// mission's, the campaign's LS800BkgdName=) is not read as a shape (Is_PCX);
// Draw_Load_Screen draws it from the PCX cache (16-bit) centred on `area`
// (the screen; the campaign's middle band), cropped to it when bigger,
// and lets the picture go unless it was cached before. Modelled: the
// campaign's band, and a shape's place as gamemd's.
bool Is_PCX(char const * name);
bool Draw_Load_Screen(Surface * surface, RectangleStruct const & area, char const * name);
void Reset_Media();

void Reset();

} // namespace Delta1
} // namespace Library

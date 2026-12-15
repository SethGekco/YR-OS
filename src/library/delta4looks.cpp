// Library Delta 4 (Phobos 0.4): building buildup and selling, detached
// animation sounds, the selection flash and the timer's blink colour
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [Building art] ZShapePointMove.OnBuildup= (no): ZShapePointMove= also
// moves the z shape while the buildup shows (BuildingClass::DrawIt
// leaves it out while building or selling). [BuildingType]
// SellBuildupLength= (23): the buildup frames a building with
// UndeploysInto= plays when sold, not undeployed (its selling is done at
// that frame). [Anim art] DetachedReport=: a sound played where the
// animation starts with no audio event handler (in addition to Report=;
// modelled: the page does not say whether it replaces it). [AudioVisual]
// SelectionFlashDuration= (0, none): the player's own technos flash for
// that many frames when selected. [AudioVisual] TimerBlinkColorScheme=:
// the colour scheme a blinking timer's time shows in (gamemd: the sixth
// entry of the scheme list, kept when the name is not found).
// [SuperWeaponType] ShowTimer.Priority= (0): the timers in ascending
// order from top to bottom (as the page words it); ties keep gamemd's
// order (SuperClass::ShowTimers, sorted as a weapon joins it; the list
// is drawn from the bottom line up). [AudioVisual] UseRetintFix= (yes):
// no turns off Delta 3's retint light-source fix (the light converts made
// again after a map retint), for speed (Retint_Fix). RA2MD.INI [Phobos]
// ShowHarvesterCounter= and ShowPowerDelta= (both yes): no hides the
// harvester counter (Delta 2) and the power delta counter (Delta 3) a mod
// shows, the user's choice. uimd.ini [Sidebar] CenterPauseMenuBackground=
// (no): the pause menu's background (BKGDxx(Y).SHP) centred in the space
// left of the credits column instead of at its top left
// (OwnerDraw::LayoutSideArt; uimd.ini read once, kept across games).
// [AudioVisual] IronCurtain.ExtraTintIntensity= and
// ForceShield.ExtraTintIntensity= (0.0): added (x 1000) to the light of a
// techno under the Iron Curtain or a force shield
// (TechnoClass::GetEffectTintIntensity; modelled: kept within gamemd's 0
// to 2000). [AudioVisual] ColorAddUse8BitRGB= (no): [ColorAdd]'s entries
// read as 0 to 255 for each of red, green and blue (taken down to gamemd's
// 5, 6 and 5 bits as read, RulesClass::Read_ColorAdd), for
// LaserTargetColor=, IronCurtainColor=, BerserkColor= and
// ForceShieldColor=. artmd.ini [InfantryType image] OnlyUseLandSequences=
// (no): yes keeps an infantry's land sequences in water (InfantryClass::
// PlayAnim; no Swim, Tread, WetIdle, WetDie or WetAttack); entering and
// leaving the water still sounds.
//
// [AudioVisual] AircraftLevelLightMultiplier= (1.0) and
// JumpjetLevelLightMultiplier= (0.0), plain or a percent: how much of the
// level lighting a craft in the air takes for its height (the height over
// twice a level times the ambient level). An aircraft's share is
// gamemd's times the first (Aircraft_Lift, AircraftClass::DrawIt). A
// jumpjet vehicle or infantry in the air, not on a bridge, takes the
// share times the second on top of its cell's light (Jumpjet_Lift;
// UnitClass::DrawIt and InfantryClass::DrawIt where gamemd adds none,
// the ambient level the storm's, the dominator's, the nuclear flash's or
// the normal lighting's as on a bridge). Modelled: an infantry jumpjet
// raised over a DrawDarkenIfInAir cell keeps gamemd's share.
//
// [AudioVisual] AirShadowBaseScale= (0.5): the scale of a
// ConsideredAircraft=yes type's voxel shadow (TechnoClass::
// RenderVoxelShadow; gamemd 0.5, fixed). HeightShadowScaling= (no): yes
// scales it by AirShadowBaseScale= to the power of the height over the
// type's ShadowSizeCharacteristicHeight= (not given: a jumpjet's
// JumpjetHeight=, else its flight level), no less than
// HeightShadowScaling.MinScale= (0.0); such a shadow is not cached
// (TechnoClass::DrawVoxelShadow), its size changing with the height. An
// aircraft's height is noted before AircraftClass::DrawIt puts it on the
// ground for its shadow (Shadow_Height). Modelled: the height over the
// characteristic height is a real division; a characteristic height of 0
// or less is the base scale.
//
// [GlobalControls] DebugPlanningPaths= (no): the planning paths (Planning::
// DrawUnderlays, DrawOverlays) of every house in a campaign or skirmish
// game; besides gamemd's houses allied with the player's, those the player
// controls are drawn in any game (Planning_Shown).
//
// artmd.ini [OverlayType image] ZAdjust= (0): added to the depth of the
// overlay's picture (CellClass::DrawOverlay, every kind; Overlay_ZAdjust,
// read when first drawn), as an animation's ZAdjust= is.
//
// artmd.ini [OverlayType image] Palette= on a Wall=yes overlay: the wall
// is drawn in that palette's scheme for its colour (ColorScheme::
// GeneratePalette, as a techno type's Palette=; Wall_Palette in
// CellClass::DrawOverlay), when the palette and the scheme are there;
// else the colour scheme's own, as gamemd.
//
// [AudioVisual] VoxelLightSource= (X,Y,Z; none): the direction the voxels
// are lit from, in the world (its length dropped). gamemd's light
// (Unsorted::VoxelLightSource, set at start-up) is in the voxel camera's
// frame: each section is lit through the inverse of its whole matrix, the
// camera's (VoxelDefaultMatrix) times the object's. The world's direction
// is that light through the camera's transpose, about 0.201, -0.910,
// -0.362 for gamemd's (the page: roughly 0.201,-0.907,-0.362); the key's
// becomes the camera times it, read with [General] at a scenario's start
// (Voxel_Light; the start-up light back on a reset). Voxel shadows keep
// gamemd's shift. UseFixedVoxelLighting= is not built (docs/LIBRARIES.md).

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/gamma2.h"
#include "lighting/lightconvertclass.h"
#include "platform/com.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_set<BuildingTypeClass const *> onBuildup;          // ZShapePointMove.OnBuildup=yes
std::unordered_map<BuildingTypeClass const *, int> sellLengths;   // SellBuildupLength=
std::unordered_map<AnimTypeClass const *, int> detachedReports;   // DetachedReport=
int selectionFlash = 0;                                           // SelectionFlashDuration=
std::string blinkName;                                            // TimerBlinkColorScheme=
std::unordered_map<SuperWeaponTypeClass const *, int> timerPriorities; // ShowTimer.Priority=
bool useRetintFix = true;                                         // UseRetintFix=
bool voxelLightSet = false;                                       // VoxelLightSource= changed it
Vector3D<float> startLight{};                                     // gamemd's before
bool showHarvesterCounter = true;                                 // RA2MD ShowHarvesterCounter=
bool showPowerDelta = true;                                       // RA2MD ShowPowerDelta=
bool centerPause = false;                                         // uimd.ini CenterPauseMenuBackground=
double curtainExtra = 0.0;                                        // IronCurtain.ExtraTintIntensity=
double shieldExtra = 0.0;                                         // ForceShield.ExtraTintIntensity=
std::unordered_set<TechnoTypeClass const *> landSequences;        // art OnlyUseLandSequences=yes
double aircraftLevelLight = 1.0;                                  // AircraftLevelLightMultiplier=
double jumpjetLevelLight = 0.0;                                   // JumpjetLevelLightMultiplier=
double airShadowBase = 0.5;                                       // AirShadowBaseScale=
bool heightShadowScaling = false;                                 // HeightShadowScaling=
double heightShadowMin = 0.0;                                     // HeightShadowScaling.MinScale=
std::unordered_map<TechnoTypeClass const *, int> shadowHeights;   // ShadowSizeCharacteristicHeight=
TechnoClass const * shadowFor = nullptr; // the aircraft drawing its shadow (Shadow_Height)
int shadowHeight = 0;
bool debugPlanningPaths = false; // [GlobalControls] DebugPlanningPaths=
std::unordered_map<ObjectTypeClass const *, int> overlayDepths; // art ZAdjust= of an overlay, read when first drawn
std::unordered_map<ObjectTypeClass const *, std::string> wallPalettes; // art Palette= of a wall or a tree, read when first drawn
bool pauseRead = false;                                           // uimd.ini read (Center_Pause_Background)

int Timer_Priority(SuperClass const * super)
{
	if (super == nullptr) {
		return 0;
	}
	auto const found = timerPriorities.find(super->Type);
	return found != timerPriorities.end() ? found->second : 0;
}

} // namespace

bool ZShape_On_Buildup(BuildingTypeClass const * type)
{
	return !onBuildup.empty() && In_Series() && onBuildup.count(type) != 0;
}

int Sell_Length(BuildingTypeClass const * type)
{
	if (sellLengths.empty() || !In_Series()) {
		return 23;
	}
	auto const found = sellLengths.find(type);
	return found != sellLengths.end() ? found->second : 23;
}

void Detached_Report(AnimClass const * anim)
{
	if (detachedReports.empty() || !In_Series() || anim == nullptr || anim->IsInert || anim->Type == nullptr) {
		return;
	}
	auto const found = detachedReports.find(anim->Type);
	if (found == detachedReports.end() || found->second < 0) {
		return;
	}
	CoordStruct buffer;
	CoordStruct const at = *anim->GetCoords(&buffer);
	VocClass::PlayAt(found->second, at, nullptr);
}

void Selection_Flash(TechnoClass * techno)
{
	if (selectionFlash <= 0 || !In_Series() || techno == nullptr || techno->Owner == nullptr
		|| !techno->Owner->IsControlledByCurrentPlayer()) {
		return;
	}
	techno->Flash(selectionFlash);
}

ColorScheme * Timer_Blink(ColorScheme * stock)
{
	if (blinkName.empty() || !In_Series()) {
		return stock;
	}
	ColorScheme * const named = ColorScheme::Find(blinkName.c_str(), 1);
	return named != nullptr ? named : stock;
}

void Sort_Timers()
{
	if (timerPriorities.empty() || !In_Series()) {
		return;
	}
	DynamicVectorClass<SuperClass *> & list = SuperClass::ShowTimers;
	// Index 0 is the bottom line: the highest value first.
	std::stable_sort(list.Items, list.Items + list.Count,
		[](SuperClass const * a, SuperClass const * b) { return Timer_Priority(a) > Timer_Priority(b); });
}

void Read_Super_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ShowTimer.Priority")) {
		return;
	}
	auto const found = timerPriorities.find(type);
	timerPriorities[type] = ini->ReadInteger(type->ID, "ShowTimer.Priority", found != timerPriorities.end() ? found->second : 0);
}

void Read_Building_Art(BuildingTypeClass const * type, INIClass * art, char const * image)
{
	if (!In_Series() || type == nullptr || art == nullptr || image == nullptr
		|| !art->Exists(image, "ZShapePointMove.OnBuildup")) {
		return;
	}
	if (art->ReadBool(image, "ZShapePointMove.OnBuildup", onBuildup.count(type) != 0)) {
		onBuildup.insert(type);
	} else {
		onBuildup.erase(type);
	}
}

void Read_Power_Up_Art(BuildingTypeClass * type, INIClass * art, char const * image)
{
	if (!In_Series() || type == nullptr || art == nullptr || image == nullptr) {
		return;
	}
	// The PowerUpN animations' slots, as gamemd puts them (N - 1; at most
	// the 21).
	int const upgrades = type->Upgrades < 21 ? type->Upgrades : 21;
	for (int n = 1; n <= upgrades; ++n) {
		BuildingTypeClass::BuildingAnimData & anim = type->BuildingAnim[n - 1];
		char key[0x30];
		std::snprintf(key, sizeof key, "PowerUp%dPowered", n);
		anim.Powered = art->ReadBool(image, key, anim.Powered);
		std::snprintf(key, sizeof key, "PowerUp%dPoweredLight", n);
		anim.PoweredLight = art->ReadBool(image, key, anim.PoweredLight);
		std::snprintf(key, sizeof key, "PowerUp%dPoweredEffect", n);
		anim.PoweredEffect = art->ReadBool(image, key, anim.PoweredEffect);
		std::snprintf(key, sizeof key, "PowerUp%dPoweredSpecial", n);
		anim.PoweredSpecial = art->ReadBool(image, key, anim.PoweredSpecial);
	}
}

void Read_Looks_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && type->WhatAmI() == AbstractType::InfantryType) {
		char const * const image = type->ImageFile[0] != 0 ? type->ImageFile : type->ID;
		if (CCINIClass::INI_Art.ReadBool(image, "OnlyUseLandSequences", false)) {
			landSequences.insert(type);
		} else {
			landSequences.erase(type);
		}
	}
	if (In_Series() && type != nullptr && ini != nullptr && ini->Exists(type->ID, "ShadowSizeCharacteristicHeight")) {
		shadowHeights[type] = ini->ReadInteger(type->ID, "ShadowSizeCharacteristicHeight", 0);
	}
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType
		|| !ini->Exists(type->ID, "SellBuildupLength")) {
		return;
	}
	BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
	sellLengths[building] = ini->ReadInteger(type->ID, "SellBuildupLength", Sell_Length(building));
}

void Read_Anim_Sounds(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char value[64];
	if (ini->ReadString(type->ID, "DetachedReport", "", value, sizeof(value)) > 0) {
		detachedReports[type] = VocClass::FindIndex(value);
	}
}

void Read_Looks_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	selectionFlash = ini->ReadInteger("AudioVisual", "SelectionFlashDuration", selectionFlash);
	useRetintFix = ini->ReadBool("AudioVisual", "UseRetintFix", useRetintFix);
	Read_User_Toggles();
	curtainExtra = ini->ReadDouble("AudioVisual", "IronCurtain.ExtraTintIntensity", curtainExtra);
	shieldExtra = ini->ReadDouble("AudioVisual", "ForceShield.ExtraTintIntensity", shieldExtra);
	aircraftLevelLight = ini->ReadDouble("AudioVisual", "AircraftLevelLightMultiplier", aircraftLevelLight);
	jumpjetLevelLight = ini->ReadDouble("AudioVisual", "JumpjetLevelLightMultiplier", jumpjetLevelLight);
	airShadowBase = ini->ReadDouble("AudioVisual", "AirShadowBaseScale", airShadowBase);
	heightShadowScaling = ini->ReadBool("AudioVisual", "HeightShadowScaling", heightShadowScaling);
	heightShadowMin = ini->ReadDouble("AudioVisual", "HeightShadowScaling.MinScale", heightShadowMin);
	debugPlanningPaths = ini->ReadBool("GlobalControls", "DebugPlanningPaths", debugPlanningPaths);
	char value[64];
	if (ini->ReadString("AudioVisual", "TimerBlinkColorScheme", "", value, sizeof(value)) > 0) {
		blinkName = value;
	}
	if (ini->ReadString("AudioVisual", "VoxelLightSource", "", value, sizeof(value)) > 0) {
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		if (std::sscanf(value, "%lf , %lf , %lf", &x, &y, &z) == 3) {
			Voxel_Light(x, y, z);
		}
	}
}

bool Voxel_Light(double x, double y, double z)
{
	double const length = std::sqrt(x * x + y * y + z * z);
	if (!In_Series() || !(length > 0.0)) {
		return false;
	}
	if (!voxelLightSet) {
		startLight = Unsorted::VoxelLightSource;
		voxelLightSet = true;
	}
	float const world[3] = {static_cast<float>(x / length), static_cast<float>(y / length), static_cast<float>(z / length)};
	Matrix3D const & camera = VoxelDefaultMatrix;
	float light[3];
	for (int i = 0; i < 3; ++i) {
		light[i] = camera.row[i][0] * world[0] + camera.row[i][1] * world[1] + camera.row[i][2] * world[2];
	}
	Unsorted::VoxelLightSource = Vector3D<float>{light[0], light[1], light[2]};
	return true;
}

void Reset_Looks()
{
	onBuildup.clear();
	sellLengths.clear();
	detachedReports.clear();
	selectionFlash = 0;
	blinkName.clear();
	timerPriorities.clear();
	useRetintFix = true;
	showHarvesterCounter = true;
	showPowerDelta = true;
	curtainExtra = 0.0;
	shieldExtra = 0.0;
	landSequences.clear();
	aircraftLevelLight = 1.0;
	jumpjetLevelLight = 0.0;
	airShadowBase = 0.5;
	heightShadowScaling = false;
	heightShadowMin = 0.0;
	shadowHeights.clear();
	shadowFor = nullptr;
	shadowHeight = 0;
	debugPlanningPaths = false;
	overlayDepths.clear();
	wallPalettes.clear();
	if (voxelLightSet) {
		Unsorted::VoxelLightSource = startLight;
		voxelLightSet = false;
	}
}

bool Retint_Fix()
{
	return !In_Series() || useRetintFix;
}

void Read_User_Toggles()
{
	showHarvesterCounter = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowHarvesterCounter", true);
	showPowerDelta = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ShowPowerDelta", true);
}

bool Show_Harvester_Counter()
{
	return !In_Series() || showHarvesterCounter;
}

bool Show_Power_Delta()
{
	return !In_Series() || showPowerDelta;
}

int Aircraft_Lift(int lift)
{
	return In_Series() ? static_cast<int>(lift * aircraftLevelLight) : lift;
}

int Jumpjet_Lift(FootClass const * foot)
{
	if (!In_Series() || jumpjetLevelLight == 0.0 || foot == nullptr || foot->OnBridge || !foot->IsInAir()) {
		return 0;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	if (type == nullptr || !(type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion))) {
		return 0;
	}
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	int level = scenario->NormalLighting.Level;
	if (LightningStorm::IsActive()) {
		LightingStruct const * const clone = Alpha5::Storm_Lighting();
		level = clone != nullptr ? clone->Level : scenario->IonLighting.Level;
	} else if (PsyDom::Active()) {
		LightingStruct const * const clone = Alpha2::Dominator_Lighting();
		level = clone != nullptr ? clone->Level : scenario->DominatorLighting.Level;
	} else if (NukeFlash::IsFadingIn()) {
		LightingStruct const * const own = Gamma2::Super_Lighting(0);
		level = own != nullptr ? own->Level : scenario->NukeLighting.Level;
	}
	int const share = foot->GetHeight() / (InitialValues::g_a8f240 + InitialValues::g_a8f240) * level;
	return static_cast<int>(share * jumpjetLevelLight);
}

int Overlay_ZAdjust(ObjectTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return 0;
	}
	auto const found = overlayDepths.find(type);
	if (found != overlayDepths.end()) {
		return found->second;
	}
	char const * const image = type->ImageFile[0] != 0 ? type->ImageFile : type->ID;
	int const depth = CCINIClass::INI_Art.ReadInteger(image, "ZAdjust", 0);
	overlayDepths[type] = depth;
	return depth;
}

ConvertClass * Wall_Palette(ObjectTypeClass const * type, int scheme, ConvertClass * stock)
{
	return Object_Palette(type, scheme, stock);
}

ConvertClass * Object_Palette(ObjectTypeClass const * type, int scheme, ConvertClass * stock)
{
	if (!In_Series() || type == nullptr) {
		return stock;
	}
	auto found = wallPalettes.find(type);
	if (found == wallPalettes.end()) {
		char const * const image = type->ImageFile[0] != 0 ? type->ImageFile : type->ID;
		char value[0x20] = {};
		CCINIClass::INI_Art.ReadString(image, "Palette", "", value, sizeof(value));
		found = wallPalettes.emplace(type, value).first;
	}
	if (found->second.empty()) {
		return stock;
	}
	// Asked each time: the theater's schemes change with the theater.
	DynamicVectorClass<ColorScheme *> * const schemes = ColorScheme::GeneratePalette(found->second.c_str());
	if (schemes == nullptr || scheme < 0 || scheme >= schemes->Count || schemes->Items[scheme] == nullptr
		|| schemes->Items[scheme]->LightConvert == nullptr) {
		return stock;
	}
	return schemes->Items[scheme]->LightConvert;
}

bool Planning_Shown(HouseClass const * house)
{
	if (!In_Series() || house == nullptr) {
		return false;
	}
	int const mode = SessionClass::Instance.GameMode;
	return house->IsControlledByCurrentPlayer() || (debugPlanningPaths && (mode == 0 || mode == 5));
}

void Shadow_Height(TechnoClass const * techno, int height)
{
	shadowFor = techno;
	shadowHeight = height;
}

float Air_Shadow_Scale(TechnoClass const * techno, float stock)
{
	if (!In_Series() || techno == nullptr) {
		return stock;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (!heightShadowScaling || type == nullptr) {
		return static_cast<float>(airShadowBase);
	}
	int characteristic = 0;
	auto const own = shadowHeights.find(type);
	if (own != shadowHeights.end()) {
		characteristic = own->second;
	} else if (type->JumpJet || Platform_SameId(type->Locomotor, ClassIds::JumpjetLocomotion)) {
		characteristic = type->JumpjetHeight;
	} else {
		characteristic = type->GetFlightLevel();
	}
	if (characteristic <= 0) {
		return static_cast<float>(airShadowBase);
	}
	int const height = std::max(techno == shadowFor ? shadowHeight : techno->GetHeight(), 0);
	double const scale = std::pow(airShadowBase, static_cast<double>(height) / characteristic);
	return static_cast<float>(std::max(scale, heightShadowMin));
}

bool Shadow_Uncached(TechnoClass const * techno)
{
	// ShadowIndex.Frame=-1 (delta4shadows.cpp): the frame shown changes.
	return (In_Series() && heightShadowScaling && techno != nullptr && techno->GetTechnoType() != nullptr
			   && techno->GetTechnoType()->ConsideredAircraft)
		|| Frame_Uncached(techno);
}

int Land_Sequence(TechnoClass const * techno, int sequence, int asked)
{
	if (!In_Series() || landSequences.empty() || techno == nullptr || sequence == asked
		|| landSequences.count(techno->GetTechnoType()) == 0) {
		return sequence;
	}
	switch (static_cast<Sequence>(sequence)) {
	case Sequence::Swim:
	case Sequence::Tread:
	case Sequence::WetIdle1:
	case Sequence::WetIdle2:
	case Sequence::WetDie1:
	case Sequence::WetDie2:
	case Sequence::WetAttack:
		return asked;
	default:
		return sequence;
	}
}

int Extra_Tint_Intensity(TechnoClass const * techno, int intensity)
{
	if (!In_Series() || techno == nullptr || !techno->IsIronCurtained()) {
		return intensity;
	}
	double const extra = techno->ForceShielded == 1 ? shieldExtra : curtainExtra;
	if (extra == 0.0) {
		return intensity;
	}
	int const light = intensity + static_cast<int>(extra * 1000.0);
	return light < 0 ? 0 : light > 2000 ? 2000 : light;
}

void ColorAdd_Bytes(CCINIClass * ini, unsigned char * bytes)
{
	if (!In_Series() || ini == nullptr || bytes == nullptr || !ini->ReadBool("AudioVisual", "ColorAddUse8BitRGB", false)) {
		return;
	}
	bytes[0] = static_cast<unsigned char>(bytes[0] >> 3);
	bytes[1] = static_cast<unsigned char>(bytes[1] >> 2);
	bytes[2] = static_cast<unsigned char>(bytes[2] >> 3);
}

void Read_Pause_Keys(INIClass * ui)
{
	pauseRead = true;
	if (ui != nullptr) {
		centerPause = ui->ReadBool("Sidebar", "CenterPauseMenuBackground", centerPause);
	}
}

void Center_Pause_Background(int * x, int * y, int width, int height, int spaceWidth, int spaceHeight)
{
	if (!In_Series()) {
		return;
	}
	if (!pauseRead) {
		CCINIClass ui;
		CCFileClass file("UIMD.INI");
		if (file.Exists(false)) {
			ui.ReadCCFile(&file, false, false);
		}
		Read_Pause_Keys(&ui);
	}
	if (!centerPause) {
		return;
	}
	*x = (spaceWidth - width) / 2;
	*y = (spaceHeight - height) / 2;
}

} // namespace Delta4
} // namespace Library

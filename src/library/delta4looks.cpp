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

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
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
bool showHarvesterCounter = true;                                 // RA2MD ShowHarvesterCounter=
bool showPowerDelta = true;                                       // RA2MD ShowPowerDelta=
bool centerPause = false;                                         // uimd.ini CenterPauseMenuBackground=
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

void Read_Looks_Keys(TechnoTypeClass const * type, INIClass * ini)
{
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
	char value[64];
	if (ini->ReadString("AudioVisual", "TimerBlinkColorScheme", "", value, sizeof(value)) > 0) {
		blinkName = value;
	}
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

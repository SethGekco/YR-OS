// Library Delta 6 (Phobos 0.5): radar invisibility per house, the
// airstrike's colours and the superweapon timers in percent; delta6.h.
//
// - [TechnoType] RadarInvisibleToHouse= (Affected House names; enemies
//   with RadarInvisible=yes, none otherwise): the houses, by their
//   relation to the techno's owner, whose radar does not show it
//   (RadarClass's drawing of the objects, for the player's own house;
//   gamemd: RadarInvisible=yes hides it from all but the player's allies).
// - [TechnoType] LaserTargetColor= (an index of [ColorAdd]; [AudioVisual]
//   LaserTargetColor=): the tint of a building that the techno's
//   airstrike is aimed at. Out of the sixteen entries: [AudioVisual]'s.
// - [AudioVisual] AirstrikeLineColor= (255,0,0) and a TechnoType's own:
//   the colour of the line and the dot from the designator to its target
//   (TechnoClass::DrawFlickerLine). Red as gamemd's flickers as gamemd's
//   does; another colour is drawn at the flicker's brightness, each part
//   times the shade over 255, 255 at most (modelled).
// - [AudioVisual] SuperWeaponTimer.Percentage= (no) and a
//   SuperWeaponType's ShowTimer.Percentage= ([AudioVisual]'s when not
//   given): the weapon's timer in the corner of the view
//   (TacticalClass::Render's countdowns, DrawTimer) shows how far it has
//   charged, "0%" to "100%", in place of the time left: the recharge time
//   less the time left, times 100, over the recharge time, cut to a whole
//   number (modelled; the page says only "as a percentage"); a weapon
//   with no recharge time 100%. The label and the blinking at 0 left are
//   gamemd's.

#include "library/delta6.h"

#include "airstrike/airstrikeclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> radarMasks; // RadarInvisibleToHouse=

struct StrikeKeys
{
	int Laser = -1;          // LaserTargetColor= (-1 not given)
	bool HasLine = false;
	ColorStruct Line{0xFF, 0, 0}; // AirstrikeLineColor=
};

std::unordered_map<TechnoTypeClass const *, StrikeKeys> strikes;
ColorStruct generalLine{0xFF, 0, 0}; // [AudioVisual] AirstrikeLineColor=
TechnoClass const * flareDesignator = nullptr;
bool timerPercentage = false; // [AudioVisual] SuperWeaponTimer.Percentage=
std::unordered_map<SuperWeaponTypeClass const *, bool> timerPercentages; // ShowTimer.Percentage=
int timerPercentNow = -1; // the timer being drawn's (Set_Timer_Percent)

bool Read_Color(INIClass * ini, char const * section, char const * key, ColorStruct & color)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	int red = 0;
	int green = 0;
	int blue = 0;
	if (std::sscanf(value, "%d,%d,%d", &red, &green, &blue) != 3) {
		return false;
	}
	auto const part = [](int value) { return static_cast<unsigned char>(value < 0 ? 0 : value > 255 ? 255 : value); };
	color = ColorStruct{part(red), part(green), part(blue)};
	return true;
}

} // namespace

void Read_Looks_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Color(ini, "AudioVisual", "AirstrikeLineColor", generalLine);
	timerPercentage = ini->ReadBool("AudioVisual", "SuperWeaponTimer.Percentage", timerPercentage);
}

void Read_Looks_Super(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ShowTimer.Percentage")) {
		return;
	}
	auto const found = timerPercentages.find(type);
	timerPercentages[type] = ini->ReadBool(type->ID, "ShowTimer.Percentage",
		found != timerPercentages.end() ? found->second : timerPercentage);
}

int Timer_Percent(SuperClass const * super, int left)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr) {
		return -1;
	}
	auto const found = timerPercentages.find(super->Type);
	if (!(found != timerPercentages.end() ? found->second : timerPercentage)) {
		return -1;
	}
	int const whole = super->GetRechargeTime();
	if (whole <= 0) {
		return 100;
	}
	left = left < 0 ? 0 : left > whole ? whole : left;
	return static_cast<int>(static_cast<long long>(whole - left) * 100 / whole);
}

void Set_Timer_Percent(int percent)
{
	timerPercentNow = percent;
}

int Timer_Percent_Now()
{
	return timerPercentNow;
}

void Read_Looks_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	char value[0x100];
	if (ini->ReadString(section, "RadarInvisibleToHouse", "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			radarMasks[type] = mask;
		}
	}
	if (ini->Exists(section, "LaserTargetColor")) {
		strikes[type].Laser = ini->ReadInteger(section, "LaserTargetColor", -1);
	}
	ColorStruct line;
	if (Read_Color(ini, section, "AirstrikeLineColor", line)) {
		StrikeKeys & keys = strikes[type];
		keys.HasLine = true;
		keys.Line = line;
	}
}

bool Radar_Hidden(TechnoClass const * object, HouseClass const * viewer)
{
	TechnoTypeClass const * const type = object->GetTechnoType();
	if (!In_Series()) {
		return type->RadarInvisible && !viewer->IsAlliedWith(static_cast<ObjectClass const *>(object));
	}
	auto const found = radarMasks.find(type);
	int const mask = found != radarMasks.end() ? found->second : type->RadarInvisible ? Delta3::HousesEnemies : 0;
	return mask != 0 && Delta3::House_Affected(mask, object->Owner, viewer);
}

int Laser_Color(AirstrikeClass const * strike, int stock)
{
	if (strikes.empty() || !In_Series() || strike == nullptr || strike->Owner == nullptr) {
		return stock;
	}
	auto const found = strikes.find(strike->Owner->GetTechnoType());
	if (found == strikes.end() || found->second.Laser < 0 || found->second.Laser >= 16) {
		return stock;
	}
	return found->second.Laser;
}

void Set_Flare(TechnoClass const * designator)
{
	flareDesignator = designator;
}

bool Flare_Line(ColorStruct * color)
{
	if (!In_Series()) {
		return false;
	}
	ColorStruct line = generalLine;
	if (flareDesignator != nullptr) {
		auto const found = strikes.find(flareDesignator->GetTechnoType());
		if (found != strikes.end() && found->second.HasLine) {
			line = found->second.Line;
		}
	}
	if (line.R == 0xFF && line.G == 0 && line.B == 0) {
		return false; // gamemd's red
	}
	*color = line;
	return true;
}

ColorStruct Flare_Dot()
{
	ColorStruct line{0xFF, 0, 0};
	Flare_Line(&line);
	return line;
}

ColorStruct Flare_Shade(ColorStruct const & color, int shade)
{
	auto const part = [shade](unsigned char value) {
		int const lit = value * shade / 255;
		return static_cast<unsigned char>(lit > 255 ? 255 : lit);
	};
	return ColorStruct{part(color.R), part(color.G), part(color.B)};
}

void Reset_Looks()
{
	radarMasks.clear();
	strikes.clear();
	generalLine = ColorStruct{0xFF, 0, 0};
	flareDesignator = nullptr;
	timerPercentage = false;
	timerPercentages.clear();
	timerPercentNow = -1;
}

} // namespace Delta6
} // namespace Library

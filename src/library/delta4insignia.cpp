// Library Delta 4 (Phobos 0.4): veterancy insignias (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [TechnoType] Insignia= (an SHP, every level), Insignia.Rookie=,
// .Veteran=, .Elite=; InsigniaFrame= (every level), InsigniaFrames=
// (rookie, veteran, elite), InsigniaFrame.Rookie=, .Veteran=, .Elite=
// (each later one over the one before; -1 the default); the same with
// .WeaponN after Insignia, InsigniaFrame and InsigniaFrames for a
// Gunner=yes type's weapon mode N (1 to WeaponCount=; what a mode does not
// give is the type's own); Insignia.ShowEnemy= ([General] EnemyInsignia=,
// yes). [AudioVisual] DrawInsignia.OnlyOnSelected= (no),
// DrawInsignia.AdjustPos.Infantry= (5,2), .Units= (10,6), .Buildings=
// (10,6), .BuildingsAnchor= (top, lefttop, leftbottom, bottom,
// rightbottom or righttop: that corner of the building's selection
// bracket; not given, the building's location).
// - Draw_Insignia (TechnoClass::DrawVeterancyPips, before Gamma 1's and
//   Gamma 5's, which it takes over in the series): in palette.pal as
//   gamemd's; a custom SHP's frame -1 is its frame 0 (as Gamma 1's);
//   pips.shp's -1 is gamemd's (none, 14, 15). Negative veterancy keeps
//   gamemd's frame 19 of pips.shp. An enemy's (not the player's own nor an
//   ally's; observers see all) only with Insignia.ShowEnemy=.
// A disguise the player sees shows the disguise type's insignia
// (delta4disguise.cpp Insignia_Disguise).
// Modelled: the order of InsigniaFrame=, InsigniaFrames= and the level's
// own key; the bracket's corners as TechnoClass::DrawExtras draws them
// (the type's Dimension2 about its centre).
//
// Delta 6 (Phobos 0.5), "Passenger-based insignias" and "InsigniaType":
// the same keys with .PassengersN (N 0 to Passengers=) for a transport
// whose passengers' sizes add up to N, under a weapon mode's; an
// InsigniaType (a section of its own, listed in [InsigniaTypes], with
// Insignia=, Insignia.Rookie= and the rest, InsigniaFrame= and the rest)
// named by [TechnoType] InsigniaType=, InsigniaType.WeaponN= and
// InsigniaType.PassengersN= over the type's own keys of that kind.
// Modelled: an InsigniaType's keys go over the type's key by key (what it
// does not give is the type's); its section read from the INI the type is
// read from, else as an earlier INI gave it.

#include "library/delta4.h"

#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "graphics/pipshapes.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Look
{
	SHPStruct * Shape[3] = {nullptr, nullptr, nullptr};
	bool ShapeGiven[3] = {false, false, false};
	int Frame[3] = {-1, -1, -1};
	bool FrameGiven[3] = {false, false, false};
};

struct InsigniaKeys
{
	Look Own;
	std::vector<Look> Modes; // Insignia.WeaponN= and the rest, N - 1
	std::vector<Look> Loads; // Delta 6 Insignia.PassengersN= and the rest, N
	int ShowEnemy = -1;      // Insignia.ShowEnemy= (-1 not given)
};

std::unordered_map<TechnoTypeClass const *, InsigniaKeys> insignias;
std::unordered_map<std::string, Look> insigniaTypes; // Delta 6 InsigniaTypes by name (upper case)
bool enemyInsignia = true;                           // [General] EnemyInsignia=
bool onlySelected = false;                           // DrawInsignia.OnlyOnSelected=
Point2D const stockAdjust[3] = {{5, 2}, {10, 6}, {10, 6}};
Point2D adjust[3] = {{5, 2}, {10, 6}, {10, 6}};      // .Infantry=, .Units=, .Buildings=
int anchor = -1;                                     // .BuildingsAnchor= (-1 none)

char const * const levelNames[3] = {"Rookie", "Veteran", "Elite"};
char const * const anchorNames[6] = {"top", "lefttop", "leftbottom", "bottom", "rightbottom", "righttop"};

SHPStruct * Shape_Named(char const * name)
{
	char file[0x48];
	std::snprintf(file, sizeof(file), "%s.SHP", name);
	return static_cast<SHPStruct *>(MixFileClass::Retrieve(file, false));
}

// One look: `file` (Insignia or Insignia.WeaponN), `frame` (InsigniaFrame
// or ...), `frames` (InsigniaFrames or ...). True when any key is given.
bool Read_Look(INIClass * ini, char const * section, char const * file, char const * frame, char const * frames,
	Look & look)
{
	bool any = false;
	char value[0x40];
	char key[0x60];
	if (ini->ReadString(section, file, "", value, sizeof(value)) > 0) {
		SHPStruct * const shape = Shape_Named(value);
		for (int level = 0; level < 3; ++level) {
			look.Shape[level] = shape;
			look.ShapeGiven[level] = true;
		}
		any = true;
	}
	for (int level = 0; level < 3; ++level) {
		std::snprintf(key, sizeof(key), "%s.%s", file, levelNames[level]);
		if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
			look.Shape[level] = Shape_Named(value);
			look.ShapeGiven[level] = true;
			any = true;
		}
	}
	if (ini->Exists(section, frame)) {
		int const all = ini->ReadInteger(section, frame, -1);
		for (int level = 0; level < 3; ++level) {
			look.Frame[level] = all;
			look.FrameGiven[level] = true;
		}
		any = true;
	}
	if (ini->ReadString(section, frames, "", value, sizeof(value)) > 0) {
		int listed[3] = {-1, -1, -1};
		int const count = std::sscanf(value, "%d , %d , %d", &listed[0], &listed[1], &listed[2]);
		for (int level = 0; level < count && level < 3; ++level) {
			look.Frame[level] = listed[level];
			look.FrameGiven[level] = true;
		}
		any = any || count > 0;
	}
	for (int level = 0; level < 3; ++level) {
		std::snprintf(key, sizeof(key), "%s.%s", frame, levelNames[level]);
		if (ini->Exists(section, key)) {
			look.Frame[level] = ini->ReadInteger(section, key, -1);
			look.FrameGiven[level] = true;
			any = true;
		}
	}
	return any;
}

// Delta 6: `over`'s given keys over `look`'s.
void Lay_Over(Look & look, Look const & over)
{
	for (int level = 0; level < 3; ++level) {
		if (over.ShapeGiven[level]) {
			look.Shape[level] = over.Shape[level];
			look.ShapeGiven[level] = true;
		}
		if (over.FrameGiven[level]) {
			look.Frame[level] = over.Frame[level];
			look.FrameGiven[level] = true;
		}
	}
}

std::string Upper(char const * name)
{
	std::string upper(name);
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

// Delta 6: the InsigniaType named by `key` of `section` laid over `look`:
// its section read from `ini` when there, else as an earlier INI gave it.
bool Apply_Insignia_Type(INIClass * ini, char const * section, char const * key, Look & look)
{
	char name[0x40];
	if (ini->ReadString(section, key, "", name, sizeof(name)) <= 0) {
		return false;
	}
	std::string const id = Upper(name);
	if (ini->GetKeyCount(name) > 0) {
		Look read;
		Read_Look(ini, name, "Insignia", "InsigniaFrame", "InsigniaFrames", read);
		insigniaTypes[id] = read;
	}
	auto const known = insigniaTypes.find(id);
	if (known == insigniaTypes.end()) {
		return false;
	}
	Lay_Over(look, known->second);
	return true;
}

bool Enemy_Hidden(HouseClass const * owner, InsigniaKeys const * keys)
{
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (owner == nullptr || player == nullptr || player == HouseClass::Observer
		|| SessionClass::Instance.MultiplayerObserver != 0) {
		return false;
	}
	if (owner == player || player->IsAlliedWith(owner)) {
		return false;
	}
	bool const shown = keys != nullptr && keys->ShowEnemy != -1 ? keys->ShowEnemy != 0 : enemyInsignia;
	return !shown;
}

Point2D Insignia_Point(TechnoClass const * techno, Point2D const & location)
{
	AbstractType const kind = techno->WhatAmI();
	int const which = kind == AbstractType::Infantry ? 0 : kind == AbstractType::Building ? 2 : 1;
	Point2D where{location.X + adjust[which].X, location.Y + adjust[which].Y};
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (which != 2 || anchor < 0 || type == nullptr || TacticalClass::Instance == nullptr) {
		return where;
	}
	CoordStruct extent{};
	type->Dimension2(&extent);
	CoordStruct buffer;
	CoordStruct const centre = *techno->GetCoords(&buffer);
	int const left = centre.X - extent.X / 2;
	int const right = centre.X + extent.X / 2;
	int const back = centre.Y - extent.Y / 2;
	int const front = centre.Y + extent.Y / 2;
	int const top = centre.Z + extent.Z;
	CoordStruct const corners[6] = {{left, back, top}, {left, front, top}, {left, front, centre.Z},
		{right, front, centre.Z}, {right, back, centre.Z}, {right, back, top}};
	Point2D corner;
	Point2D middle;
	TacticalClass::Instance->CoordsToScreen(&corner, &corners[anchor]);
	TacticalClass::Instance->CoordsToScreen(&middle, &centre);
	where.X += corner.X - middle.X;
	where.Y += corner.Y - middle.Y;
	return where;
}

} // namespace

void Read_Insignia_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	enemyInsignia = ini->ReadBool("General", "EnemyInsignia", enemyInsignia);
	if (Delta_Series() >= 6) {
		// Delta 6 [InsigniaTypes]: each listed section read now.
		int const count = ini->GetKeyCount("InsigniaTypes");
		for (int index = 0; index < count; ++index) {
			char name[0x40];
			char const * const entry = ini->GetKeyName("InsigniaTypes", index);
			if (entry == nullptr || ini->ReadString("InsigniaTypes", entry, "", name, sizeof(name)) <= 0) {
				continue;
			}
			Look read;
			Read_Look(ini, name, "Insignia", "InsigniaFrame", "InsigniaFrames", read);
			insigniaTypes[Upper(name)] = read;
		}
	}
	onlySelected = ini->ReadBool("AudioVisual", "DrawInsignia.OnlyOnSelected", onlySelected);
	static char const * const keys[3] = {"DrawInsignia.AdjustPos.Infantry", "DrawInsignia.AdjustPos.Units",
		"DrawInsignia.AdjustPos.Buildings"};
	for (int which = 0; which < 3; ++which) {
		Point2D read;
		adjust[which] = ini->ReadPoint2D(read, "AudioVisual", keys[which], adjust[which]);
	}
	char value[0x20];
	if (ini->ReadString("AudioVisual", "DrawInsignia.AdjustPos.BuildingsAnchor", "", value, sizeof(value)) > 0) {
		anchor = -1;
		for (int index = 0; index < 6; ++index) {
			if (Platform_Stricmp(value, anchorNames[index]) == 0) {
				anchor = index;
			}
		}
	}
}

void Read_Insignia_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	auto const found = insignias.find(type);
	InsigniaKeys keys = found != insignias.end() ? found->second : InsigniaKeys{};
	bool any = Read_Look(ini, section, "Insignia", "InsigniaFrame", "InsigniaFrames", keys.Own);
	if (ini->Exists(section, "Insignia.ShowEnemy")) {
		keys.ShowEnemy = ini->ReadBool(section, "Insignia.ShowEnemy", true) ? 1 : 0;
		any = true;
	}
	if (type->Gunner && type->WeaponCount > 0) {
		if (static_cast<int>(keys.Modes.size()) < type->WeaponCount) {
			keys.Modes.resize(static_cast<std::size_t>(type->WeaponCount));
		}
		for (int mode = 1; mode <= type->WeaponCount; ++mode) {
			char file[0x30];
			char frame[0x30];
			char frames[0x30];
			std::snprintf(file, sizeof(file), "Insignia.Weapon%d", mode);
			std::snprintf(frame, sizeof(frame), "InsigniaFrame.Weapon%d", mode);
			std::snprintf(frames, sizeof(frames), "InsigniaFrames.Weapon%d", mode);
			if (Read_Look(ini, section, file, frame, frames, keys.Modes[static_cast<std::size_t>(mode - 1)])) {
				any = true;
			}
		}
	}
	if (Delta_Series() >= 6) {
		// Delta 6: .PassengersN (0 to Passengers=), then the InsigniaTypes
		// over the type's own keys.
		if (type->Passengers > 0) {
			std::size_t const loads = static_cast<std::size_t>(type->Passengers) + 1;
			if (keys.Loads.size() < loads) {
				keys.Loads.resize(loads);
			}
			for (int load = 0; load <= type->Passengers; ++load) {
				char file[0x30];
				char frame[0x30];
				char frames[0x30];
				std::snprintf(file, sizeof(file), "Insignia.Passengers%d", load);
				std::snprintf(frame, sizeof(frame), "InsigniaFrame.Passengers%d", load);
				std::snprintf(frames, sizeof(frames), "InsigniaFrames.Passengers%d", load);
				if (Read_Look(ini, section, file, frame, frames, keys.Loads[static_cast<std::size_t>(load)])) {
					any = true;
				}
			}
		}
		any = Apply_Insignia_Type(ini, section, "InsigniaType", keys.Own) || any;
		for (std::size_t mode = 0; mode < keys.Modes.size(); ++mode) {
			char key[0x30];
			std::snprintf(key, sizeof(key), "InsigniaType.Weapon%d", static_cast<int>(mode) + 1);
			any = Apply_Insignia_Type(ini, section, key, keys.Modes[mode]) || any;
		}
		if (type->Passengers > 0) {
			for (std::size_t load = 0; load < keys.Loads.size(); ++load) {
				char key[0x30];
				std::snprintf(key, sizeof(key), "InsigniaType.Passengers%d", static_cast<int>(load));
				any = Apply_Insignia_Type(ini, section, key, keys.Loads[load]) || any;
			}
		}
	}
	if (any || found != insignias.end()) {
		insignias[type] = keys;
	}
}

bool Draw_Insignia(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds)
{
	if (!In_Series() || techno == nullptr || location == nullptr) {
		return false;
	}
	if (onlySelected && !techno->IsSelected) {
		return true;
	}
	TechnoTypeClass const * type = techno->GetTechnoType();
	HouseClass const * owner = techno->Owner;
	// A disguise the player sees: its type's insignia, its house's
	// (delta4disguise.cpp); none for a disguise as no techno.
	if (Insignia_Disguise(techno, &type, &owner) && type == nullptr) {
		return true;
	}
	auto const found = insignias.empty() ? insignias.end() : insignias.find(type);
	InsigniaKeys const * const keys = found != insignias.end() ? &found->second : nullptr;
	if (Enemy_Hidden(owner, keys)) {
		return true;
	}
	SHPStruct * shape = FileSystem::PIPS_SHP;
	int frame = -1;
	if (techno->Veterancy.IsNegative()) {
		frame = 19;
	} else {
		int const level = techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
		SHPStruct * own = nullptr;
		int chosen = -1;
		if (keys != nullptr) {
			Look const * mode = nullptr;
			int const number = techno->CurrentWeaponNumber;
			if (type != nullptr && type->Gunner && number >= 0 && number < static_cast<int>(keys->Modes.size())) {
				mode = &keys->Modes[static_cast<std::size_t>(number)];
			}
			// Delta 6: the passengers' look under the weapon mode's.
			Look const * load = nullptr;
			if (Delta_Series() >= 6 && !keys->Loads.empty()) {
				int const size = techno->Passengers.GetTotalSize();
				if (size >= 0 && size < static_cast<int>(keys->Loads.size())) {
					load = &keys->Loads[static_cast<std::size_t>(size)];
				}
			}
			own = mode != nullptr && mode->ShapeGiven[level] ? mode->Shape[level]
				: load != nullptr && load->ShapeGiven[level] ? load->Shape[level] : keys->Own.Shape[level];
			chosen = mode != nullptr && mode->FrameGiven[level] ? mode->Frame[level]
				: load != nullptr && load->FrameGiven[level] ? load->Frame[level] : keys->Own.Frame[level];
		}
		if (own != nullptr) {
			shape = own;
			frame = chosen >= 0 ? chosen : 0;
		} else {
			frame = chosen >= 0 ? chosen : level == 2 ? 15 : level == 1 ? 14 : -1;
		}
	}
	if (frame < 0 || shape == nullptr) {
		return true;
	}
	Point2D const where = Insignia_Point(techno, *location);
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, 0xE00, nullptr, -2, 0,
		1000, 0, nullptr, 0, 0, 0);
	return true;
}

void Reset_Insignias()
{
	insignias.clear();
	insigniaTypes.clear();
	enemyInsignia = true;
	onlySelected = false;
	for (int which = 0; which < 3; ++which) {
		adjust[which] = stockAdjust[which];
	}
	anchor = -1;
}

} // namespace Delta4
} // namespace Library

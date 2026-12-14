#include "library/gamma1.h"
#include "library/gamma1cursor.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "library/library.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/voxclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/alpha4.h"
#include "map/mapclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stricmp.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's superweapon keys "Building
// Animations", "Cursors" (Action=Custom, Cursor.*, NoCursor.*), "Cost"
// (Money.Amount=), "Animation/Sound" (SW.Animation=, SW.AnimationHeight=),
// "Targeting" (SW.FireIntoShroud=) and "EVA Events" (EVA.Detected=,
// EVA.Ready=, EVA.Activated=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// Action=Custom: weapon n's action is First_Action + 2n, its cursor the
// same number; the action one higher (and its cursor) is its "cannot
// fire here" form. No weapon has that one, so a click with it fires
// nothing (DisplayClass::OrderSelection fires FindFirstOfAction's).
int const First_Action = 0x200;

// A NoCursor.* field not given: as Cursor.*.
int const As_Cursor = INT_MIN;

struct SuperKeys
{
	int Money = 0;                       // Money.Amount=
	AnimTypeClass * Animation = nullptr; // SW.Animation=
	int AnimationHeight = 0;             // SW.AnimationHeight=
	bool HeightGiven = false;            // SW.AnimationHeight= given
	bool FireIntoShroud = true;          // SW.FireIntoShroud=
	std::string EvaDetected;             // EVA.Detected= (empty: the game's)
	std::string EvaReady;                // EVA.Ready=
	std::string EvaActivated;            // EVA.Activated=
	bool Custom = false;                 // Action=Custom
	// Cursor.*: the attack cursor's frames (DisplayClass::Cursors[18]) with
	// the help's interval of 5, at the centre.
	DisplayClass::MouseCursor Cursor{31, 10, 5, 42, 10, 0x3039, 0x3039};
	DisplayClass::MouseCursor NoCursorKeys{As_Cursor, As_Cursor, As_Cursor, As_Cursor, As_Cursor, As_Cursor,
		As_Cursor};
	DisplayClass::MouseCursor NoCursor{}; // resolved
};
std::unordered_map<std::string, SuperKeys> Supers; // by the weapon's ID, upper case

// The weapon ClickFire is launching.
SuperClass const * Firing = nullptr;
bool Charged = false; // it was ready
bool Said = false;    // its EVA.Activated was said

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

SuperKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Supers.find(Upper(type->ID));
	return found != Supers.end() ? &found->second : nullptr;
}

void Read_Line(INIClass * ini, char const * section, char const * key, std::string & line)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof value) != 0) {
		line = value;
	}
}

// Left, Center (or Middle), Right; Top, Middle (or Center), Bottom.
int Hot_Spot(char const * word, bool vertical, int fallback)
{
	if (Game_stricmp(word, vertical ? "top" : "left") == 0) {
		return 0;
	}
	if (Game_stricmp(word, "center") == 0 || Game_stricmp(word, "middle") == 0) {
		return 0x3039;
	}
	if (Game_stricmp(word, vertical ? "bottom" : "right") == 0) {
		return 0xD431;
	}
	return fallback;
}

void Read_Cursor(INIClass * ini, char const * section, char const * prefix, DisplayClass::MouseCursor & cursor)
{
	auto const key = [&](char const * name) {
		static std::string made;
		made = std::string(prefix) + name;
		return made.c_str();
	};
	if (Gamma_Series() >= 6) {
		// Gamma 6 (0.8): the cursor on one line, <base>= (the prefix
		// without its dot); the separate keys after it.
		std::string base(prefix);
		if (!base.empty() && base.back() == '.') {
			base.pop_back();
		}
		char line[0x80];
		if (ini->ReadString(section, base.c_str(), "", line, sizeof line) != 0) {
			Cursor_Line(line, cursor);
		}
	}
	cursor.Frame = ini->ReadInteger(section, key("Frame"), cursor.Frame);
	cursor.Count = ini->ReadInteger(section, key("Count"), cursor.Count);
	cursor.Interval = ini->ReadInteger(section, key("Interval"), cursor.Interval);
	cursor.MiniFrame = ini->ReadInteger(section, key("MiniFrame"), cursor.MiniFrame);
	cursor.MiniCount = ini->ReadInteger(section, key("MiniCount"), cursor.MiniCount);
	char value[0x40];
	if (ini->ReadString(section, key("HotSpot"), "", value, sizeof value) != 0) {
		char * const comma = std::strchr(value, ',');
		char const * second = "";
		if (comma != nullptr) {
			*comma = '\0';
			second = comma + 1;
			while (*second == ' ') {
				++second;
			}
		}
		cursor.HotX = Hot_Spot(value, false, cursor.HotX == As_Cursor ? 0x3039 : cursor.HotX);
		if (comma != nullptr) {
			cursor.HotY = Hot_Spot(second, true, cursor.HotY == As_Cursor ? 0x3039 : cursor.HotY);
		}
	}
}

DisplayClass::MouseCursor Resolved(DisplayClass::MouseCursor const & keys, DisplayClass::MouseCursor const & cursor)
{
	auto const pick = [](int value, int fallback) {
		return value == As_Cursor ? fallback : value;
	};
	return DisplayClass::MouseCursor{pick(keys.Frame, cursor.Frame), pick(keys.Count, cursor.Count),
		pick(keys.Interval, cursor.Interval), pick(keys.MiniFrame, cursor.MiniFrame),
		pick(keys.MiniCount, cursor.MiniCount), pick(keys.HotX, cursor.HotX), pick(keys.HotY, cursor.HotY)};
}

} // namespace

void Cursor_Line(char const * line, DisplayClass::MouseCursor & cursor)
{
	if (line == nullptr) {
		return;
	}
	char copy[0x80];
	std::strncpy(copy, line, sizeof copy - 1);
	copy[sizeof copy - 1] = '\0';
	int * const numbers[5] = {&cursor.Frame, &cursor.Count, &cursor.Interval, &cursor.MiniFrame, &cursor.MiniCount};
	int field = 0;
	char * rest = copy;
	while (rest != nullptr && field < 7) {
		char * const comma = std::strchr(rest, ',');
		if (comma != nullptr) {
			*comma = '\0';
		}
		char * piece = rest;
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		if (length != 0) {
			if (field < 5) {
				*numbers[field] = std::atoi(piece);
			} else if (field == 5) {
				cursor.HotX = Hot_Spot(piece, false, cursor.HotX == As_Cursor ? 0x3039 : cursor.HotX);
			} else {
				cursor.HotY = Hot_Spot(piece, true, cursor.HotY == As_Cursor ? 0x3039 : cursor.HotY);
			}
		}
		++field;
		rest = comma != nullptr ? comma + 1 : nullptr;
	}
}

void Read_Cursor_Keys(INIClass * ini, char const * section, char const * prefix, DisplayClass::MouseCursor & cursor)
{
	if (ini != nullptr && section != nullptr && prefix != nullptr) {
		Read_Cursor(ini, section, prefix, cursor);
	}
}

void Read_Super_Weapon_General(SuperWeaponTypeClass * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	SuperKeys & keys = Supers[Upper(section)];
	keys.Money = ini->ReadInteger(section, "Money.Amount", keys.Money);
	char value[0x40];
	if (ini->ReadString(section, "SW.Animation", "", value, sizeof value) != 0) {
		keys.Animation = AnimTypeClass::FindOrAllocate(value);
	}
	if (ini->ReadString(section, "SW.AnimationHeight", "", value, sizeof value) != 0) {
		keys.AnimationHeight = ini->ReadInteger(section, "SW.AnimationHeight", keys.AnimationHeight);
		keys.HeightGiven = true;
	}
	keys.FireIntoShroud = ini->ReadBool(section, "SW.FireIntoShroud", keys.FireIntoShroud);
	Read_Line(ini, section, "EVA.Detected", keys.EvaDetected);
	Read_Line(ini, section, "EVA.Ready", keys.EvaReady);
	Read_Line(ini, section, "EVA.Activated", keys.EvaActivated);
	if (ini->ReadString(section, "Action", "", value, sizeof value) != 0) {
		keys.Custom = Game_stricmp(value, "Custom") == 0;
	}
	Read_Cursor(ini, section, "Cursor.", keys.Cursor);
	Read_Cursor(ini, section, "NoCursor.", keys.NoCursorKeys);
	keys.NoCursor = Resolved(keys.NoCursorKeys, keys.Cursor);
	// Gamma 2 (0.2): the cursors of any weapon, as Action=Custom's (its
	// own action, so the click fires this weapon).
	if (Gamma2::In_Series() && !keys.Custom) {
		static char const * const Names[12] = {"Cursor.Frame", "Cursor.Count", "Cursor.Interval", "Cursor.MiniFrame",
			"Cursor.MiniCount", "Cursor.HotSpot", "NoCursor.Frame", "NoCursor.Count", "NoCursor.Interval",
			"NoCursor.MiniFrame", "NoCursor.MiniCount", "NoCursor.HotSpot"};
		for (char const * const name : Names) {
			if (ini->ReadString(section, name, "", value, sizeof value) != 0) {
				keys.Custom = true;
				break;
			}
		}
		// Gamma 6 (0.8): the one-line Cursor= and NoCursor= too.
		if (Gamma_Series() >= 6 && (ini->Exists(section, "Cursor") || ini->Exists(section, "NoCursor"))) {
			keys.Custom = true;
		}
	}
	if (keys.Custom) {
		// The executable read Custom as no action (0).
		type->Action = First_Action + 2 * type->ArrayIndex;
	}
}

int Custom_Cursor(int action)
{
	if (!In_Series() || action < First_Action || action >= First_Action + 2 * SuperWeaponTypeClass::Array.Count) {
		return -1;
	}
	return action;
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	if (Custom_Cursor(cursor) == -1) {
		return nullptr;
	}
	int const index = (cursor - First_Action) / 2;
	bool const cannot = (cursor - First_Action) % 2 != 0;
	SuperKeys const * const keys = Keys_Of(SuperWeaponTypeClass::Array.Items[index]);
	if (keys == nullptr || !keys->Custom) {
		// The game's own "cannot" cursor, or its attack cursor.
		return &DisplayClass::Cursors[cannot ? 0x3C : 0x12];
	}
	return cannot ? &keys->NoCursor : &keys->Cursor;
}

bool Cursor_Mini_Frame_Off(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Keys_Of(type);
	// Gamma 9 (0.D): the named cursor's.
	return Gamma9::Super_Mini_Off(type, keys != nullptr && keys->Cursor.MiniFrame == -1);
}

int Super_Action(SuperWeaponTypeClass const * type, CellStruct const & cell, int aimed)
{
	SuperKeys const * const keys = Keys_Of(type);
	if (keys == nullptr) {
		return aimed;
	}
	int const cannot = First_Action + 2 * type->ArrayIndex + 1;
	if (!keys->FireIntoShroud && MapClass::Instance.GetCellAt(cell)->IsShrouded()) {
		return cannot;
	}
	// Type=SonarPulse: water cells only.
	if (Cannot_Aim(type, cell)) {
		return cannot;
	}
	// Gamma 2 (0.2): SW.RequiresTarget=, SW.RequiresHouse=.
	if (Gamma2::Cannot_Fire_At(type, HouseClass::CurrentPlayer, cell)) {
		return cannot;
	}
	// Gamma 6 (0.8): SW.RangeMaximum=, SW.RangeMinimum=, designators.
	if (Gamma6::Out_Of_Range(type, HouseClass::CurrentPlayer, cell)) {
		return cannot;
	}
	// Gamma 6 (0.8): no Force Shield on a building at 0% or less.
	if (Gamma6::Shield_Refused(type, cell)) {
		return cannot;
	}
	// A custom weapon the executable answers otherwise for (the Force
	// Shield off a building of the player's: NoForceShield).
	if (keys->Custom && aimed != 0 && aimed != type->Action) {
		return cannot;
	}
	return aimed;
}

int Money_Amount(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->Money : 0;
}

bool Super_Anim_Of(SuperWeaponTypeClass const * type, int superWeapon)
{
	if (type == nullptr) {
		return false;
	}
	if (In_Series()) {
		// Any weapon by its index (the executable compares the index with
		// each weapon's kind).
		return superWeapon != -1 && type->ArrayIndex == superWeapon;
	}
	return type->Type == superWeapon || Alpha4::Super_Anim_Match(type, superWeapon);
}

char const * Eva_Detected(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = Keys_Of(type);
	// Gamma 6 (0.7): a new kind's default line.
	return keys != nullptr && !keys->EvaDetected.empty() ? keys->EvaDetected.c_str() : Gamma6::Kind_Eva(type, 0, line);
}

char const * Eva_Ready(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->EvaReady.empty() ? keys->EvaReady.c_str() : Gamma6::Kind_Eva(type, 1, line);
}

void Begin_Fire(SuperClass const * super)
{
	Firing = super;
	Charged = super != nullptr && super->IsReady;
	Said = false;
}

char const * Announce_Line(char const * line)
{
	SuperKeys const * const keys = Firing != nullptr && Charged ? Keys_Of(Firing->Type) : nullptr;
	if (keys == nullptr || keys->EvaActivated.empty()) {
		return line;
	}
	Said = true;
	return keys->EvaActivated.c_str();
}

void End_Fire(SuperClass const * super, CellStruct const & cell)
{
	bool const fired = Firing == super && Charged;
	bool const said = Said;
	Firing = nullptr;
	Charged = false;
	Said = false;
	SuperKeys const * const keys = fired && super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr) {
		return;
	}
	if (keys->Money > 0) {
		super->Owner->GiveMoney(keys->Money);
	} else if (keys->Money < 0) {
		super->Owner->TakeMoney(-keys->Money);
	}
	// Gamma 2 (0.2): the type's own animation and height when it plays
	// them here.
	int height = keys->AnimationHeight;
	AnimTypeClass * const shown = Gamma2::Type_Anim(super, keys->Animation, keys->HeightGiven, height);
	if (shown != nullptr) {
		CoordStruct where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		where.Z = MapClass::Instance.GetZPos(where) + height;
		AnimClass * const anim = new AnimClass(shown, where, 0, 1, 0x600, 0, false);
		if (anim != nullptr && !Gamma2::Anim_Visible(super)) { // Gamma 2 (0.2): SW.AnimationVisibility=
			anim->Invisible = true;
		}
	}
	if (!said && !keys->EvaActivated.empty() && HouseClass::MuteSWLaunches == 0) {
		VoxClass::Play(keys->EvaActivated.c_str(), -1, -1);
	}
}

bool Anim_Keys_Given(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Keys_Of(type);
	return keys != nullptr && (keys->Animation != nullptr || keys->HeightGiven);
}

void Reset_Supers()
{
	Supers.clear();
	Firing = nullptr;
	Charged = false;
	Said = false;
}

} // namespace Gamma1
} // namespace Library

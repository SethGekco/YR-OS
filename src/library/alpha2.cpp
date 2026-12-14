#include "library/alpha2.h"

#include "abstract/abstractclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"
#include "library/alpha2cursor.h"
#include "library/alpha3.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/alpha6.h"
#include "library/alpha7.h"
#include "library/beta3.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma1cursor.h"
#include "library/gamma2.h"
#include "library/gamma2cursor.h"
#include "library/gamma6.h"
#include "library/gamma9cursor.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 2 (alpha2.h).

namespace Library {
namespace Alpha2 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 2;
}

// Gamma 2 (Ares 0.2): its Type=MultiMissile weapons are nuke clones.
bool Ares_Series()
{
	return Gamma_Series() >= 2;
}

// A type's own keys, kept by its kind and ID (a type freed and another
// made at its address must not inherit them).
struct TypeKeys
{
	int Kind;
	char ID[0x18 + 1];
	bool IsCow;
	bool IsDesolator;
	bool IsIFV;
	int VoiceIFVRepair;

	bool operator==(TypeKeys const & other) const
	{
		return Kind == other.Kind && std::strcmp(ID, other.ID) == 0 && IsCow == other.IsCow
			&& IsDesolator == other.IsDesolator && IsIFV == other.IsIFV && VoiceIFVRepair == other.VoiceIFVRepair;
	}
	bool operator!=(TypeKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<TypeKeys> Keys;

TypeKeys * Keys_Of(ObjectTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	int const kind = static_cast<int>(type->WhatAmI());
	for (int index = 0; index < Keys.Count; ++index) {
		TypeKeys & keys = Keys.Items[index];
		if (keys.Kind == kind && std::strcmp(keys.ID, type->ID) == 0) {
			return &keys;
		}
	}
	return nullptr;
}

// The type's entry, made with the defaults when it has none.
TypeKeys & Keys_For(ObjectTypeClass const * type)
{
	if (TypeKeys * const found = Keys_Of(type)) {
		return *found;
	}
	TypeKeys made{};
	made.Kind = static_cast<int>(type->WhatAmI());
	std::memcpy(made.ID, type->ID, sizeof(made.ID));
	made.ID[sizeof(made.ID) - 1] = '\0';
	made.VoiceIFVRepair = -1;
	Keys.AddItem(made);
	return Keys.Items[Keys.Count - 1];
}

// A superweapon's own keys, kept by its ID.
struct SuperKeys
{
	char ID[0x18 + 1];
	char EvaReady[0x40];
	char EvaActivated[0x40];
	char EvaDetected[0x40];

	bool operator==(SuperKeys const & other) const
	{
		return std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(SuperKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<SuperKeys> Supers;

SuperKeys * Super_Keys_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index].ID, type->ID) == 0) {
			return &Supers.Items[index];
		}
	}
	return nullptr;
}

// Whether a superweapon is a clone of the series' kinds.
bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Alpha1::Para_Drop_Clone(type) != nullptr || Is_Dominator_Clone(type) || Is_Nuke_Clone(type)
		|| Alpha3::Is_Clone(type) || Alpha4::Is_Clone(type) || Alpha5::Is_Clone(type);
}

// A key's value and whether it was given.
template <class T>
struct Given
{
	T Value{};
	bool Set = false;

	T Or(T fallback) const
	{
		return Set ? Value : fallback;
	}
};

// A Psychic Dominator clone's keys (Type=NewDominator).
struct DominatorClone
{
	char ID[0x18 + 1];
	Given<WarheadTypeClass *> Warhead;
	Given<AnimTypeClass *> FirstAnim;
	Given<AnimTypeClass *> SecondAnim;
	Given<int> FireAtPercentage;
	Given<int> CaptureRange;
	Given<int> Damage;
	Given<int> ActivateSound;
	Given<int> Ambient;
	Given<int> Red;
	Given<int> Green;
	Given<int> Blue;
	Given<int> Ground;
	Given<int> Level;
	Given<int> ChangeRate;
	// Series 3 (1.06): DomLight=, DomCapture=.
	Given<bool> Light;
	Given<bool> Capture;
	// Gamma 2 (Ares 0.2): a Type=PsychicDominator weapon's.
	bool Ares = false;
	int FirstHeight = 750;          // Dominator.FirstAnimHeight=
	int SecondHeight = 0;           // Dominator.SecondAnimHeight=
	Given<AnimTypeClass *> ControlAnim; // Dominator.ControlAnim=
	bool AresCapture = true;        // Dominator.Capture=
	bool Ripple = true;             // Dominator.Ripple=
	bool CaptureControlled = true;  // Dominator.CaptureMindControlled=
	bool CapturePermanent = true;   // Dominator.CapturePermaMindControlled=
	bool CaptureImmune = false;     // Dominator.CaptureImmuneToPsionics=
	bool Permanent = true;          // Dominator.PermanentCapture=
};
DynamicVectorClass<DominatorClone *> Dominators;

int Dominator_Index(char const * id)
{
	for (int index = 0; index < Dominators.Count; ++index) {
		if (std::strcmp(Dominators.Items[index]->ID, id) == 0) {
			return index;
		}
	}
	return -1;
}

DominatorClone const * Dominator_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	int const index = Dominator_Index(type->ID);
	if (index == -1) {
		return nullptr;
	}
	DominatorClone const * const clone = Dominators.Items[index];
	return (clone->Ares ? Gamma_Series() >= 2 : In_Series()) ? clone : nullptr;
}

// Type=NewDominator makes the type a clone, another Type= undoes it; then
// the clone's keys.
void Read_Dominator(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	int index = Dominator_Index(section);
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		// CE (Alpha 7): the executable's own type name.
		bool const clone = Platform_Stricmp(value, Alpha7::Key("NewDominator", "PsychicDominator")) == 0;
		if (clone && index == -1) {
			DominatorClone * const made = new DominatorClone{};
			std::strncpy(made->ID, section, sizeof(made->ID) - 1);
			Dominators.AddItem(made);
			index = Dominators.Count - 1;
		} else if (!clone && index != -1) {
			delete Dominators.Items[index];
			Dominators.RemoveItem(index);
			index = -1;
		}
	}
	if (index == -1) {
		return;
	}
	DominatorClone & clone = *Dominators.Items[index];
	auto const given = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const number = [&](char const * key, Given<int> & field) {
		if (given(key)) {
			field.Value = ini->ReadInteger(section, key, field.Value);
			field.Set = true;
		}
	};
	auto const anim = [&](char const * key, Given<AnimTypeClass *> & field) {
		if (given(key)) {
			field.Value = AnimTypeClass::FindOrAllocate(value);
			field.Set = true;
		}
	};
	if (given(Alpha7::Key("DomWarhead", "Warhead"))) {
		clone.Warhead.Value = WarheadTypeClass::FindOrAllocate(value);
		clone.Warhead.Set = true;
	}
	anim("DomFirstAnim", clone.FirstAnim);
	anim("DomSecondAnim", clone.SecondAnim);
	number("DomFireAtPercentage", clone.FireAtPercentage);
	number("DomCaptureRange", clone.CaptureRange);
	number("DomDamage", clone.Damage);
	// As the rules' sounds: a name that is no sound keeps the value.
	// Renamed ActivateSound in 1.08 SE (Alpha 6).
	if (given(Alpha6::Sound_Renamed() ? "ActivateSound" : "DomActivateSound")) {
		int const sound = VocClass::FindIndex(value);
		if (sound != -1) {
			clone.ActivateSound.Value = sound;
			clone.ActivateSound.Set = true;
		}
	}
	// The lighting keys; renamed in 1.08 (Alpha 5).
	bool const renamed = Alpha5::Renamed();
	number(renamed ? "LightAmbient" : "DomAmbient", clone.Ambient);
	number(renamed ? "LightRed" : "DomRed", clone.Red);
	number(renamed ? "LightGreen" : "DomGreen", clone.Green);
	number(renamed ? "LightBlue" : "DomBlue", clone.Blue);
	number(renamed ? "LightGround" : "DomGround", clone.Ground);
	number(renamed ? "LightLevel" : "DomLevel", clone.Level);
	number(renamed ? "LightAmbientChangeRate" : "DomAmbientChangeRate", clone.ChangeRate);
	if (Alpha_Series() >= 3) {
		auto const yes = [&](char const * key, Given<bool> & field) {
			if (given(key)) {
				field.Value = ini->ReadBool(section, key, field.Value);
				field.Set = true;
			}
		};
		yes(renamed ? "Lighting" : "DomLight", clone.Light);
		yes("DomCapture", clone.Capture);
	}
}

// A nuclear missile clone's keys (Type=NewNuke).
struct NukeClone
{
	char ID[0x18 + 1];
	Given<int> ActivateSound;
	Given<AnimTypeClass *> TakeOff;
	Given<BulletTypeClass *> Projectile;
	Given<WarheadTypeClass *> Warhead;
	Given<AnimTypeClass *> FirstAnim;
	Given<WeaponTypeClass *> Payload;
	Given<AnimTypeClass *> PsiWarning;
	Given<bool> ScreenFlash;
	// Gamma 2 (Ares 0.2): a Type=MultiMissile weapon's.
	bool Ares = false;
	Given<int> Damage;      // SW.Damage= (below 0: the payload's)
	bool SiloLaunch = true; // Nuke.SiloLaunch=
};
DynamicVectorClass<NukeClone *> Nukes;

int Nuke_Index(char const * id)
{
	for (int index = 0; index < Nukes.Count; ++index) {
		if (std::strcmp(Nukes.Items[index]->ID, id) == 0) {
			return index;
		}
	}
	return -1;
}

NukeClone const * Nuke_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	int const index = Nuke_Index(type->ID);
	if (index == -1) {
		return nullptr;
	}
	NukeClone const * const clone = Nukes.Items[index];
	return (clone->Ares ? Ares_Series() : In_Series()) ? clone : nullptr;
}

NukeClone const * Nuke_At(int super)
{
	if (super < 0 || super >= SuperWeaponTypeClass::ArrayCount) {
		return nullptr;
	}
	return Nuke_Of(SuperWeaponTypeClass::ArrayItems[super]);
}

// Type=NewNuke makes the type a clone, another Type= undoes it; then the
// clone's keys.
void Read_Nuke(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	int index = Nuke_Index(section);
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		// CE (Alpha 7): the executable's own type name.
		bool const clone = Platform_Stricmp(value, Alpha7::Key("NewNuke", "MultiMissile")) == 0;
		if (clone && index == -1) {
			NukeClone * const made = new NukeClone{};
			std::strncpy(made->ID, section, sizeof(made->ID) - 1);
			Nukes.AddItem(made);
			index = Nukes.Count - 1;
		} else if (!clone && index != -1) {
			delete Nukes.Items[index];
			Nukes.RemoveItem(index);
			index = -1;
		}
	}
	if (index == -1) {
		return;
	}
	NukeClone & clone = *Nukes.Items[index];
	auto const given = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const anim = [&](char const * key, Given<AnimTypeClass *> & field) {
		if (given(key)) {
			field.Value = AnimTypeClass::FindOrAllocate(value);
			field.Set = true;
		}
	};
	// As the rules' sounds: a name that is no sound keeps the value.
	if (given("ActivateSound")) {
		int const sound = VocClass::FindIndex(value);
		if (sound != -1) {
			clone.ActivateSound.Value = sound;
			clone.ActivateSound.Set = true;
		}
	}
	// CE (Alpha 7) renamed these Nuke*.
	anim(Alpha7::Key("TakeOff", "NukeTakeOff"), clone.TakeOff);
	if (given(Alpha7::Key("Projectile", "NukeProjectile"))) {
		clone.Projectile.Value = BulletTypeClass::FindOrAllocate(value);
		clone.Projectile.Set = true;
	}
	if (given("Warhead")) {
		clone.Warhead.Value = WarheadTypeClass::FindOrAllocate(value);
		clone.Warhead.Set = true;
	}
	anim(Alpha7::Key("FirstAnim", "NukeFirstAnim"), clone.FirstAnim);
	if (given(Alpha7::Key("Payload", "NukePayload"))) {
		clone.Payload.Value = WeaponTypeClass::FindOrAllocate(value);
		clone.Payload.Set = true;
	}
	anim(Alpha7::Key("PsiWarning", "NukePsiWarning"), clone.PsiWarning);
	// Gone from CE's help (Alpha 7): not read there.
	if (!Alpha7::Renamed() && given("ScreenFlash")) {
		clone.ScreenFlash.Value = ini->ReadBool(section, "ScreenFlash", true);
		clone.ScreenFlash.Set = true;
	}
}

// A clone's missile in flight.
struct NukeTag
{
	BulletClass const * Bullet;
	int Super;
	bool Payload;
};
DynamicVectorClass<NukeTag *> Tags;

int Tag_Index(BulletClass const * bullet)
{
	for (int index = 0; index < Tags.Count; ++index) {
		if (Tags.Items[index]->Bullet == bullet) {
			return index;
		}
	}
	return -1;
}

int Tagged(BulletClass const * bullet, bool payload)
{
	if (!In_Series() && !Ares_Series()) {
		return -1;
	}
	int const index = Tag_Index(bullet);
	if (index == -1 || Tags.Items[index]->Payload != payload) {
		return -1;
	}
	return Tags.Items[index]->Super;
}

// The values of a Psychic Dominator's run, a clone's resolved at its
// launch.
struct DominatorRun
{
	bool Active = false;
	WarheadTypeClass * Warhead = nullptr;
	AnimTypeClass * FirstAnim = nullptr;
	AnimTypeClass * SecondAnim = nullptr;
	int FireAtPercentage = 0;
	int CaptureRange = 0;
	int Damage = 0;
	int Ambient = 0;
	LightingStruct Lighting;
	int ChangeRate = 0;
	bool Light = true;
	bool Capture = true;
	// Gamma 2 (Ares 0.2).
	bool Ares = false;
	SuperWeaponTypeClass const * Type = nullptr;
	int FirstHeight = 750;
	int SecondHeight = 0;
	AnimTypeClass * ControlAnim = nullptr;
	bool Ripple = true;
	bool CaptureControlled = true;
	bool CapturePermanent = true;
	bool CaptureImmune = false;
	bool Permanent = true;
};
// The clone's run in force (Active), and the rules' own values while the
// clone's stand in their place (Swapped).
DominatorRun Running;
DominatorRun Saved;
bool Swapped = false;

void Put_Rules(RulesClass * rules, DominatorRun const & run)
{
	rules->DominatorWarhead = run.Warhead;
	rules->DominatorFirstAnim = run.FirstAnim;
	rules->DominatorSecondAnim = run.SecondAnim;
	rules->DominatorFireAtPercentage = run.FireAtPercentage;
	rules->DominatorCaptureRange = run.CaptureRange;
	rules->DominatorDamage = run.Damage;
}

void Restore_Rules()
{
	if (Swapped && RulesClass::Instance != nullptr) {
		Put_Rules(RulesClass::Instance, Saved);
	}
	Swapped = false;
}

char const * Line(char const * own, char const * line)
{
	return own[0] != '\0' ? own : line;
}

// [MousePointers], in order.
struct Pointer
{
	char Name[0x20];
	DisplayClass::MouseCursor Cursor;

	bool operator==(Pointer const & other) const
	{
		return std::strcmp(Name, other.Name) == 0;
	}
	bool operator!=(Pointer const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<Pointer> Pointers;

int const FirstCustomAction = 73;
int const FirstCustomCursor = 86;

// The paradrop's cursor (47) as the series has it: animated.
DisplayClass::MouseCursor const AnimatedParaDrop = {259, 10, 4, 516, -1, 0x3039, 0x3039};

// The entries that are actions: the first only in this series.
int Usable_Pointers()
{
	if (!In_Series()) {
		return 0;
	}
	return Library::Alpha_Series() == 2 && Pointers.Count > 1 ? 1 : Pointers.Count;
}

} // namespace

namespace {

// [General] FourthPowerPlant=, a building type's name.
char FourthPowerPlant[0x18 + 1] = "";

void Read_Pointers(CCINIClass * ini)
{
	// CE (Alpha 7, Using_MouseCursors.htm): [MouseCursors] with all seven
	// values in its place ("Old Rock Patch versions was using
	// MousePointers system").
	bool const seven = Alpha7::Renamed();
	char const * const section = seven ? "MouseCursors" : "MousePointers";
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	Pointers.Clear();
	int const count = ini->GetKeyCount(section);
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		char value[0x80];
		if (key == nullptr || ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
			continue;
		}
		// StartFrame first; the frame count, interval and minimap form
		// that follow are not used in this series.
		char * const first = std::strtok(value, ",");
		Pointer pointer{};
		std::strncpy(pointer.Name, key, sizeof(pointer.Name) - 1);
		// Centred, as the executable's superweapon cursors.
		pointer.Cursor = DisplayClass::MouseCursor{first != nullptr ? std::atoi(first) : 0, 1, 0, -1, -1, 0x3039, 0x3039};
		if (seven) {
			// [StartFrame], [NumberOfFrames], [AnimationInterval],
			// [MinimapFrame], [MinimapNumberOfFrames], [HotSpotX],
			// [HotSpotY] (0, 12345 or 54321, gamemd's own forms); those
			// not given as an older entry's.
			int * const fields[6] = {&pointer.Cursor.Count, &pointer.Cursor.Interval, &pointer.Cursor.MiniFrame,
				&pointer.Cursor.MiniCount, &pointer.Cursor.HotX, &pointer.Cursor.HotY};
			for (int field = 0; field < 6; ++field) {
				char * const token = std::strtok(nullptr, ",");
				if (token == nullptr) {
					break;
				}
				*fields[field] = std::atoi(token);
			}
			// At least the one frame (the animation steps through Count).
			if (pointer.Cursor.Count < 1) {
				pointer.Cursor.Count = 1;
			}
		}
		Pointers.AddItem(pointer);
	}
}

} // namespace

void Read_General(CCINIClass * ini)
{
	Read_Pointers(ini);
	// A later read without the key keeps it.
	char plant[sizeof(FourthPowerPlant)];
	if (ini->ReadString("General", "FourthPowerPlant", "", plant, sizeof(plant)) != 0) {
		std::memcpy(FourthPowerPlant, plant, sizeof(plant));
	}
}

BuildingTypeClass * Fourth_Power_Plant(int side)
{
	if (!In_Series() || Alpha_Series() >= 8 || side != 3 || FourthPowerPlant[0] == '\0') {
		return nullptr;
	}
	int const index = BuildingTypeClass::FindIndex(FourthPowerPlant);
	return index != -1 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

ColorScheme * Fourth_Load_Scheme(int side)
{
	if (Beta3::In_Series()) {
		return Beta3::Load_Scheme(side);
	}
	if (!In_Series() || side != 3) {
		return nullptr;
	}
	return ColorScheme::Find("FourthLoad", 1);
}

bool Taunt_Name(unsigned country, int number, char * name)
{
	if (!In_Series() || country < 10 || country > 15) {
		return false;
	}
	std::snprintf(name, 20, "taunts\\tau%02u%02i.wav", country, number);
	return true;
}

bool Has_Custom_Actions()
{
	return Usable_Pointers() > 0;
}

int Read_SW_Action(CCINIClass * ini, char const * section, char const * key, int defaultValue,
	char const * const * names, int count)
{
	char const * fallback = Custom_Action_Name(defaultValue);
	if (fallback == nullptr) {
		fallback = defaultValue >= 0 && defaultValue < count ? names[defaultValue] : names[0];
	}
	char value[0x20];
	ini->ReadString(section, key, fallback, value, sizeof(value));
	for (int index = 0; index < count; ++index) {
		if (Platform_Stricmp(value, names[index]) == 0) {
			return index;
		}
	}
	int const custom = Custom_Action(value);
	return custom != -1 ? custom : 0;
}

int Custom_Action(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	int const usable = Usable_Pointers();
	for (int index = 0; index < usable; ++index) {
		if (Platform_Stricmp(Pointers.Items[index].Name, name) == 0) {
			return FirstCustomAction + index;
		}
	}
	return -1;
}

char const * Custom_Action_Name(int action)
{
	int const index = action - FirstCustomAction;
	if (index < 0 || index >= Usable_Pointers()) {
		return nullptr;
	}
	return Pointers.Items[index].Name;
}

int Custom_Cursor(int action)
{
	// Gamma 1's Action=Custom weapons.
	int const custom = Gamma1::Custom_Cursor(action);
	if (custom != -1) {
		return custom;
	}
	int const index = action - FirstCustomAction;
	if (index < 0 || index >= Usable_Pointers()) {
		return -1;
	}
	return FirstCustomCursor + index;
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	// Gamma 9's named cursors (0.D) over the earlier series'.
	if (DisplayClass::MouseCursor const * const named = Gamma9::Cursor_Data(cursor)) {
		return named;
	}
	// Gamma 1's Action=Custom weapons.
	if (DisplayClass::MouseCursor const * const custom = Gamma1::Cursor_Data(cursor)) {
		return custom;
	}
	// Gamma 2's animated superweapon cursors (0.2).
	if (DisplayClass::MouseCursor const * const animated = Gamma2::Cursor_Data(cursor)) {
		return animated;
	}
	if (!In_Series()) {
		return nullptr;
	}
	if (cursor == 47) {
		return &AnimatedParaDrop;
	}
	int const index = cursor - FirstCustomCursor;
	if (index < 0 || index >= Usable_Pointers()) {
		return nullptr;
	}
	return &Pointers.Items[index].Cursor;
}

bool Is_Dominator_Clone(SuperWeaponTypeClass const * type)
{
	return Dominator_Of(type) != nullptr;
}

void Start_Dominator(SuperWeaponTypeClass const * type)
{
	// Alpha 6's keys for the same run.
	Alpha6::Note_Dominator(type);
	DominatorClone const * const clone = Dominator_Of(type);
	RulesClass const * const rules = RulesClass::Instance;
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (clone == nullptr || rules == nullptr || scenario == nullptr) {
		Running.Active = false;
		return;
	}
	Running.Active = true;
	Running.Warhead = clone->Warhead.Or(rules->DominatorWarhead);
	Running.FirstAnim = clone->FirstAnim.Or(rules->DominatorFirstAnim);
	Running.SecondAnim = clone->SecondAnim.Or(rules->DominatorSecondAnim);
	// An Ares clone's value not given: rulesmd.ini's in series 2 to 5
	// (Gamma 6).
	auto const First = [clone](int which, int live) { return clone->Ares ? Gamma6::First_Int(which, live) : live; };
	Running.FireAtPercentage = clone->FireAtPercentage.Or(First(Gamma6::FirstDominatorFireAt, rules->DominatorFireAtPercentage));
	Running.CaptureRange = clone->CaptureRange.Or(First(Gamma6::FirstDominatorRange, rules->DominatorCaptureRange));
	Running.Damage = clone->Damage.Or(First(Gamma6::FirstDominatorDamage, rules->DominatorDamage));
	Running.Ambient = clone->Ambient.Or(scenario->DominatorAmbient);
	Running.Lighting.Tint.Red = clone->Red.Or(scenario->DominatorLighting.Tint.Red);
	Running.Lighting.Tint.Green = clone->Green.Or(scenario->DominatorLighting.Tint.Green);
	Running.Lighting.Tint.Blue = clone->Blue.Or(scenario->DominatorLighting.Tint.Blue);
	// The help's 0; in series 7 (CE: the Psychic Dominator's own type is
	// the clone) the map's, so a clone without the keys lights as gamemd.
	bool const own = Alpha7::Renamed();
	Running.Lighting.Ground = clone->Ground.Or(own ? scenario->DominatorLighting.Ground : 0);
	Running.Lighting.Level = clone->Level.Or(own ? scenario->DominatorLighting.Level : 0);
	Running.ChangeRate = clone->ChangeRate.Or(scenario->DominatorAmbientChangeRate);
	// Series 3 (1.06): both on unless the keys say no.
	bool const later = Alpha_Series() >= 3;
	Running.Light = !later || clone->Light.Or(true);
	Running.Capture = !later || clone->Capture.Or(true);
	// Gamma 2 (Ares 0.2): Light.* is Gamma 2's (the readers ask it while
	// no Alpha 2 clone runs, as here).
	Running.Ares = clone->Ares;
	Running.Type = type;
	if (clone->Ares) {
		Running.Capture = clone->AresCapture;
		Running.FirstHeight = clone->FirstHeight;
		Running.SecondHeight = clone->SecondHeight;
		Running.ControlAnim = clone->ControlAnim.Or(rules->PermaControlledAnimationType);
		Running.Ripple = clone->Ripple;
		Running.CaptureControlled = clone->CaptureControlled;
		Running.CapturePermanent = clone->CapturePermanent;
		Running.CaptureImmune = clone->CaptureImmune;
		Running.Permanent = clone->Permanent;
	}
}

void Swap_Dominator_Rules(bool in)
{
	RulesClass * const rules = RulesClass::Instance;
	if (in) {
		if (Running.Active && !Swapped && rules != nullptr && (In_Series() || (Running.Ares && Gamma_Series() >= 2))) {
			Saved.Warhead = rules->DominatorWarhead;
			Saved.FirstAnim = rules->DominatorFirstAnim;
			Saved.SecondAnim = rules->DominatorSecondAnim;
			Saved.FireAtPercentage = rules->DominatorFireAtPercentage;
			Saved.CaptureRange = rules->DominatorCaptureRange;
			Saved.Damage = rules->DominatorDamage;
			Put_Rules(rules, Running);
			Swapped = true;
		}
		return;
	}
	Restore_Rules();
	if (PsyDom::Status == 0) {
		Running.Active = false;
	}
}

int Dominator_Activate_Sound(SuperWeaponTypeClass const * type, int sound)
{
	DominatorClone const * const clone = Dominator_Of(type);
	if (clone != nullptr && clone->Ares) {
		// Gamma 6: rulesmd.ini's in series 2 to 5.
		return clone->ActivateSound.Or(Gamma6::First_Int(Gamma6::FirstDominatorSound, sound));
	}
	return clone != nullptr ? clone->ActivateSound.Or(sound) : sound;
}

bool Is_Nuke_Clone(SuperWeaponTypeClass const * type)
{
	return Nuke_Of(type) != nullptr;
}

bool Is_Nuke_Clone_At(int super)
{
	return Nuke_At(super) != nullptr;
}

int Nuke_Activate_Sound(SuperWeaponTypeClass const * type, int sound)
{
	NukeClone const * const clone = Nuke_Of(type);
	if (clone != nullptr && clone->Ares) {
		// Gamma 1's SW.ActivationSound= (Nuke.Sound= in 0.1).
		return Gamma1::Nuke_Sound(type, sound);
	}
	return clone != nullptr ? clone->ActivateSound.Or(sound) : sound;
}

int Nuke_Damage(int super, int damage)
{
	NukeClone const * const clone = Nuke_At(super);
	return clone != nullptr ? clone->Damage.Or(damage) : damage;
}

bool Nuke_Silo_Launch(SuperWeaponTypeClass const * type)
{
	NukeClone const * const clone = Nuke_Of(type);
	return clone == nullptr || !clone->Ares || clone->SiloLaunch;
}

bool Nuke_Any_Silo(SuperWeaponTypeClass const * type)
{
	NukeClone const * const clone = Nuke_Of(type);
	return clone != nullptr && clone->Ares;
}

void Read_Ares_Nuke(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!Ares_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	int index = Nuke_Index(type->ID);
	if (type->Type != 0) {
		if (index != -1 && Nukes.Items[index]->Ares) {
			delete Nukes.Items[index];
			Nukes.RemoveItem(index);
		}
		return;
	}
	if (index == -1) {
		NukeClone * const made = new NukeClone{};
		std::strncpy(made->ID, type->ID, sizeof(made->ID) - 1);
		made->Ares = true;
		Nukes.AddItem(made);
		index = Nukes.Count - 1;
	}
	NukeClone & clone = *Nukes.Items[index];
	if (!clone.Ares) {
		return;
	}
	char const * const section = type->ID;
	char value[0x80];
	auto const given = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const anim = [&](char const * key, Given<AnimTypeClass *> & field) {
		if (given(key)) {
			field.Value = AnimTypeClass::FindOrAllocate(value);
			field.Set = true;
		}
	};
	if (given("SW.Damage")) {
		int const damage = ini->ReadInteger(section, "SW.Damage", -1);
		clone.Damage.Value = damage;
		clone.Damage.Set = damage >= 0;
	}
	if (given("SW.Warhead")) {
		bool const none = Platform_Stricmp(value, "none") == 0;
		clone.Warhead.Value = none ? nullptr : WarheadTypeClass::FindOrAllocate(value);
		clone.Warhead.Set = !none;
	}
	if (given("Nuke.Payload")) {
		// Gamma 10 (Ares 0.E): only a weapon already declared; another name
		// leaves the payload as it was.
		if (!Gamma10::In_Series()) {
			clone.Payload.Value = WeaponTypeClass::FindOrAllocate(value);
			clone.Payload.Set = true;
		} else if (WeaponTypeClass * const listed = Gamma10::Listed_Weapon(value)) {
			clone.Payload.Value = listed;
			clone.Payload.Set = true;
		}
	}
	anim("Nuke.TakeOff", clone.TakeOff);
	anim("Nuke.PsiWarning", clone.PsiWarning);
	clone.SiloLaunch = ini->ReadBool(section, "Nuke.SiloLaunch", clone.SiloLaunch);
}

AnimTypeClass * Nuke_Psi_Warning(int super)
{
	NukeClone const * const clone = Nuke_At(super);
	return clone != nullptr ? clone->PsiWarning.Or(nullptr) : nullptr;
}

char const * Nuke_Psi_Warning_Name(int super, char const * name)
{
	AnimTypeClass const * const warning = Nuke_Psi_Warning(super);
	return warning != nullptr ? warning->ID : name;
}

AnimTypeClass * Nuke_Take_Off(int super, AnimTypeClass * anim)
{
	NukeClone const * const clone = Nuke_At(super);
	if (clone != nullptr && clone->Ares) {
		// Gamma 6: rulesmd.ini's in series 2 to 5.
		return clone->TakeOff.Or(Gamma6::First_Anim(Gamma6::FirstNukeTakeOff, anim));
	}
	return clone != nullptr ? clone->TakeOff.Or(anim) : anim;
}

BulletTypeClass * Nuke_Projectile(int super, BulletTypeClass * projectile)
{
	NukeClone const * const clone = Nuke_At(super);
	return clone != nullptr ? clone->Projectile.Or(projectile) : projectile;
}

WeaponTypeClass * Nuke_Payload(int super)
{
	NukeClone const * const clone = Nuke_At(super);
	if (clone != nullptr && clone->Payload.Set) {
		return clone->Payload.Value;
	}
	int const index = WeaponTypeClass::FindIndex("NukePayload");
	return index >= 0 ? WeaponTypeClass::Array.Items[index] : nullptr;
}

WarheadTypeClass * Nuke_Warhead(int super, WarheadTypeClass * warhead)
{
	NukeClone const * const clone = Nuke_At(super);
	return clone != nullptr ? clone->Warhead.Or(warhead) : warhead;
}

AnimTypeClass * Nuke_First_Anim(int super)
{
	NukeClone const * const clone = Nuke_At(super);
	if (clone != nullptr && clone->FirstAnim.Set) {
		return clone->FirstAnim.Value;
	}
	int const index = AnimTypeClass::FindIndex("NUKEBALL");
	return index != -1 ? AnimTypeClass::ArrayItems[index] : nullptr;
}

bool Nuke_Screen_Flash(int super)
{
	NukeClone const * const clone = Nuke_At(super);
	return clone != nullptr ? clone->ScreenFlash.Or(true) : true;
}

void Tag_Nuke(BulletClass const * bullet, int super, bool payload)
{
	if (bullet == nullptr) {
		return;
	}
	// Gamma 2 (Ares 0.2): a Type=MultiMissile payload comes down as
	// gamemd's (its warhead NUKE's flash and NUKEBALL, PreImpactAnim=).
	NukeClone const * const clone = Nuke_At(super);
	if (payload && clone != nullptr && clone->Ares) {
		Untag_Nuke(bullet);
		return;
	}
	int const index = Tag_Index(bullet);
	if (index != -1) {
		Tags.Items[index]->Super = super;
		Tags.Items[index]->Payload = payload;
		return;
	}
	Tags.AddItem(new NukeTag{bullet, super, payload});
}

int Nuke_Up_Of(BulletClass const * bullet)
{
	return Tagged(bullet, false);
}

int Nuke_Payload_Of(BulletClass const * bullet)
{
	return Tagged(bullet, true);
}

void Untag_Nuke(BulletClass const * bullet)
{
	int const index = Tag_Index(bullet);
	if (index != -1) {
		delete Tags.Items[index];
		Tags.RemoveItem(index);
	}
}

LightingStruct const * Dominator_Lighting()
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a Dominator weapon's Light.*.
		return Gamma2::Super_Lighting(7);
	}
	if (!Running.Light) {
		// The lighting the readers take after the Dominator's: the nuclear
		// flash's while it fades in, else the map's own.
		ScenarioClass * const scenario = ScenarioClass::Instance;
		return NukeFlash::IsFadingIn() ? &scenario->NukeLighting : &scenario->NormalLighting;
	}
	return &Running.Lighting;
}

bool Dominator_Lit()
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a Dominator weapon's Light.Enabled=.
		return Gamma2::Super_Lit(7);
	}
	return Running.Light;
}

bool Dominator_Captures()
{
	if (Ares_Dominator()) {
		return Running.Capture;
	}
	return !Running.Active || !In_Series() || Running.Capture;
}

void Read_Ares_Dominator(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (Gamma_Series() < 2 || type == nullptr || ini == nullptr) {
		return;
	}
	int index = Dominator_Index(type->ID);
	if (type->Type != 7) {
		if (index != -1 && Dominators.Items[index]->Ares) {
			delete Dominators.Items[index];
			Dominators.RemoveItem(index);
		}
		return;
	}
	if (index == -1) {
		DominatorClone * const made = new DominatorClone{};
		std::strncpy(made->ID, type->ID, sizeof(made->ID) - 1);
		made->Ares = true;
		Dominators.AddItem(made);
		index = Dominators.Count - 1;
	}
	DominatorClone & clone = *Dominators.Items[index];
	if (!clone.Ares) {
		return;
	}
	char const * const section = type->ID;
	char value[0x80];
	auto const given = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const number = [&](char const * key, Given<int> & field) {
		if (given(key)) {
			field.Value = ini->ReadInteger(section, key, field.Value);
			field.Set = true;
		}
	};
	auto const anim = [&](char const * key, Given<AnimTypeClass *> & field) {
		if (given(key)) {
			field.Value = AnimTypeClass::FindOrAllocate(value);
			field.Set = true;
		}
	};
	// SW.Range=: the capture's radius in cells (w,h: the width).
	if (given("SW.Range")) {
		clone.CaptureRange.Value = static_cast<int>(std::atof(value));
		clone.CaptureRange.Set = true;
	}
	number("SW.Damage", clone.Damage);
	if (given("SW.Warhead")) {
		clone.Warhead.Value = WarheadTypeClass::FindOrAllocate(value);
		clone.Warhead.Set = true;
	}
	if (given("SW.ActivationSound")) {
		int const sound = VocClass::FindIndex(value);
		if (sound != -1) {
			clone.ActivateSound.Value = sound;
			clone.ActivateSound.Set = true;
		}
	}
	anim("Dominator.FirstAnim", clone.FirstAnim);
	anim("Dominator.SecondAnim", clone.SecondAnim);
	number("Dominator.FireAtPercentage", clone.FireAtPercentage);
	clone.FirstHeight = ini->ReadInteger(section, "Dominator.FirstAnimHeight", clone.FirstHeight);
	clone.SecondHeight = ini->ReadInteger(section, "Dominator.SecondAnimHeight", clone.SecondHeight);
	anim("Dominator.ControlAnim", clone.ControlAnim);
	clone.AresCapture = ini->ReadBool(section, "Dominator.Capture", clone.AresCapture);
	clone.Ripple = ini->ReadBool(section, "Dominator.Ripple", clone.Ripple);
	clone.CaptureControlled = ini->ReadBool(section, "Dominator.CaptureMindControlled", clone.CaptureControlled);
	clone.CapturePermanent = ini->ReadBool(section, "Dominator.CapturePermaMindControlled", clone.CapturePermanent);
	clone.CaptureImmune = ini->ReadBool(section, "Dominator.CaptureImmuneToPsionics", clone.CaptureImmune);
	clone.Permanent = ini->ReadBool(section, "Dominator.PermanentCapture", clone.Permanent);
}

bool Ares_Dominator()
{
	return Running.Active && Running.Ares && Gamma_Series() >= 2;
}

int Dominator_Anim_Height(bool second, int height)
{
	if (!Ares_Dominator()) {
		return height;
	}
	return second ? Running.SecondHeight : Running.FirstHeight;
}

AnimTypeClass * Dominator_Control_Anim(AnimTypeClass * anim)
{
	return Ares_Dominator() ? Running.ControlAnim : anim;
}

bool Dominator_Ripple()
{
	return !Ares_Dominator() || Running.Ripple;
}

bool Dominator_Damages()
{
	return !Ares_Dominator() || Running.Damage > 0;
}

bool Dominator_Permanent()
{
	return !Ares_Dominator() || Running.Permanent;
}

bool Dominator_Catches(TechnoClass * techno, bool catchable)
{
	if (!Ares_Dominator() || techno == nullptr) {
		return catchable;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if ((type->ImmuneToPsionics && !Running.CaptureImmune) || techno->IsIronCurtained() || type->BalloonHover
		|| techno->IsInAir()) {
		return false;
	}
	if (techno->MindControlledBy != nullptr && !Running.CaptureControlled) {
		return false;
	}
	if (techno->MindControlledByAUnit && !Running.CapturePermanent) {
		return false;
	}
	CellStruct at;
	techno->GetMapCoords(&at);
	bool const water = MapClass::Instance.GetCellAt(at)->Land == LandType::Water;
	return Gamma2::Affects(Running.Type, PsyDom::Owner, techno, water,
		Gamma2::Affects_Owner | Gamma2::Affects_Allies | Gamma2::Affects_Enemies,
		Gamma2::Target_Infantry | Gamma2::Target_Units);
}

int Dominator_Ambient(int ambient)
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a Dominator weapon's Light.Ambient=.
		return Gamma2::Super_Ambient(7, ambient);
	}
	return Running.Ambient;
}

int Dominator_Change_Rate(int rate)
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a Dominator weapon lighting nothing takes the
		// rate without the Dominator.
		if (!Gamma2::Super_Lit(7)) {
			return FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->AmbientChangeRate, 900.0));
		}
		return rate;
	}
	if (!Running.Light) {
		// The rate without the Dominator (LogicClass::AI's last branch).
		return FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->AmbientChangeRate, 900.0));
	}
	return Running.ChangeRate;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	Read_Dominator(type, ini);
	Read_Nuke(type, ini);
	SuperKeys * found = Super_Keys_Of(type);
	char ready[0x40];
	char activated[0x40];
	char detected[0x40];
	ini->ReadString(type->ID, "EvaReady", found != nullptr ? found->EvaReady : "", ready, sizeof(ready));
	ini->ReadString(type->ID, "EvaActivated", found != nullptr ? found->EvaActivated : "", activated, sizeof(activated));
	ini->ReadString(type->ID, "EvaDetected", found != nullptr ? found->EvaDetected : "", detected, sizeof(detected));
	if (found == nullptr) {
		if (ready[0] == '\0' && activated[0] == '\0' && detected[0] == '\0') {
			return;
		}
		SuperKeys made{};
		std::memcpy(made.ID, type->ID, sizeof(made.ID));
		made.ID[sizeof(made.ID) - 1] = '\0';
		Supers.AddItem(made);
		found = &Supers.Items[Supers.Count - 1];
	}
	std::memcpy(found->EvaReady, ready, sizeof(ready));
	std::memcpy(found->EvaActivated, activated, sizeof(activated));
	std::memcpy(found->EvaDetected, detected, sizeof(detected));
}

char const * Eva_Ready(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return Gamma1::Eva_Ready(type, keys != nullptr ? Line(keys->EvaReady, line) : line);
}

char const * Eva_Activated(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Dominator_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return keys != nullptr ? Line(keys->EvaActivated, line) : line;
}

char const * Eva_Detected(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return Gamma1::Eva_Detected(type, keys != nullptr ? Line(keys->EvaDetected, line) : line);
}

void Read_Infantry_Type(ObjectTypeClass const * type, INIClass * ini)
{
	TypeKeys * const found = Keys_Of(type);
	bool const cow = ini->ReadBool(type->ID, "IsCow", found != nullptr && found->IsCow);
	bool const desolator = ini->ReadBool(type->ID, "IsDesolator", found != nullptr && found->IsDesolator);
	if (found == nullptr && !cow && !desolator) {
		return;
	}
	TypeKeys & keys = Keys_For(type);
	keys.IsCow = cow;
	keys.IsDesolator = desolator;
}

void Read_Unit_Type(ObjectTypeClass const * type, INIClass * ini)
{
	TypeKeys * const found = Keys_Of(type);
	bool const ifv = ini->ReadBool(type->ID, "IsIFV", found != nullptr && found->IsIFV);
	int voice = found != nullptr ? found->VoiceIFVRepair : -1;
	// As the rules read their voices: a name no sound has keeps the value.
	char name[0x80];
	if (ini->ReadString(type->ID, "VoiceIFVRepair", "", name, sizeof(name)) != 0) {
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			voice = index;
		}
	}
	if (found == nullptr && !ifv && voice == -1) {
		return;
	}
	TypeKeys & keys = Keys_For(type);
	keys.IsIFV = ifv;
	keys.VoiceIFVRepair = voice;
}

bool Is_Cow(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsCow;
}

bool Is_Desolator(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsDesolator;
}

bool Is_IFV(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsIFV;
}

int IFV_Repair_Voice(ObjectTypeClass const * type, int rules)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->VoiceIFVRepair != -1 ? keys->VoiceIFVRepair : rules;
}

void Reset()
{
	Keys.Clear();
	Supers.Clear();
	Pointers.Clear();
	FourthPowerPlant[0] = '\0';
	Restore_Rules();
	Running = DominatorRun{};
	for (int index = 0; index < Dominators.Count; ++index) {
		delete Dominators.Items[index];
	}
	Dominators.Clear();
	for (int index = 0; index < Nukes.Count; ++index) {
		delete Nukes.Items[index];
	}
	Nukes.Clear();
	for (int index = 0; index < Tags.Count; ++index) {
		delete Tags.Items[index];
	}
	Tags.Clear();
	Reset_Rail_Bridges();
}

} // namespace Alpha2
} // namespace Library

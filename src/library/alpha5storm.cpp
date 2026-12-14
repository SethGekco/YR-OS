#include "library/alpha5.h"

#include "animtype/animtypeclass.h"
#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/alpha7.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <utility>

// Not game functions: library Alpha 5's lightning storm clones (alpha5.h),
// and Gamma 2's Type=LightningStorm weapons (Ares 0.2), run as clones.

namespace Library {
namespace Alpha5 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 5;
}

// Gamma 2 (Ares 0.2): its Type=LightningStorm weapons are clones too.
bool Ares_Series()
{
	return Gamma_Series() >= 2;
}

// A key's value and whether it was given.
template <class T>
struct Given
{
	T Value{};
	bool Set = false;
	T Or(T other) const { return Set ? Value : other; }
};

// A lightning storm clone's keys (Type=NewLightningStorm), by its ID.
struct StormClone
{
	char ID[0x18 + 1] = "";
	Given<int> Deferment;
	Given<int> Damage;
	Given<int> Duration;
	Given<int> HitDelay;
	Given<int> ScatterDelay;
	Given<int> CellSpread;
	Given<int> Separation;
	Given<bool> PrintText;
	char Text[0x20] = ""; // LightningText=, empty for gamemd's
	char Text2[0x20] = ""; // LStormText2= (CE), empty for gamemd's
	Given<WarheadTypeClass *> Warhead;
	Given<int> Sound; // ActivateSound= (the page's StormSound=)
	bool SoundsGiven = false;
	TypeList<int> Sounds;
	bool CloudsGiven = false;
	TypeList<AnimTypeClass *> Clouds;
	bool BoltsGiven = false;
	TypeList<AnimTypeClass *> Bolts;
	Given<AnimTypeClass *> BoltExplosion;
	Given<bool> Lighting;
	Given<int> Ambient;
	Given<int> Red;
	Given<int> Green;
	Given<int> Blue;
	Given<int> Ground;
	Given<int> Level;
	// Gamma 2 (Ares 0.2): a Type=LightningStorm weapon's.
	bool Ares = false;
	Given<int> Outage;       // Lightning.RadarOutage=
	int OutageAffects = Gamma2::Affects_Enemies; // Lightning.RadarOutageAffects=
	int ScatterCount = 1;    // Lightning.ScatterCount=
	bool IgnoreRods = false; // Lightning.IgnoreLightningRod=
	int DebrisMin = 2;       // Lightning.DebrisMin=
	int DebrisMax = 4;       // Lightning.DebrisMax=
	int CloudHeight = -1;    // Lightning.CloudHeight= (leptons)
	bool DebrisGiven = false;
	TypeList<AnimTypeClass *> Debris; // Lightning.Debris=
};

DynamicVectorClass<StormClone *> Storms;

// The storm in force: a clone's values, the rules' and the map's where it
// gives none.
struct StormRun
{
	bool Active = false;
	char Text[0x20] = "";
	char Text2[0x20] = "";
	int Deferment = 0;
	int Damage = 0;
	int Duration = 0;
	int HitDelay = 0;
	int ScatterDelay = 0;
	int CellSpread = 0;
	int Separation = 0;
	bool PrintText = false;
	WarheadTypeClass * Warhead = nullptr;
	int Sound = -1;
	TypeList<int> Sounds;
	TypeList<AnimTypeClass *> Clouds;
	TypeList<AnimTypeClass *> Bolts;
	AnimTypeClass * BoltExplosion = nullptr;
	bool Light = false;
	int Ambient = 0;
	LightingStruct Lighting{};
	bool Ares = false;
	int Outage = 0;
	int OutageAffects = Gamma2::Affects_Enemies;
	int ScatterCount = 1;
	bool IgnoreRods = false;
	int DebrisMin = 2;
	int DebrisMax = 4;
	int CloudHeight = -1;
	TypeList<AnimTypeClass *> Debris;
};

StormRun Running;
bool Swapped = false;

StormClone * Storm_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < Storms.Count; ++index) {
		if (std::strcmp(Storms.Items[index]->ID, type->ID) == 0) {
			return Storms.Items[index];
		}
	}
	return nullptr;
}

template <class T>
void Swap_List(TypeList<T> & a, TypeList<T> & b)
{
	std::swap(a.Items, b.Items);
	std::swap(a.Capacity, b.Capacity);
	std::swap(a.IsInitialized, b.IsInitialized);
	std::swap(a.IsAllocated, b.IsAllocated);
	std::swap(a.Count, b.Count);
	std::swap(a.CapacityIncrement, b.CapacityIncrement);
	std::swap(a.unknown_18, b.unknown_18);
}

// Swaps the run's values with the rules' (in, and out again).
void Swap_Values(RulesClass * rules)
{
	std::swap(rules->LightningDeferment, Running.Deferment);
	std::swap(rules->LightningDamage, Running.Damage);
	std::swap(rules->LightningStormDuration, Running.Duration);
	std::swap(rules->LightningHitDelay, Running.HitDelay);
	std::swap(rules->LightningScatterDelay, Running.ScatterDelay);
	std::swap(rules->LightningCellSpread, Running.CellSpread);
	std::swap(rules->LightningSeparation, Running.Separation);
	std::swap(rules->LightningPrintText, Running.PrintText);
	std::swap(rules->LightningWarhead, Running.Warhead);
	std::swap(rules->StormSound, Running.Sound);
	Swap_List(rules->LightningSounds, Running.Sounds);
	Swap_List(rules->WeatherConClouds, Running.Clouds);
	Swap_List(rules->WeatherConBolts, Running.Bolts);
	std::swap(rules->WeatherConBoltExplosion, Running.BoltExplosion);
}

// A comma list of animation types (FindOrAllocate, as the rules read
// them).
void Read_Anims(char * value, TypeList<AnimTypeClass *> & list)
{
	list.Clear();
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ') {
			++piece;
		}
		if (*piece != '\0') {
			list.AddItem(AnimTypeClass::FindOrAllocate(piece));
		}
	}
}

} // namespace

void Read_Storm_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x200];
	StormClone * clone = Storm_Of(type);
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		// CE (Alpha 7): the executable's own type name.
		bool const wanted = Platform_Stricmp(value, Alpha7::Key("NewLightningStorm", "LightningStorm")) == 0;
		if (wanted && clone == nullptr) {
			clone = new StormClone;
			std::strncpy(clone->ID, section, sizeof(clone->ID) - 1);
			Storms.AddItem(clone);
		} else if (!wanted && clone != nullptr) {
			Storms.RemoveItem(Storms.FindItemIndex(clone));
			delete clone;
			clone = nullptr;
		}
	}
	if (clone == nullptr) {
		return;
	}
	auto const given = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const number = [&](char const * key, Given<int> & field) {
		if (given(key)) {
			field.Value = ini->ReadInteger(section, key, field.Value);
			field.Set = true;
		}
	};
	auto const yes = [&](char const * key, Given<bool> & field) {
		if (given(key)) {
			field.Value = ini->ReadBool(section, key, field.Value);
			field.Set = true;
		}
	};
	// As the rules' sounds: a name that is no sound keeps the value.
	auto const sound = [&](char const * key) {
		if (given(key)) {
			int const index = VocClass::FindIndex(value);
			if (index != -1) {
				clone->Sound.Value = index;
				clone->Sound.Set = true;
			}
		}
	};
	// CE (Alpha 7) renamed these LStorm* (and the warhead Warhead).
	number(Alpha7::Key("LightningDeferment", "LStormDeferment"), clone->Deferment);
	number(Alpha7::Key("LightningDamage", "LStormDamage"), clone->Damage);
	number(Alpha7::Key("LightningStormDuration", "LStormDuration"), clone->Duration);
	number(Alpha7::Key("LightningHitDelay", "LStormHitDelay"), clone->HitDelay);
	number(Alpha7::Key("LightningScatterDelay", "LStormScatterDelay"), clone->ScatterDelay);
	number(Alpha7::Key("LightningCellSpread", "LStormCellSpread"), clone->CellSpread);
	number(Alpha7::Key("LightningSeparation", "LStormSeparation"), clone->Separation);
	yes(Alpha7::Key("LightningPrintText", "LStormPrintText"), clone->PrintText);
	if (given(Alpha7::Key("LightningText", "LStormText"))) {
		std::strncpy(clone->Text, value, sizeof(clone->Text) - 1);
	}
	// CE (Alpha 7): the approaching storm's text.
	if (Alpha7::Renamed() && given("LStormText2")) {
		std::strncpy(clone->Text2, value, sizeof(clone->Text2) - 1);
	}
	if (given(Alpha7::Key("LightningWarhead", "Warhead"))) {
		clone->Warhead.Value = WarheadTypeClass::FindOrAllocate(value);
		clone->Warhead.Set = true;
	}
	sound(Alpha7::Key("StormSound", "LStormSound"));
	sound("ActivateSound");
	if (given(Alpha7::Key("LightningSounds", "LStormSounds"))) {
		clone->SoundsGiven = true;
		clone->Sounds.Clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			while (*piece == ' ') {
				++piece;
			}
			int const index = VocClass::FindIndex(piece);
			if (index != -1) {
				clone->Sounds.AddItem(index);
			}
		}
	}
	if (given(Alpha7::Key("WeatherConClouds", "LStormClouds"))) {
		clone->CloudsGiven = true;
		Read_Anims(value, clone->Clouds);
	}
	if (given(Alpha7::Key("WeatherConBolts", "LStormBolts"))) {
		clone->BoltsGiven = true;
		Read_Anims(value, clone->Bolts);
	}
	if (given(Alpha7::Key("WeatherConBoltExplosion", "LStormBoltExplosion"))) {
		clone->BoltExplosion.Value = AnimTypeClass::FindOrAllocate(value);
		clone->BoltExplosion.Set = true;
	}
	yes("Lighting", clone->Lighting);
	number("LightAmbient", clone->Ambient);
	number("LightRed", clone->Red);
	number("LightGreen", clone->Green);
	number("LightBlue", clone->Blue);
	number("LightGround", clone->Ground);
	number("LightLevel", clone->Level);
}

bool Is_Storm_Clone(SuperWeaponTypeClass const * type)
{
	return In_Series() && Storm_Of(type) != nullptr;
}

void Start_Storm(SuperWeaponTypeClass const * type)
{
	// A storm raging or booked keeps its own values (gamemd's Start leaves
	// it so).
	if (LightningStorm::Active || LightningStorm::Deferment > 0) {
		return;
	}
	StormClone const * clone = Storm_Of(type);
	if (clone != nullptr && !(clone->Ares ? Ares_Series() : In_Series())) {
		clone = nullptr;
	}
	RulesClass const * const rules = RulesClass::Instance;
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	if (clone == nullptr || rules == nullptr || scenario == nullptr) {
		Running.Active = false;
		return;
	}
	Running.Active = true;
	// An Ares clone's value not given: rulesmd.ini's in series 2 to 5
	// (Gamma 6), else the live global.
	bool const ares = clone->Ares;
	auto const First = [ares](int which, int live) { return ares ? Gamma6::First_Int(which, live) : live; };
	std::strcpy(Running.Text, clone->Text);
	std::strcpy(Running.Text2, clone->Text2);
	Running.Deferment = clone->Deferment.Or(First(Gamma6::FirstLightningDeferment, rules->LightningDeferment));
	Running.Damage = clone->Damage.Or(First(Gamma6::FirstLightningDamage, rules->LightningDamage));
	Running.Duration = clone->Duration.Or(First(Gamma6::FirstLightningDuration, rules->LightningStormDuration));
	Running.HitDelay = clone->HitDelay.Or(First(Gamma6::FirstLightningHitDelay, rules->LightningHitDelay));
	Running.ScatterDelay = clone->ScatterDelay.Or(First(Gamma6::FirstLightningScatterDelay, rules->LightningScatterDelay));
	Running.CellSpread = clone->CellSpread.Or(First(Gamma6::FirstLightningCellSpread, rules->LightningCellSpread));
	Running.Separation = clone->Separation.Or(First(Gamma6::FirstLightningSeparation, rules->LightningSeparation));
	Running.PrintText = clone->PrintText.Or(ares ? Gamma6::First_Bool(Gamma6::FirstLightningPrintText, rules->LightningPrintText) : rules->LightningPrintText);
	Running.Warhead = clone->Warhead.Or(rules->LightningWarhead);
	Running.Sound = clone->Sound.Or(First(Gamma6::FirstStormSound, rules->StormSound));
	// An Ares clone's lists not given: the globals, rulesmd.ini's in
	// series 2 and 3 (Gamma 4).
	Running.Sounds = clone->SoundsGiven ? clone->Sounds
		: ares ? Gamma4::Lightning_Sounds_Default(rules->LightningSounds) : rules->LightningSounds;
	Running.Clouds = clone->CloudsGiven ? clone->Clouds
		: ares ? Gamma4::Lightning_Anims_Default(Gamma4::Anims::Clouds, rules->WeatherConClouds) : rules->WeatherConClouds;
	Running.Bolts = clone->BoltsGiven ? clone->Bolts
		: ares ? Gamma4::Lightning_Anims_Default(Gamma4::Anims::Bolts, rules->WeatherConBolts) : rules->WeatherConBolts;
	Running.BoltExplosion = clone->BoltExplosion.Or(ares ? Gamma6::First_Anim(Gamma6::FirstBoltExplosion, rules->WeatherConBoltExplosion) : rules->WeatherConBoltExplosion);
	Running.Ares = clone->Ares;
	if (clone->Ares) {
		Running.Outage = clone->Outage.Or(First(Gamma6::FirstLightningDuration, rules->LightningStormDuration));
		Running.OutageAffects = clone->OutageAffects;
		Running.ScatterCount = clone->ScatterCount;
		Running.IgnoreRods = clone->IgnoreRods;
		Running.DebrisMin = clone->DebrisMin < 0 ? 0 : clone->DebrisMin;
		Running.DebrisMax = clone->DebrisMax < Running.DebrisMin ? Running.DebrisMin : clone->DebrisMax;
		Running.CloudHeight = clone->CloudHeight;
		Running.Debris = clone->DebrisGiven ? clone->Debris
			: Gamma4::Lightning_Anims_Default(Gamma4::Anims::Debris, rules->MetallicDebris);
		// A delay (or a count) of 0 or lower: none of those hits, as a
		// delay the game does not reach.
		if (Running.HitDelay <= 0) {
			Running.HitDelay = INT_MAX;
		}
		if (Running.ScatterDelay <= 0 || Running.ScatterCount <= 0) {
			Running.ScatterDelay = INT_MAX;
		}
	}
	// Lighting= on unless the key says no (as a Dominator clone's).
	Running.Light = clone->Lighting.Or(true);
	Running.Ambient = clone->Ambient.Or(scenario->IonAmbient);
	Running.Lighting.Tint.Red = clone->Red.Or(scenario->IonLighting.Tint.Red);
	Running.Lighting.Tint.Green = clone->Green.Or(scenario->IonLighting.Tint.Green);
	Running.Lighting.Tint.Blue = clone->Blue.Or(scenario->IonLighting.Tint.Blue);
	// 0 (as a Dominator clone's); in series 7 (CE: the storm's own type is
	// the clone) the map's, so a clone without the keys lights as gamemd.
	bool const own = Alpha7::Renamed();
	Running.Lighting.Ground = clone->Ground.Or(own ? scenario->IonLighting.Ground : 0);
	Running.Lighting.Level = clone->Level.Or(own ? scenario->IonLighting.Level : 0);
}

void Swap_Storm_Rules(bool in)
{
	RulesClass * const rules = RulesClass::Instance;
	if (in) {
		if (Running.Active && !Swapped && rules != nullptr && (In_Series() || (Running.Ares && Ares_Series()))) {
			Swap_Values(rules);
			Swapped = true;
		}
		return;
	}
	if (Swapped && rules != nullptr) {
		Swap_Values(rules);
		Swapped = false;
	}
	// The storm over (neither raging nor booked): the run ends.
	if (!LightningStorm::Active && LightningStorm::Deferment <= 0) {
		Running.Active = false;
	}
}

char const * Storm_Text2(char const * label)
{
	return Running.Active && In_Series() && Running.Text2[0] != '\0' ? Running.Text2 : label;
}

char const * Storm_Text(char const * label)
{
	return Running.Active && In_Series() && Running.Text[0] != '\0' ? Running.Text : label;
}

bool Storm_Lit()
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a storm weapon's Light.Enabled=.
		return Gamma2::Super_Lit(2);
	}
	return Running.Light;
}

LightingStruct const * Storm_Lighting()
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a storm weapon's Light.*.
		return Gamma2::Super_Lighting(2);
	}
	if (!Running.Light) {
		// The lighting the readers take after the storm's: the nuclear
		// flash's while it fades in, else the map's own.
		ScenarioClass * const scenario = ScenarioClass::Instance;
		return NukeFlash::IsFadingIn() ? &scenario->NukeLighting : &scenario->NormalLighting;
	}
	return &Running.Lighting;
}

int Storm_Ambient(int ambient)
{
	if (!Running.Active || !In_Series()) {
		// Gamma 2 (Ares 0.2): a storm weapon's Light.Ambient=.
		return Gamma2::Super_Ambient(2, ambient);
	}
	return Running.Light ? Running.Ambient : ambient;
}

bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Storm_Of(type) != nullptr;
}

void Read_Ares_Storm(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!Ares_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	StormClone * clone = Storm_Of(type);
	if (type->Type != 2) {
		if (clone != nullptr && clone->Ares) {
			Storms.RemoveItem(Storms.FindItemIndex(clone));
			delete clone;
		}
		return;
	}
	if (clone == nullptr) {
		clone = new StormClone;
		std::strncpy(clone->ID, type->ID, sizeof(clone->ID) - 1);
		clone->Ares = true;
		Storms.AddItem(clone);
	}
	if (!clone->Ares) {
		return;
	}
	char const * const section = type->ID;
	char value[0x200];
	// A key given (gamemd's loader keeps no empty value; ReadString trims
	// every byte up to 0x20, so no sentinel default can mark a missing key).
	auto const given = [&](char const * key) {
		if (!ini->Exists(section, key)) {
			return false;
		}
		ini->ReadString(section, key, "", value, sizeof(value));
		return true;
	};
	auto const number = [&](char const * key, Given<int> & field) {
		if (given(key) && value[0] != '\0') {
			field.Value = ini->ReadInteger(section, key, field.Value);
			field.Set = true;
		}
	};
	auto const list = [&](char const * key, bool & set, TypeList<AnimTypeClass *> & anims) {
		if (given(key)) {
			set = true;
			Read_Anims(value, anims);
		}
	};
	// SW.Range=: a single value the storm's diameter (w,h: the width).
	if (given("SW.Range") && value[0] != '\0') {
		clone->CellSpread.Value = static_cast<int>(std::atof(value));
		clone->CellSpread.Set = true;
	}
	number("SW.Damage", clone->Damage);
	if (given("SW.Warhead") && value[0] != '\0') {
		clone->Warhead.Value = WarheadTypeClass::FindOrAllocate(value);
		clone->Warhead.Set = true;
	}
	number("SW.Deferment", clone->Deferment);
	if (given("SW.ActivationSound") && value[0] != '\0') {
		int const index = VocClass::FindIndex(value);
		if (index != -1) {
			clone->Sound.Value = index;
			clone->Sound.Set = true;
		}
	}
	number("Lightning.Duration", clone->Duration);
	number("Lightning.RadarOutage", clone->Outage);
	if (given("Lightning.RadarOutageAffects")) {
		clone->OutageAffects = Gamma2::Houses_Of(value, clone->OutageAffects);
	}
	number("Lightning.HitDelay", clone->HitDelay);
	number("Lightning.ScatterDelay", clone->ScatterDelay);
	clone->ScatterCount = ini->ReadInteger(section, "Lightning.ScatterCount", clone->ScatterCount);
	number("Lightning.Separation", clone->Separation);
	if (given("Lightning.PrintText") && value[0] != '\0') {
		clone->PrintText.Value = ini->ReadBool(section, "Lightning.PrintText", clone->PrintText.Value);
		clone->PrintText.Set = true;
	}
	clone->IgnoreRods = ini->ReadBool(section, "Lightning.IgnoreLightningRod", clone->IgnoreRods);
	clone->DebrisMin = ini->ReadInteger(section, "Lightning.DebrisMin", clone->DebrisMin);
	clone->DebrisMax = ini->ReadInteger(section, "Lightning.DebrisMax", clone->DebrisMax);
	clone->CloudHeight = ini->ReadInteger(section, "Lightning.CloudHeight", clone->CloudHeight);
	if (given("Lightning.BoltExplosion") && value[0] != '\0') {
		clone->BoltExplosion.Value = AnimTypeClass::FindOrAllocate(value);
		clone->BoltExplosion.Set = true;
	}
	if (given("Lightning.Sounds")) {
		clone->SoundsGiven = true;
		clone->Sounds.Clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			while (*piece == ' ') {
				++piece;
			}
			int const index = VocClass::FindIndex(piece);
			if (index != -1) {
				clone->Sounds.AddItem(index);
			}
		}
	}
	list("Lightning.Clouds", clone->CloudsGiven, clone->Clouds);
	list("Lightning.Bolts", clone->BoltsGiven, clone->Bolts);
	list("Lightning.Debris", clone->DebrisGiven, clone->Debris);
}

namespace {

// An Ares storm runs (its values in Running).
bool Ares_Runs()
{
	return Running.Active && Running.Ares && Ares_Series();
}

} // namespace

bool Storm_Outage(HouseClass * owner)
{
	if (!Ares_Runs()) {
		return false;
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (!Gamma2::House_Allowed(Running.OutageAffects, owner, house)) {
			continue;
		}
		if (house->Defeated || HouseClass::MuteSWLaunches != 0) {
			continue;
		}
		house->CreateRadarOutage(Running.Outage);
	}
	return true;
}

bool Storm_Without_Clouds()
{
	return Ares_Runs() && RulesClass::Instance->WeatherConClouds.Count == 0;
}

bool Storm_Without_Bolts()
{
	return Ares_Runs() && RulesClass::Instance->WeatherConBolts.Count == 0;
}

bool Storm_Cloud_Z(int * z)
{
	if (!Ares_Runs()) {
		return false;
	}
	if (Running.CloudHeight >= 0) {
		*z = Running.CloudHeight;
		return true;
	}
	// No bolt to stand the cloud on: on the ground.
	if (RulesClass::Instance->WeatherConBolts.Count == 0) {
		*z = 0;
		return true;
	}
	return false;
}

void Storm_Debris_Range(int * fewest, int * most)
{
	if (!Ares_Runs()) {
		return;
	}
	*fewest = Running.Debris.Count > 0 ? Running.DebrisMin : 0;
	*most = Running.Debris.Count > 0 ? Running.DebrisMax : 0;
}

TypeList<AnimTypeClass *> const * Storm_Debris(TypeList<AnimTypeClass *> const * list)
{
	return Ares_Runs() ? &Running.Debris : list;
}

void Storm_Scatter_More()
{
	if (!Ares_Runs()) {
		return;
	}
	RulesClass const * const rules = RulesClass::Instance;
	int const spread = rules->LightningCellSpread >> 1;
	for (int extra = 1; extra < Running.ScatterCount; ++extra) {
		// As LightningStorm::Update's one: three tries.
		for (int tries = 3; tries > 0; --tries) {
			CellStruct cell = LightningStorm::Coords;
			cell.X = static_cast<short>(cell.X + ScenarioClass::Instance->Random.RandomRanged(-spread, spread));
			cell.Y = static_cast<short>(cell.Y + ScenarioClass::Instance->Random.RandomRanged(-spread, spread));
			bool tooClose = false;
			for (int j = 0; j < LightningStorm::CloudsPresent.Count; ++j) {
				CoordStruct at;
				LightningStorm::CloudsPresent.Items[j]->GetCoords(&at);
				int const dx = cell.X - static_cast<short>(at.X / 256);
				int const dy = cell.Y - static_cast<short>(at.Y / 256);
				if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < rules->LightningSeparation) {
					tooClose = true;
					break;
				}
			}
			if (MapClass::Instance.CoordinatesLegal(cell) && !tooClose) {
				LightningStorm::Strike(Gamma2::Rod_Cell(cell));
				break;
			}
		}
	}
}

bool Storm_Ignores_Rods()
{
	return Ares_Runs() && Running.IgnoreRods;
}

void Reset_Storms()
{
	RulesClass * const rules = RulesClass::Instance;
	if (Swapped && rules != nullptr) {
		Swap_Values(rules);
	}
	Swapped = false;
	Running.Active = false;
	for (int index = 0; index < Storms.Count; ++index) {
		delete Storms.Items[index];
	}
	Storms.Clear();
}

} // namespace Alpha5
} // namespace Library

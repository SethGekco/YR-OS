// Not game functions: library Gamma 2 (Ares 0.2), Prism forwarding: prism
// towers as networks ([BuildingType] PrismForwarding= and its keys, the
// support weapon), Overpowerable= for a firing tower and the support
// fixes (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "audio/vocclass.h"
#include "bullet/bulletclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/alpha5.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "radbeam/radbeam.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

enum PrismMode { Unset = -1, No = 0, Yes = 1, Forward = 2, Attack = 3 };

struct PrismKeys
{
	int Mode = Unset;                 // PrismForwarding= (the PrismType: yes)
	bool TargetsGiven = false;        // PrismForwarding.Targets= (the type itself)
	std::vector<BuildingTypeClass const *> Targets;
	int MaxFeeds = INT_MIN;           // PrismSupportMax
	int MaxChainLength = 1;
	int MaxNetworkSize = INT_MIN;     // PrismSupportMax
	bool ModifierGiven = false;       // PrismSupportModifier
	double SupportModifier = 0.0;     // a fraction (150% is 1.5)
	int DamageAdd = 0;
	int MyHeight = INT_MIN;           // PrismSupportHeight
	bool ToAllies = false;
	bool BreakSupport = false;
	int ChargeDelay = 1;              // at least 1
	int Intensity = -2;
	WeaponTypeClass * SupportWeapon = nullptr;
	bool EliteGiven = false;
	WeaponTypeClass * EliteSupportWeapon = nullptr;
};

// A tower taking part in a network, by its UniqueID.
struct PrismState
{
	int Network = 0;                  // the network's number
	bool Master = false;              // the firing tower
	BuildingClass * Feeds = nullptr;  // a supporter's tower (checked by FeedsId first)
	int FeedsId = -1;
	int Start = -1;                   // the frame its charge starts; -1 started
	int Weapon = 0;                   // the firing tower's weapon
	int Chains = 0;                   // backward links behind it
	double Modifier = 0.0;            // the support arrived: modifiers summed
	int DamageAdd = 0;                // ... and the flat bonuses
	int Arrived = 0;                  // ... and the beams
};

std::unordered_map<std::string, PrismKeys> Prisms; // by the type's ID, upper case
std::unordered_map<int, PrismState> States;
int Networks = 0;

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

// A list key's names (blanks trimmed); false when the key is not given.
bool Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	names.clear();
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string name;
	for (char const * at = value;; ++at) {
		if (*at == ',' || *at == '\0') {
			std::size_t start = 0;
			while (start < name.size() && (name[start] == ' ' || name[start] == '\t')) {
				++start;
			}
			std::size_t end = name.size();
			while (end > start && (name[end - 1] == ' ' || name[end - 1] == '\t')) {
				--end;
			}
			if (end > start) {
				names.push_back(name.substr(start, end - start));
			}
			name.clear();
			if (*at == '\0') {
				break;
			}
		} else {
			name += *at;
		}
	}
	return true;
}

WeaponTypeClass * Read_Weapon(INIClass * ini, char const * section, char const * key, WeaponTypeClass * weapon)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
		return weapon;
	}
	return Upper(value) == "NONE" ? nullptr : WeaponTypeClass::FindOrAllocate(value);
}

PrismKeys const * Keys_Of(BuildingTypeClass const * type)
{
	if (type == nullptr || Prisms.empty()) {
		return nullptr;
	}
	auto const found = Prisms.find(Upper(type->ID));
	return found != Prisms.end() ? &found->second : nullptr;
}

int Mode_Of(BuildingTypeClass const * type)
{
	PrismKeys const * const keys = Keys_Of(type);
	if (keys != nullptr && keys->Mode != Unset) {
		return keys->Mode;
	}
	return type != nullptr && type == RulesClass::Instance->PrismType ? Yes : No;
}

bool May_Fire(BuildingTypeClass const * type)
{
	int const mode = Mode_Of(type);
	return mode == Yes || mode == Attack;
}

bool May_Support(BuildingTypeClass const * type)
{
	int const mode = Mode_Of(type);
	return mode == Yes || mode == Forward;
}

int Or_Rule(int value, int rule)
{
	return value != INT_MIN ? value : rule;
}

double Modifier_Of(BuildingTypeClass const * type)
{
	PrismKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->ModifierGiven ? keys->SupportModifier
		: RulesClass::Instance->PrismSupportModifier / 100.0;
}

WeaponTypeClass const * Support_Weapon(BuildingClass const * tower)
{
	PrismKeys const * const keys = Keys_Of(tower->Type);
	if (keys == nullptr) {
		return nullptr;
	}
	if (tower->Veterancy.IsElite() && keys->EliteGiven) {
		return keys->EliteSupportWeapon;
	}
	return keys->SupportWeapon;
}

// The tower works: powered and online (not being built or sold, no EMP)
// and not switched off.
bool Working(BuildingClass const * tower)
{
	return tower->IsAlive && !tower->InLimbo && !tower->Deactivated && tower->IsPowerOnline();
}

int Distance(BuildingClass const * from, BuildingClass const * to)
{
	CoordStruct a;
	CoordStruct b;
	from->GetCoords(&a);
	to->GetCoords(&b);
	double const dx = a.X - b.X;
	double const dy = a.Y - b.Y;
	double const dz = a.Z - b.Z;
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

// The tower `candidate` may feed `target` in `master`'s network.
bool May_Feed(BuildingClass const * candidate, BuildingClass const * target, BuildingClass const * master)
{
	if (!May_Support(candidate->Type)) {
		return false;
	}
	PrismKeys const * const keys = Keys_Of(candidate->Type);
	if (keys != nullptr && keys->TargetsGiven) {
		if (std::find(keys->Targets.begin(), keys->Targets.end(), target->Type) == keys->Targets.end()) {
			return false;
		}
	} else if (candidate->Type != target->Type) {
		return false;
	}
	if (candidate->Owner == target->Owner && candidate->Owner == master->Owner) {
		return true;
	}
	return keys != nullptr && keys->ToAllies && candidate->Owner->IsAlliedWith(target->Owner)
		&& candidate->Owner->IsAlliedWith(master->Owner);
}

// Free to support: alive and working, not charging, rearmed, not drained,
// not attacking and in no network.
bool Idle(BuildingClass const * tower)
{
	return Working(tower) && tower->PrismStage == 0 && tower->DelayBeforeFiring == 0
		&& tower->RearmTimer.GetTimeLeft() == 0 && !tower->IsBeingDrained()
		&& tower->GetCurrentMission() != Mission::Attack && States.find(tower->UniqueID) == States.end();
}

bool In_Range(BuildingClass const * candidate, int distance)
{
	WeaponTypeClass const * const weapon = Support_Weapon(candidate);
	if (weapon == nullptr) {
		// The primary's range and one cell more.
		return distance <= candidate->GetWeaponRange(0) + 256;
	}
	return (weapon->Range == -512 || distance <= weapon->Range) && distance >= weapon->MinimumRange;
}

// The tower `id`, when it is still a live building that is `tower`.
BuildingClass * Live(BuildingClass * tower, int id)
{
	if (tower == nullptr) {
		return nullptr;
	}
	DynamicVectorClass<BuildingClass *> const & all = BuildingClass::Array;
	for (int i = 0; i < all.Count; ++i) {
		if (all.Items[i] == tower) {
			return tower->UniqueID == id && tower->IsAlive ? tower : nullptr;
		}
	}
	return nullptr;
}

// Where a support beam aims: the tower's centre raised by its
// PrismForwarding.MyHeight= (Gamma 12, Ares 3.0: removed, the rule's).
CoordStruct Receiver(BuildingClass const * tower)
{
	PrismKeys const * const keys = Keys_Of(tower->Type);
	CoordStruct at;
	tower->GetCoords(&at);
	at.Z += Or_Rule(keys != nullptr && !Gamma12::In_Series() ? keys->MyHeight : INT_MIN,
		RulesClass::Instance->PrismSupportHeight);
	return at;
}

// The support beam's origin: AlternateFLH0 (AlternateFLH1 when elite),
// the weapon's FLH when that is 0,0,0.
CoordStruct Support_FLH(BuildingClass * tower)
{
	bool const elite = tower->Veterancy.IsElite();
	CoordStruct const & alternate = tower->Type->AlternativeFLH[elite ? 1 : 0];
	CoordStruct flh;
	bool const none = alternate.X == 0 && alternate.Y == 0 && alternate.Z == 0;
	tower->GetFLH(&flh, none ? 0 : (elite ? -2 : -1), CoordStruct{0, 0, 0});
	return flh;
}

int Intensity_Of(BuildingTypeClass const * type)
{
	PrismKeys const * const keys = Keys_Of(type);
	return keys != nullptr ? keys->Intensity : -2;
}

void Draw_Support(BuildingClass * tower, CoordStruct const & to, int chains)
{
	CoordStruct const from = Support_FLH(tower);
	int const intensity = Intensity_Of(tower->Type);
	// Gamma 7 (Ares 0.9): a negative Intensity= for a fed supporter too.
	int const extra = Gamma7::Support_Extra(intensity, chains, intensity > 0 ? intensity * chains : 0);
	WeaponTypeClass const * const weapon = Support_Weapon(tower);
	if (weapon == nullptr) {
		// The traditional support laser.
		LaserDrawClass * const laser = new LaserDrawClass(from, to, 0, 1, tower->Owner->LaserColor,
			ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, RulesClass::Instance->PrismSupportDuration, false, true,
			1.0f, 0.0f);
		laser->IsHouseColor = true;
		laser->Thickness = 3 + extra;
		return;
	}
	if (weapon->Report.Count > 0) {
		VocClass::PlayAt(weapon->Report.Items[0], from, nullptr);
	}
	if (weapon->IsLaser) {
		ColorStruct inner = weapon->LaserInnerColor;
		ColorStruct outer = weapon->LaserOuterColor;
		if (weapon->IsHouseColor) {
			ColorStruct const & house = tower->Owner->LaserColor;
			inner = house;
			outer = ColorStruct{static_cast<unsigned char>(house.R >> 1), static_cast<unsigned char>(house.G >> 1),
				static_cast<unsigned char>(house.B >> 1)};
		}
		LaserDrawClass * const laser = new LaserDrawClass(from, to, 0, 1, inner, outer, weapon->LaserOuterSpread,
			weapon->LaserDuration, false, true, 1.0f, 0.0f);
		if (weapon->IsHouseColor) {
			laser->IsHouseColor = true;
			laser->Thickness = 3;
			Laser_Thickness(laser, weapon);
			laser->Thickness += extra;
		}
	}
	if (weapon->IsElectricBolt) {
		EBolt * const bolt = GameNew<EBolt>();
		if (bolt != nullptr) {
			bolt->AlternateColor = weapon->IsAlternateColor;
			Alpha5::Color_Bolt(bolt, weapon);
			Gamma11::Bolt_Weapon(bolt, weapon); // Gamma 11 (2.0)
			bolt->Fire(from, to, 0);
		}
	}
	if (weapon->IsRadBeam) {
		RadBeam * const beam = RadBeam::Allocate(RadBeamType::RadBeam);
		if (beam != nullptr) {
			beam->SetCoordsSource(from);
			beam->SetCoordsTarget(to);
			beam->SetPeriod(15);
			beam->SetAmplitude(40.0);
			beam->SetColor(RulesClass::Instance->RadColor);
			Gamma1::Style_Beam(beam, weapon, tower->Owner);
		}
	}
}

// A tower of a network starts its charge; false when it cannot.
bool Begin(BuildingClass * tower, PrismState const & state)
{
	if (state.Master) {
		tower->StartDelayedFire(1, CoordStruct{state.Weapon, 0, 0});
		return true;
	}
	BuildingClass * const target = Live(state.Feeds, state.FeedsId);
	if (target == nullptr || !Working(tower)) {
		return false;
	}
	tower->StartDelayedFire(2, Receiver(target));
	return true;
}

struct Member
{
	BuildingClass * Tower;
	int Parent;
	int Depth;
};

// `master` enlists its network (all at once, the nearest first) and the
// charges are set going, the farthest first.
void Enlist(BuildingClass * master, int weapon)
{
	PrismKeys const * const keys = Keys_Of(master->Type);
	int const maxSize = Or_Rule(keys != nullptr ? keys->MaxNetworkSize : INT_MIN, RulesClass::Instance->PrismSupportMax);
	int const maxChain = keys != nullptr ? keys->MaxChainLength : 1;
	std::vector<Member> net;
	net.push_back(Member{master, -1, 0});
	auto const in = [&net](BuildingClass const * tower) {
		for (Member const & member : net) {
			if (member.Tower == tower) {
				return true;
			}
		}
		return false;
	};
	DynamicVectorClass<BuildingClass *> const & all = BuildingClass::Array;
	std::size_t begin = 0;
	std::size_t end = 1;
	int depth = 0;
	while (begin < end && (maxChain < 0 || depth < maxChain)) {
		for (std::size_t i = begin; i < end; ++i) {
			BuildingClass * const target = net[i].Tower;
			PrismKeys const * const targetKeys = Keys_Of(target->Type);
			int const feeds = Or_Rule(targetKeys != nullptr ? targetKeys->MaxFeeds : INT_MIN,
				RulesClass::Instance->PrismSupportMax);
			std::vector<std::pair<int, BuildingClass *>> found;
			for (int b = 0; b < all.Count; ++b) {
				BuildingClass * const candidate = all.Items[b];
				if (candidate == nullptr || in(candidate) || !May_Feed(candidate, target, master) || !Idle(candidate)) {
					continue;
				}
				int const distance = Distance(candidate, target);
				if (In_Range(candidate, distance)) {
					found.emplace_back(distance, candidate);
				}
			}
			std::stable_sort(found.begin(), found.end(),
				[](auto const & a, auto const & b) { return a.first < b.first; });
			int taken = 0;
			for (auto const & item : found) {
				if ((feeds >= 0 && taken >= feeds) || (maxSize >= 0 && static_cast<int>(net.size()) - 1 >= maxSize)) {
					break;
				}
				if (in(item.second)) {
					continue;
				}
				net.push_back(Member{item.second, static_cast<int>(i), depth + 1});
				++taken;
			}
		}
		begin = end;
		end = net.size();
		++depth;
	}
	if (net.size() == 1) {
		// Alone: it charges itself at once.
		master->StartDelayedFire(1, CoordStruct{weapon, 0, 0});
		return;
	}
	// The links behind each tower and when its charge starts: the
	// farthest at once, each tower its PrismForwarding.ChargeDelay= after
	// the last of its feeders.
	std::vector<int> chains(net.size(), 0);
	std::vector<int> start(net.size(), 0);
	for (std::size_t i = net.size() - 1; i > 0; --i) {
		int const parent = net[i].Parent;
		PrismKeys const * const parentKeys = Keys_Of(net[parent].Tower->Type);
		int const delay = std::max(1, parentKeys != nullptr ? parentKeys->ChargeDelay : 1);
		chains[parent] = std::max(chains[parent], chains[i] + 1);
		start[parent] = std::max(start[parent], start[i] + delay);
	}
	int const network = ++Networks;
	master->SupportingPrisms = 0;
	for (std::size_t i = 0; i < net.size(); ++i) {
		PrismState state;
		state.Network = network;
		state.Master = i == 0;
		if (i != 0) {
			state.Feeds = net[net[i].Parent].Tower;
			state.FeedsId = state.Feeds->UniqueID;
		}
		state.Start = Unsorted::CurrentFrame + start[i];
		state.Weapon = weapon;
		state.Chains = chains[i];
		States[net[i].Tower->UniqueID] = state;
	}
	for (std::size_t i = 0; i < net.size(); ++i) {
		Prism_Update(net[i].Tower);
	}
}

} // namespace

void Read_Prism_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	static char const * const keyNames[] = {"PrismForwarding", "PrismForwarding.Targets", "PrismForwarding.MaxFeeds",
		"PrismForwarding.MaxChainLength", "PrismForwarding.MaxNetworkSize", "PrismForwarding.SupportModifier",
		"PrismForwarding.DamageAdd", "PrismForwarding.MyHeight", "PrismForwarding.ToAllies",
		"PrismForwarding.BreakSupport", "PrismForwarding.ChargeDelay", "PrismForwarding.Intensity",
		"PrismForwarding.SupportWeapon", "PrismForwarding.EliteSupportWeapon"};
	bool any = false;
	for (char const * key : keyNames) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	PrismKeys & keys = Prisms[Upper(section)];
	char value[0x40];
	if (ini->ReadString(section, "PrismForwarding", "", value, sizeof(value)) != 0) {
		std::string const word = Upper(value);
		if (word == "FORWARD") {
			keys.Mode = Forward;
		} else if (word == "ATTACK") {
			keys.Mode = Attack;
		} else {
			keys.Mode = ini->ReadBool(section, "PrismForwarding", keys.Mode == Yes) ? Yes : No;
		}
	}
	std::vector<std::string> names;
	if (Read_Names(ini, section, "PrismForwarding.Targets", names)) {
		keys.TargetsGiven = true;
		keys.Targets.clear();
		for (std::string const & name : names) {
			int const index = BuildingTypeClass::FindIndex(name.c_str());
			if (index != -1) {
				keys.Targets.push_back(BuildingTypeClass::Array.Items[index]);
			}
		}
	}
	keys.MaxFeeds = ini->ReadInteger(section, "PrismForwarding.MaxFeeds", keys.MaxFeeds);
	keys.MaxChainLength = ini->ReadInteger(section, "PrismForwarding.MaxChainLength", keys.MaxChainLength);
	keys.MaxNetworkSize = ini->ReadInteger(section, "PrismForwarding.MaxNetworkSize", keys.MaxNetworkSize);
	if (ini->Exists(section, "PrismForwarding.SupportModifier")) {
		keys.ModifierGiven = true;
		keys.SupportModifier = ini->ReadDouble(section, "PrismForwarding.SupportModifier", keys.SupportModifier);
	}
	keys.DamageAdd = ini->ReadInteger(section, "PrismForwarding.DamageAdd", keys.DamageAdd);
	keys.MyHeight = ini->ReadInteger(section, "PrismForwarding.MyHeight", keys.MyHeight);
	keys.ToAllies = ini->ReadBool(section, "PrismForwarding.ToAllies", keys.ToAllies);
	keys.BreakSupport = ini->ReadBool(section, "PrismForwarding.BreakSupport", keys.BreakSupport);
	keys.ChargeDelay = std::max(1, ini->ReadInteger(section, "PrismForwarding.ChargeDelay", keys.ChargeDelay));
	keys.Intensity = ini->ReadInteger(section, "PrismForwarding.Intensity", keys.Intensity);
	keys.SupportWeapon = Read_Weapon(ini, section, "PrismForwarding.SupportWeapon", keys.SupportWeapon);
	if (ini->Exists(section, "PrismForwarding.EliteSupportWeapon")) {
		keys.EliteGiven = true;
		keys.EliteSupportWeapon = Read_Weapon(ini, section, "PrismForwarding.EliteSupportWeapon",
			keys.EliteSupportWeapon);
	}
}

bool Prism_Attack(BuildingClass * tower, int weaponIndex)
{
	if (!In_Series() || tower == nullptr) {
		return false;
	}
	BuildingTypeClass const * const type = tower->Type;
	auto const found = States.find(tower->UniqueID);
	if (found != States.end()) {
		PrismState & state = found->second;
		PrismKeys const * const keys = Keys_Of(type);
		if (state.Master || keys == nullptr || !keys->BreakSupport || !May_Fire(type)) {
			return true; // busy with its network
		}
		// PrismForwarding.BreakSupport=: it fires instead, its charge kept.
		state.Master = true;
		state.Feeds = nullptr;
		state.FeedsId = -1;
		state.Weapon = type->Overpowerable && tower->IsOverpowered ? 1 : 0;
		if (tower->PrismStage == 2) {
			tower->PrismStage = 1;
			tower->PrismTargetCoords = CoordStruct{state.Weapon, 0, 0};
		}
		return true;
	}
	if (May_Fire(type)) {
		// Overpowerable=: an overpowered tower fires its secondary weapon.
		Enlist(tower, type->Overpowerable && tower->IsOverpowered ? 1 : 0);
		return true;
	}
	if (type == RulesClass::Instance->PrismType) {
		// No prism: an ordinary building.
		if (type->IsAnimDelayedFire) {
			tower->StartDelayedFire(1, CoordStruct{weaponIndex, 0, 0});
		} else {
			tower->Fire(tower->Target, weaponIndex);
		}
		return true;
	}
	return false;
}

bool Breaks_Support(BuildingClass const * tower)
{
	if (!In_Series() || tower == nullptr || States.empty() || tower->PrismStage != 2) {
		return false;
	}
	auto const found = States.find(tower->UniqueID);
	if (found == States.end() || found->second.Master) {
		return false;
	}
	PrismKeys const * const keys = Keys_Of(tower->Type);
	return keys != nullptr && keys->BreakSupport && May_Fire(tower->Type);
}

bool Prism_Update(BuildingClass * tower)
{
	if (!In_Series() || tower == nullptr || States.empty()) {
		return false;
	}
	auto const found = States.find(tower->UniqueID);
	if (found == States.end() || found->second.Start < 0) {
		return false;
	}
	if (Unsorted::CurrentFrame < found->second.Start) {
		return true; // its turn has not come
	}
	found->second.Start = -1;
	if (!Begin(tower, found->second)) {
		States.erase(found);
		return true;
	}
	return false;
}

bool Prism_Support_Beam(BuildingClass * tower, CoordStruct const & coords)
{
	if (!In_Series() || tower == nullptr) {
		return false;
	}
	auto const found = States.find(tower->UniqueID);
	if (found == States.end()) {
		return false;
	}
	PrismState const state = found->second;
	States.erase(found);
	tower->SupportingPrisms = 0;
	WeaponTypeClass const * const weapon = Support_Weapon(tower);
	tower->RearmTimer.StartTime = Unsorted::CurrentFrame;
	tower->RearmTimer.TimeLeft = weapon != nullptr ? weapon->ROF : RulesClass::Instance->PrismSupportDelay;
	// A disabled supporter adds nothing.
	if (!Working(tower)) {
		return true;
	}
	Draw_Support(tower, coords, state.Chains);
	// The power goes over to a tower of the same network still charging.
	BuildingClass * const target = Live(state.Feeds, state.FeedsId);
	if (target == nullptr) {
		return true;
	}
	auto const fed = States.find(target->UniqueID);
	if (fed == States.end() || fed->second.Network != state.Network) {
		return true;
	}
	PrismKeys const * const keys = Keys_Of(tower->Type);
	fed->second.Modifier += Modifier_Of(tower->Type) + state.Modifier;
	fed->second.DamageAdd += (keys != nullptr ? keys->DamageAdd : 0) + state.DamageAdd;
	fed->second.Arrived += 1 + state.Arrived;
	++target->SupportingPrisms;
	return true;
}

void Prism_Fired(BuildingClass * tower, BulletClass * bullet)
{
	if (!In_Series() || tower == nullptr || States.empty()) {
		return;
	}
	auto const found = States.find(tower->UniqueID);
	if (found == States.end() || (!found->second.Master && bullet == nullptr)) {
		return;
	}
	PrismState const state = found->second;
	States.erase(found);
	tower->SupportingPrisms = 0;
	if (bullet != nullptr && state.Arrived > 0) {
		// (damage + the bonuses) times (100% + the modifiers).
		bullet->Health += state.DamageAdd;
		bullet->DamageMultiplier = static_cast<int>((1.0 + state.Modifier) * 256.0);
	}
}

void Prism_Laser(BuildingClass const * tower, LaserDrawClass * laser, WeaponTypeClass const * weapon)
{
	if (!In_Series() || tower == nullptr || laser == nullptr || !May_Fire(tower->Type)) {
		return;
	}
	int chains = 0;
	auto const found = States.find(tower->UniqueID);
	if (found != States.end()) {
		chains = found->second.Chains;
	}
	laser->Thickness = 3;
	Laser_Thickness(laser, weapon);
	laser->IsSupported = false;
	if (tower->SupportingPrisms > 0) {
		int const intensity = Intensity_Of(tower->Type);
		laser->IsSupported = true;
		laser->Thickness += intensity < 0 ? -intensity : intensity * chains;
	}
}

void Reset_Prisms()
{
	Prisms.clear();
	States.clear();
	Networks = 0;
}

} // namespace Gamma2
} // namespace Library

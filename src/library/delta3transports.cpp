// Library Delta 3: Phobos 0.3's TechnoType keys, batch d-3b
// (docs/LIBRARIES.md "Delta 3"): passenger deletion
// (PassengerDeletion.*=), passengers that follow the transport's owner
// (Passengers.SyncOwner=), auto-firing (AutoFire=), the per-transport
// OpenTopped.*= overrides, Kill Object Automatically (AutoDeath.*=) and
// Explodes.KillPassengers=. A type without them, or Delta_Series() under
// 3, is gamemd's. AutoDeath= of a parasite inside another unit: it lets
// go of its victim and dies where it is (0.4's crash fix, for Delta 3 too).
//
// Delta 4 (Phobos 0.4) adds to the deletion: PassengerDeletion.
// UseCostAsRate= (no; the passenger's Cost=, no modifiers, times
// .CostMultiplier=, 1.0, percents too, at most .CostRateCap=, none, in
// place of .Rate=), .AllowedHouses= (all: whose passengers go, against the
// transport's owner; the one aboard longest of them goes), .DontScore=
// (no: the transport is the passenger's destroyer, score and veterancy
// as a kill), .SoylentMultiplier= (1.0), .SoylentAllowedHouses= (enemies,
// in place of .SoylentFriendlies=), .DisplaySoylent= (no; .ToHouses= all,
// .Offset= 0,0: the refund rising over the transport, as Grinding.
// DisplayRefund= shows it) and .UnderEMP= (no: the countdown waits while
// the transport is under EMP or deactivated). 0.4's fixes: the refund is
// the passenger's Soylent=, else its whole cost with the factory plants
// and country (gamemd's GetRefund at full price; Delta 3 the sale
// refund); a Gunner= transport hands its gunner back and takes the next
// one aboard longest as its new gunner when the gunner (the one aboard
// longest) goes (Delta 3 only when emptied).
// Modelled: Rate.SizeMultiply= applies to the cost-based time as well; the
// deletion runs when .Rate= is above 0 or .UseCostAsRate=yes.
// Delta 6 (Phobos 0.5): PassengerDeletion.Anim= as a list, one played at
// random.

#include "library/delta3.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/delta6anims.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "parasite/parasiteclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta3 {

namespace {

enum class Death { None, Kill, Vanish, Sell };

struct Keys
{
	int DeletionRate = 0;               // PassengerDeletion.Rate= (frames; 0: none)
	bool DeletionBySize = true;         // PassengerDeletion.Rate.SizeMultiply=
	bool Soylent = false;               // PassengerDeletion.Soylent=
	bool SoylentFriendlies = false;     // PassengerDeletion.SoylentFriendlies=
	int DeletionSound = -1;             // PassengerDeletion.ReportSound=
	AnimTypeClass * DeletionAnim = nullptr; // PassengerDeletion.Anim=
	std::vector<AnimTypeClass *> DeletionAnims; // Delta 6: as a list, one at random
	// Delta 4 (Phobos 0.4):
	bool CostAsRate = false;            // PassengerDeletion.UseCostAsRate=
	double CostMultiplier = 1.0;        // PassengerDeletion.CostMultiplier=
	int CostRateCap = INT_MAX;          // PassengerDeletion.CostRateCap= (none: no cap)
	int AllowedHouses = HousesAll;      // PassengerDeletion.AllowedHouses=
	bool DontScore = false;             // PassengerDeletion.DontScore=
	double SoylentMultiplier = 1.0;     // PassengerDeletion.SoylentMultiplier=
	int SoylentHouses = HousesEnemies;  // PassengerDeletion.SoylentAllowedHouses=
	bool DisplaySoylent = false;        // PassengerDeletion.DisplaySoylent=
	int DisplayHouses = HousesAll;      // PassengerDeletion.DisplaySoylentToHouses=
	int DisplayX = 0;                   // PassengerDeletion.DisplaySoylentOffset=
	int DisplayY = 0;
	bool UnderEMP = false;              // PassengerDeletion.UnderEMP=
	bool SyncOwner = false;             // Passengers.SyncOwner=
	bool RevertOnExit = true;           // Passengers.SyncOwner.RevertOnExit=
	bool AutoFire = false;              // AutoFire=
	bool AutoFireSelf = false;          // AutoFire.TargetSelf=
	int RangeBonus = INT_MIN;           // OpenTopped.RangeBonus= (INT_MIN: the rules')
	bool HasDamageMultiplier = false;   // OpenTopped.DamageMultiplier=
	double DamageMultiplier = 1.0;
	int WarpDistance = INT_MIN;         // OpenTopped.WarpDistance= (INT_MIN: the rules')
	bool IgnoreRangefinding = false;    // OpenTopped.IgnoreRangefinding=
	bool FiringIfDeactivated = true;    // OpenTopped.AllowFiringIfDeactivated=
	bool ShareTarget = true;            // OpenTopped.ShareTransportTarget= (Delta 4)
	Death DeathBy = Death::None;        // AutoDeath.Behavior=
	bool DeathNoAmmo = false;           // AutoDeath.OnAmmoDepletion=
	int DeathDelay = 0;                 // AutoDeath.AfterDelay= (frames; 0: none)
	bool ExplodesKill = true;           // Explodes.KillPassengers=
};

std::unordered_map<TechnoTypeClass const *, Keys> types;

// A transport's next passenger to go and the frame it goes.
struct Deletion
{
	FootClass const * Victim; // compared, never read
	int Due;
	int Seen; // the frame it was last looked at (Delta 4's UnderEMP=)
};
std::unordered_map<TechnoClass const *, Deletion> deletions;

// A passenger that took its transport's owner: the house it had, and
// whether it gets it back on leaving.
struct Original
{
	HouseClass * House;
	bool Revert;
};
std::unordered_map<TechnoClass const *, Original> originals;

std::unordered_set<TechnoClass const *> abducted; // taken by an Abductor= weapon, while aboard
std::unordered_map<TechnoClass const *, int> deathDue; // AutoDeath.AfterDelay='s frame

Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || types.empty()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

Keys const * Transport_Keys(TechnoClass const * passenger)
{
	if (passenger == nullptr || passenger->Transporter == nullptr) {
		return nullptr;
	}
	return Keys_Of(passenger->Transporter->GetTechnoType());
}

bool Is_Foot(ObjectClass const * object)
{
	return object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

// The passengers along the chain while they are feet (as gamemd walks it).
template <typename Visit>
void For_Passengers(TechnoClass const * transport, Visit visit)
{
	FootClass * passenger = transport->Passengers.FirstPassenger;
	while (passenger != nullptr) {
		ObjectClass * const next = passenger->NextObject;
		visit(passenger);
		passenger = Is_Foot(next) ? static_cast<FootClass *>(next) : nullptr;
	}
}

void Gone(TechnoClass const * techno)
{
	deletions.erase(techno);
	originals.erase(techno);
	abducted.erase(techno);
	deathDue.erase(techno);
}

// A synced passenger that has left: its old owner back. An abducted one
// that has left is no longer marked.
void Left(TechnoClass * techno)
{
	if (techno->Transporter != nullptr || techno->InLimbo) {
		return;
	}
	abducted.erase(techno);
	auto const found = originals.find(techno);
	if (found == originals.end()) {
		return;
	}
	Original const original = found->second;
	originals.erase(found);
	if (original.Revert && original.House != nullptr) {
		// Delta 6 (Phobos 0.5): AutoDeath.OnOwnerChange.IgnoreRevertOnExit=.
		Delta6::Reverting_Owner(true);
		techno->SetOwningHouse(original.House, false);
		Delta6::Reverting_Owner(false);
	}
}

// A floating key read as Phobos' "percents or absolute": 50% is 0.5.
double Read_Ratio(INIClass * ini, char const * section, char const * key, double fallback)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	char * end = nullptr;
	double const read = std::strtod(value, &end);
	if (end == value) {
		return fallback;
	}
	while (*end == ' ' || *end == '\t') {
		++end;
	}
	return *end == '%' ? read / 100.0 : read;
}

void Read_Houses(INIClass * ini, char const * section, char const * key, int & mask)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		int const read = House_Mask(value);
		if (read >= 0) {
			mask = read;
		}
	}
}

// Delta 4's deletion keys (Phobos 0.4).
void Read_Deletion_Keys(INIClass * ini, char const * section, Keys & keys)
{
	keys.CostAsRate = ini->ReadBool(section, "PassengerDeletion.UseCostAsRate", keys.CostAsRate);
	keys.CostMultiplier = Read_Ratio(ini, section, "PassengerDeletion.CostMultiplier", keys.CostMultiplier);
	keys.CostRateCap = ini->ReadInteger(section, "PassengerDeletion.CostRateCap", keys.CostRateCap);
	Read_Houses(ini, section, "PassengerDeletion.AllowedHouses", keys.AllowedHouses);
	keys.DontScore = ini->ReadBool(section, "PassengerDeletion.DontScore", keys.DontScore);
	keys.SoylentMultiplier = Read_Ratio(ini, section, "PassengerDeletion.SoylentMultiplier", keys.SoylentMultiplier);
	Read_Houses(ini, section, "PassengerDeletion.SoylentAllowedHouses", keys.SoylentHouses);
	keys.DisplaySoylent = ini->ReadBool(section, "PassengerDeletion.DisplaySoylent", keys.DisplaySoylent);
	Read_Houses(ini, section, "PassengerDeletion.DisplaySoylentToHouses", keys.DisplayHouses);
	char value[64];
	if (ini->ReadString(section, "PassengerDeletion.DisplaySoylentOffset", "", value, sizeof(value)) > 0) {
		int x = 0;
		int y = 0;
		if (std::sscanf(value, "%d,%d", &x, &y) == 2) {
			keys.DisplayX = x;
			keys.DisplayY = y;
		}
	}
	keys.UnderEMP = ini->ReadBool(section, "PassengerDeletion.UnderEMP", keys.UnderEMP);
}

// A passenger's refund: Delta 3 the sale refund (GetRefund); Delta 4
// Soylent=, else the whole cost with its house's factory plants and
// country, times SoylentMultiplier=.
int Soylent_Of(FootClass const * passenger, Keys const & keys)
{
	if (Delta_Series() < 4) {
		return passenger->GetRefund();
	}
	int const value = passenger->GetTechnoType()->GetRefund(passenger->Owner, true);
	return static_cast<int>(value * keys.SoylentMultiplier);
}

// The passenger aboard longest (the chain's last) goes after Rate frames
// (times its Size=); a grinder's refund with Soylent=. Delta 4: the one
// aboard longest of AllowedHouses=, after its cost's frames with
// UseCostAsRate=; the countdown waits under EMP unless UnderEMP=.
void Delete_Passengers(TechnoClass * transport, Keys const & keys)
{
	bool const later = Delta_Series() >= 4;
	if (keys.DeletionRate <= 0 && !(later && keys.CostAsRate)) {
		return;
	}
	FootClass * last = nullptr;
	FootClass * oldest = nullptr; // the gunner of a Gunner= transport
	For_Passengers(transport, [&](FootClass * passenger) {
		oldest = passenger;
		if (!later || keys.AllowedHouses == HousesAll
			|| House_Affected(keys.AllowedHouses, transport->Owner, passenger->Owner)) {
			last = passenger;
		}
	});
	if (last == nullptr) {
		deletions.erase(transport);
		return;
	}
	auto const found = deletions.find(transport);
	if (found == deletions.end() || found->second.Victim != last) {
		int frames = keys.DeletionRate;
		if (later && keys.CostAsRate) {
			double const cost = last->GetTechnoType()->Cost * keys.CostMultiplier;
			frames = cost >= static_cast<double>(keys.CostRateCap) ? keys.CostRateCap : static_cast<int>(cost);
		}
		double const size = last->GetTechnoType()->Size;
		if (keys.DeletionBySize && size > 0.0) {
			frames = std::max(1, static_cast<int>(frames * size));
		}
		deletions[transport] = Deletion{last, Unsorted::CurrentFrame + frames, Unsorted::CurrentFrame};
		return;
	}
	int const passed = Unsorted::CurrentFrame - found->second.Seen;
	found->second.Seen = Unsorted::CurrentFrame;
	if (later && !keys.UnderEMP && (transport->IsUnderEMP() || transport->IsDeactivated())) {
		// Held: the frame it goes moves on with the clock.
		found->second.Due += passed;
		return;
	}
	if (Unsorted::CurrentFrame < found->second.Due) {
		return;
	}
	deletions.erase(found);
	transport->Passengers.RemovePassenger(last);
	last->NextObject = nullptr;
	if (Is_Foot(transport) && transport->GetTechnoType()->Gunner) {
		FootClass * const carrier = static_cast<FootClass *>(transport);
		if (transport->Passengers.NumPassengers == 0) {
			carrier->RemoveGunner(last);
		} else if (later && last == oldest) {
			// Delta 4: the gunner gives back what it held, and the one
			// aboard longest now takes its place.
			carrier->RemoveGunner(last);
			FootClass * next = nullptr;
			For_Passengers(transport, [&](FootClass * passenger) { next = passenger; });
			if (next != nullptr) {
				carrier->ReceiveGunner(next);
			}
		}
	}
	HouseClass * const owner = transport->Owner;
	bool const pays = keys.Soylent && owner != nullptr
		&& (later ? House_Affected(keys.SoylentHouses, owner, last->Owner)
				  : keys.SoylentFriendlies || !owner->IsAlliedWith(last->Owner));
	if (pays) {
		int refund = 0;
		while (last->Passengers.FirstPassenger != nullptr) {
			FootClass * const inner = last->RemoveFirstPassenger();
			if (inner != nullptr) {
				refund += Soylent_Of(inner, keys);
				inner->UnInit();
			}
		}
		refund += Soylent_Of(last, keys);
		owner->GiveMoney(refund);
		HouseClass const * const player = HouseClass::CurrentPlayer;
		if (later && keys.DisplaySoylent && refund != 0 && player != nullptr && !Delta4::Text_Hidden(transport)
			&& (player == HouseClass::Observer || House_Affected(keys.DisplayHouses, owner, player))) {
			CoordStruct where;
			transport->GetCoords(&where);
			Gamma7::Merge_Shown_Text(where.X, where.Y, where.Z, refund, keys.DisplayX, keys.DisplayY);
		}
	}
	if (later && !keys.DontScore) {
		// As killed by the transport: its owner's score, the veterancy.
		last->RegisterDestruction(transport);
	}
	CoordStruct const where = transport->Location;
	if (keys.DeletionSound != -1) {
		VocClass::PlayAt(keys.DeletionSound, where, nullptr);
	}
	if (keys.DeletionAnim != nullptr) {
		GameNew<AnimClass>(Delta6::One_Of(keys.DeletionAnim, keys.DeletionAnims), where, 0, 1, 0x600u, 0, false);
	}
	originals.erase(last);
	abducted.erase(last);
	last->UnInit();
}

// With no target: its own cell, or itself.
void Auto_Fire(TechnoClass * techno, Keys const & keys)
{
	if (!keys.AutoFire || techno->Target != nullptr || techno->InLimbo) {
		return;
	}
	AbstractClass * const target = keys.AutoFireSelf ? static_cast<AbstractClass *>(techno)
		: static_cast<AbstractClass *>(techno->GetCell());
	if (target != nullptr) {
		techno->SetTarget(target);
	}
}

// Whether AutoDeath= is due: out of ammo (a type with Ammo=), or
// AfterDelay= frames after it was first asked.
bool Death_Comes(TechnoClass * techno, Keys const & keys)
{
	bool due = keys.DeathNoAmmo && techno->GetTechnoType()->Ammo > 0 && techno->Ammo <= 0;
	// Delta 4 (Phobos 0.4): AutoDeath.TechnosExist=, .TechnosDontExist=.
	due = due || Delta4::Technos_Due(techno);
	// Delta 6 (Phobos 0.5): AutoDeath.OnOwnerChange=.
	due = due || Delta6::Owner_Change_Due(techno);
	if (keys.DeathDelay > 0) {
		auto const made = deathDue.try_emplace(techno, Unsorted::CurrentFrame + keys.DeathDelay);
		due = due || Unsorted::CurrentFrame >= made.first->second;
	}
	// Delta 6 (Phobos 0.5): AutoDeath.AllowLimboed=.
	return due && !Delta6::Limbo_Death_Held(techno);
}

// A parasite inside its victim lets go as gamemd's ParasiteClass::ExitUnit
// has a suppressed one let go (the victim's paralysis over, its parasite
// pointer cleared); true when it was inside.
bool Parasite_Let_Go(TechnoClass * techno)
{
	if (!Is_Foot(techno)) {
		return false;
	}
	ParasiteClass * const parasite = static_cast<FootClass *>(techno)->ParasiteImUsing;
	if (parasite == nullptr || parasite->Victim == nullptr) {
		return false;
	}
	FootClass * const victim = parasite->Victim;
	victim->ParalysisTimer.StartTime = Unsorted::CurrentFrame;
	victim->ParalysisTimer.TimeLeft = 0;
	if (victim->ParasiteEatingMe == techno) {
		victim->ParasiteEatingMe = nullptr;
	}
	parasite->Victim = nullptr;
	return true;
}

// True when it was killed or removed.
bool Auto_Death(TechnoClass * techno, Keys const & keys)
{
	if (keys.DeathBy == Death::None || !techno->IsAlive) {
		return false;
	}
	if (!Death_Comes(techno, keys)) {
		return false;
	}
	deathDue.erase(techno);
	Delta6::Forget_Owner_Change(techno);
	if (keys.DeathBy == Death::Sell && techno->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass *>(techno)->HasBuildUp) {
		// BuildingClass::Sell(-1) without its click (0.3.0.1).
		if (techno->GetCurrentMission() != Mission::Selling) {
			techno->QueueMission(Mission::Selling, false);
			techno->NextMission();
		}
		return false;
	}
	// Delta 4's fix (Phobos 0.4), here for every series as it ends a crash:
	// a parasite inside another unit dies where it is, as gamemd's
	// suppressed parasite does, after its victim lets go of it (the
	// victim's pointer to one vanished with health left was never cleared).
	if (Parasite_Let_Go(techno)) {
		techno->Health = 0;
		techno->UnInit();
		return true;
	}
	if (keys.DeathBy == Death::Vanish) {
		// Delta 4 (Phobos 0.4): AutoDeath.VanishAnimation=.
		Delta4::Vanish_Anim(techno);
		// Delta 5's fix (Phobos 0.4.0.2), here for every series as it ends
		// a crash: a vehicle vanishing from a tank bunker lets the bunker
		// go first, as gamemd's dying vehicle does (UnitClass::
		// ReceiveDamage, ClearBunker); the bunker kept its pointer to the
		// deleted vehicle (TechnoClass::PointerExpired clears it only
		// while a scenario is read) and stayed shut on nothing.
		TechnoClass * const bunker = techno->BunkerLinkedItem; // +0x2E4
		if (bunker != nullptr && techno->WhatAmI() != AbstractType::Building
			&& bunker->WhatAmI() == AbstractType::Building) {
			static_cast<BuildingClass *>(bunker)->ClearBunker(); // 0x459470
		}
		techno->UnInit();
		return true;
	}
	int damage = techno->Health;
	techno->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, nullptr);
	return true;
}

Death Death_Of(char * value)
{
	if (Platform_Stricmp(value, "kill") == 0) {
		return Death::Kill;
	}
	if (Platform_Stricmp(value, "vanish") == 0) {
		return Death::Vanish;
	}
	if (Platform_Stricmp(value, "sell") == 0) {
		return Death::Sell;
	}
	return Death::None;
}

} // namespace

void Read_Transport(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		types.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"PassengerDeletion.Rate", "PassengerDeletion.Rate.SizeMultiply",
		"PassengerDeletion.Soylent", "PassengerDeletion.SoylentFriendlies", "PassengerDeletion.ReportSound",
		"PassengerDeletion.Anim", "Passengers.SyncOwner", "Passengers.SyncOwner.RevertOnExit", "AutoFire",
		"AutoFire.TargetSelf", "OpenTopped.RangeBonus", "OpenTopped.DamageMultiplier", "OpenTopped.WarpDistance",
		"OpenTopped.IgnoreRangefinding", "OpenTopped.AllowFiringIfDeactivated", "AutoDeath.Behavior",
		"AutoDeath.OnAmmoDepletion", "AutoDeath.AfterDelay", "Explodes.KillPassengers",
		"PassengerDeletion.UseCostAsRate", "PassengerDeletion.CostMultiplier", "PassengerDeletion.CostRateCap",
		"PassengerDeletion.AllowedHouses", "PassengerDeletion.DontScore", "PassengerDeletion.SoylentMultiplier",
		"PassengerDeletion.SoylentAllowedHouses", "PassengerDeletion.DisplaySoylent",
		"PassengerDeletion.DisplaySoylentToHouses", "PassengerDeletion.DisplaySoylentOffset",
		"PassengerDeletion.UnderEMP", "OpenTopped.ShareTransportTarget"};
	// LIBRARY Delta6 (Phobos 0.5): AutoFire= renamed.
	bool const keyed = std::any_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })
		|| Delta6::Given(ini, section, "AutoTargetOwnPosition") || Delta6::Given(ini, section, "AutoTargetOwnPosition.Self");
	if (!keyed) {
		return;
	}
	Keys & keys = types[type];
	keys.DeletionRate = ini->ReadInteger(section, "PassengerDeletion.Rate", keys.DeletionRate);
	keys.DeletionBySize = ini->ReadBool(section, "PassengerDeletion.Rate.SizeMultiply", keys.DeletionBySize);
	keys.Soylent = ini->ReadBool(section, "PassengerDeletion.Soylent", keys.Soylent);
	keys.SoylentFriendlies = ini->ReadBool(section, "PassengerDeletion.SoylentFriendlies", keys.SoylentFriendlies);
	char value[128];
	if (Delta_Series() >= 4) {
		Read_Deletion_Keys(ini, section, keys);
	}
	if (ini->ReadString(section, "PassengerDeletion.ReportSound", "", value, sizeof(value)) > 0) {
		keys.DeletionSound = Platform_Stricmp(value, "none") == 0 ? -1 : VocClass::FindIndex(value);
	}
	// Delta 6 (Phobos 0.5): a list, one played at random.
	Delta6::Read_Anim_Or_List(ini, section, "PassengerDeletion.Anim", keys.DeletionAnim, keys.DeletionAnims);
	keys.SyncOwner = ini->ReadBool(section, "Passengers.SyncOwner", keys.SyncOwner);
	keys.RevertOnExit = ini->ReadBool(section, "Passengers.SyncOwner.RevertOnExit", keys.RevertOnExit);
	keys.AutoFire = ini->ReadBool(section, Delta6::Key(ini, section, "AutoTargetOwnPosition", "AutoFire"), keys.AutoFire);
	keys.AutoFireSelf = ini->ReadBool(section,
		Delta6::Key(ini, section, "AutoTargetOwnPosition.Self", "AutoFire.TargetSelf"), keys.AutoFireSelf);
	keys.RangeBonus = ini->ReadInteger(section, "OpenTopped.RangeBonus", keys.RangeBonus);
	if (ini->Exists(section, "OpenTopped.DamageMultiplier")) {
		keys.HasDamageMultiplier = true;
		keys.DamageMultiplier = ini->ReadDouble(section, "OpenTopped.DamageMultiplier", keys.DamageMultiplier);
	}
	keys.WarpDistance = ini->ReadInteger(section, "OpenTopped.WarpDistance", keys.WarpDistance);
	keys.IgnoreRangefinding = ini->ReadBool(section, "OpenTopped.IgnoreRangefinding", keys.IgnoreRangefinding);
	keys.FiringIfDeactivated = ini->ReadBool(section, "OpenTopped.AllowFiringIfDeactivated", keys.FiringIfDeactivated);
	if (Delta_Series() >= 4) {
		keys.ShareTarget = ini->ReadBool(section, "OpenTopped.ShareTransportTarget", keys.ShareTarget);
	}
	if (ini->ReadString(section, "AutoDeath.Behavior", "", value, sizeof(value)) > 0) {
		keys.DeathBy = Death_Of(value);
	}
	keys.DeathNoAmmo = ini->ReadBool(section, "AutoDeath.OnAmmoDepletion", keys.DeathNoAmmo);
	keys.DeathDelay = ini->ReadInteger(section, "AutoDeath.AfterDelay", keys.DeathDelay);
	keys.ExplodesKill = ini->ReadBool(section, "Explodes.KillPassengers", keys.ExplodesKill);
}

bool Update_Techno(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	// LIBRARY Delta6 (Phobos 0.5): a foot's after its move (Update_Foot_Trails).
	if (!(Delta6::In_Series() && techno->WhatAmI() != AbstractType::Building)) {
		Update_Trails(techno); // batch d-5c
	}
	Watch_Enhancer(techno); // batch d-6b
	Low_Power_Spawns(techno);
	if (!originals.empty() || !abducted.empty()) {
		Left(techno);
	}
	Share_Ammo(techno); // batch d-4
	Keys const * const keys = Keys_Of(techno->GetTechnoType());
	if (keys == nullptr) {
		return false;
	}
	Delete_Passengers(techno, *keys);
	Auto_Fire(techno, *keys);
	return Auto_Death(techno, *keys);
}

bool Death_Due(TechnoClass * techno)
{
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	if (keys == nullptr || keys->DeathBy == Death::None || !techno->IsAlive || !Death_Comes(techno, *keys)) {
		return false;
	}
	deathDue.erase(techno);
	Delta6::Forget_Owner_Change(techno);
	return true;
}

void Sync_Passengers(TechnoClass * transport)
{
	Keys const * const keys = transport != nullptr ? Keys_Of(transport->GetTechnoType()) : nullptr;
	if (keys == nullptr || !keys->SyncOwner || transport->Owner == nullptr) {
		return;
	}
	For_Passengers(transport, [&](FootClass * passenger) {
		if (passenger->Owner == transport->Owner || abducted.count(passenger) != 0) {
			return;
		}
		originals.try_emplace(passenger, Original{passenger->Owner, keys->RevertOnExit});
		passenger->SetOwningHouse(transport->Owner, false);
	});
}

bool Synced(TechnoClass const * transport)
{
	Keys const * const keys = transport != nullptr ? Keys_Of(transport->GetTechnoType()) : nullptr;
	return keys != nullptr && keys->SyncOwner;
}

void Abducted(FootClass const * victim)
{
	if (In_Series() && victim != nullptr) {
		abducted.insert(victim);
	}
}

int Open_Range_Bonus(TechnoClass const * passenger)
{
	Keys const * const keys = Transport_Keys(passenger);
	int const bonus = keys != nullptr && keys->RangeBonus != INT_MIN ? keys->RangeBonus
		: RulesClass::Instance->OpenToppedRangeBonus;
	// Delta 6 (Phobos 0.5): the passenger's OpenTransport.RangeBonus= too.
	return bonus + Delta6::Passenger_Range_Bonus(passenger);
}

double Open_Damage_Multiplier(TechnoClass const * passenger)
{
	Keys const * const keys = Transport_Keys(passenger);
	double const multiplier = keys != nullptr && keys->HasDamageMultiplier ? keys->DamageMultiplier
		: static_cast<double>(RulesClass::Instance->OpenToppedDamageMultiplier);
	// Delta 6 (Phobos 0.5): the passenger's OpenTransport.DamageMultiplier= too.
	double const own = Delta6::Passenger_Damage_Multiplier(passenger);
	return own == 1.0 ? multiplier : multiplier * own;
}

int Open_Warp_Distance(TechnoClass const * passenger)
{
	Keys const * const keys = Transport_Keys(passenger);
	return keys != nullptr && keys->WarpDistance != INT_MIN ? keys->WarpDistance
		: RulesClass::Instance->OpenToppedWarpDistance;
}

bool Ignore_Rangefinding(TechnoClass const * transport)
{
	Keys const * const keys = transport != nullptr ? Keys_Of(transport->GetTechnoType()) : nullptr;
	return keys != nullptr && keys->IgnoreRangefinding;
}

bool Keeps_Target(TechnoClass const * transport)
{
	Keys const * const keys = transport != nullptr ? Keys_Of(transport->GetTechnoType()) : nullptr;
	return keys != nullptr && !keys->ShareTarget;
}

bool Transport_Holds_Fire(TechnoClass const * passenger)
{
	Keys const * const keys = Transport_Keys(passenger);
	return keys != nullptr && !keys->FiringIfDeactivated && passenger->Transporter->Deactivated;
}

bool Spare_Passengers(TechnoClass const * techno)
{
	Keys const * const keys = techno != nullptr ? Keys_Of(techno->GetTechnoType()) : nullptr;
	return keys != nullptr && !keys->ExplodesKill;
}

void Forget_Transport(TechnoClass const * techno)
{
	Delta6::Forget_Owner_Change(techno); // Delta 6 (Phobos 0.5) AutoDeath.OnOwnerChange=
	Delta6::Forget_Turret_Return(techno); // Delta 6 (Phobos 0.6) turret turning back
	if (!deletions.empty() || !originals.empty() || !abducted.empty() || !deathDue.empty()) {
		Gone(techno);
	}
}

void Reset_Transports()
{
	types.clear();
	deletions.clear();
	originals.clear();
	abducted.clear();
	deathDue.clear();
}

} // namespace Delta3
} // namespace Library

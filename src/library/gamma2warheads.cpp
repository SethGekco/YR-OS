// Not game functions: library Gamma 2 (Ares 0.2), the warheads' new keys
// Malicious=, PreImpactAnim= and KillDriver= (docs/LIBRARIES.md, "Gamma
// 2"; see gamma2.h).
#include "library/gamma2.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "game/game.h"
#include "ini/iniclass.h"
#include "object/pointerexpirednotification.h"
#include "radar/radareventclass.h"
#include "runtime/gamenew.h"
#include "super/nukeflash.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct WarheadKeys
{
	bool Malicious = true;
	int CurtainCap = -1;
	bool PreImpactGiven = false;
	AnimTypeClass * PreImpact = nullptr;
	bool KillDriver = false;
};

std::unordered_map<std::string, WarheadKeys> Warheads; // by the warhead's ID, upper case
WarheadTypeClass const * Hitting = nullptr;

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = Warheads.find(Upper(warhead->ID));
	return found != Warheads.end() ? &found->second : nullptr;
}

} // namespace

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	WarheadKeys & keys = Warheads[Upper(section)];
	keys.Malicious = ini->ReadBool(section, "Malicious", keys.Malicious);
	keys.CurtainCap = ini->ReadInteger(section, "IronCurtain.Cap", keys.CurtainCap);
	keys.KillDriver = ini->ReadBool(section, "KillDriver", keys.KillDriver);
	if (ini->Exists(section, "PreImpactAnim")) {
		char value[0x40];
		ini->ReadString(section, "PreImpactAnim", "", value, sizeof(value));
		keys.PreImpactGiven = true;
		keys.PreImpact = value[0] == '\0' || std::strcmp(Upper(value).c_str(), "NONE") == 0
			? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
}

bool Malicious(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys == nullptr || keys->Malicious;
}

bool Kills_Driver(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->KillDriver;
}

WarheadTypeClass const * Hit_By(WarheadTypeClass const * warhead)
{
	WarheadTypeClass const * const before = Hitting;
	Hitting = warhead;
	return before;
}

bool Miner_Alert_Quiet()
{
	return In_Series() && Hitting != nullptr && !Malicious(Hitting);
}

bool Pre_Impact_Anim(WarheadTypeClass const * warhead, AnimTypeClass ** anim)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || !keys->PreImpactGiven) {
		return false;
	}
	if (anim != nullptr) {
		*anim = keys->PreImpact;
	}
	return true;
}

int Curtain_Cap(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr ? keys->CurtainCap : -1;
}

bool Pre_Impact(BulletClass * bullet, bool * waits)
{
	AnimTypeClass * type = nullptr;
	if (bullet == nullptr || !Pre_Impact_Anim(bullet->WH, &type)) {
		return false;
	}
	// The NUKE warhead keeps its flash and radar event (gamemd's, before
	// its NUKEBALL); the animation is the key's.
	if (bullet->WH->IsNamed("NUKE")) {
		if (bullet->GetHeight() < 0) {
			bullet->SetHeight(0);
		}
		NukeFlash::FadeIn();
		CellStruct cell;
		RadarEventClass::Create(13, *bullet->GetMapCoords(&cell));
	}
	if (type != nullptr) {
		CoordStruct const at = bullet->Location;
		bullet->NextAnim = GameNew<AnimClass>(type, at, 0, 1, 0x2600u, Game::GetExplosionZAdjust(bullet->Location), false);
		bullet->SpawnNextAnim = true;
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(bullet);
		if (waits != nullptr) {
			*waits = true;
		}
	}
	return true;
}

void Reset_Warheads()
{
	Warheads.clear();
	Hitting = nullptr;
}

} // namespace Gamma2
} // namespace Library

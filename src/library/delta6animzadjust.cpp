// Library Delta 6 (Phobos 0.5): the ZAdjust of a warhead's animation;
// delta6.h.
//
// [AudioVisual] WarheadAnimZAdjust= and [WarheadType] AnimZAdjust= (the
// warhead's over [AudioVisual]'s): the ZAdjust a detonation's animation
// (AnimList=, the splash list or a critical hit's, at BulletClass::Detonate
// and in Delta 4's AnimList.CreateAll= maker) is made with, in place of
// gamemd's fixed -15 (Game::GetExplosionZAdjust). 0 is the animation type's
// own ZAdjust= (AnimClass's constructor takes 0 so). Neither given: -15.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "types/warheadtypeclass.h"

#include <climits>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

int general = INT_MIN; // [AudioVisual] WarheadAnimZAdjust= (INT_MIN not given)
std::unordered_map<WarheadTypeClass const *, int> warheads; // AnimZAdjust=

} // namespace

void Read_Anim_ZAdjust_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || !ini->Exists("AudioVisual", "WarheadAnimZAdjust")) {
		return;
	}
	general = ini->ReadInteger("AudioVisual", "WarheadAnimZAdjust", general != INT_MIN ? general : -15);
}

void Read_Anim_ZAdjust_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "AnimZAdjust")) {
		return;
	}
	auto const found = warheads.find(warhead);
	warheads[warhead] = ini->ReadInteger(warhead->ID, "AnimZAdjust",
		found != warheads.end() ? found->second : general != INT_MIN ? general : -15);
}

int Warhead_Anim_ZAdjust(WarheadTypeClass const * warhead, int zAdjust)
{
	if (!In_Series()) {
		return zAdjust;
	}
	auto const found = warhead != nullptr ? warheads.find(warhead) : warheads.end();
	if (found != warheads.end()) {
		return found->second;
	}
	return general != INT_MIN ? general : zAdjust;
}

void Reset_Anim_ZAdjust()
{
	general = INT_MIN;
	warheads.clear();
}

} // namespace Delta6
} // namespace Library

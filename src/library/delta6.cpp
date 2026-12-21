// Library Delta 6 (Phobos 0.5): the series (docs/LIBRARIES.md "Delta 6");
// delta6.h.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/debuglog.h"

namespace Library {
namespace Delta6 {

bool In_Series()
{
	return Delta_Series() >= 6;
}

char const * Key(INIClass * ini, char const * section, char const * newer, char const * older)
{
	if (!In_Series()) {
		return older;
	}
	if (ini == nullptr || section == nullptr || ini->Exists(section, newer) || !ini->Exists(section, older)) {
		return newer;
	}
	Debug::Log("Delta 6: [%s] %s= is the old name of %s=; read as such\n", section, older, newer);
	return older;
}

bool Given(INIClass * ini, char const * section, char const * newer)
{
	return In_Series() && ini != nullptr && section != nullptr && ini->Exists(section, newer);
}

void Reset()
{
	Reset_Airstrike();
	Reset_Deploy();
	Reset_Paradrop();
	Reset_Projectiles();
	Reset_Scatter();
	Reset_Speed();
	Reset_Keys();
	Reset_Targeting();
	Reset_Sink();
	Reset_Parasite();
	Reset_Kill();
	Reset_Sell();
	Reset_Combat();
	Reset_Anims();
	Reset_Overload();
	Reset_Looks();
	Reset_Drain();
	Reset_Damage();
	Reset_Alert();
	Reset_Return();
	Reset_Select();
	Reset_Climb();
	Reset_Wake();
	Reset_Lift();
	Reset_Recruit();
	Reset_Actions();
	Reset_Penetrate();
	Reset_Firing_Anim();
	Reset_Extra_Range();
	Reset_Friendlies();
	Reset_No_Threat();
	Reset_Per_Target();
	Reset_Low_Deploy();
	Reset_Vehicle_Deploy();
	Reset_Turret_Shape();
	Reset_Miner_Guard();
	Reset_Reverse();
	Reset_Wall();
	Reset_Scan_Delay();
	Reset_Burst();
	Reset_Turret_Response();
	Reset_Health_Bar();
	Reset_Crush();
	Reset_Debris();
	Reset_Unlimbo();
	Reset_Recoil();
	Reset_Voices();
	Reset_Crash_Spin();
	Reset_Guard_Retry();
	Reset_Escape();
	Reset_Cloning();
	Reset_Anim_ZAdjust();
	Reset_Temporal();
	Reset_Owner_Death();
	Reset_Open();
	Reset_Spread();
	Reset_Invoker();
	Reset_Hide();
	Reset_Reveal();
	Reset_Reload();
	Reset_Berzerk();
	Reset_Terrain_Defaults();
	Reset_Start_Facing();
	Reset_Loaner();
	Reset_Beacons();
	Reset_Gap();
	Reset_Liberate();
	Reset_Single_Player();
	Reset_AI_Base();
	Reset_Rebuild();
	Reset_Orders();
	Reset_Crate();
	Reset_Harvest();
	Reset_Fall();
	Reset_Range();
	Reset_Threat();
	Reset_Taunt();
	Reset_Aircraft();
	Reset_Force();
	Reset_Control();
}

} // namespace Delta6
} // namespace Library

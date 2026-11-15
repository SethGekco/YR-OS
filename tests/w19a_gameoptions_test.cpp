// The GameOptionsClass constructor (wave 19a, foundation): the static
// Instance (initializer 0x4E7E20) and a fresh object carry the defaults the
// constructor stores. Expected values by hand from the disassembly (the
// volumes as the float bit patterns it stores).
// VERIFIES 0x5FA350
#include "game/gameoptionsclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::uint32_t Bits(float value)
{
	std::uint32_t bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

void Defaults(char const * which, GameOptionsClass const & options)
{
	char what[96];
	auto check = [&](char const * field, bool ok) {
		std::snprintf(what, sizeof(what), "%s: %s", which, field);
		Check(what, ok);
	};
	check("speed 3, difficulty 1", options.GameSpeed == 3 && options.Difficulty == 1);
	check("campaign difficulty untouched", options.CampDifficulty == 0);
	check("scroll method 0, rate 3, auto-scroll", options.ScrollMethod == 0 && options.ScrollRate == 3 && options.AutoScroll);
	check("detail level 2", options.DetailLevel == 2);
	check("sidebar right, cameo texts, action lines", options.SidebarMode && options.SidebarCameoText && options.UnitActionLines);
	check("hidden objects not shown, tooltips on", !options.ShowHidden && options.Tooltips);
	check("no screen size yet", options.ScreenWidth == -1 && options.ScreenHeight == -1);
	check("the 800 x 600 shell", options.ShellWidth == 800 && options.ShellHeight == 600);
	check("no stretch, hi-res or VRAM sidebar", !options.StretchMovies && !options.AllowHiResModes && !options.AllowVRAMSidebar);
	check("volumes 0.7, 0.7, 0.4", Bits(options.SoundVolume) == 0x3F333333u && Bits(options.VoiceVolume) == 0x3F333333u
		&& Bits(options.MovieVolume) == 0x3ECCCCCDu);
	check("music in game, no repeat or shuffle", options.InGameMusic && !options.IsScoreRepeat && !options.IsScoreShuffle);
	check("latency 9, socket -1", options.SoundLatency == 9 && options.Socket == -1);
	check("no campaign movie seen", options.LastUnlockedSovMovie == -1 && options.LastUnlockedAllMovie == -1);
	check("net card 0, empty NetID", options.NetCard == 0 && options.NetID[0] == '\0');
	check("force move Alt", options.KeyForceMove1 == 0x12 && options.KeyForceMove2 == 0x12);
	check("force fire Ctrl", options.KeyForceFire1 == 0x11 && options.KeyForceFire2 == 0x11);
	check("force select Shift", options.KeyForceSelect1 == 0x10 && options.KeyForceSelect2 == 0x10);
	check("queued move Q", options.KeyQueueMove1 == 0x51 && options.KeyQueueMove2 == 0x51);
}

} // namespace

int main()
{
	Defaults("the static instance", GameOptionsClass::Instance);
	GameOptionsClass fresh;
	Defaults("a fresh object", fresh);
	// A changed object keeps its changes until constructed anew.
	fresh.GameSpeed = 6;
	fresh.SidebarMode = false;
	GameOptionsClass again;
	Check("a new object starts over", again.GameSpeed == 3 && again.SidebarMode && fresh.GameSpeed == 6);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}

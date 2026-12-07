// More radiation on a working site (wave 14b, upper range).
// VERIFIES 0x65B530
//
// Expected values by hand from the disassembly; the base cell's level by a
// small Python model of the chopped x87 arithmetic: a site of 500 for 5000
// frames (steps of 5000 / 90 = 55) half way through has 500 * 2500 / 5000
// = 250 left; Deactivate takes 28 steps (2500 / 90 + 1) of 500 / 55 =
// 9.09090909090909 off the base cell (254.5454545454545: 245.4545454545455
// left), then the new level 350 comes on top: 595.4545454545455. Lighting
// is switched off (LightSourceClass::LightingEnabled) so the light source
// only records its levels.
#include "w10a_world.h"

#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"
#include "runtime/fixes.h"

using namespace W10a;

namespace {

void TestAdd(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 100;
	world.Scenario.Theater = 0;
	RulesClass & rules = world.Rules;
	rules.RadDurationMultiple = 10;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLightFactor = 2.0;
	rules.RadTintFactor = 1.0;
	rules.RadColor = ColorStruct{0, 255, 0};
	RadSiteClass site;
	CellStruct const base{5, 5};
	site.SetBaseCell(&base);
	site.SetSpread(1);
	site.SetRadLevel(500);
	site.Activate();
	LightSourceClass * const light = site.LightSource;
	Check("started: the whole level on the base cell", world.At(5, 5).RadLevel == 500.0);

	site.RadTimeLeft = 2500;
	Unsorted::CurrentFrame = 2600;
	site.Add(100);
	CheckIs("level: 250 left plus 100", site.RadLevel, 350);
	Check("duration afresh: 3500 frames, all left", site.RadDuration == 3500 && site.RadTimeLeft == 3500);
	Check("activated again: steps 3500 / 90, timers from now", site.LevelSteps == 38
		&& site.RadLevelTimer.StartTime == 2600 && site.RadLevelTimer.TimeLeft == 90);
	Check("the same light at 700", site.LightSource == light && light->LightIntensity == 700);
	Check("the base cell: what was left taken off, the new level on", world.At(5, 5).RadLevel == 595.4545454545455);

	// What is left is truncated: 7 * 1 / 2 = 3.5 -> 3. Its duration, 30
	// frames, is shorter than RadLightDelay: no intensity steps, which the
	// executable divides by (a fault), so only with the fixes.
	if constexpr (Fixes::Enabled) {
		site.RadLevel = 7;
		site.RadTimeLeft = 1;
		site.RadDuration = 2;
		site.Add(0);
		CheckIs("truncated (fix)", site.RadLevel, 3);
	}
	// No duration: 0 / 0 is NaN on the x87, _ftol's indefinite: 0 left.
	site.RadTimeLeft = 0;
	site.RadDuration = 0;
	site.Add(40);
	Check("no duration: the amount alone", site.RadLevel == 40 && site.RadDuration == 400);

	delete light;
	site.LightSource = nullptr;
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	TestAdd(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

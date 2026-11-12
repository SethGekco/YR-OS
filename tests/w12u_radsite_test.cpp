// A radiation site starts and its light steps down (wave 12b, upper range).
// VERIFIES 0x65B580
// VERIFIES 0x65BE90
//
// Expected values by hand from the disassembly. Lighting is switched off
// (LightSourceClass::LightingEnabled) so the light source only records its
// levels; the cells' radiation comes from Radiate (tested in
// w6u_radsite_test), of which only the base cell's whole level is checked.
#include "w10a_world.h"

#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"

using namespace W10a;

namespace {

World * theWorld = nullptr;

void Rules(double lightFactor, double tintFactor, ColorStruct color)
{
	RulesClass & rules = theWorld->Rules;
	rules.RadDurationMultiple = 10;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLightFactor = lightFactor;
	rules.RadTintFactor = tintFactor;
	rules.RadColor = color;
}

bool Tinted(int const * tint, int red, int green, int blue)
{
	return tint[0] == red && tint[1] == green && tint[2] == blue;
}

void TestActivate()
{
	theWorld->Reset();
	Unsorted::CurrentFrame = 100;
	theWorld->Scenario.Theater = 0;
	Rules(2.0, 1.0, ColorStruct{0, 255, 0});
	RadSiteClass site;
	CellStruct const base{5, 5};
	site.SetBaseCell(&base);
	site.SetSpread(1);    // reach 384 leptons
	site.SetRadLevel(500); // 5000 frames
	site.Activate();
	Check("timers from now: level delay 90, light delay 60", site.RadLevelTimer.StartTime == 100
		&& site.RadLevelTimer.TimeLeft == 90 && site.RadLightTimer.StartTime == 100 && site.RadLightTimer.TimeLeft == 60);
	Check("intensity 500 * 2.0, green 255 * 1000 / 255", site.Intensity == 1000 && Tinted(site.Tint, 0, 1000, 0));
	Check("steps: 5000 / 90, 5000 / 60, 1000 / 83", site.LevelSteps == 55 && site.IntensitySteps == 83
		&& site.IntensityDecrement == 12);
	LightSourceClass * const light = site.LightSource;
	CoordStruct center;
	theWorld->At(5, 5).GetCoords(&center);
	Check("a light at the base cell's centre", light != nullptr && light->Location.X == 1408 && light->Location.Y == 1408
		&& light->Location.Z == center.Z);
	Check("the light: reach 384, the levels, detail 0, lit", light != nullptr && light->LightVisibility == 384
		&& light->LightIntensity == 1000 && Tinted(light->LightTint, 0, 1000, 0) && light->DetailLevel == 0
		&& light->Activated);
	Check("radiated: the base cell has the whole level", theWorld->At(5, 5).RadLevel == 500.0);

	// Again with a light: its levels change, no new light.
	Rules(3.0, 3.0, ColorStruct{0, 255, 0});
	site.SetRadLevel(400);
	site.Activate();
	Check("again: the same light, intensity 1200, green capped at 2000", site.LightSource == light
		&& light->LightIntensity == 1200 && Tinted(light->LightTint, 0, 2000, 0) && site.Intensity == 1200);
	Check("again: steps of 4000 frames", site.LevelSteps == 44 && site.IntensitySteps == 66
		&& site.IntensityDecrement == 18);

	// The intensity is capped too.
	Rules(10.0, 1.0, ColorStruct{0, 255, 0});
	site.Activate();
	Check("intensity capped at 2000", site.Intensity == 2000 && light->LightIntensity == 2000);

	// Snow: red and blue count as -128 (-128000 / 255 = -501 toward zero).
	theWorld->Scenario.Theater = 1;
	Rules(2.0, 1.0, ColorStruct{200, 255, 100});
	site.Activate();
	Check("snow: red and blue -501", Tinted(site.Tint, -501, 1000, -501) && Tinted(light->LightTint, -501, 1000, -501));
	// Elsewhere the colour as it is: 200 -> 784, 100 -> 392, times 0.5.
	theWorld->Scenario.Theater = 2;
	Rules(2.0, 0.5, ColorStruct{200, 255, 100});
	site.Activate();
	Check("urban: the colour scaled, halved", Tinted(site.Tint, 392, 500, 196));
	theWorld->Scenario.Theater = 0;

	delete light;
	site.LightSource = nullptr;
}

void TestDecreaseLight()
{
	theWorld->Reset();
	Rules(2.0, 1.0, ColorStruct{0, 255, 0});
	RadSiteClass site;
	LightSourceClass light(0, 0, 0, 384, 1000, 7, 7, 7);
	site.LightSource = &light;
	site.IntensityDecrement = 12;
	site.Tint[0] = 300;
	site.Tint[1] = 1000;
	site.Tint[2] = -501;
	site.RadDuration = 5000;
	site.RadTimeLeft = 2500;
	site.DecreaseLight();
	Check("one step down: 988, the tint halved", light.LightIntensity == 988 && Tinted(light.LightTint, 150, 500, -250));
	site.RadTimeLeft = 1;
	site.DecreaseLight();
	Check("near the end: 976, the tint toward zero", light.LightIntensity == 976 && Tinted(light.LightTint, 0, 0, 0));
	site.LightSource = nullptr;
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	LightSourceClass::LightingEnabled = false;
	TestActivate();
	TestDecreaseLight();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

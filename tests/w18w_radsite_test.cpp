// RadSiteClass's frame and saved-game read (wave 18a, world).
// VERIFIES 0x65B800
// VERIFIES 0x65B3D0
//
// Expected values by hand from the disassembly. A site of 500 on (5, 5)
// started at frame 100 with RadLevelDelay 90 and RadLightDelay 60: each
// frame takes one off RadTimeLeft; at frame 160 the light timer has run
// out (one IntensityDecrement off the light, the timer from 160 for 60
// more); at frame 190 the level timer (one step of 500 / LevelSteps off
// the base cell, the timer from 190 for 90 more); with no time left the
// site deletes itself (it leaves Array, its light goes). The base cell's
// step, 500 / 55 = 9.090909..., is compared to 1e-9 (the x87's chopped
// division differs from the host's in the last bit at most). Lighting is
// off (LightSourceClass::LightingEnabled), so the light only records its
// levels. Load: Internal_Load's answer, the fields of the image back,
// both timers restarted now with nothing left (the Clock words as read)
// and the light source swizzled.
#include "w12n_common.h"

#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"

#include <cmath>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

void Prepare(World & world)
{
	world.Reset();
	world.Scenario.Theater = 0;
	RulesClass & rules = world.Rules;
	rules.RadDurationMultiple = 10;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLightFactor = 2.0;
	rules.RadTintFactor = 1.0;
	rules.RadColor = ColorStruct{0, 255, 0};
}

void TestUpdate(World & world)
{
	Prepare(world);
	Unsorted::CurrentFrame = 100;
	int const sites = RadSiteClass::Array.Count;
	RadSiteClass * const site = new RadSiteClass;
	CellStruct const base{5, 5};
	site->SetBaseCell(&base);
	site->SetSpread(1);
	site->SetRadLevel(500);
	site->Activate();
	LightSourceClass * const light = site->LightSource;
	int const intensity = light->LightIntensity;
	int const decrement = site->IntensityDecrement;
	int const left = site->RadTimeLeft;
	int const steps = site->LevelSteps;
	Check("set up: listed, a light, the level on the base cell, 55 steps", RadSiteClass::Array.Count == sites + 1
		&& light != nullptr && world.At(5, 5).RadLevel == 500.0 && steps == 55 && decrement != 0);

	Unsorted::CurrentFrame = 150;
	site->Update();
	CheckIs("frame 150: one frame less", site->RadTimeLeft, left - 1);
	Check("frame 150: both timers still running, nothing changed", site->RadLevelTimer.StartTime == 100
		&& site->RadLightTimer.StartTime == 100 && light->LightIntensity == intensity
		&& world.At(5, 5).RadLevel == 500.0);

	Unsorted::CurrentFrame = 160;
	site->Update();
	CheckIs("frame 160: one more frame less", site->RadTimeLeft, left - 2);
	CheckIs("frame 160: the light one step down", light->LightIntensity, intensity - decrement);
	Check("frame 160: the light timer from now for RadLightDelay", site->RadLightTimer.StartTime == 160
		&& site->RadLightTimer.TimeLeft == 60);
	Check("frame 160: the level timer and the cell untouched", site->RadLevelTimer.StartTime == 100
		&& site->RadLevelTimer.TimeLeft == 90 && world.At(5, 5).RadLevel == 500.0);

	Unsorted::CurrentFrame = 190;
	site->Update();
	Check("frame 190: one step off the base cell", std::fabs(world.At(5, 5).RadLevel - (500.0 - 500.0 / 55.0)) < 1e-9);
	Check("frame 190: the level timer from now for RadLevelDelay", site->RadLevelTimer.StartTime == 190
		&& site->RadLevelTimer.TimeLeft == 90);
	CheckIs("frame 190: the light kept", light->LightIntensity, intensity - decrement);

	// The last frame: deleted (out of Array, the cell forgets it).
	site->RadTimeLeft = 1;
	Unsorted::CurrentFrame = 191;
	site->Update();
	Check("no time left: the site deleted itself", RadSiteClass::Array.Count == sites
		&& world.At(5, 5).RadSite == nullptr);
}

void TestLoad(World & world)
{
	Prepare(world);
	Unsorted::CurrentFrame = 300;
	RadSiteClass * const site = new RadSiteClass;
	site->LightSource = reinterpret_cast<LightSourceClass *>(static_cast<std::uintptr_t>(0x4400));
	site->RadLevelTimer = CDTimerClass{};
	site->RadLevelTimer.StartTime = 12;
	site->RadLevelTimer.Clock = 7;
	site->RadLevelTimer.TimeLeft = 34;
	site->RadLightTimer.StartTime = 56;
	site->RadLightTimer.Clock = 8;
	site->RadLightTimer.TimeLeft = 78;
	site->BaseCell = CellStruct{6, 7};
	site->Spread = 2;
	site->SpreadInLeptons = 512;
	site->RadLevel = 640;
	site->LevelSteps = 11;
	site->Intensity = 900;
	site->Tint[0] = 1;
	site->Tint[1] = 2;
	site->Tint[2] = 3;
	site->IntensitySteps = 4;
	site->IntensityDecrement = 5;
	site->RadDuration = 6000;
	site->RadTimeLeft = 4321;
	ByteStream stream;
	CheckIs("save: Internal_Save's 0", site->Save(&stream, 1), 0);

	Unsorted::CurrentFrame = 777;
	RadSiteClass * const back = new RadSiteClass;
	long const loaded = back->RadSiteClass::Load(&stream);
	CheckIs("load: Internal_Load's 0", loaded, 0);
	Check("load: the fields back", back->BaseCell.X == 6 && back->BaseCell.Y == 7 && back->Spread == 2
		&& back->SpreadInLeptons == 512 && back->RadLevel == 640 && back->LevelSteps == 11 && back->Intensity == 900
		&& back->Tint[0] == 1 && back->Tint[1] == 2 && back->Tint[2] == 3 && back->IntensitySteps == 4
		&& back->IntensityDecrement == 5 && back->RadDuration == 6000 && back->RadTimeLeft == 4321);
	Check("load: both timers from now with nothing left, the Clock words as read",
		back->RadLevelTimer.StartTime == 777 && back->RadLevelTimer.TimeLeft == 0 && back->RadLevelTimer.Clock == 7
		&& back->RadLightTimer.StartTime == 777 && back->RadLightTimer.TimeLeft == 0
		&& back->RadLightTimer.Clock == 8);
	LightSourceClass * const light = new LightSourceClass(0, 0, 0, 256, 100, 0, 0, 0);
	SwizzleManagerClass::Instance.Here_I_Am(0x4400, light);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the light source swizzled", back->LightSource == light);

	// A failed read: its answer, nothing restarted.
	RadSiteClass * const failing = new RadSiteClass;
	failing->RadLevelTimer.StartTime = 5;
	FailingStream nothing;
	long const failed = failing->RadSiteClass::Load(&nothing);
	Check("load: a failed read answered as it is, the timer kept", static_cast<unsigned>(failed) == 0x80004005u
		&& failing->RadLevelTimer.StartTime == 5);

	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	site->LightSource = nullptr;
	delete site;
	delete back; // deletes the light source
	delete failing;
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	TestUpdate(world);
	TestLoad(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

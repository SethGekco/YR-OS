// VERIFIES 0x556A20 (LineTrail::LineTrail)
// VERIFIES 0x556B30 (LineTrail::~LineTrail)
// VERIFIES 0x556B50 (LineTrail::SetDecrement)
// VERIFIES 0x556DF0 (LineTrail::DeleteAll)
// VERIFIES 0x5FB2E0 (GameOptionsClass::GetAnimSpeed)
// VERIFIES 0x5FF250 (SpotlightClass::SpotlightClass)
// VERIFIES 0x5FF2D0 (SpotlightClass::~SpotlightClass)
// VERIFIES 0x5FF320 (SpotlightClass::Update)
// VERIFIES 0x53CB10 (IonBlastClass::IonBlastClass)
// VERIFIES 0x53CB90 (IonBlastClass::~IonBlastClass)
// VERIFIES 0x54FE60 (LaserDrawClass::LaserDrawClass)
// VERIFIES 0x54FFB0 (LaserDrawClass::~LaserDrawClass)
// VERIFIES 0x554760 (LightSourceClass::LightSourceClass)
// VERIFIES 0x555080 (LightSourceClass::GetClassID)
// VERIFIES 0x555070 (LightSourceClass::ComputeCRC)
// VERIFIES 0x555130 (LightSourceClass::Size)
// VERIFIES 0x555140 (LightSourceClass::WhatAmI)
// VERIFIES 0x5BD5A0 (MotLib::~MotLib)
// VERIFIES 0x5BD730 (MotLib::Scale)
// Expected values by hand: the constants the constructors store, the
// animation speed table copied from the executable's data at 0x832D0C, and
// float products that are exact.
#include "fakes.h"

#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/motlib.h"
#include "ionblast/ionblastclass.h"
#include "laserdraw/laserdrawclass.h"
#include "lighting/lightsourceclass.h"
#include "linetrail/linetrail.h"
#include "spotlight/spotlightclass.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void LineTrails()
{
	Check("no trails yet", LineTrail::Array.Count == 0);
	{
		LineTrail trail;
		Check("grey", trail.Color.R == 0x80 && trail.Color.G == 0x80 && trail.Color.B == 0x80);
		Check("no owner, decrement 16, slot 0", trail.Owner == nullptr && trail.Decrement == 16 && trail.ActiveSlot == 0);
		bool empty = true;
		for (LineTrailNode const & node : trail.Trails) {
			empty = empty && node.Position.X == 0 && node.Position.Y == 0 && node.Position.Z == 0 && node.Value == 0;
		}
		Check("32 empty nodes", empty && sizeof(trail.Trails) / sizeof(trail.Trails[0]) == 32);
		Check("listed", LineTrail::Array.Count == 1 && LineTrail::Array.Items[0] == &trail);

		// The decrement doubles at the lowest detail level only.
		GameOptionsClass::Instance.DetailLevel = 2;
		trail.SetDecrement(5);
		Check("decrement as given", trail.Decrement == 5);
		GameOptionsClass::Instance.DetailLevel = 1;
		trail.SetDecrement(7);
		Check("detail 1: as given", trail.Decrement == 7);
		GameOptionsClass::Instance.DetailLevel = 0;
		trail.SetDecrement(7);
		Check("detail 0: doubled", trail.Decrement == 14);
		GameOptionsClass::Instance.DetailLevel = 0;

		// The destructor unlinks the owner and leaves the array alone.
		FakeObject owner;
		trail.Owner = &owner;
		owner.LineTrailer = &trail;
		trail.~LineTrail();
		Check("the owner is unlinked", owner.LineTrailer == nullptr && trail.Owner == nullptr);
		Check("still listed", LineTrail::Array.Count == 1);
		new (&trail) LineTrail; // listed twice now; the block's end destroys it once more
		Check("listed again", LineTrail::Array.Count == 2);
		LineTrail::Array.Clear();
	}

	// DeleteAll destroys every second trail (the index advances over the
	// one that moved down) and forgets the rest: of five, the first, third
	// and fifth.
	FakeObject owners[5];
	LineTrail * trails[5];
	for (int i = 0; i < 5; ++i) {
		trails[i] = new LineTrail;
		trails[i]->Owner = &owners[i];
		owners[i].LineTrailer = trails[i];
	}
	Check("five listed", LineTrail::Array.Count == 5);
	LineTrail::DeleteAll();
	Check("the array is empty and freed", LineTrail::Array.Count == 0 && LineTrail::Array.Items == nullptr
		&& LineTrail::Array.Capacity == 0 && !LineTrail::Array.IsAllocated);
	Check("first, third and fifth destroyed", owners[0].LineTrailer == nullptr && owners[2].LineTrailer == nullptr
		&& owners[4].LineTrailer == nullptr);
	Check("second and fourth forgotten alive", owners[1].LineTrailer == trails[1] && owners[3].LineTrailer == trails[3]
		&& trails[1]->Owner == &owners[1] && trails[3]->Owner == &owners[3]);
	// The survivors are the test's to free; the vector takes new trails
	// again.
	delete trails[1];
	delete trails[3];
	Check("the survivors' owners unlinked", owners[1].LineTrailer == nullptr && owners[3].LineTrailer == nullptr);
	Check("nothing was listed by the deletes", LineTrail::Array.Count == 0);
	LineTrail::DeleteAll(); // empty: nothing happens
	Check("empty again", LineTrail::Array.Count == 0);
}

void AnimSpeed()
{
	static int const Table[4][8] = {
		{2, 2, 1, 1, 1, 1, 1, 1},
		{3, 3, 3, 2, 2, 2, 1, 1},
		{5, 4, 4, 3, 3, 2, 2, 1},
		{7, 6, 5, 4, 4, 4, 3, 2},
	};
	GameOptionsClass options;
	bool table = true;
	bool zero = true;
	bool above = true;
	for (int speed = 0; speed < 8; ++speed) {
		options.GameSpeed = speed;
		zero = zero && options.GetAnimSpeed(0) == 0;
		for (int rate = 1; rate <= 4; ++rate) {
			table = table && options.GetAnimSpeed(rate) == Table[rate - 1][speed];
		}
		for (int rate = 5; rate < 40; ++rate) {
			above = above && options.GetAnimSpeed(rate) == rate * 8 / (speed + 1);
		}
	}
	Check("rate 0 is 0", zero);
	Check("rates 1 to 4 from the table", table);
	Check("rates above 4 by division", above);
	options.GameSpeed = 2;
	Check("rate 5 at speed 2 is 13", options.GetAnimSpeed(5) == 13);
	options.GameSpeed = 6;
	Check("rate 100 at speed 6 is 114", options.GetAnimSpeed(100) == 114);
	// Outside the table the executable reads its data around it unchecked
	// (the default build; FIX anim-speed-index answers 0): speed 8 at rate 1
	// is the word at 0x832D2C (the next row's 3), rate -1 at speed 3 the
	// word at 0x832CD8 (2); both read from re/gamemd-spawn.exe (objdump -s).
	options.GameSpeed = 8;
	Check("speed 8, rate 1", options.GetAnimSpeed(1) == (Fixes::Enabled ? 0 : 3));
	Check("speed 8, rate 9 still divides", options.GetAnimSpeed(9) == 8);
	options.GameSpeed = 3;
	Check("negative rate", options.GetAnimSpeed(-1) == (Fixes::Enabled ? 0 : 2));
	// DetailLevel is the constructor's 2 (0x5FA350), untouched.
	Check("the options are not written", options.GameSpeed == 3 && options.DetailLevel == 2);
}

void Spotlights()
{
	Check("no spotlights yet", SpotlightClass::Array.Count == 0);
	SpotlightClass * const first = new SpotlightClass(CoordStruct{1, 2, 3}, 50);
	SpotlightClass * const second = new SpotlightClass(CoordStruct{4, 5, 6}, 60);
	SpotlightClass * const third = new SpotlightClass(CoordStruct{7, 8, 9}, 70);
	Check("fields", first->Coords.X == 1 && first->Coords.Y == 2 && first->Coords.Z == 3 && first->Size == 50
		&& first->MovementRadius == 0 && first->DisableFlags == 0);
	Check("listed in order", SpotlightClass::Array.Count == 3 && SpotlightClass::Array.Items[0] == first
		&& SpotlightClass::Array.Items[2] == third);

	// Nine updates reach 72; the tenth reaches 80 and deletes it.
	for (int i = 0; i < 9; ++i) {
		second->Update();
	}
	Check("72 after nine updates", second->MovementRadius == 72 && SpotlightClass::Array.Count == 3);
	second->Update();
	Check("gone at 80", SpotlightClass::Array.Count == 2 && SpotlightClass::Array.Items[0] == first
		&& SpotlightClass::Array.Items[1] == third);

	// A radius already past 80 goes at the next update.
	third->MovementRadius = 200;
	third->Update();
	Check("past 80", SpotlightClass::Array.Count == 1 && SpotlightClass::Array.Items[0] == first);
	// The destructor of an unlisted spotlight changes nothing.
	SpotlightClass::Array.Count = 0;
	SpotlightClass::Array.AddItem(nullptr);
	delete first;
	Check("an unlisted spotlight leaves the array", SpotlightClass::Array.Count == 1);
	SpotlightClass::Array.Clear();
}

void IonBlasts()
{
	Check("no blasts yet", IonBlastClass::Array.Count == 0);
	IonBlastClass * const first = new IonBlastClass(CoordStruct{10, 20, 30});
	IonBlastClass * const second = new IonBlastClass(CoordStruct{-1, -2, -3});
	Check("fields", second->Location.X == -1 && second->Location.Y == -2 && second->Location.Z == -3
		&& second->Lifetime == 0 && second->DisableIonBeam == 0);
	Check("listed", IonBlastClass::Array.Count == 2 && IonBlastClass::Array.Items[0] == first
		&& IonBlastClass::Array.Items[1] == second);
	delete first;
	Check("the first leaves", IonBlastClass::Array.Count == 1 && IonBlastClass::Array.Items[0] == second);
	delete second;
	Check("empty", IonBlastClass::Array.Count == 0);
	IonBlastClass::Array.Clear();
}

void Lasers()
{
	Check("no lasers yet", LaserDrawClass::Array.Count == 0);
	Unsorted::CurrentFrame = 1000;
	LaserDrawClass * const laser = new LaserDrawClass(CoordStruct{1, 2, 3}, CoordStruct{4, 5, 6}, 7, 9,
		ColorStruct{10, 11, 12}, ColorStruct{20, 21, 22}, ColorStruct{30, 31, 32}, 15, true, false, 0.25f, 0.75f);
	Check("the progress counter runs at one frame per step", laser->Progress.Value == 0 && laser->Progress.Rate == 1
		&& laser->Progress.Step == 1 && !laser->Progress.HasChanged && laser->Progress.Timer.StartTime == 1000
		&& laser->Progress.Timer.TimeLeft == 1);
	Check("defaults", laser->Thickness == 1 && !laser->IsHouseColor && !laser->IsSupported && !laser->BlinkState);
	Check("ends", laser->Source.X == 1 && laser->Source.Y == 2 && laser->Source.Z == 3 && laser->Target.X == 4
		&& laser->Target.Y == 5 && laser->Target.Z == 6 && laser->ZAdjust == 7 && laser->field_40 == 9);
	Check("colors", laser->InnerColor.R == 10 && laser->InnerColor.B == 12 && laser->OuterColor.G == 21
		&& laser->OuterSpread.R == 30 && laser->OuterSpread.B == 32);
	Check("the rest", laser->Duration == 15 && laser->Blinks && !laser->Fades && laser->StartIntensity == 0.25f
		&& laser->EndIntensity == 0.75f);
	LaserDrawClass * const other = new LaserDrawClass(CoordStruct{}, CoordStruct{}, 0, 0, ColorStruct{0, 0, 0},
		ColorStruct{0, 0, 0}, ColorStruct{0, 0, 0}, 1, false, true, 1.0f, 0.0f);
	Check("flags the other way", !other->Blinks && other->Fades);
	Check("listed", LaserDrawClass::Array.Count == 2 && LaserDrawClass::Array.Items[0] == laser
		&& LaserDrawClass::Array.Items[1] == other);
	delete laser;
	Check("the first leaves", LaserDrawClass::Array.Count == 1 && LaserDrawClass::Array.Items[0] == other);
	delete other;
	Check("empty", LaserDrawClass::Array.Count == 0);
	LaserDrawClass::Array.Clear();
	Unsorted::CurrentFrame = 0;
}

unsigned Sum(AbstractClass const & object, bool own)
{
	CRCEngine crc;
	if (own) {
		object.ComputeCRC(crc);
	} else {
		object.AbstractClass::ComputeCRC(crc);
	}
	return crc();
}

void Lights()
{
	Check("no lights yet", LightSourceClass::Array.Count == 0);
	{
		LightSourceClass light(100, 200, 300, 4000, 500, 60, 70, 80);
		Check("fields", light.Location.X == 100 && light.Location.Y == 200 && light.Location.Z == 300
			&& light.LightVisibility == 4000 && light.LightIntensity == 500 && light.LightTint[0] == 60
			&& light.LightTint[1] == 70 && light.LightTint[2] == 80);
		Check("detail level 2, switched off", light.DetailLevel == 2 && !light.Activated);
		Check("listed", LightSourceClass::Array.Count == 1 && LightSourceClass::Array.Items[0] == &light);

		AbstractClass const & base = light;
		Check("kind", base.WhatAmI() == AbstractType::LightSource);
		Check("size", base.Size() == 0x4C);
		ClassID id{};
		Check("class id", base.GetClassID(&id) == 0 && id.Data1 == 0x6F9C48F0 && id.Data2 == 0x1207
			&& id.Data3 == 0x11D2 && id.Data4[0] == 0x81 && id.Data4[1] == 0x74 && id.Data4[2] == 0x00
			&& id.Data4[3] == 0x60 && id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B
			&& id.Data4[7] == 0xB5);
		Check("class id without a place", static_cast<int>(base.GetClassID(nullptr)) == static_cast<int>(0x80004003u));

		// The checksum is the base's: the light's own fields are not in it.
		unsigned const before = Sum(light, true);
		Check("the base's checksum", before == Sum(light, false));
		light.LightIntensity = 1;
		light.Location.X = 7;
		light.Activated = true;
		Check("own fields do not count", Sum(light, true) == before);

		LightSourceClass second(0, 0, 0, 0, 0, 0, 0, 0);
		Check("the second is listed behind", LightSourceClass::Array.Count == 2
			&& LightSourceClass::Array.Items[1] == &second);
	}
	// The destructor (0x555150, tests/w11m_effects_test.cpp) took each
	// light off the list; the list's storage is let go here.
	Check("the destructor took the lights off the list", LightSourceClass::Array.Count == 0);
	LightSourceClass::Array.Clear();
}

void MotLibs()
{
	MotLib lib;
	Check("empty", !lib.LoadedFailed && lib.LayerCount == 0 && lib.FrameCount == 0 && lib.Matrixes == nullptr);
	lib.Scale(2.0f); // nothing to scale
	lib.LayerCount = 2;
	lib.FrameCount = 3;
	lib.Matrixes = static_cast<Matrix3D *>(::operator new(sizeof(Matrix3D) * 6));
	for (int i = 0; i < 6; ++i) {
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 4; ++c) {
				lib.Matrixes[i].row[r][c] = static_cast<float>(i * 100 + r * 10 + c + 1);
			}
		}
	}
	lib.Scale(0.5f);
	bool translation = true;
	bool rotation = true;
	for (int i = 0; i < 6; ++i) {
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				rotation = rotation && lib.Matrixes[i].row[r][c] == static_cast<float>(i * 100 + r * 10 + c + 1);
			}
			translation = translation && lib.Matrixes[i].row[r][3] == static_cast<float>(i * 100 + r * 10 + 4) * 0.5f;
		}
	}
	Check("every translation halved", translation);
	Check("the rotations untouched", rotation);

	// Only FrameCount * LayerCount transforms are scaled.
	lib.FrameCount = 1;
	lib.Scale(4.0f);
	Check("the first row of transforms only", lib.Matrixes[0].row[0][3] == 8.0f && lib.Matrixes[1].row[2][3] == 248.0f
		&& lib.Matrixes[2].row[0][3] == 102.0f && lib.Matrixes[5].row[2][3] == 262.0f);
	lib.FrameCount = 3;

	// The destructor frees the transforms and clears the pointer.
	lib.~MotLib();
	Check("freed", lib.Matrixes == nullptr);
	new (&lib) MotLib;
}

} // namespace

int main()
{
	LineTrails();
	AnimSpeed();
	Spotlights();
	IonBlasts();
	Lasers();
	Lights();
	MotLibs();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

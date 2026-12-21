// Library Delta 3 (Phobos 0.3), batch d-5c: laser trails. A unit's two
// art trails (one on the turret, house-coloured): a segment once each has
// moved its SegmentLength=, with its colour, glow, thickness, IsIntense=
// and FadeDuration=; none while cloaked without CloakVisible=; a break
// in limbo. A projectile's LaserTrail.Types= with IgnoreVertical=. Delta 2
// draws none. Delta 4 (Phobos 0.4): a soldier in a drop pod and
// DropPodOnly=. The hooks (TechnoClass::Update through Update_Techno,
// BulletClass::Update, VoxelAnimClass::Update, the destructors,
// VoxelAnimTypeClass::LoadFromINI) are checked by the code review.
// Expected values by hand.
#include "w10a_world.h"
#include "fakes.h"

#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Colour(ColorStruct const & c, int r, int g, int b)
{
	return c.R == r && c.G == g && c.B == b;
}

LaserDrawClass * Last()
{
	return LaserDrawClass::Array.Count > 0 ? LaserDrawClass::Array.Items[LaserDrawClass::Array.Count - 1] : nullptr;
}

void Clear_Lasers(int keep)
{
	while (LaserDrawClass::Array.Count > keep) {
		delete LaserDrawClass::Array.Items[LaserDrawClass::Array.Count - 1];
	}
}

void TestUnit(HouseClass & house)
{
	UnitTypeClass & bike = *new UnitTypeClass("D3TBIKE"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	char const * const image = bike.ImageFile;
	art.WriteString("D3TGREEN", "Color", "0,255,0");
	art.WriteString("D3TGREEN", "SegmentLength", "100");
	art.WriteString("D3TGREEN", "FadeDuration", "30");
	art.WriteString("D3TGREEN", "Thickness", "3");
	art.WriteString("D3TGREEN", "IsIntense", "yes");
	art.WriteString("D3TOWN", "IsHouseColor", "yes");
	art.WriteString(image, "LaserTrail0.Type", "D3TGREEN");
	art.WriteString(image, "LaserTrail1.Type", "D3TOWN");
	art.WriteString(image, "LaserTrail1.IsOnTurret", "yes");
	art.WriteString(image, "LaserTrail3.Type", "D3TGREEN"); // past the gap: not read
	CCINIClass rules;
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&bike, &rules);
	house.LaserColor = ColorStruct{200, 100, 50};
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &bike;
	unit.Owner = &house;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	CoordStruct const start{10 * 256, 10 * 256, 0};
	unit.Location = start;
	int const before = LaserDrawClass::Array.Count;
	using Library::Delta3::Update_Trails;
	Update_Trails(&unit);
	CheckIs("delta3: the first frame draws nothing", LaserDrawClass::Array.Count, before);
	unit.Location.X += 60;
	Update_Trails(&unit);
	CheckIs("delta3: under SegmentLength, nothing", LaserDrawClass::Array.Count, before);
	unit.Location.X += 60;
	Update_Trails(&unit);
	CheckIs("delta3: 120 moved, the 100 one's segment", LaserDrawClass::Array.Count, before + 1);
	LaserDrawClass const * laser = Last();
	Check("delta3: from the last point to this one", laser != nullptr && Same(laser->Source, start)
		&& Same(laser->Target, unit.Location));
	Check("delta3: Color= and its glow at half", laser != nullptr && Colour(laser->InnerColor, 0, 255, 0)
		&& Colour(laser->OuterColor, 0, 127, 0));
	Check("delta3: thickness, intense, fading", laser != nullptr && laser->IsHouseColor && laser->Thickness == 3
		&& laser->IsSupported && laser->Duration == 30 && laser->Fades);
	unit.Location.X += 20;
	Update_Trails(&unit);
	CheckIs("delta3: 140 moved, the 128 (default) one's", LaserDrawClass::Array.Count, before + 2);
	laser = Last();
	Check("delta3: the house's LaserColor, default thickness and fade", laser != nullptr
		&& Colour(laser->InnerColor, 200, 100, 50) && Colour(laser->OuterColor, 100, 50, 25) && laser->Thickness == 4
		&& laser->Duration == 64 && !laser->IsSupported);
	unit.CloakState = 2;
	unit.Location.X += 300;
	Update_Trails(&unit);
	CheckIs("delta3: cloaked, nothing drawn", LaserDrawClass::Array.Count, before + 2);
	unit.CloakState = 0;
	unit.Location.X += 110;
	Update_Trails(&unit);
	CheckIs("delta3: uncloaked, from where it was last", LaserDrawClass::Array.Count, before + 3);
	unit.InLimbo = true;
	Update_Trails(&unit);
	unit.InLimbo = false;
	unit.Location.X += 1000;
	Update_Trails(&unit);
	CheckIs("delta3: after limbo it starts again", LaserDrawClass::Array.Count, before + 3);
	Library::Delta3::Forget_Trails(&unit);
	Series(Library::Id::Delta2);
	Library::Read_Techno_Type(&bike, &rules);
	unit.Location.X += 1000;
	Update_Trails(&unit);
	unit.Location.X += 1000;
	Update_Trails(&unit);
	CheckIs("delta2: none", LaserDrawClass::Array.Count, before + 3);
	Clear_Lasers(before);
}

struct Seen : FakeUnit
{
	int Look = 0;
	int VisualCharacter(short, HouseClass *) const override
	{
		return Look;
	}
};

// Delta 4 (Phobos 0.4) CloakVisible.DetectedOnly=: a cloaked unit's trail
// only where the player detects it.
void TestDetectedOnly(HouseClass & house)
{
	UnitTypeClass & sub = *new UnitTypeClass("D4TSUB"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D4TSEEN", "CloakVisible", "yes");
	art.WriteString("D4TSEEN", "CloakVisible.DetectedOnly", "yes");
	art.WriteString("D4TSEEN", "SegmentLength", "100");
	art.WriteString(sub.ImageFile, "LaserTrail0.Type", "D4TSEEN");
	CCINIClass rules;
	Seen & unit = *new Seen; // kept
	unit.Type = &sub;
	unit.Owner = &house;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Location = CoordStruct{20 * 256, 20 * 256, 0};
	unit.CloakState = 2;
	unit.Look = 5;
	int const before = LaserDrawClass::Array.Count;
	using Library::Delta3::Update_Trails;
	auto step = [&]() {
		unit.Location.X += 150;
		Update_Trails(&unit);
	};
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&sub, &rules);
	Update_Trails(&unit);
	step();
	CheckIs("delta3: CloakVisible=, hidden: drawn (DetectedOnly= not read)", LaserDrawClass::Array.Count, before + 1);
	Library::Delta3::Forget_Trails(&unit);
	Series(Library::Id::Delta4);
	Library::Read_Techno_Type(&sub, &rules);
	Update_Trails(&unit);
	step();
	CheckIs("delta4 DetectedOnly=: hidden from the player, none", LaserDrawClass::Array.Count, before + 1);
	unit.Look = 3;
	step();
	CheckIs("delta4 DetectedOnly=: detected, drawn", LaserDrawClass::Array.Count, before + 2);
	unit.Look = 5;
	unit.CloakState = 0;
	step();
	CheckIs("delta4 DetectedOnly=: not cloaked, drawn", LaserDrawClass::Array.Count, before + 3);
	Library::Delta3::Forget_Trails(&unit);
	Library::Clear();
	Clear_Lasers(before);
}

// Delta 4 (Phobos 0.4) DropPodOnly=: a soldier falling in a drop pod draws
// only its DropPodOnly= trails, and those only then.
void TestDropPodOnly(HouseClass & house)
{
	InfantryTypeClass & trooper = *new InfantryTypeClass("D4TPOD"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D4TPODONLY", "DropPodOnly", "yes");
	art.WriteString("D4TPODONLY", "SegmentLength", "100");
	art.WriteString("D4TPLAIN", "SegmentLength", "100");
	art.WriteString(trooper.ImageFile, "LaserTrail0.Type", "D4TPODONLY");
	art.WriteString(trooper.ImageFile, "LaserTrail1.Type", "D4TPLAIN");
	CCINIClass rules;
	FakeInfantry & soldier = *new FakeInfantry; // kept
	soldier.Type = &trooper;
	soldier.Owner = &house;
	soldier.IsOnMap = true;
	soldier.InLimbo = false;
	soldier.Location = CoordStruct{20 * 256, 20 * 256, 900};
	int const before = LaserDrawClass::Array.Count;
	using Library::Delta3::Update_Trails;
	auto step = [&](bool falling) {
		if (falling) {
			// The pod's frame: its trailer asked (frame 7, no trailer made).
			Library::Delta4::Pod_Trailer(&soldier, soldier.Location);
		}
		soldier.Location.X += 150;
		Update_Trails(&soldier);
		return LaserDrawClass::Array.Count;
	};
	Unsorted::CurrentFrame = 7;
	Series(Library::Id::Delta3);
	Library::Read_Techno_Type(&trooper, &rules);
	Update_Trails(&soldier);
	CheckIs("delta3: falling, both drawn (DropPodOnly= not read)", step(true), before + 2);
	Library::Delta3::Forget_Trails(&soldier);
	Series(Library::Id::Delta4);
	Library::Read_Techno_Type(&trooper, &rules);
	Update_Trails(&soldier);
	CheckIs("delta4: falling, only the DropPodOnly= one", step(true), before + 3);
	Unsorted::CurrentFrame = 8;
	CheckIs("delta4: the next frame still falling", step(false), before + 4);
	Unsorted::CurrentFrame = 10;
	CheckIs("delta4: landed, only the other one", step(false), before + 5);
	Check("delta4: the other one's segment", Last() != nullptr && Last()->Source.X == 20 * 256 + 450);
	Library::Delta3::Forget_Trails(&soldier);
	Library::Clear();
	Unsorted::CurrentFrame = 0;
	Clear_Lasers(before);
}

void TestProjectile()
{
	BulletTypeClass & rocket = *new BulletTypeClass("D3TROCKET"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D3TUP", "SegmentLength", "50");
	art.WriteString("D3TUP", "IgnoreVertical", "yes");
	art.WriteString(rocket.ImageFile, "LaserTrail.Types", "D3TUP, none");
	CCINIClass rules;
	Series(Library::Id::Delta3);
	Library::Read_Bullet_Type(&rocket, &rules);
	TypedFakeBullet bullet;
	bullet.Type = &rocket;
	bullet.IsOnMap = true;
	bullet.InLimbo = false;
	bullet.Location = CoordStruct{10 * 256, 10 * 256, 0};
	int const before = LaserDrawClass::Array.Count;
	using Library::Delta3::Update_Trails;
	Update_Trails(&bullet);
	bullet.Location.Z += 100;
	Update_Trails(&bullet);
	CheckIs("delta3: IgnoreVertical, straight up draws nothing", LaserDrawClass::Array.Count, before);
	bullet.Location.X += 60;
	Update_Trails(&bullet);
	CheckIs("delta3: across, a segment", LaserDrawClass::Array.Count, before + 1);
	Check("delta3: from the top of the climb", Last() != nullptr && Last()->Source.Z == 100 && Last()->Source.X == 10 * 256);
	Library::Delta3::Forget_Trails(&bullet);
	Clear_Lasers(before);
	bullet.Type = nullptr;
	Library::Clear();
}

} // namespace

// Phobos 0.5 (Delta 6): a foot's trails follow its move (FootClass::
// Update after the locomotor), no longer TechnoClass::Update's a frame
// behind.
void TestAfterMove(HouseClass & house)
{
	UnitTypeClass & cart = *new UnitTypeClass("D6TCART"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D6TLINE", "SegmentLength", "100");
	art.WriteString(cart.ImageFile, "LaserTrail0.Type", "D6TLINE");
	CCINIClass rules;
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &cart;
	unit.Owner = &house;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	auto const run = [&](Library::Id id) {
		Series(id);
		Library::Read_Techno_Type(&cart, &rules);
		unit.Location = CoordStruct{30 * 256, 30 * 256, 0};
		int const before = LaserDrawClass::Array.Count;
		for (int frame = 0; frame < 3; ++frame) {
			Library::Delta3::Update_Techno(&unit);
			Library::Delta3::Update_Foot_Trails(&unit);
			unit.Location.X += 150;
		}
		return LaserDrawClass::Array.Count - before;
	};
	CheckIs("delta5: from TechnoClass::Update", run(Library::Id::Delta5), 2);
	CheckIs("delta6: from FootClass::Update, once a frame", run(Library::Id::Delta6), 2);
	Series(Library::Id::Delta6);
	unit.Location = CoordStruct{30 * 256, 30 * 256, 0};
	int const before = LaserDrawClass::Array.Count;
	Library::Delta3::Update_Techno(&unit);
	unit.Location.X += 150;
	Library::Delta3::Update_Techno(&unit);
	CheckIs("delta6: TechnoClass::Update leaves a foot's trails", LaserDrawClass::Array.Count - before, 0);
	Library::Clear();
}

// Delta 6 (Phobos 0.5): RA2MD.INI [Phobos] HideLaserTrailEffects= hides the
// trails, except a type's IsHideable=no.
void TestHidden(HouseClass & house)
{
	UnitTypeClass & van = *new UnitTypeClass("D6THVAN"); // kept
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D6THIDE", "SegmentLength", "100");
	art.WriteString("D6TKEEP", "SegmentLength", "100");
	art.WriteString("D6TKEEP", "IsHideable", "no");
	art.WriteString(van.ImageFile, "LaserTrail0.Type", "D6THIDE");
	art.WriteString(van.ImageFile, "LaserTrail1.Type", "D6TKEEP");
	CCINIClass rules;
	FakeUnit & unit = *new FakeUnit; // kept
	unit.Type = &van;
	unit.Owner = &house;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	auto const run = [&](Library::Id id) {
		Series(id);
		Library::Read_General(&rules);
		Library::Read_Techno_Type(&van, &rules);
		unit.Location = CoordStruct{40 * 256, 40 * 256, 0};
		int const before = LaserDrawClass::Array.Count;
		for (int frame = 0; frame < 3; ++frame) {
			Library::Delta3::Update_Trails(&unit);
			unit.Location.X += 150;
		}
		return LaserDrawClass::Array.Count - before;
	};
	CheckIs("delta6 not hidden: both trails, twice", run(Library::Id::Delta6), 4);
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "HideLaserTrailEffects", true);
	CheckIs("delta5 HideLaserTrailEffects=yes: both", run(Library::Id::Delta5), 4);
	CheckIs("delta6 HideLaserTrailEffects=yes: only IsHideable=no", run(Library::Id::Delta6), 2);
	CCINIClass::INI_RA2MD.WriteBool("Phobos", "HideLaserTrailEffects", false);
	Library::Clear();
}

int main()
{
	static World world;
	world.Reset();
	HouseClass & house = *new HouseClass; // kept
	house.ArrayIndex = 0;
	TestUnit(house);
	TestDetectedOnly(house);
	TestDropPodOnly(house);
	TestProjectile();
	TestAfterMove(house);
	TestHidden(house);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

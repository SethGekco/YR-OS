// ObjectClass::Update (wave 14a), run by its qualified name on the wave 10a
// ground: the type asked for its ambient sound out of limbo, the fall by
// FallRate (marked up and down on the map), the landing (height 0,
// UpdatePosition 2, the parachute's loops ended), the speed gathered under
// a parachute and without, the layer resubmitted, a landed bomb's C4
// damage, and a burning infantry animation that lands (and splashes into
// water). The object's slots are recorded by a test vehicle. Expected
// values by hand from the disassembly.
// VERIFIES 0x5F3E70
#include "w12n_common.h"

#include "display/displayclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose slots Update calls record what they were asked: L the
// layer (answered from Layers in turn, the last one repeated), u / d the
// marks, h the height (over Ground), s the height set, pN UpdatePosition,
// t the type, r the damage.
struct Faller : FakeUnit
{
	mutable std::string Log;
	mutable std::vector<Layer> Layers{Layer::Ground};
	mutable std::size_t Asked = 0;
	int Ground = 0;
	ObjectTypeClass * TypeAnswer = nullptr;
	int Damage = 0;
	int Distance = -1;
	WarheadTypeClass * Warhead = nullptr;
	ObjectClass * Attacker = reinterpret_cast<ObjectClass *>(1);
	bool Ignore = false;
	bool Prevent = false;
	HouseClass * House = reinterpret_cast<HouseClass *>(1);

	Layer InWhichLayer() const override
	{
		Log += 'L';
		Layer const layer = Layers[Asked < Layers.size() ? Asked : Layers.size() - 1];
		++Asked;
		return layer;
	}
	bool Mark(MarkType mark) override
	{
		Log += mark == MarkType::Up ? 'u' : mark == MarkType::Down ? 'd' : '?';
		return true;
	}
	int GetHeight() const override
	{
		Log += 'h';
		return Location.Z - Ground;
	}
	void SetHeight(int height) override
	{
		Log += 's';
		Location.Z = Ground + height;
	}
	void UpdatePosition(int how) override
	{
		Log += 'p';
		Log += static_cast<char>('0' + how);
	}
	ObjectTypeClass * GetType() const override
	{
		Log += 't';
		return TypeAnswer;
	}
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		Log += 'r';
		Damage = *damage;
		Distance = distance;
		Warhead = warhead;
		Attacker = attacker;
		Ignore = ignoreDefenses;
		Prevent = preventPassengerEscape;
		House = attackingHouse;
		return DamageState::Unaffected;
	}
};

void Ready(Faller & f)
{
	f.Log.clear();
	f.Asked = 0;
	f.Layers = {Layer::Ground};
	f.InLimbo = false;
	f.IsOnMap = false;
	f.IsFallingDown = false;
	f.HasParachute = false;
	f.Parachute = nullptr;
	f.IsABomb = false;
	f.FallRate = 0;
	f.CustomSound = -1;
	f.LastLayer = Layer::None;
	f.Location = Centre(5, 5, 0);
}

void TestSounds()
{
	Faller f;
	Ready(f);
	f.InLimbo = true;
	f.ObjectClass::Update();
	Check("in limbo, not falling: nothing", f.Log.empty());
	f.InLimbo = false;
	f.ObjectClass::Update();
	Check("no type: asked once", f.Log == "t");
	static UnitTypeClass unitType;
	ObjectTypeClass * const type = &unitType;
	type->AmbientSound = -1;
	f.TypeAnswer = type;
	f.Log.clear();
	f.ObjectClass::Update();
	Check("a type without an ambient sound: asked twice", f.Log == "tt");
	type->AmbientSound = 0;
}

void TestFall()
{
	world->Rules.ParachuteMaxFallRate = -3;
	world->Rules.NoParachuteMaxFallRate = -100;
	Faller f;

	// Under a parachute on the map: marked up, moved, marked down; one
	// lepton faster, no faster than the rules' -3.
	Ready(f);
	f.IsOnMap = true;
	f.IsFallingDown = true;
	f.HasParachute = true;
	f.Location.Z = 1000;
	f.FallRate = -2;
	f.ObjectClass::Update();
	Check("parachute: the slots in order", f.Log == "tLudhL");
	Check("parachute: fallen 2, now -3", f.Location.Z == 998 && f.FallRate == -3 && f.IsFallingDown);
	f.Log.clear();
	f.ObjectClass::Update();
	Check("parachute: -3 is the limit", f.Location.Z == 995 && f.FallRate == -3);

	// Without a parachute, off the map: no marks; 1.4 faster, truncated.
	Ready(f);
	f.IsFallingDown = true;
	f.Location.Z = 1000;
	f.FallRate = -2;
	f.ObjectClass::Update();
	Check("free fall: no marks off the map", f.Log == "tLhL");
	Check("free fall: -2 - 1.4 truncates to -3", f.Location.Z == 998 && f.FallRate == -3);
	f.FallRate = 0;
	f.ObjectClass::Update();
	Check("free fall: 0 - 1.4 truncates to -1", f.FallRate == -1);
	f.FallRate = 3;
	f.ObjectClass::Update();
	Check("free fall: rising, 3 - 1.4 truncates to 1", f.FallRate == 1);
	f.FallRate = -99;
	f.Location.Z = 100000;
	f.ObjectClass::Update();
	Check("free fall: -100.4 truncates to the limit -100", f.FallRate == -100);
	f.ObjectClass::Update();
	Check("free fall: the limit holds", f.FallRate == -100);

	// The layer changes during the fall: resubmitted (Submit asks again).
	Ready(f);
	f.IsFallingDown = true;
	f.Location.Z = 1000;
	f.Layers = {Layer::Air, Layer::Ground};
	f.ObjectClass::Update();
	Check("new layer: submitted", f.Log == "tLhLL" && f.LastLayer == Layer::Ground);
	DisplayClass::Instance.Remove(&f);
}

void TestLanding()
{
	world->Rules.ParachuteMaxFallRate = -3;
	static WarheadTypeClass c4;
	world->Rules.C4Warhead = &c4;
	Faller f;

	// A parachuted bomb lands: height 0, UpdatePosition(2), the
	// parachute's loops ended, then the rate, then its health as damage.
	Ready(f);
	f.IsFallingDown = true;
	f.HasParachute = true;
	f.IsABomb = true;
	f.Health = 37;
	f.Location.Z = 2;
	f.FallRate = -3;
	{
		int const anims = AnimClass::Array.Count;
		int const destroyed = DestroyedObjects.Count;
		AnimClass * const chute = new AnimClass(nullptr, Centre(5, 5), 0, 1, 0x600u, 0, false);
		chute->RemainingIterations = 9;
		f.Parachute = chute;
		f.ObjectClass::Update();
		Check("landing: the slots in order", f.Log == "tLhsp2Lr");
		Check("landing: on the ground, no longer falling", f.Location.Z == 0 && !f.IsFallingDown);
		Check("landing: the parachute's loops ended", chute->RemainingIterations == 0);
		Check("landing: the rate still gathers", f.FallRate == -3);
		Check("landing: the bomb's damage", f.Damage == 37 && f.Distance == 0 && f.Warhead == &c4
			&& f.Attacker == nullptr && f.Ignore && f.Prevent && f.House == nullptr);
		f.Parachute = nullptr;
		while (AnimClass::Array.Count > anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			delete anim;
		}
		DestroyedObjects.Count = destroyed;
	}

	// No health: no damage.
	Ready(f);
	f.IsFallingDown = true;
	f.IsABomb = true;
	f.Health = 0;
	f.Location.Z = 1;
	f.FallRate = -3;
	f.ObjectClass::Update();
	Check("no health: no damage", f.Log == "tLhsp2L");

	// Landing in limbo: the display forgets it and nothing more happens
	// (not the rate, not the damage).
	Ready(f);
	f.InLimbo = true;
	f.IsFallingDown = true;
	f.IsABomb = true;
	f.Health = 37;
	f.Location.Z = 1;
	f.FallRate = -3;
	f.LastLayer = Layer::Ground;
	f.ObjectClass::Update();
	Check("limbo: landed, then removed", f.Log == "Lhsp2" && f.LastLayer == Layer::None && f.FallRate == -3);
	// Still falling in limbo: removed too.
	Ready(f);
	f.InLimbo = true;
	f.IsFallingDown = true;
	f.Location.Z = 500;
	f.FallRate = -3;
	f.ObjectClass::Update();
	Check("limbo, falling: removed, the rate left", f.Log == "Lh" && f.FallRate == -3 && f.Location.Z == 497);
	world->Rules.C4Warhead = nullptr;
}

void TestFlamingGuy()
{
	world->Reset();
	static AnimTypeClass guy;
	static AnimTypeClass splash;
	guy.IsFlamingGuy = true;
	guy.RunningFrames = 4;
	guy.End = 10;
	splash.End = 10;
	world->Rules.SplashList.AddItem(&splash);
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;
	Unsorted::CurrentFrame = 700;

	CoordStruct const where = Centre(5, 5, 1);
	AnimClass * const anim = new AnimClass(&guy, where, 0, 1, 0x600u, 0, false);
	world->At(5, 5).Land = LandType::Water;
	anim->InLimbo = false; // landing in limbo ends the update early
	anim->IsFallingDown = true;
	anim->FallRate = -5;
	anim->Location = where;
	int const before = AnimClass::Array.Count;
	anim->ObjectClass::Update();
	Check("flaming guy: landed", !anim->IsFallingDown);
	Check("flaming guy: runs on", anim->FlamingGuyExpire && anim->Animation.Value == 33
		&& anim->Animation.Timer.StartTime == 700 && anim->Animation.Timer.TimeLeft == 1 && anim->Animation.Rate == 1);
	// (The game is not running: the splash stays in limbo, where it was
	// put is not kept.)
	Check("flaming guy: a splash in water", AnimClass::Array.Count == before + 1
		&& AnimClass::Array.Items[before]->Type == &splash);

	// On land: no splash.
	world->At(5, 5).Land = LandType::Clear;
	anim->IsFallingDown = true;
	anim->FallRate = -5;
	anim->Location = where;
	anim->FlamingGuyExpire = false;
	int const again = AnimClass::Array.Count;
	anim->ObjectClass::Update();
	Check("flaming guy on land: runs on, no splash", anim->FlamingGuyExpire && AnimClass::Array.Count == again);

	// Not a flaming guy: nothing of it.
	guy.IsFlamingGuy = false;
	anim->IsFallingDown = true;
	anim->FallRate = -5;
	anim->Location = where;
	anim->FlamingGuyExpire = false;
	anim->Animation.Value = 2;
	anim->ObjectClass::Update();
	Check("plain anim: lands only", !anim->IsFallingDown && !anim->FlamingGuyExpire && anim->Animation.Value == 2);

	while (AnimClass::Array.Count > anims) {
		AnimClass * const each = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		--AnimClass::Array.Count;
		DisplayClass::Instance.Remove(each);
		delete each;
	}
	DestroyedObjects.Count = destroyed;
	world->Rules.SplashList.Clear();
	Unsorted::CurrentFrame = 0;
	world->Reset();
}

} // namespace

int main()
{
	static World w;
	world = &w;
	TestSounds();
	TestFall();
	TestLanding();
	TestFlamingGuy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

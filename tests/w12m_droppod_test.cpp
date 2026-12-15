// The drop pod's fall and its first order (wave 12b, middle range).
// VERIFIES 0x4B5B70 (DropPodLocomotionClass::Process, slot 16)
// VERIFIES 0x4B6040 (DropPodLocomotionClass::Move_To, slot 17)
//
// Expected values by hand from the disassembly. The rules' DropPodHeight,
// DropPodSpeed and DropPodAngle are read from the rules (+0x5A8, +0x5AC,
// +0x5B0); the constructor's values (1500, 40, pi/2) are in force except
// in one case with another speed; the game's own trig tables give
// cos(pi/2) = 1.2246e-16 and tan(pi/2) = 1.633e16, so with the truncating
// x87 a step "back along X" is one lepton toward minus (1000 - 7.6e-15 is
// 999.999..., truncated 999) and "forward" none (1000 + tiny is 1000). The
// object the pod carries records the slots it is asked through. The world
// is the wave 10a one (16 x 16 cells, the usable ones around 5, 5); the
// animations are real, of types lent to the rules. LIBRARY Delta4
// (Phobos 0.4): the DropPod.* keys of the object's type.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "locomotion/droppodlocomotionclass.h"
#include "object/pointerexpirednotification.h"
#include "trigger/destroyedobjects.h"
#include "types/weapontypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// The TechnoClass constructor appends to TechnoClass::Array: dropped again.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// The animations made since, taken out of AnimClass::Array (and freed when
// nothing freed them).
struct Anims
{
	int Start = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	int Made() const { return AnimClass::Array.Count - Start; }
	AnimClass * At(int index) const { return AnimClass::Array.Items[Start + index]; }
	~Anims()
	{
		while (AnimClass::Array.Count > Start) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimTypeClass * typeItems[5];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[5];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 1;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

// The five animation types, lent to AnimTypeClass's array and the rules.
struct Types
{
	Types(RulesClass & rules)
		: Puff(Named(0, "PUFF")), PodIn(Named(1, "PODIN")), PodOut(Named(2, "PODOUT")), Entry(Named(3, "ENTRY")),
		  Smoke(Named(4, "SMOKEY")), Rules(rules), OldItems(AnimTypeClass::ArrayItems), OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 5;
		Pods[0] = &PodIn;
		Pods[1] = &PodOut;
		OldPods = rules.DropPod.Items;
		OldPodCount = rules.DropPod.Count;
		rules.DropPod.Items = Pods;
		rules.DropPod.Count = 2;
		rules.DropPodPuff = &Puff;
		rules.AtmosphereEntry = &Entry;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
		Rules.DropPod.Items = OldPods;
		Rules.DropPod.Count = OldPodCount;
		Rules.DropPodPuff = nullptr;
		Rules.AtmosphereEntry = nullptr;
	}
	AnimTypeClass & Puff;
	AnimTypeClass & PodIn;
	AnimTypeClass & PodOut;
	AnimTypeClass & Entry;
	AnimTypeClass & Smoke;
	AnimTypeClass * Pods[2];
	RulesClass & Rules;
	AnimTypeClass ** OldItems;
	int OldCount;
	AnimTypeClass ** OldPods;
	int OldPodCount;
};

// The object a pod carries: its slots recorded, its height answered.
class Cargo : public FakeUnit
{
public:
	int GetHeight() const override
	{
		int const answer = Heights[HeightCalls < 1 ? 0 : 1];
		++HeightCalls;
		return answer;
	}
	void SetLocation(CoordStruct const & coords) override
	{
		Log += "loc ";
		Placed.push_back(coords);
		Location = coords;
	}
	void SetHeight(int height) override { Log += "height" + std::to_string(height) + " "; }
	bool Limbo() override
	{
		Log += "limbo ";
		return true;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		Log += "unlimbo ";
		Put.push_back(coords);
		Facings.push_back(static_cast<int>(facing));
		return UnlimboAnswer;
	}
	bool Mark(MarkType mark) override
	{
		Log += "mark" + std::to_string(static_cast<int>(mark)) + " ";
		return true;
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Log += std::string("idle") + (initial ? "1" : "0") + (unused ? "1" : "0") + " ";
		return false;
	}
	bool NextMission() override
	{
		Log += "next ";
		return true;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		Log += std::string("scatter") + (Same(coords, CoordStruct{0, 0, 0}) ? "0" : "?") + (ignoreMission ? "1" : "0")
			+ (ignoreDestination ? "1" : "0") + " ";
	}
	int Heights[2] = {0, 0};
	mutable int HeightCalls = 0;
	bool UnlimboAnswer = true;
	std::string Log;
	std::vector<CoordStruct> Placed;
	std::vector<CoordStruct> Put;
	std::vector<int> Facings;
};

// A pod on the heap, as the game makes them: one reference (the cargo's),
// and a flag set when it is freed.
class Pod : public DropPodLocomotionClass
{
public:
	explicit Pod(bool * gone) : Gone(gone) {}
	~Pod() override { *Gone = true; }
	bool * Gone;
};

struct Rig
{
	Rig()
	{
		Type.ArrayIndex = 3;
		House.Type = &Type;
		House.ArrayIndex = 0;
		Unit.Owner = &House;
		Loco = new Pod(&Gone);
		Loco->AddRef();
		Loco->Owner = &Unit;
		Loco->LinkedTo = &Unit;
		Unit.Locomotor = Loco;
	}
	~Rig()
	{
		if (!Gone) {
			Unit.Locomotor = nullptr;
			delete Loco;
		}
		Unit.Locomotor = nullptr;
	}
	TechnoArrayGuard Guard;
	HouseTypeClass Type;
	HouseClass House;
	Cargo Unit;
	bool Gone = false;
	Pod * Loco = nullptr;
};

bool NextDrawsMatch(Randomizer copy, Randomizer & live)
{
	return copy.Random() == live.Random();
}

// --- 0x4B6040 ---------------------------------------------------------------

void TestMoveTo(World & world)
{
	Types types(world.Rules);
	{
		Anims anims;
		Rig rig;
		// Inside the usable area: 1500 up, the same X (forward by nothing).
		rig.Loco->Move_To(CoordStruct{5 * 256 + 100, 5 * 256 + 50, 777});
		CoordStruct const start{5 * 256 + 100, 5 * 256 + 50, 1500};
		Check("move: the destination, on the ground", Same(rig.Loco->DestinationCoords, CoordStruct{1380, 1330, 0})
			&& !rig.Loco->OutOfMap);
		Check("move: placed twice, put once facing 0x80", rig.Unit.Placed.size() == 2 && Same(rig.Unit.Placed[0], start)
			&& Same(rig.Unit.Placed[1], start) && rig.Unit.Put.size() == 1 && Same(rig.Unit.Put[0], start)
			&& rig.Unit.Facings[0] == 0x80);
		Check("move: facing south", rig.Unit.PrimaryFacing.Current().Raw == 0x8000);
		Check("move: the entry animation there", anims.Made() == 1 && anims.At(0)->Type == &types.Entry
			&& Same(anims.At(0)->Location, start));
		// Only the first destination counts.
		rig.Loco->Move_To(CoordStruct{6 * 256, 6 * 256, 0});
		Check("move: a second order does nothing", Same(rig.Loco->DestinationCoords, CoordStruct{1380, 1330, 0})
			&& rig.Unit.Placed.size() == 2 && anims.Made() == 1);
	}
	{
		Anims anims;
		Rig rig;
		// Cell 0, 0 is outside the usable area: back by one lepton, and the
		// object cannot be put there (asked twice, no animation).
		rig.Unit.UnlimboAnswer = false;
		rig.Loco->Move_To(CoordStruct{10, 20, 0});
		CoordStruct const start{9, 20, 1500};
		Check("move: outside the map", rig.Loco->OutOfMap && Same(rig.Loco->DestinationCoords, CoordStruct{10, 20, 0}));
		Check("move: refused, asked again", rig.Unit.Placed.size() == 1 && Same(rig.Unit.Placed[0], start)
			&& rig.Unit.Put.size() == 2 && Same(rig.Unit.Put[1], start) && rig.Unit.Facings[1] == 0x80 && anims.Made() == 0);
	}
}

// --- 0x4B5B70 ---------------------------------------------------------------

void TestFall(World & world)
{
	Types types(world.Rules);
	{
		Anims anims;
		Rig rig;
		Unsorted::CurrentFrame = 101;
		// A tenth of 600 plus 2: 62 down, a lepton back along X.
		rig.Unit.Location = CoordStruct{1000, 2000, 900};
		rig.Unit.Heights[0] = 600;
		rig.Unit.Heights[1] = 600;
		Check("fall: true", rig.Loco->Process());
		Check("fall: 62 down", rig.Unit.Placed.size() == 1 && Same(rig.Unit.Placed[0], CoordStruct{999, 2000, 838})
			&& rig.Unit.HeightCalls == 2 && anims.Made() == 0 && !rig.Gone);
		// From outside the map: forward by nothing.
		rig.Loco->OutOfMap = true;
		rig.Unit.Location = CoordStruct{1000, 2000, 900};
		rig.Unit.HeightCalls = 0;
		rig.Loco->Process();
		Check("fall: from outside", Same(rig.Unit.Placed.back(), CoordStruct{1000, 2000, 838}));
		rig.Loco->OutOfMap = false;
		// At least DropPodSpeed (40).
		rig.Unit.Location = CoordStruct{1000, 2000, 900};
		rig.Unit.HeightCalls = 0;
		rig.Unit.Heights[0] = 100;
		rig.Loco->Process();
		Check("fall: at least 40", Same(rig.Unit.Placed.back(), CoordStruct{999, 2000, 860}));
		rig.Unit.Location = CoordStruct{1000, 2000, 900};
		rig.Unit.HeightCalls = 0;
		rig.Unit.Heights[0] = -395; // -39 + 2, toward zero
		rig.Loco->Process();
		Check("fall: a negative height", Same(rig.Unit.Placed.back(), CoordStruct{999, 2000, 860}));
		// DropPodSpeed is the rules' (+0x5AC): 70 here.
		world.Rules.DropPodSpeed = 70;
		rig.Unit.Location = CoordStruct{1000, 2000, 900};
		rig.Unit.HeightCalls = 0;
		rig.Unit.Heights[0] = 100;
		rig.Loco->Process();
		world.Rules.DropPodSpeed = 40;
		Check("fall: at least the rules' DropPodSpeed (70)", Same(rig.Unit.Placed.back(), CoordStruct{999, 2000, 830}));
	}

	// With a weapon: smoke where it was every sixth frame; every third
	// frame the ground near the destination is hit unless a friend is
	// nearest there.
	{
		WeaponTypeClass weapon;
		int sounds[1] = {7};
		weapon.Damage = 30;
		weapon.Report.Items = sounds;
		weapon.Report.Count = 1;
		world.Rules.DropPodWeapon = &weapon;
		Anims anims;
		Rig rig;
		rig.Loco->DestinationCoords = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		rig.Unit.Heights[0] = 600;
		rig.Unit.Heights[1] = 600;
		auto fall = [&](int frame) {
			Unsorted::CurrentFrame = frame;
			rig.Unit.Location = CoordStruct{1200, 1300, 900};
			rig.Unit.HeightCalls = 0;
			rig.Loco->Process();
		};
		Randomizer const scenario = world.Scenario.Random;
		Randomizer const global = Randomizer::Global;
		fall(101);
		Check("weapon: frame 101, nothing", anims.Made() == 0 && NextDrawsMatch(scenario, world.Scenario.Random)
			&& NextDrawsMatch(global, Randomizer::Global));
		// Frame 105: hit (one draw for the spot, one for the sound); the
		// warhead is none, so the damage and its animation type are none.
		Randomizer scenario2 = world.Scenario.Random;
		Randomizer global2 = Randomizer::Global;
		fall(105);
		scenario2.Random();
		global2.Random();
		Check("weapon: frame 105, the ground hit", anims.Made() == 1 && anims.At(0)->Type == nullptr
			&& NextDrawsMatch(scenario2, world.Scenario.Random) && NextDrawsMatch(global2, Randomizer::Global));
		// Frame 102: smoke where it was, and a hit.
		fall(102);
		Check("weapon: frame 102, smoke where it was", anims.Made() == 3 && anims.At(1)->Type == &types.Smoke
			&& Same(anims.At(1)->Location, CoordStruct{1200, 1300, 900}) && anims.At(2)->Type == nullptr);
		// A friend nearest the destination: no hit.
		FakeUnit friendUnit;
		friendUnit.Owner = &rig.House;
		CellClass & cell = world.At(5, 5);
		cell.FirstObject = &friendUnit;
		Randomizer scenario3 = world.Scenario.Random;
		Randomizer global3 = Randomizer::Global;
		fall(105);
		Check("weapon: a friend there", anims.Made() == 3 && NextDrawsMatch(scenario3, world.Scenario.Random)
			&& NextDrawsMatch(global3, Randomizer::Global));
		cell.FirstObject = nullptr;
		// No sounds: the spot is still drawn, the sound is not.
		weapon.Report.Count = 0;
		Randomizer scenario4 = world.Scenario.Random;
		Randomizer global4 = Randomizer::Global;
		fall(105);
		scenario4.Random();
		Check("weapon: no sounds", anims.Made() == 4 && NextDrawsMatch(scenario4, world.Scenario.Random)
			&& NextDrawsMatch(global4, Randomizer::Global));
		weapon.Report.Items = nullptr;
		world.Rules.DropPodWeapon = nullptr;
	}
}

void TestLanding(World & world)
{
	Types types(world.Rules);
	Unsorted::CurrentFrame = 101;
	{
		// Down: the locomotor underneath takes over, the pod goes.
		Anims anims;
		Rig rig;
		FakeDrive under;
		under.RefCount = 1;
		rig.Loco->Piggybackee = &under;
		CoordStruct const landed{5 * 256 + 10, 5 * 256 + 20, 30};
		rig.Unit.Location = landed;
		Check("land: true", rig.Loco->Process());
		Check("land: in order", rig.Unit.Log == "height0 limbo unlimbo mark1 height0 idle01 next scatter000 ");
		Check("land: put down where it was, facing 0", rig.Unit.Put.size() == 1 && Same(rig.Unit.Put[0], landed)
			&& rig.Unit.Facings[0] == 0 && rig.Unit.Placed.empty());
		Check("land: the locomotor underneath", rig.Unit.Locomotor == &under && under.RefCount == 1 && rig.Gone);
		Check("land: the puff and the pod", anims.Made() == 2 && anims.At(0)->Type == &types.Puff
			&& anims.At(1)->Type == &types.PodIn && Same(anims.At(0)->Location, landed) && Same(anims.At(1)->Location, landed));
		rig.Unit.Locomotor = nullptr;
	}
	{
		// From outside the map: the other pod.
		Anims anims;
		Rig rig;
		rig.Loco->OutOfMap = true;
		rig.Unit.Location = CoordStruct{5 * 256, 5 * 256, 0};
		rig.Loco->Process();
		Check("land: from outside", anims.Made() == 2 && anims.At(1)->Type == &types.PodOut && rig.Gone
			&& rig.Unit.Locomotor == nullptr);
	}
	{
		// No room: it blows up (no C4Warhead here: no damage, no type).
		Anims anims;
		Rig rig;
		rig.Unit.UnlimboAnswer = false;
		rig.Unit.Location = CoordStruct{5 * 256, 5 * 256, 0};
		rig.Loco->Process();
		Check("land: no room", rig.Unit.Log == "height0 limbo unlimbo " && anims.Made() == 1 && anims.At(0)->Type == nullptr
			&& rig.Gone);
	}
}

// LIBRARY Delta4 (Phobos 0.4): a type's DropPod.* keys in place of the
// rules' for its pod.
void TestTypeKeys(World & world)
{
	Types types(world.Rules);
	UnitTypeClass & podded = *new UnitTypeClass("W12MPODDED"); // kept
	WeaponTypeClass & gun = *WeaponTypeClass::FindOrAllocate("W12MPODGUN"); // kept
	gun.Damage = 30;
	int sounds[1] = {7};
	gun.Report.Items = sounds;
	gun.Report.Count = 1;
	CCINIClass ini;
	ini.WriteString("W12MPODDED", "DropPod.Speed", "70");
	ini.WriteString("W12MPODDED", "DropPod.Height", "800");
	ini.WriteString("W12MPODDED", "DropPod.Puff", "ENTRY");
	ini.WriteString("W12MPODDED", "DropPod.GroundAnim", "PUFF, SMOKEY");
	ini.WriteString("W12MPODDED", "DropPod.AtmosphereEntry", "PODIN");
	ini.WriteString("W12MPODDED", "DropPod.Trailer", "PODOUT");
	ini.WriteString("W12MPODDED", "DropPod.Trailer.SpawnDelay", "4");
	ini.WriteString("W12MPODDED", "DropPod.Trailer.Attached", "yes");
	ini.WriteString("W12MPODDED", "DropPod.Weapon", "W12MPODGUN");
	ini.WriteString("W12MPODDED", "DropPod.Weapon.HitLandOnly", "yes");
	auto series = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(&podded, &ini);
	};
	for (Library::Id id : {Library::Id::Delta3, Library::Id::Delta4}) {
		bool const four = id == Library::Id::Delta4;
		series(id);
		{
			Anims anims;
			Rig rig;
			rig.Unit.Type = &podded;
			rig.Loco->Move_To(CoordStruct{5 * 256 + 100, 5 * 256 + 50, 0});
			Check(four ? "delta4 move: 800 up, its entry" : "delta3 move: 1500 up, the rules' entry",
				rig.Unit.Put.size() == 1 && rig.Unit.Put[0].Z == (four ? 800 : 1500) && anims.Made() == 1
					&& anims.At(0)->Type == (four ? &types.PodIn : &types.Entry));
			rig.Unit.Type = nullptr;
		}
		{
			Anims anims;
			Rig rig;
			rig.Unit.Type = &podded;
			rig.Unit.Heights[0] = 100;
			rig.Unit.Heights[1] = 100;
			rig.Unit.Location = CoordStruct{1000, 2000, 900};
			Unsorted::CurrentFrame = 104;
			rig.Loco->Process();
			Check(four ? "delta4 fall: at least 70" : "delta3 fall: at least 40",
				Same(rig.Unit.Placed.back(), CoordStruct{999, 2000, four ? 830 : 860}));
			if (four) {
				// Attached, its location is kept from the pod's (now 999, 2000,
				// 830): where it was less that.
				Check("delta4 fall: its trailer on frame 104, where it was, with the pod", anims.Made() == 1
					&& anims.At(0)->Type == &types.PodOut && Same(anims.At(0)->Location, CoordStruct{1, 0, 70})
					&& anims.At(0)->OwnerObject == &rig.Unit);
				Check("delta4 fall: noted falling", Library::Delta4::Pod_Falling(&rig.Unit));
				rig.Unit.Location = CoordStruct{1000, 2000, 900};
				rig.Unit.HeightCalls = 0;
				Unsorted::CurrentFrame = 105;
				Randomizer const global = Randomizer::Global;
				rig.Loco->Process();
				Check("delta4 fall: frame 105, no trailer (every 4), no shot (HitLandOnly)", anims.Made() == 1
					&& NextDrawsMatch(global, Randomizer::Global));
			} else {
				Check("delta3 fall: no rules' weapon, nothing made", anims.Made() == 0);
			}
			rig.Unit.Type = nullptr;
		}
		{
			Anims anims;
			Rig rig;
			rig.Unit.Type = &podded;
			rig.Loco->DestinationCoords = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
			CoordStruct const landed{5 * 256 + 10, 5 * 256 + 20, 0};
			rig.Unit.Location = landed;
			Unsorted::CurrentFrame = 106;
			Randomizer global = Randomizer::Global;
			rig.Loco->Process();
			if (four) {
				global.Random();
				// (The warhead is none: no damage, the explosion's type none.)
				Check("delta4 land: the one shot (its report drawn), then its puff and ground animation",
					anims.Made() == 3 && anims.At(0)->Type == nullptr && anims.At(1)->Type == &types.Entry
						&& anims.At(2)->Type == &types.Puff && NextDrawsMatch(global, Randomizer::Global)
						&& Same(anims.At(1)->Location, landed));
				Check("delta4 land: no longer falling", !Library::Delta4::Pod_Falling(&rig.Unit));
			} else {
				Check("delta3 land: the rules' puff and pod", anims.Made() == 2 && anims.At(0)->Type == &types.Puff
					&& anims.At(1)->Type == &types.PodIn && NextDrawsMatch(global, Randomizer::Global));
			}
			rig.Unit.Type = nullptr;
			rig.Unit.Locomotor = nullptr;
		}
		{
			// From outside the map: the second ground animation.
			Anims anims;
			Rig rig;
			rig.Unit.Type = &podded;
			rig.Loco->OutOfMap = true;
			rig.Unit.Location = CoordStruct{5 * 256, 5 * 256, 0};
			rig.Loco->Process();
			Check(four ? "delta4 land from outside: SMOKEY" : "delta3 land from outside: the rules' second",
				anims.Made() >= 2 && anims.At(anims.Made() - 1)->Type == (four ? &types.Smoke : &types.PodOut));
			rig.Unit.Type = nullptr;
			rig.Unit.Locomotor = nullptr;
		}
	}
	gun.Report.Items = nullptr;
	gun.Report.Count = 0;

	// DropPod.AirImage=: the soldier's pod shape by its file name (".SHP"
	// added), POD.SHP otherwise; found in the mix cache here.
	int podBytes = 1;
	int ownBytes = 2;
	auto crc = [](char const * name) {
		CRCEngine engine;
		return static_cast<int>(engine(name, static_cast<int>(std::strlen(name))));
	};
	MixFileClass::CacheNode podNode{nullptr, nullptr, crc("POD.SHP"), &podBytes};
	MixFileClass::CacheNode ownNode{nullptr, nullptr, crc("W12MPOD.SHP"), &ownBytes};
	if (podNode.ID < ownNode.ID) {
		podNode.Right = &ownNode;
	} else {
		podNode.Left = &ownNode;
	}
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = &podNode;
	FakeInfantry soldier;
	InfantryTypeClass & trooper = *new InfantryTypeClass("W12MTROOPER"); // kept
	CCINIClass image;
	image.WriteString("W12MTROOPER", "DropPod.AirImage", "W12MPOD");
	soldier.Type = &trooper;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4 air image: none given, POD.SHP", Library::Delta4::Pod_Image(&soldier) == &podBytes);
	Library::Read_Techno_Type(&trooper, &image);
	Check("delta4 air image: its own", Library::Delta4::Pod_Image(&soldier) == &ownBytes);
	soldier.Type = nullptr;
	MixFileClass::CacheRoot = savedRoot;
	Library::Clear();
	Unsorted::CurrentFrame = 101;
}

} // namespace

int main()
{
	World world;
	// The animations are put on the map only while the game runs.
	Game::IsActive = true;
	TestMoveTo(world);
	TestFall(world);
	TestLanding(world);
	TestTypeKeys(world);
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}

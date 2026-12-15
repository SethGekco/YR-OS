// VERIFIES 0x74C5B0 (VeinholeMonsterClass::VeinholeMonsterClass)
// VERIFIES 0x7493B0 (VoxelAnimClass::VoxelAnimClass)
// VERIFIES 0x6E1780 (TActionClass::PlayAudioAtRandomWP)
// VERIFIES 0x6E18B0 (TActionClass::PlayAudioAtSpecificWP)
// VERIFIES 0x6E1980 (TActionClass::StopAudioAtSpecificWP)
// VERIFIES 0x6E1B90 (TActionClass::PlayTheme)
// VERIFIES 0x6E1BB0 (TActionClass::PlayEVA)
// VERIFIES 0x6E1CC0 (TActionClass::DiplayDropFlare)
// VERIFIES 0x6E2290 (TActionClass::PlayAnimAtWP)
// VERIFIES 0x6E2AA0 (TActionClass::ForceTrigger)
// VERIFIES 0x6E36E0 (TActionClass::IronCurtainAtWP)
// Expected values by hand from the pseudocode and the disassembly; random
// draws against a second generator with the same seed. Not pinned: the
// announcer's line of PlayEVA (the announcer has no stream here, so
// VoxClass::PlayIndex returns at once), the sounds' own playing (voices
// are off), and the particle system of a voxel animation.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "bounce/bounceclass.h"
#include "game/initialvalues.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "runtime/priorityqueue.h"
#include "target/targetindex.h"
#include "terrain/veinholemonsterclass.h"
#include "terraintype/terraintypeclass.h"
#include "theme/themeclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tactionclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "rules/rulesclass.h"

#include <cstdint>

using namespace W10a;

namespace
{

struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			// Off the map and out of the display layers first: nothing
			// else takes an animation out of them.
			if (!anim->InLimbo) {
				anim->Limbo();
			}
			delete anim;
		}
		DestroyedObjects.Count = Destroyed;
	}
};

AnimClass * Newest()
{
	return AnimClass::Array.Items[AnimClass::Array.Count - 1];
}

void Plain(AnimTypeClass & type)
{
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	type.MiddleFrameIndex = 5;
}

VocTrackedSound * LastTracked()
{
	AudioListNode * last = nullptr;
	for (AudioListNode * node = AudioListNode::First(&VocClass::TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		last = node;
	}
	return static_cast<VocTrackedSound *>(last);
}

int TrackedCount()
{
	int count = 0;
	for (AudioListNode * node = AudioListNode::First(&VocClass::TrackedList); node != nullptr; node = AudioListNode::Next_(node)) {
		++count;
	}
	return count;
}

// |value| mod `divisor` as the constructor computes it.
int AbsMod(int value, int divisor)
{
	return (value < 0 ? -value : value) % divisor;
}

struct Debris : VoxelAnimClass
{
	using VoxelAnimClass::VoxelAnimClass;
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

// TActionClass::Execute is real: a fired action of kind 6 naming 0x2325
// sends its trigger's own house to hunt (HouseClass::All_To_Hunt 0x501400,
// converted: with no techno of the house only its AllToHunt flag is set),
// which tells the triggers apart; one of kind 0x20 has the place of its
// cell redrawn unless that is the undefined waypoint cell. (Kind 0x25 was
// used while HouseClass::MakeAlly 0x4F9B70 was pending; it calls the
// acting house's MakeAlly unchecked, and these triggers have none.)

void TestHandlers(World & world)
{
	static TActionClass action;
	CellStruct no{};
	VocClass::VoicesEnabled = false;
	VocClass::TrackedList.InitHead();
	AudioPoolTag * const savedPool = VocClass::TrackedPool;
	VocClass::TrackedPool = AudioPoolTag::Create(16, sizeof(VocTrackedSound));
	world.Scenario.ClearWaypoints();
	world.Scenario.SetWaypoint(3, CellStruct{5, 5});
	world.Scenario.SetWaypoint(7, CellStruct{6, 5});

	// PlayAudioAtRandomWP.
	{
		action.Value = 4;
		world.Scenario.Random = Randomizer(91u);
		Randomizer twin(91u);
		int const pick = twin.RandomRanged(0, 1);
		CellStruct const cell = pick == 0 ? CellStruct{5, 5} : CellStruct{6, 5};
		Check("random waypoint: true", action.PlayAudioAtRandomWP(nullptr, nullptr, nullptr, no));
		VocTrackedSound const * const sound = LastTracked();
		Check("random waypoint: a tracked sound at the picked waypoint's middle", TrackedCount() == 1 && sound != nullptr
			&& sound->Coords.X == cell.X * 256 + 128 && sound->Coords.Y == cell.Y * 256 + 128 && sound->Coords.Z == 0
			&& sound->Flags == 0);
	}

	// PlayAudioAtSpecificWP / StopAudioAtSpecificWP.
	{
		action.Value = 6;
		action.Waypoint = 3;
		CoordStruct at;
		world.Scenario.GetWaypointCoords3D(&at, 3);
		Check("specific waypoint: true", action.PlayAudioAtSpecificWP(nullptr, nullptr, nullptr, no));
		VocTrackedSound const * sound = LastTracked();
		Check("specific waypoint: nothing there, so a tracked sound with flag 1", TrackedCount() == 2 && sound != nullptr
			&& sound->Coords.X == at.X && sound->Coords.Y == at.Y && sound->Coords.Z == at.Z && sound->Flags == 1);

		Game::IsActive = true;
		FakeBuilding building;
		building.InLimbo = false;
		world.At(5, 5).FirstObject = &building;
		building.CustomSound = -1;
		action.PlayAudioAtSpecificWP(nullptr, nullptr, nullptr, no);
		Check("specific waypoint: a building there takes the sound", building.CustomSound == 6 && TrackedCount() == 2);
		Check("stop at waypoint: true", action.StopAudioAtSpecificWP(nullptr, nullptr, nullptr, no));
		Check("stop at waypoint: the building's sound is taken away", building.CustomSound == -1 && TrackedCount() == 2);
		world.At(5, 5).FirstObject = nullptr;

		FakeTerrain tree;
		tree.InLimbo = false;
		world.At(5, 5).FirstObject = &tree;
		tree.CustomSound = -1;
		action.PlayAudioAtSpecificWP(nullptr, nullptr, nullptr, no);
		Check("specific waypoint: so does a terrain object", tree.CustomSound == 6 && TrackedCount() == 2);
		action.StopAudioAtSpecificWP(nullptr, nullptr, nullptr, no);
		Check("stop at waypoint: and loses it", tree.CustomSound == -1);
		world.At(5, 5).FirstObject = nullptr;

		action.StopAudioAtSpecificWP(nullptr, nullptr, nullptr, no);
		Check("stop at waypoint: nothing there: the tracked sounds stay listed", TrackedCount() == 2);
	}

	// PlayTheme.
	{
		bool const savedScores = ThemeClass::ScoresPresent;
		bool const savedOff = ThemeClass::MusicOff;
		AudioDeviceTag * const savedDevice = Audio::Device;
		static int device = 0;
		ThemeClass::ScoresPresent = true;
		ThemeClass::MusicOff = false;
		Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
		ThemeClass::Instance.Stream = nullptr;
		ThemeClass::Instance.QueuedTheme = 0;
		action.Value = 9;
		Check("theme: true", action.PlayTheme(nullptr, nullptr, nullptr, no));
		CheckIs("theme: Value queued on the music player", ThemeClass::Instance.QueuedTheme, 9);
		Audio::Device = savedDevice;
		ThemeClass::ScoresPresent = savedScores;
		ThemeClass::MusicOff = savedOff;
	}

	// PlayEVA.
	{
		AudioStream * const savedStream = VoxClass::Stream;
		VoxClass::Stream = nullptr;
		action.Value = 2;
		Check("EVA: true", action.PlayEVA(nullptr, nullptr, nullptr, no));
		VoxClass::Stream = savedStream;
	}

	// DiplayDropFlare / PlayAnimAtWP.
	{
		Cleanup cleanup;
		static AnimTypeClass flare;
		static AnimTypeClass other;
		Plain(flare);
		Plain(other);
		world.Rules.DropZoneAnim = &flare;
		action.Waypoint = 3;
		Check("flare: true", action.DiplayDropFlare(nullptr, nullptr, nullptr, no));
		Check("flare: one animation of the drop-zone type, inert", AnimClass::Array.Count == cleanup.Anims + 1
			&& Newest()->Type == &flare && Newest()->IsInert);
		Check("flare: at the waypoint's middle on the ground", Newest()->Location.X == 5 * 256 + 128
			&& Newest()->Location.Y == 5 * 256 + 128 && Newest()->Location.Z == 0);
		world.At(5, 5).Flags = 0x100;
		action.DiplayDropFlare(nullptr, nullptr, nullptr, no);
		Check("flare: a bridge higher on a bridge cell", AnimClass::Array.Count == cleanup.Anims + 2
			&& Newest()->Location.Z == MapClass::Instance.GetZPos(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}) + InitialValues::g_b0e6d4);
		world.At(5, 5).Flags = 0;

		static AnimTypeClass * types[2] = {&other, &flare};
		AnimTypeClass ** const savedItems = AnimTypeClass::ArrayItems;
		int const savedCount = AnimTypeClass::ArrayCount;
		AnimTypeClass::ArrayItems = types;
		AnimTypeClass::ArrayCount = 2;
		action.Waypoint = 7;
		action.Value = 0;
		Check("anim at waypoint: true", action.PlayAnimAtWP(nullptr, nullptr, nullptr, no));
		Check("anim at waypoint: type number Value, inert, at the waypoint", AnimClass::Array.Count == cleanup.Anims + 3
			&& Newest()->Type == &other && Newest()->IsInert && Newest()->Location.X == 6 * 256 + 128
			&& Newest()->Location.Y == 5 * 256 + 128);
		// LIBRARY Delta4 (Phobos 0.4): a third parameter other than 0
		// leaves it live; before Delta 4 still inert.
		action.Param3 = 1;
		Library::Select(Library::Id::Delta3);
		action.PlayAnimAtWP(nullptr, nullptr, nullptr, no);
		Check("anim at waypoint, delta3, third parameter 1: inert", Newest()->IsInert);
		Library::Select(Library::Id::Delta4);
		action.PlayAnimAtWP(nullptr, nullptr, nullptr, no);
		Check("anim at waypoint, delta4, third parameter 1: live", AnimClass::Array.Count == cleanup.Anims + 5
			&& !Newest()->IsInert);
		action.Param3 = 0;
		action.PlayAnimAtWP(nullptr, nullptr, nullptr, no);
		Check("anim at waypoint, delta4, third parameter 0: inert", Newest()->IsInert);
		Library::Clear();
		AnimTypeClass::ArrayItems = savedItems;
		AnimTypeClass::ArrayCount = savedCount;
	}

	// ForceTrigger.
	{
		static TriggerTypeClass wanted;
		static TriggerTypeClass unwanted;
		static TActionClass fired;
		wanted.FirstAction = &fired;
		unwanted.FirstAction = &fired;
		static TriggerClass a, b, c;
		a.Type = &wanted;
		b.Type = &unwanted;
		c.Type = &wanted;
		a.Enabled = b.Enabled = c.Enabled = true;
		TriggerClass * triggers[3] = {&a, &b, &c};
		LentArray<TriggerClass *> lent(TriggerClass::Array, triggers, 3);
		// Each trigger has a house of its own; the fired action sends it to
		// hunt.
		static HouseClass houseA, houseB, houseC;
		a.House = &houseA;
		b.House = &houseB;
		c.House = &houseC;
		fired.ActionKind = 6;
		fired.Value = 0x2325;
		auto hunting = [] {
			return (houseA.AllToHunt ? 1 : 0) | (houseB.AllToHunt ? 2 : 0) | (houseC.AllToHunt ? 4 : 0);
		};
		houseA.AllToHunt = houseB.AllToHunt = houseC.AllToHunt = false;
		action.TriggerType = nullptr;
		Check("force: true", action.ForceTrigger(nullptr, nullptr, nullptr, no));
		Check("force: nothing without a trigger type", hunting() == 0);
		action.TriggerType = &wanted;
		action.ForceTrigger(nullptr, nullptr, nullptr, no);
		Check("force: every trigger of the type fires its actions", hunting() == (1 | 4));
		// The cell handed on is the undefined waypoint cell: an action
		// that has the place of any other cell redrawn asks for no
		// redraw. (The object reaches no action's code.)
		fired.ActionKind = 0x20;
		int const dirtyBefore = Drawing::DirtyAreas.Count;
		action.ForceTrigger(nullptr, nullptr, nullptr, no);
		Check("force: with the undefined waypoint cell", Drawing::DirtyAreas.Count == dirtyBefore);
		fired.ActionKind = 0;
		a.House = b.House = c.House = nullptr;
		action.TriggerType = nullptr;
		// The type destructors (wave 12t) delete their chains: the static
		// action is unlinked first.
		wanted.FirstAction = nullptr;
		unwanted.FirstAction = nullptr;
	}

	// IronCurtainAtWP.
	{
		Cleanup cleanup;
		static AnimTypeClass invoke;
		Plain(invoke);
		world.Rules.IronCurtainInvokeAnim = &invoke;
		world.Rules.IronCurtainDuration = 300;
		FakeTechno here, also, beside, far;
		here.NextObject = &also;
		world.At(5, 5).FirstObject = &here;
		world.At(6, 6).FirstObject = &beside;
		world.At(7, 5).FirstObject = &far;
		action.Waypoint = 3;
		Check("curtain: true", action.IronCurtainAtWP(nullptr, nullptr, nullptr, no));
		CoordStruct middle;
		world.At(5, 5).GetCoords(&middle);
		Check("curtain: the invoke animation 5 leptons above the cell's middle", AnimClass::Array.Count == cleanup.Anims + 1
			&& Newest()->Type == &invoke && Newest()->Location.X == middle.X && Newest()->Location.Y == middle.Y
			&& Newest()->Location.Z == middle.Z + 5);
		Check("curtain: every object on the cell", here.IronCurtains == 1 && also.IronCurtains == 1
			&& here.IronCurtainTimer.TimeLeft == 300);
		Check("curtain: and on the eight around it, no further", beside.IronCurtains == 1 && far.IronCurtains == 0);
		here.NextObject = nullptr;
		world.At(5, 5).FirstObject = nullptr;
		world.At(6, 6).FirstObject = nullptr;
		world.At(7, 5).FirstObject = nullptr;
	}

	// The tracked sounds go back before the pool does.
	VocClass::TrackedList.InitHead();
	VocClass::TrackedPool = savedPool;
	world.Reset();
}

void TestVeinhole(World & world)
{
	static TerrainTypeClass holeType;
	holeType.Strength = 700;
	world.Rules.VeinholeTypeClass = &holeType;
	world.Rules.VeinholeGrowthRate = 50;
	world.Rules.MaxVeinholeGrowth = 16;
	IsometricTileTypeClass::RampBase = 100;
	Unsorted::CurrentFrame = 200;
	int const before = VeinholeMonsterClass::Array.Count;

	// A cell that is not eligible (level 0): the fields, and nothing more.
	{
		CellStruct const cell{5, 5};
		VeinholeMonsterClass monster(&cell);
		Check("ineligible: not listed, not placed", VeinholeMonsterClass::Array.Count == before && monster.InLimbo
			&& monster.Queue == nullptr && monster.Nodes == nullptr && monster.CellIndexesWithVeins == nullptr);
		Check("ineligible: the fields", monster.Position.X == 5 && monster.Position.Y == 5 && monster.MonsterFrameIdxChange == 1
			&& monster.MonsterFrameIdx == 0 && monster.AnimationUpdatePeriod == 0 && !monster.IsDead && monster.VeinCount == 0);
		Check("ineligible: the timers", monster.VeinTimer.StartTime == 200 && monster.VeinTimer.TimeLeft == 50
			&& monster.UpdateAnimationFrameTimer.StartTime == 200 && monster.UpdateAnimationFrameTimer.TimeLeft == 0
			&& monster.UpdateStateTimer.StartTime == 200 && monster.UpdateStateTimer.TimeLeft == 0);
		Check("ineligible: the ground is untouched", world.At(5, 5).Level == 0 && world.At(5, 5).SlopeIndex == 0);
	}

	// An eligible cell: flat ground two levels up.
	for (int y = 4; y <= 6; ++y) {
		for (int x = 4; x <= 6; ++x) {
			world.At(x, y).Level = 2;
			world.At(x, y).IsoTileTypeIndex = 55;
		}
	}
	{
		CellStruct const cell{5, 5};
		VeinholeMonsterClass monster(&cell);
		Check("eligible: listed", VeinholeMonsterClass::Array.Count == before + 1
			&& VeinholeMonsterClass::Array.Items[before] == &monster);
		// The crater, row by row: slopes 0B 04 0C / 03 00 01 / 0A 02 09.
		static int const slopes[3][3] = {{0x0B, 0x04, 0x0C}, {0x03, 0x00, 0x01}, {0x0A, 0x02, 0x09}};
		bool crater = true;
		for (int dy = -1; dy <= 1; ++dy) {
			for (int dx = -1; dx <= 1; ++dx) {
				CellClass const & at = world.At(5 + dx, 5 + dy);
				int const slope = slopes[dy + 1][dx + 1];
				int const tile = slope == 0 ? 0 : slope - 1 + 100;
				if (at.SlopeIndex != slope || at.IsoTileTypeIndex != tile || at.Level != 1 || at.SubTileIndex != 0) {
					crater = false;
				}
			}
		}
		Check("eligible: the crater is dug (slopes, ramp tiles, one level down)", crater);
		Check("eligible: the animation state", monster.MonsterFrameIdx == -1 && monster.MonsterFrameIdxChange == 0
			&& monster.AnimationUpdatePeriod == 4 && monster.UpdateAnimationFrameTimer.StartTime == 200
			&& monster.UpdateAnimationFrameTimer.TimeLeft == 4);
		Check("eligible: the growth data", monster.Nodes != nullptr && monster.Queue != nullptr
			&& monster.CellIndexesWithVeins != nullptr && VeinholeMonsterClass::SharedVeinMap != nullptr);
		if (monster.Queue != nullptr) {
			bool empty = monster.Queue->Nodes != nullptr;
			for (int i = 0; empty && i <= 16; ++i) {
				empty = monster.Queue->Nodes[i] == nullptr;
			}
			Check("eligible: an empty heap of the rules' capacity", monster.Queue->Count == 0 && monster.Queue->Capacity == 16
				&& empty && monster.Queue->LMost == nullptr
				&& reinterpret_cast<std::uintptr_t>(monster.Queue->RMost) == ~std::uintptr_t{0});
		}
		CoordStruct middle{5 * 256 + 128, 5 * 256 + 128, 0};
		middle.Z = MapClass::Instance.GetZPos(middle);
		Check("eligible: placed at the cell's middle with the type's strength", !monster.InLimbo
			&& monster.Location.X == middle.X && monster.Location.Y == middle.Y && monster.Location.Z == middle.Z
			&& monster.Health == 700);
		Check("eligible: entered in the target index", TargetIndex.Is_Present(monster.Fetch_ID()));
		TargetIndex.Remove_Index(monster.Fetch_ID());
		VeinholeMonsterClass::ClearVeinGrowthData();
		--VeinholeMonsterClass::Array.Count;
		monster.Limbo();
	}
	world.Reset();

	// During scenario setup every cell is eligible and nothing is dug.
	{
		Unsorted::ScenarioInit = 1;
		CellStruct const cell{6, 6};
		VeinholeMonsterClass monster(&cell);
		Check("setup: listed without the crater", VeinholeMonsterClass::Array.Count == before + 1 && world.At(6, 6).Level == 0
			&& world.At(6, 6).SlopeIndex == 0 && world.At(5, 5).SlopeIndex == 0 && monster.Queue != nullptr);
		Unsorted::ScenarioInit = 0;
		TargetIndex.Remove_Index(monster.Fetch_ID());
		VeinholeMonsterClass::ClearVeinGrowthData();
		--VeinholeMonsterClass::Array.Count;
		monster.Limbo();
	}
	IsometricTileTypeClass::RampBase = 0;
	world.Reset();
}

void TestVoxelAnim(World & world)
{
	static VoxelAnimTypeClass type;
	static HouseClass owner;
	type.Duration = 30;
	type.Elasticity = 0.5;
	type.MinAngularVelocity = 2.0;
	type.MaxAngularVelocity = 6.5;
	type.MinZVel = 2.5;
	type.MaxZVel = 5.5;
	type.MaxXYVel = 3.0;
	type.StartSound = -1;
	type.AttachedSystem = nullptr;
	CoordStruct const where{5 * 256 + 128, 5 * 256 + 100, 40};
	int const before = VoxelAnimClass::Array.Count;

	// An ordinary piece of debris.
	{
		type.IsMeteor = false;
		world.Scenario.Random = Randomizer(4711u);
		Debris debris(&type, &where, &owner);
		Randomizer twin(4711u);
		int const r0 = twin.Random();
		int const r1 = twin.Random();
		int const r2 = twin.Random();
		int const r3 = twin.Random();
		// Ranges: 2 x 3.0 = 6; 5.5 - 2.5 + 1 = 4; 6.5 - 2.0 + 1 = 5 (5.5 chopped).
		float const x = static_cast<float>(AbsMod(r3, 6) - 3.0);
		float const y = static_cast<float>(AbsMod(r2, 6) - 3.0);
		float const z = static_cast<float>(AbsMod(r1, 4) + 2.5);
		double const spin = AbsMod(r0, 5) + 2.0;
		Check("debris: listed, owned, lasting the type's time", VoxelAnimClass::Array.Count == before + 1
			&& VoxelAnimClass::Array.Items[before] == &debris && debris.OwnerHouse == &owner && debris.Type == &type
			&& debris.Duration == 30 && debris.unknown_int_100 == -1 && !debris.TimeToDie && !debris.Invisible
			&& debris.AttachedSystem == nullptr);
		Check("debris: placed where it was thrown from", !debris.InLimbo && debris.Location.X == where.X
			&& debris.Location.Y == where.Y && debris.Location.Z == where.Z);
		Check("debris: the velocity", debris.Bounce.Velocity.X == x && debris.Bounce.Velocity.Y == y && debris.Bounce.Velocity.Z == z);
		Check("debris: starts 10 leptons higher", debris.Bounce.Coords.X == static_cast<float>(where.X)
			&& debris.Bounce.Coords.Y == static_cast<float>(where.Y) && debris.Bounce.Coords.Z == static_cast<float>(where.Z + 10));
		Check("debris: elasticity, the float 1.4 as gravity, no speed limit", debris.Bounce.Elasticity == 0.5
			&& debris.Bounce.Gravity == static_cast<double>(1.4f) && debris.Bounce.MaxVelocity == 0.0);
		// The spin: the same tumble started from the same generator state.
		world.Scenario.Random = twin;
		BounceClass reference;
		Vector3D<float> const velocity{x, y, z};
		CoordStruct const start{where.X, where.Y, where.Z + 10};
		reference.Initialize(start, 0.5, static_cast<double>(1.4f), 0.0, velocity, spin);
		Check("debris: the spin", debris.Bounce.AngularVelocity.X == reference.AngularVelocity.X
			&& debris.Bounce.AngularVelocity.Y == reference.AngularVelocity.Y
			&& debris.Bounce.AngularVelocity.Z == reference.AngularVelocity.Z
			&& debris.Bounce.AngularVelocity.W == reference.AngularVelocity.W);
		debris.ObjectClass::Limbo();
	}

	// A meteor.
	{
		type.IsMeteor = true;
		type.MinZVel = -20.0;
		world.Scenario.Random = Randomizer(815u);
		Debris meteor(&type, &where, &owner);
		Randomizer twin(815u);
		int const r0 = twin.Random();
		int const r1 = twin.Random();
		int const r2 = twin.Random();
		float y = static_cast<float>(AbsMod(r0, 6) - 3.0);
		float x = static_cast<float>(AbsMod(r1, 6) - 3.0);
		if (x < -y) {
			x = -x;
			y = -y;
		}
		int const cut = r2 % 20;
		int const duration = 30 - (cut < 0 ? -cut : cut);
		Check("meteor: the velocity, never heading up and left of the diagonal", meteor.Bounce.Velocity.X == x
			&& meteor.Bounce.Velocity.Y == y && meteor.Bounce.Velocity.Z == -20.0f && x >= -y);
		CheckIs("meteor: a shortened duration", meteor.Duration, duration);
		Check("meteor: starts where it must to arrive on time", meteor.Location.X == where.X - static_cast<int>(duration * x)
			&& meteor.Location.Y == where.Y - static_cast<int>(duration * y) && meteor.Location.Z == where.Z + duration * 20);
		meteor.ObjectClass::Limbo();
	}

	// A range of 0: the remainder is 0 (a division fault in the original).
	{
		type.IsMeteor = false;
		type.MinZVel = 2.5;
		type.MaxXYVel = 0.25;
		Debris still(&type, &where, &owner);
		Check("no range: X and Y are -MaxXYVel", still.Bounce.Velocity.X == -0.25f && still.Bounce.Velocity.Y == -0.25f);
		still.ObjectClass::Limbo();
	}
	Check("destructors: the animations left the list", VoxelAnimClass::Array.Count == before);
	world.Reset();
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	World world;
	// ObjectClass::Unlimbo places nothing unless the game is active.
	Game::IsActive = true;
	TestHandlers(world);
	TestVeinhole(world);
	TestVoxelAnim(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

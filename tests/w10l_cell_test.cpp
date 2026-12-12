// CellClass: veins, bridges and lighting (wave 10b, lower range).
// VERIFIES 0x485390 (CellClass::GetVeinNeighbours)
// VERIFIES 0x485460 (CellClass::CanVeinsGrowHere)
// VERIFIES 0x486920 (CellClass::ActivateVeins)
// VERIFIES 0x485AF0 (CellClass::GrowVeins)
// VERIFIES 0x487A10 (CellClass::KillStranded)
// VERIFIES 0x47DD70 (CellClass::BlowUpBridge)
// VERIFIES 0x47E040 (CellClass::LayBridge)
// VERIFIES 0x47E470 (CellClass::LayWoodBridge)
// VERIFIES 0x484180 (CellClass::ProcessColourComponents)
// VERIFIES 0x484050 (CellClass::GetLightConvert)
// VERIFIES 0x483E30 (CellClass::InitLightConvert)
// VERIFIES 0x545000 (LightConvertClass::ResetAll)
// VERIFIES 0x487C10 (CellClass::IsGroundBuildable)
// VERIFIES 0x47BDB0 (CellClass::GetColour)
//
// Expected values by hand from the pseudocode and the disassembly. Random
// results are checked against a second generator with the same seed, the
// jitter of the bridge explosion with plain double arithmetic. The redraw
// rectangles of GrowVeins are run but not pinned (the overlay types here
// have no pictures). The tint's normalization and the game's square root
// are asked of their own (separately verified) functions.
#include "w10a_world.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "lighting/lightconvertclass.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/locomotionclass.h"
#include "game/gameoptionsclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "types/warheadtypeclass.h"

#include <cstring>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// A techno that answers slot 107 with a number of its own and has a type.
template<class Base>
class Victim : public Base
{
public:
	using Base::Base;
	TechnoTypeClass * GetTechnoType() const override { return TechnoType; }
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		LastAskedCell = destination;
		LastAskedFacing = static_cast<int>(facing);
		LastAskedLevel = level;
		LastAskedSource = source;
		LastAskedAlt = alt;
		return Occupied;
	}
	TechnoTypeClass * TechnoType = nullptr;
	int Occupied = 0;
	mutable int Asked = 0;
	mutable CellClass * LastAskedCell = nullptr;
	mutable int LastAskedFacing = 0;
	mutable int LastAskedLevel = 0;
	mutable CellClass * LastAskedSource = nullptr;
	mutable bool LastAskedAlt = false;
};

class MovingHere : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override
	{
		++Asked;
		LastTo = to;
		return Answer;
	}
	int Asked = 0;
	CoordStruct LastTo{0, 0, 0};
	bool Answer = false;
};

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

OverlayTypeClass * overlayItems[0x80];

CellClass & Neighbour(int x, int y, int facing)
{
	CellStruct const & step = Unsorted::AdjacentCell[facing];
	return world.At(x + step.X, y + step.Y);
}

// Takes the animations made since `before` off the list and frees them.
void Drop_Anims(int before)
{
	while (AnimClass::Array.Count > before) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		anim->Limbo();
		--AnimClass::Array.Count;
		delete anim;
	}
}

void Test_VeinNeighbours()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	Check("GetVeinNeighbours: bare ground", cell.GetVeinNeighbours() == 0);
	CellClass & north = Neighbour(5, 5, 0);
	CellClass & east = Neighbour(5, 5, 2);
	CellClass & south = Neighbour(5, 5, 4);
	CellClass & west = Neighbour(5, 5, 6);
	north.OverlayTypeIndex = 0x7E;
	north.OverlayData = 0x30;
	east.OverlayTypeIndex = 0x7E;
	east.OverlayData = 0x2F; // an edge picture: not a centre
	south.OverlayTypeIndex = 0x7F; // another veins type
	west.OverlayTypeIndex = 0x10;  // not veins
	Check("GetVeinNeighbours: north and south", cell.GetVeinNeighbours() == 5);
	east.OverlayData = 0x30;
	west.OverlayTypeIndex = 0x7F;
	Check("GetVeinNeighbours: all four", cell.GetVeinNeighbours() == 15);
	// On a ramp only an overlay whose type is IsVeins counts.
	north.SlopeIndex = 2;
	Check("GetVeinNeighbours: a ramp with a veins type", cell.GetVeinNeighbours() == 15);
	overlayItems[0x7E]->IsVeins = false;
	Check("GetVeinNeighbours: a ramp without a veins type", cell.GetVeinNeighbours() == 14);
	north.SlopeIndex = 0;
	Check("GetVeinNeighbours: flat, by the overlay number alone", cell.GetVeinNeighbours() == 15);
	overlayItems[0x7E]->IsVeins = true;
}

void Test_CanGrow()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	CellClass & east = Neighbour(5, 5, 2);
	Check("CanVeinsGrowHere: bare ground", cell.CanVeinsGrowHere());
	cell.SlopeIndex = 4;
	Check("CanVeinsGrowHere: a plain ramp", cell.CanVeinsGrowHere());
	cell.SlopeIndex = 5;
	Check("CanVeinsGrowHere: a steep ramp", !cell.CanVeinsGrowHere());
	cell.SlopeIndex = 0;
	for (LandType land : {LandType::Water, LandType::Rock, LandType::Ice, LandType::Beach}) {
		cell.Land = land;
		Check("CanVeinsGrowHere: hostile land", !cell.CanVeinsGrowHere());
		cell.Land = LandType::Clear;
		east.Land = land;
		Check("CanVeinsGrowHere: hostile land next door", !cell.CanVeinsGrowHere());
		east.Land = LandType::Clear;
	}
	cell.Land = LandType::Rough;
	Check("CanVeinsGrowHere: other land", cell.CanVeinsGrowHere());
	cell.Land = LandType::Clear;
	cell.OverlayTypeIndex = 0x10;
	Check("CanVeinsGrowHere: another overlay here", !cell.CanVeinsGrowHere());
	cell.OverlayTypeIndex = 0x7E;
	Check("CanVeinsGrowHere: veins here", cell.CanVeinsGrowHere());
	cell.OverlayTypeIndex = -1;
	east.OverlayTypeIndex = 0x10;
	Check("CanVeinsGrowHere: another overlay next door", !cell.CanVeinsGrowHere());
	east.OverlayTypeIndex = 0x7F;
	Check("CanVeinsGrowHere: veins next door", cell.CanVeinsGrowHere());
	// A steep ramp next to a flat cell: only when it carries veins.
	east.SlopeIndex = 5;
	Check("CanVeinsGrowHere: a steep ramp with veins next door", cell.CanVeinsGrowHere());
	east.OverlayTypeIndex = -1;
	Check("CanVeinsGrowHere: a bare steep ramp next door", !cell.CanVeinsGrowHere());
	cell.SlopeIndex = 1;
	Check("CanVeinsGrowHere: unless this cell is a ramp too", cell.CanVeinsGrowHere());
}

void Test_ActivateVeins()
{
	world.Reset();
	static AnimTypeClass attack;
	attack.LoopCount = 1;
	attack.End = 4;
	attack.LoopEnd = 4;
	attack.MiddleFrameIndex = 2;
	world.Rules.VeinAttack = &attack;
	static BuildingTypeClass type;
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	Game::IsActive = true; // so that the animations go on the map
	Unsorted::ScenarioInit = 1;

	CellClass & cell = world.At(5, 5);
	cell.Level = 3;
	Victim<FakeTechno> walker;
	walker.TechnoType = &type;
	cell.FirstObject = &walker;
	int const before = AnimClass::Array.Count;

	cell.ActivateVeins();
	Check("ActivateVeins: no veins, nothing", AnimClass::Array.Count == before && cell.Flags == 0);
	cell.OverlayTypeIndex = 0x7E;
	cell.OverlayData = 0x2F;
	cell.ActivateVeins();
	Check("ActivateVeins: an edge picture, nothing", AnimClass::Array.Count == before && cell.Flags == 0);
	cell.OverlayData = 0x30;
	cell.SlopeIndex = 1;
	cell.ActivateVeins();
	Check("ActivateVeins: a ramp, nothing", AnimClass::Array.Count == before && cell.Flags == 0);
	cell.SlopeIndex = 0;

	// Nobody the veins can hurt: too high, immune, or with ability 8.
	walker.Height = 6;
	cell.ActivateVeins();
	Check("ActivateVeins: too high", AnimClass::Array.Count == before && cell.Flags == 0);
	walker.Height = 5;
	type.ImmuneToVeins = true;
	cell.ActivateVeins();
	Check("ActivateVeins: immune", AnimClass::Array.Count == before && cell.Flags == 0);
	type.ImmuneToVeins = false;
	FakeObject thing;
	cell.FirstObject = &thing;
	cell.ActivateVeins();
	Check("ActivateVeins: not a techno", AnimClass::Array.Count == before && cell.Flags == 0);
	cell.FirstObject = &walker;

	cell.ActivateVeins();
	Check("ActivateVeins: an animation and the flag", AnimClass::Array.Count == before + 1
		&& cell.Flags == static_cast<unsigned>(CellFlag::AnimAttached));
	if (AnimClass::Array.Count == before + 1) {
		AnimClass const * const anim = AnimClass::Array.Items[before];
		// The cell's corner, at the floor height of its centre.
		Check("ActivateVeins: where", anim->Location.X == 5 * 256 && anim->Location.Y == 5 * 256 && anim->Location.Z == 3 * 104);
		Check("ActivateVeins: what", anim->Type == &attack && anim->AnimFlags == 0x600u && anim->LoopDelay == 0);
	}
	cell.ActivateVeins();
	Check("ActivateVeins: only while the flag is clear", AnimClass::Array.Count == before + 1);
	Drop_Anims(before);

	// Every techno that qualifies gets one.
	cell.Flags = 0;
	Victim<FakeTechno> second;
	second.TechnoType = &type;
	walker.NextObject = &second;
	cell.ActivateVeins();
	Check("ActivateVeins: one for each", AnimClass::Array.Count == before + 2);
	Drop_Anims(before);
	walker.NextObject = nullptr;
	cell.FirstObject = nullptr;
	Unsorted::LevelHeight = savedLevelHeight;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
}

void Test_GrowVeins()
{
	world.Reset();
	World::Forget();
	CellClass & cell = world.At(5, 5);
	CellClass & north = Neighbour(5, 5, 0);
	CellClass & east = Neighbour(5, 5, 2);
	CellClass & south = Neighbour(5, 5, 4);
	CellClass & west = Neighbour(5, 5, 6);

	// Not where veins cannot grow.
	cell.Land = LandType::Water;
	Randomizer untouched = world.Scenario.Random;
	cell.GrowVeins();
	Check("GrowVeins: refused", cell.OverlayTypeIndex == -1 && World::RadarCount() == 0
		&& world.Scenario.Random.Random() == untouched.Random());
	cell.Land = LandType::Clear;

	// A flat cell: a centre picture here; the flat neighbours get the
	// edge picture for their own vein neighbours (only this cell: bit 2
	// for the northern one, whose south this is, and so on), the ramp its
	// ramp picture; the neighbour that is a centre already is left alone.
	east.SlopeIndex = 2;
	south.OverlayTypeIndex = 0x7E;
	south.OverlayData = 0x31;
	Randomizer twin = world.Scenario.Random;
	cell.GrowVeins();
	auto const magnitude = [](int n) { return n < 0 ? -n : n; };
	int const centre = magnitude(twin.Random()) % 3;
	int const northPick = magnitude(twin.Random() % 3);
	int const eastPick = magnitude(twin.Random()) & 1;
	int const westPick = magnitude(twin.Random() % 3);
	Check("GrowVeins: this cell is a centre", cell.OverlayTypeIndex == 0x7E && cell.OverlayData == 0x30 + centre);
	Check("GrowVeins: the flat neighbour north", north.OverlayTypeIndex == 0x7E && north.OverlayData == 3 * 4 + northPick);
	Check("GrowVeins: the ramp east", east.OverlayTypeIndex == 0x7E && east.OverlayData == 0x33 + 2 * 2 + eastPick);
	Check("GrowVeins: the centre south is left alone", south.OverlayData == 0x31);
	// The western cell sees this cell to its east: bit 1.
	Check("GrowVeins: the flat neighbour west", west.OverlayTypeIndex == 0x7E && west.OverlayData == 3 * 2 + westPick);
	Check("GrowVeins: the generator", world.Scenario.Random.Random() == twin.Random());
	Check("GrowVeins: the radar is told of the changed cells",
		World::RadarHas(5, 5) && World::RadarHas(north.MapCoords.X, north.MapCoords.Y)
			&& World::RadarHas(east.MapCoords.X, east.MapCoords.Y) && World::RadarHas(west.MapCoords.X, west.MapCoords.Y)
			&& !World::RadarHas(south.MapCoords.X, south.MapCoords.Y));

	// Again: the neighbours show the right pictures now (their mask is
	// unchanged), so only this cell draws a number, and the ramp, which
	// is veins of a veins type, is passed over.
	World::Forget();
	unsigned char const northBefore = north.OverlayData;
	unsigned char const eastBefore = east.OverlayData;
	twin = world.Scenario.Random;
	cell.GrowVeins();
	int const again = magnitude(twin.Random()) % 3;
	Check("GrowVeins: again, this cell", cell.OverlayData == 0x30 + again);
	Check("GrowVeins: again, the neighbours keep their pictures",
		north.OverlayData == northBefore && east.OverlayData == eastBefore);
	Check("GrowVeins: again, one number only", world.Scenario.Random.Random() == twin.Random());

	// A ramp gets its own ramp picture and touches no neighbour.
	world.Reset();
	World::Forget();
	CellClass & ramp = world.At(5, 5);
	ramp.SlopeIndex = 3;
	twin = world.Scenario.Random;
	ramp.GrowVeins();
	int const rampPick = magnitude(twin.Random()) & 1;
	Check("GrowVeins: a ramp", ramp.OverlayTypeIndex == 0x7E && ramp.OverlayData == 0x33 + 6 + rampPick);
	Check("GrowVeins: a ramp leaves its neighbours", Neighbour(5, 5, 0).OverlayTypeIndex == -1
		&& Neighbour(5, 5, 2).OverlayTypeIndex == -1 && World::RadarCount() == 1);
}

void Test_KillStranded()
{
	world.Reset();
	static BuildingTypeClass plainType;
	static BuildingTypeClass jumpjetType;
	jumpjetType.JumpJet = true;
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	CellClass & cell = world.At(5, 5);

	Victim<FakeTechno> stuck;
	stuck.TechnoType = &plainType;
	stuck.Occupied = 7;
	stuck.Health = 40;
	Victim<FakeTechno> jumpjet;
	jumpjet.TechnoType = &jumpjetType;
	jumpjet.Health = 50;
	Victim<FakeTechno> plane(AbstractType::Aircraft);
	plane.TechnoType = &plainType;
	plane.Health = 60;
	Victim<FakeTechno> fine;
	fine.TechnoType = &plainType;
	cell.FirstObject = &stuck;
	stuck.NextObject = &jumpjet;
	jumpjet.NextObject = &plane;
	plane.NextObject = &fine;

	cell.KillStranded(false);
	Check("KillStranded: what cannot be here dies", stuck.DamagesReceived == 1 && stuck.LastDamage == 40
		&& stuck.LastDamageWarhead == &c4 && stuck.LastDamageIgnoredDefenses && stuck.LastDamagePreventedEscape
		&& stuck.LastDamageAttacker == nullptr && stuck.LastDamageHouse == nullptr && stuck.LastDamageDistance == 0);
	Check("KillStranded: slot 107 is asked about this cell on the bridge", stuck.LastAskedCell == &cell
		&& stuck.LastAskedFacing == -1 && stuck.LastAskedLevel == -1 && stuck.LastAskedSource == nullptr && stuck.LastAskedAlt);
	Check("KillStranded: a jumpjet stays without the flag", jumpjet.DamagesReceived == 0);
	Check("KillStranded: an aircraft dies", plane.DamagesReceived == 1 && plane.LastDamage == 60);
	Check("KillStranded: the rest stays", fine.DamagesReceived == 0);
	cell.KillStranded(true);
	Check("KillStranded: a jumpjet dies with the flag", jumpjet.DamagesReceived == 1 && jumpjet.LastDamage == 50
		&& fine.DamagesReceived == 0);
	cell.FirstObject = nullptr;

	// Feet on the cells around that are moving here and cannot be here.
	int const savedLevelHeight = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	cell.Level = 2;
	MovingHere moving;
	moving.Answer = true;
	MovingHere elsewhere;
	{
		Victim<FakeFoot> coming;
		coming.Occupied = 7;
		coming.Health = 70;
		coming.Locomotor = &moving;
		Victim<FakeFoot> allowed;
		allowed.Locomotor = &moving;
		Victim<FakeFoot> away;
		away.Occupied = 7;
		away.Locomotor = &elsewhere;
		Victim<FakeFoot> noLocomotor;
		noLocomotor.Occupied = 7;
		Victim<FakeTechno> building;
		building.Occupied = 7;
		world.At(7, 5).FirstObject = &coming;
		coming.NextObject = &allowed;
		world.At(3, 3).FirstObject = &away;
		away.NextObject = &noLocomotor;
		noLocomotor.NextObject = &building;
		Victim<FakeFoot> tooFar;
		tooFar.Occupied = 7;
		tooFar.Locomotor = &moving;
		world.At(8, 5).FirstObject = &tooFar;

		cell.KillStranded(false);
		Check("KillStranded: a foot moving here that cannot be here dies", coming.DamagesReceived == 1
			&& coming.LastDamage == 70 && coming.LastDamageWarhead == &c4);
		Check("KillStranded: asked about the centre at ground height",
			moving.LastTo.X == 5 * 256 + 128 && moving.LastTo.Y == 5 * 256 + 128 && moving.LastTo.Z == 2 * 104);
		Check("KillStranded: a foot that may be here lives", allowed.DamagesReceived == 0 && allowed.Asked == 1);
		Check("KillStranded: a foot going elsewhere lives", away.DamagesReceived == 0 && away.Asked == 0
			&& elsewhere.Asked == 1);
		Check("KillStranded: no locomotor, passed over", noLocomotor.DamagesReceived == 0);
		Check("KillStranded: not a foot", building.DamagesReceived == 0 && building.Asked == 0);
		Check("KillStranded: three cells away is out of reach", tooFar.DamagesReceived == 0);

		world.At(7, 5).FirstObject = nullptr;
		world.At(3, 3).FirstObject = nullptr;
		world.At(8, 5).FirstObject = nullptr;
		for (Victim<FakeFoot> * foot : {&coming, &allowed, &away, &tooFar}) {
			foot->Locomotor = nullptr;
		}
	}
	Unsorted::LevelHeight = savedLevelHeight;
}

void Test_BlowUpBridge()
{
	world.Reset();
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;
	static AnimTypeClass debris;
	static AnimTypeClass explosion;
	for (AnimTypeClass * type : {&debris, &explosion}) {
		type->LoopCount = 1;
		type->End = 4;
		type->LoopEnd = 4;
		type->MiddleFrameIndex = 2;
	}
	int const savedLevelHeight = Unsorted::LevelHeight;
	int const savedBridgeHeight = Unsorted::BridgeHeight;
	Unsorted::LevelHeight = 104;
	Unsorted::BridgeHeight = 416;

	CellClass & cell = world.At(5, 5);
	cell.Level = 2;
	FakeTechno under1;
	under1.Health = 30;
	FakeTechno under2;
	under2.Health = 31;
	// What is on the bridge is told to fall (slot 59, ObjectClass::
	// DropAsBomb 0x5F4160; its body is pinned in w11a_seams_test): these
	// record the call.
	static std::vector<ObjectClass *> dropped;
	dropped.clear();
	struct Dropped : FakeTechno
	{
		void DropAsBomb() override { dropped.push_back(this); }
	};
	Dropped on1;
	Dropped on2;
	cell.FirstObject = &under1;
	under1.NextObject = &under2;
	cell.AltObject = &on1;
	on1.NextObject = &on2;
	int const before = AnimClass::Array.Count;

	// Nothing in Armageddon mode.
	Unsorted::ArmageddonMode = true;
	cell.BlowUpBridge();
	Check("BlowUpBridge: Armageddon", under1.DamagesReceived == 0 && dropped.empty()
		&& MapClass::Instance.CellStructs1.Count == 0);
	Unsorted::ArmageddonMode = false;

	// No explosions listed: the objects only, no number drawn.
	Randomizer twin = world.Scenario.Random;
	int const notedBefore = MapClass::Instance.CellStructs1.Count;
	cell.BlowUpBridge();
	Check("BlowUpBridge: the cell joins the blown-up list (MapClass +0xD4)",
		MapClass::Instance.CellStructs1.Count == notedBefore + 1
		&& MapClass::Instance.CellStructs1.Items[notedBefore].X == cell.MapCoords.X
		&& MapClass::Instance.CellStructs1.Items[notedBefore].Y == cell.MapCoords.Y);
	Check("BlowUpBridge: what is under takes its health in damage", under1.DamagesReceived == 1 && under1.LastDamage == 30
		&& under2.DamagesReceived == 1 && under2.LastDamage == 31 && under1.LastDamageWarhead == &c4
		&& under1.LastDamageIgnoredDefenses && under1.LastDamagePreventedEscape);
	Check("BlowUpBridge: what is on it is dropped", dropped.size() == 2 && dropped[0] == &on1 && dropped[1] == &on2);
	Check("BlowUpBridge: no explosions listed", AnimClass::Array.Count == before
		&& world.Scenario.Random.Random() == twin.Random());
	cell.FirstObject = nullptr;
	cell.AltObject = nullptr;

	// With explosions: the same numbers from a second generator.
	Game::IsActive = true; // so that the animations go on the map
	Unsorted::ScenarioInit = 1;
	AnimTypeClass * explosionItems[1] = {&explosion};
	AnimTypeClass * debrisItems[1] = {&debris};
	LentArray<AnimTypeClass *> lentExplosions(world.Rules.BridgeExplosions, explosionItems, 1);
	LentArray<AnimTypeClass *> lentDebris(world.Rules.MetallicDebris, debrisItems, 1);
	int withDebris = 0;
	int withoutDebris = 0;
	int skipped = 0;
	for (unsigned seed = 1; seed <= 60; ++seed) {
		world.Scenario.Random = Randomizer(seed);
		twin = Randomizer(seed);
		cell.BlowUpBridge();
		double const scale = 4.656612877414201e-10;
		bool const happens = twin.RandomRanged(0, 0x7FFFFFFE) * scale < 0.95;
		if (!happens) {
			++skipped;
			Check("BlowUpBridge: 5 in 100 nothing", AnimClass::Array.Count == before);
		} else {
			int const x = static_cast<int>((twin.RandomRanged(0, 0x7FFFFFFE) * scale - 0.5) * 50.0 + (5 * 256 + 128));
			int const y = static_cast<int>((twin.RandomRanged(0, 0x7FFFFFFE) * scale - 0.5) * 50.0 + (5 * 256 + 128));
			bool const extra = twin.RandomRanged(0, 0x7FFFFFFE) * scale < 0.5;
			int const delay = twin.RandomRanged(1, 5);
			int const made = extra ? 2 : 1;
			(extra ? withDebris : withoutDebris) += 1;
			Check("BlowUpBridge: how many animations", AnimClass::Array.Count == before + made);
			if (AnimClass::Array.Count == before + made) {
				AnimClass const * const boom = AnimClass::Array.Items[before + made - 1];
				Check("BlowUpBridge: the explosion", boom->Type == &explosion && boom->LoopDelay == delay
					&& boom->AnimFlags == 0x600u);
				Check("BlowUpBridge: where", boom->Location.X == x && boom->Location.Y == y
					&& boom->Location.Z == 2 * 104 + 416);
				Check("BlowUpBridge: within 25 leptons of the centre", x >= 5 * 256 + 128 - 25 && x <= 5 * 256 + 128 + 25);
				if (extra) {
					AnimClass const * const piece = AnimClass::Array.Items[before];
					Check("BlowUpBridge: the debris", piece->Type == &debris && piece->LoopDelay == 0
						&& piece->Location.X == x && piece->Location.Y == y);
				}
			}
		}
		Check("BlowUpBridge: the generator", world.Scenario.Random.Random() == twin.Random());
		Drop_Anims(before);
	}
	Check("BlowUpBridge: both kinds were seen", withDebris > 0 && withoutDebris > 0);
	std::printf("note: BlowUpBridge over 60 seeds: %d with debris, %d without, %d skipped\n", withDebris, withoutDebris,
		skipped);
	Check("BlowUpBridge: one list entry per call", MapClass::Instance.CellStructs1.Count == 61);
	MapClass::Instance.CellStructs1.Clear();
	Unsorted::LevelHeight = savedLevelHeight;
	Unsorted::BridgeHeight = savedBridgeHeight;
	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
}

void Test_LayBridge()
{
	world.Reset();
	World::Forget();
	static WarheadTypeClass c4;
	world.Rules.C4Warhead = &c4;

	// East (2), standing: this cell, two more to the east, a fourth, and
	// the one behind (west).
	CellClass & cell = world.At(5, 5);
	CellClass & second = world.At(6, 5);
	CellClass & third = world.At(7, 5);
	CellClass & beyond = world.At(8, 5);
	CellClass & behind = world.At(4, 5);
	cell.LayBridge(2, true);
	Check("LayBridge: this cell's flags", cell.Flags == (0x80u | 0x100u | 0x200u | 0x1000u | 0x10000u));
	Check("LayBridge: the second cell", second.Flags == (0x100u | 0x200u | 0x1000u | 0x10000u)
		&& second.BridgeOwnerCell == &cell);
	Check("LayBridge: the third cell lacks 0x200", third.Flags == (0x100u | 0x1000u | 0x10000u)
		&& third.BridgeOwnerCell == &cell);
	Check("LayBridge: the fourth cell takes 0x1000 only", beyond.Flags == 0x1000u && beyond.BridgeOwnerCell == nullptr);
	Check("LayBridge: the cell behind lacks 0x1000", behind.Flags == (0x100u | 0x200u | 0x10000u)
		&& behind.BridgeOwnerCell == &cell);
	Check("LayBridge: frame 9 for a direction other than 0", cell.OverlayData == 9 && second.OverlayData == 9
		&& third.OverlayData == 9 && behind.OverlayData == 9 && beyond.OverlayData == 0);
	Check("LayBridge: this cell owns itself not", cell.BridgeOwnerCell == nullptr);
	Check("LayBridge: the radar", World::RadarHas(5, 5) && World::RadarHas(6, 5) && World::RadarHas(7, 5)
		&& World::RadarHas(4, 5) && !World::RadarHas(8, 5));

	// North (0), down, over cells with every flag set: the bits are
	// cleared, BridgeBody (0x400) and 0x800 set, the owner forgotten, the
	// frame 0, and each cell blows up (what is under it is hurt).
	world.Reset();
	CellClass & n1 = world.At(5, 4);
	CellClass & n2 = world.At(5, 3);
	CellClass & n3 = world.At(5, 2);
	CellClass & s1 = world.At(5, 6);
	CellClass & centre = world.At(5, 5);
	for (CellClass * each : {&centre, &n1, &n2, &n3, &s1}) {
		each->Flags = 0xFFFFFFFFu;
		each->BridgeOwnerCell = &centre;
		each->OverlayData = 5;
	}
	FakeTechno under[4];
	centre.FirstObject = &under[0];
	n1.FirstObject = &under[1];
	n2.FirstObject = &under[2];
	s1.FirstObject = &under[3];
	centre.LayBridge(0, false);
	Check("LayBridge down: this cell", centre.Flags == ((0xFFFFFFFFu & ~0x11F80u) | 0x400u | 0x800u));
	Check("LayBridge down: the second and third", n1.Flags == ((0xFFFFFFFFu & ~0x11F00u) | 0x400u | 0x800u)
		&& n2.Flags == n1.Flags && n1.BridgeOwnerCell == nullptr && n2.BridgeOwnerCell == nullptr);
	Check("LayBridge down: the fourth loses 0x1000", n3.Flags == (0xFFFFFFFFu & ~0x1000u) && n3.BridgeOwnerCell == &centre);
	Check("LayBridge down: the cell behind", s1.Flags == n1.Flags && s1.BridgeOwnerCell == nullptr);
	Check("LayBridge down: frame 0", centre.OverlayData == 0 && n1.OverlayData == 0 && n2.OverlayData == 0
		&& s1.OverlayData == 0 && n3.OverlayData == 5);
	Check("LayBridge down: each cell blows up", under[0].DamagesReceived == 1 && under[1].DamagesReceived == 1
		&& under[2].DamagesReceived == 1 && under[3].DamagesReceived == 1);
	for (CellClass * each : {&centre, &n1, &n2, &s1}) {
		each->FirstObject = nullptr;
	}

	// North, standing: frame 0 and bit 0x800.
	world.Reset();
	world.At(5, 5).LayBridge(0, true);
	Check("LayBridge: direction 0", world.At(5, 5).Flags == (0x80u | 0x100u | 0x200u | 0x800u | 0x1000u | 0x10000u)
		&& world.At(5, 5).OverlayData == 0 && world.At(5, 4).Flags == (0x100u | 0x200u | 0x800u | 0x1000u | 0x10000u)
		&& world.At(5, 6).Flags == (0x100u | 0x200u | 0x800u | 0x10000u));

	// West (6): the cell east of the one behind joins. The wooden
	// bridge's copy does the same.
	world.Reset();
	CellClass & west = world.At(5, 5);
	west.LayWoodBridge(6, true);
	Check("LayWoodBridge: along the direction", world.At(4, 5).Flags == (0x100u | 0x200u | 0x1000u | 0x10000u)
		&& world.At(3, 5).Flags == (0x100u | 0x1000u | 0x10000u) && world.At(2, 5).Flags == 0x1000u);
	// Behind is (6, 5); east of it (7, 5).
	Check("LayWoodBridge: the cell behind", world.At(6, 5).Flags == (0x100u | 0x200u | 0x10000u)
		&& world.At(6, 5).BridgeOwnerCell == &west);
	Check("LayWoodBridge: direction 6 adds a cell", world.At(7, 5).Flags == 0x10000u
		&& world.At(7, 5).BridgeOwnerCell == &west);
	Check("LayWoodBridge: frames", west.OverlayData == 9 && world.At(4, 5).OverlayData == 9 && world.At(7, 5).OverlayData == 0);
	world.Reset();
	World::Forget();
}

void Test_Lighting()
{
	world.Reset();
	// A made-up light object: only its counters and colour are touched.
	alignas(LightConvertClass) static unsigned char storage[2][sizeof(LightConvertClass)];
	LightConvertClass * const plain = reinterpret_cast<LightConvertClass *>(storage[0]);
	LightConvertClass * const tinted = reinterpret_cast<LightConvertClass *>(storage[1]);
	plain->RefCount = 0;
	plain->Color1[0] = plain->Color1[1] = plain->Color1[2] = 1000;
	tinted->RefCount = 5;
	tinted->Color1[0] = 700;
	tinted->Color1[1] = 800;
	tinted->Color1[2] = 900;
	LightConvertClass * items[1] = {plain};
	LentArray<LightConvertClass *> lent(LightConvertClass::Array, items, 1);
	// LightConvertClass::InitLightConvert answers nothing without a
	// primary surface.
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;

	// The stand-in cells are lit plainly.
	CellClass & origin = world.At(0, 0);
	int numbers[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	origin.ProcessColourComponents(&numbers[0], &numbers[1], &numbers[2], &numbers[3], &numbers[4], &numbers[5],
		&numbers[6], &numbers[7]);
	Check("ProcessColourComponents: the cell at (0, 0)", numbers[0] == 0x10000 && numbers[1] == 0 && numbers[2] == 1000
		&& numbers[3] == 1000 && numbers[4] == 1000 && numbers[5] == 1000 && numbers[6] == 1000 && numbers[7] == 1000);
	CellClass offMap;
	offMap.MapCoords = CellStruct{-1, -1};
	int more[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	offMap.ProcessColourComponents(&more[0], &more[1], &more[2], &more[3], &more[4], &more[5], &more[6], &more[7]);
	Check("ProcessColourComponents: the cell at (-1, -1)", more[0] == 0x10000 && more[1] == 0 && more[2] == 1000
		&& more[7] == 1000);

	LightConvertClass * got = nullptr;
	int five[5] = {9, 9, 9, 9, 9};
	origin.GetLightConvert(&got, &five[0], &five[1], &five[2], &five[3], &five[4]);
	Check("GetLightConvert: the stand-in cell gets the plain light", got == plain && five[0] == 0x10000 && five[1] == 0
		&& five[2] == 1000 && five[3] == 1000 && five[4] == 1000);
	Check("GetLightConvert: the cell is not changed", origin.LightConvert == nullptr && plain->RefCount == 0);

	// InitLightConvert with an object: taken as given, the numbers cut
	// to 16 bits, the colour copied.
	CellClass & cell = world.At(5, 5);
	cell.LightConvert = plain;
	plain->RefCount = 3;
	Game::IsActive = false;
	cell.InitLightConvert(tinted, 0x23456, 0x10007, 0x20008, 0x30009, 0x4000A);
	Check("InitLightConvert: the object given", cell.LightConvert == tinted && tinted->RefCount == 6);
	Check("InitLightConvert: the old one keeps its count outside a game", plain->RefCount == 3);
	Check("InitLightConvert: the numbers", cell.Intensity == 0x23456u && cell.Ambient == 7 && cell.Intensity_Normal == 8
		&& cell.Intensity_Terrain == 9 && cell.Color1_Blue == 10);
	Check("InitLightConvert: the object's colour", cell.Color2_Red == 700 && cell.Color2_Green == 800
		&& cell.Color2_Blue == 900);
	Game::IsActive = true;
	cell.InitLightConvert(plain, 1, 2, 3, 4, 5);
	Check("InitLightConvert: in a game the old one loses a reference", tinted->RefCount == 5 && plain->RefCount == 4
		&& cell.LightConvert == plain && cell.Color2_Red == 1000);
	Game::IsActive = false;

	// Without an object the stand-in cell takes the plain light and
	// plain numbers.
	origin.LightConvert = nullptr;
	plain->RefCount = 0;
	origin.Ambient = 77;
	origin.InitLightConvert(nullptr, 5, 6, 7, 8, 9);
	Check("InitLightConvert: the stand-in cell", origin.LightConvert == plain && plain->RefCount == 1
		&& origin.Intensity == 0x10000u && origin.Ambient == 0 && origin.Intensity_Normal == 1000
		&& origin.Intensity_Terrain == 1000 && origin.Color1_Blue == 1000 && origin.Color2_Red == 1000
		&& origin.Color2_Green == 1000 && origin.Color2_Blue == 1000);
	origin.LightConvert = nullptr;
	cell.LightConvert = nullptr;
	ScreenSurface::Primary = savedPrimary;
}

// What ProcessColourComponents must answer for (5, 5) at level 2, from
// the sums worked out by hand: `ambient` and `terrain` before the cap and
// the tint's normalization, which is asked of the (separately verified)
// Lighting::NormalizeTint.
void Expect_Light(char const * what, int lights, int ambient, int terrain, int red, int green, int blue)
{
	CellClass & cell = world.At(5, 5);
	int got[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
	cell.ProcessColourComponents(&got[0], &got[1], &got[2], &got[3], &got[4], &got[5], &got[6], &got[7]);
	int scale = 0;
	int capped = ambient >= 2000 ? 2000 : ambient;
	int normal = capped;
	Lighting::NormalizeTint(&scale, &normal, &red, &green, &blue);
	int lit = (terrain * scale) >> 16;
	if (lit >= 2000) {
		lit = 2000;
	}
	auto const floor0 = [](int v) { return v <= 0 ? 0 : v; };
	bool const ok = got[0] == scale && got[1] == lights && got[2] == floor0(capped) && got[3] == floor0(normal)
		&& got[4] == floor0(lit) && got[5] == red && got[6] == green && got[7] == blue;
	if (!ok) {
		std::printf("  got %d %d %d %d %d %d %d %d\n", got[0], got[1], got[2], got[3], got[4], got[5], got[6], got[7]);
	}
	Check(what, ok);
}

void Test_LightOnMap()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	cell.Level = 2;
	ScenarioClass & scenario = world.Scenario;
	scenario.AmbientCurrent = 80;
	scenario.NormalLighting.Tint.Red = 100;
	scenario.NormalLighting.Tint.Green = 90;
	scenario.NormalLighting.Tint.Blue = 80;
	scenario.NormalLighting.Ground = 30;
	scenario.NormalLighting.Level = 20;
	scenario.IonLighting.Ground = 3;
	scenario.IonLighting.Level = 7;
	scenario.NukeLighting.Ground = 2;
	scenario.NukeLighting.Level = 5;
	scenario.DominatorLighting.Ground = 4;
	scenario.DominatorLighting.Level = 9;
	int const savedDetail = GameOptionsClass::Instance.DetailLevel;
	GameOptionsClass::Instance.DetailLevel = 2;
	bool const savedStorm = LightningStorm::Active;
	unsigned const savedDominator = PsyDom::Status;
	unsigned const savedNuke = NukeFlash::Status;
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	NukeFlash::Status = 0;
	int const savedLights = LightSourceClass::Array.Count;
	LightSourceClass::Array.Count = 0;

	// No light source: ambient 80 x 10, plus Level x 2 less Ground;
	// terrain the same four levels up.
	Expect_Light("light: the scenario's alone", 0, 800 + 20 * 2 - 30, 800 + 20 * 6 - 30, 1000, 900, 800);

	// A light source 500 leptons away that reaches 1000: half of its
	// intensity and tint. (The distance is the game's own square root.)
	int const x = 5 * 256 + 128;
	int const y = 5 * 256 + 128;
	static LightSourceClass lamp(x + 300, y + 400, 0, 1000, 200, 50, -20, 10);
	lamp.Activated = true;
	int const distance = FPU::Ftol(Math::sqrt(250000.0));
	int const share = (1000 * 1000 - distance * 1000) / 1000;
	int const lights = 200 * share / 1000;
	int const base = 800 + lights;
	Expect_Light("light: a light source", lights, base + 10, base + 90, 1000 + 50 * share / 1000,
		900 + (-20 * share) / 1000, 800 + 10 * share / 1000);
	// Lamps that do not count: switched off, above the game's detail
	// level, out of reach.
	static LightSourceClass off(x, y, 0, 1000, 999, 0, 0, 0);
	static LightSourceClass detailed(x, y, 0, 1000, 999, 0, 0, 0);
	detailed.Activated = true;
	detailed.DetailLevel = 3;
	static LightSourceClass far(x + 300, y + 400, 0, 499, 999, 0, 0, 0);
	far.Activated = true;
	// A lamp with a reach of 0 on the spot: the executable divides by its
	// reach (a fault), so it is switched on only under FIX
	// CellLightZeroReach, which adds nothing for it.
	static LightSourceClass none(x, y, 0, 0, 999, 0, 0, 0);
	none.Activated = Fixes::Enabled;
	Expect_Light("light: lamps that do not count", lights, base + 10, base + 90, 1000 + 50 * share / 1000,
		900 + (-20 * share) / 1000, 800 + 10 * share / 1000);
	LightSourceClass::Array.Count = 0;

	// The screen effects' ground and level terms, in their order.
	NukeFlash::Status = 1;
	Expect_Light("light: the nuke flash fading in", 0, 800 + 5 * 2 - 2, 800 + 5 * 6 - 2, 1000, 900, 800);
	PsyDom::Status = 1;
	// Quirk: the dominator's first term uses the nuke flash's Level.
	Expect_Light("light: the dominator goes before the flash", 0, 800 + 5 * 2 - 4, 800 + 9 * 6 - 4, 1000, 900, 800);
	// Library Alpha 2 (RockPatch 1.05): a Psychic Dominator clone's run
	// takes its own ground and level (DomGround 1, DomLevel 3); the quirk
	// stays.
	{
		SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W10LDOM");
		CCINIClass ini;
		ini.WriteString("W10LDOM", "Type", "NewDominator");
		ini.WriteString("W10LDOM", "DomGround", "1");
		ini.WriteString("W10LDOM", "DomLevel", "3");
		Library::Select(Library::Id::Alpha2);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		Expect_Light("light: alpha2 dominator clone", 0, 800 + 5 * 2 - 1, 800 + 3 * 6 - 1, 1000, 900, 800);
		Library::Clear();
		Expect_Light("light: without the library the map's", 0, 800 + 5 * 2 - 4, 800 + 9 * 6 - 4, 1000, 900, 800);
	}
	// Library Alpha 3 (RockPatch 1.06): a clone's run with DomLight=no
	// lights the cell as it would be lit without it: the nuke flash's while
	// it fades in, else the map's own (the quirk gone with the Dominator).
	{
		SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W10LDOMX");
		CCINIClass ini;
		ini.WriteString("W10LDOMX", "Type", "NewDominator");
		ini.WriteString("W10LDOMX", "DomLevel", "3");
		ini.WriteString("W10LDOMX", "DomLight", "no");
		Library::Select(Library::Id::Alpha3);
		Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
		Library::Alpha2::Start_Dominator(type);
		Expect_Light("light: alpha3 unlit clone, the flash fading in", 0, 800 + 5 * 2 - 2, 800 + 5 * 6 - 2, 1000, 900,
			800);
		NukeFlash::Status = 0;
		Expect_Light("light: alpha3 unlit clone, the map's own", 0, 800 + 20 * 2 - 30, 800 + 20 * 6 - 30, 1000, 900,
			800);
		NukeFlash::Status = 1;
		Library::Clear();
		Expect_Light("light: alpha3 cleared, the dominator's", 0, 800 + 5 * 2 - 4, 800 + 9 * 6 - 4, 1000, 900, 800);
	}
	LightningStorm::Active = true;
	Expect_Light("light: the lightning storm goes before both", 0, 800 + 7 * 2 - 3, 800 + 7 * 6 - 3, 1000, 900, 800);
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	NukeFlash::Status = 0;

	// The caps: 2000 at the top, 0 at the bottom.
	scenario.AmbientCurrent = 250;
	Expect_Light("light: capped at 2000", 0, 2500 + 10, 2500 + 90, 1000, 900, 800);
	scenario.AmbientCurrent = -50;
	Expect_Light("light: held at 0", 0, -500 + 10, -500 + 90, 1000, 900, 800);

	// A plain white light: the cell takes the plain LightConvert.
	scenario.AmbientCurrent = 80;
	scenario.NormalLighting.Tint.Red = 100;
	scenario.NormalLighting.Tint.Green = 100;
	scenario.NormalLighting.Tint.Blue = 100;
	alignas(LightConvertClass) static unsigned char storage[2][sizeof(LightConvertClass)];
	LightConvertClass * const plain = reinterpret_cast<LightConvertClass *>(storage[0]);
	LightConvertClass * const own = reinterpret_cast<LightConvertClass *>(storage[1]);
	plain->RefCount = 0;
	plain->Color1[0] = plain->Color1[1] = plain->Color1[2] = 1000;
	// What ScenarioClass::ScenarioLighting makes of (1000, 1000, 1000) at
	// detail level 2: the low five bits go.
	own->RefCount = 4;
	own->Color1[0] = own->Color1[1] = own->Color1[2] = 992;
	LightConvertClass * items[1] = {plain};
	LentArray<LightConvertClass *> lent(LightConvertClass::Array, items, 1);
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;

	LightConvertClass * got = nullptr;
	int five[5] = {};
	cell.LightConvert = nullptr;
	cell.GetLightConvert(&got, &five[0], &five[1], &five[2], &five[3], &five[4]);
	Check("GetLightConvert: a map cell without one gets the light's", got == plain && five[0] == 0x10000 && five[1] == 0
		&& five[2] == 810 && five[3] == 810 && five[4] == 890);
	cell.LightConvert = own;
	cell.GetLightConvert(&got, &five[0], &five[1], &five[2], &five[3], &five[4]);
	Check("GetLightConvert: the cell's own while its colour fits", got == own && cell.LightConvert == own);
	own->Color1[1] = 960;
	cell.GetLightConvert(&got, &five[0], &five[1], &five[2], &five[3], &five[4]);
	Check("GetLightConvert: not when its colour is another", got == plain && cell.LightConvert == own && own->RefCount == 4);

	// InitLightConvert without an object: the numbers are worked out;
	// a LightConvert of another colour is dropped (its reference only in
	// a game) and the light's taken.
	Game::IsActive = true;
	cell.InitLightConvert(nullptr, 1, 2, 3, 4, 5);
	Check("InitLightConvert: a stale object is replaced", cell.LightConvert == plain && own->RefCount == 3
		&& plain->RefCount == 1);
	Check("InitLightConvert: the numbers worked out", cell.Intensity == 0x10000u && cell.Ambient == 0
		&& cell.Intensity_Normal == 810 && cell.Intensity_Terrain == 810 && cell.Color1_Blue == 890
		&& cell.Color2_Red == 1000 && cell.Color2_Green == 1000 && cell.Color2_Blue == 1000);
	Game::IsActive = false;
	own->Color1[1] = 992;
	cell.LightConvert = own;
	cell.InitLightConvert(nullptr, 1, 2, 3, 4, 5);
	Check("InitLightConvert: a fitting object is kept", cell.LightConvert == own && own->RefCount == 3
		&& plain->RefCount == 1 && cell.Intensity_Normal == 810);
	cell.LightConvert = nullptr;

	ScreenSurface::Primary = savedPrimary;
	LightSourceClass::Array.Count = savedLights;
	GameOptionsClass::Instance.DetailLevel = savedDetail;
	LightningStorm::Active = savedStorm;
	PsyDom::Status = savedDominator;
	NukeFlash::Status = savedNuke;
}

void Test_GroundBuildable()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	bool const savedClear = GroundType::Array[static_cast<int>(LandType::Clear)].Buildable;
	bool const savedWater = GroundType::Array[static_cast<int>(LandType::Water)].Buildable;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = true;
	GroundType::Array[static_cast<int>(LandType::Water)].Buildable = false;
	Check("IsGroundBuildable: clear ground", cell.IsGroundBuildable());
	cell.Land = LandType::Water;
	Check("IsGroundBuildable: by the land", !cell.IsGroundBuildable());
	cell.Land = LandType::Clear;
	cell.SlopeIndex = 1;
	Check("IsGroundBuildable: not on a ramp", !cell.IsGroundBuildable());
	cell.SlopeIndex = 0;
	// A building in the way counts only while the game is active.
	FakeTechno unit;
	FakeTechno building(AbstractType::Building);
	cell.FirstObject = &unit;
	unit.NextObject = &building;
	Game::IsActive = false;
	Check("IsGroundBuildable: objects are not looked at outside a game", cell.IsGroundBuildable());
	Game::IsActive = true;
	Check("IsGroundBuildable: a building stands here", !cell.IsGroundBuildable());
	unit.NextObject = nullptr;
	Check("IsGroundBuildable: other objects do not matter", cell.IsGroundBuildable());
	Game::IsActive = false;
	cell.FirstObject = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Buildable = savedClear;
	GroundType::Array[static_cast<int>(LandType::Water)].Buildable = savedWater;
}

// A building that is hidden from everybody (slot 26 answers 5).
class Hidden : public FakeBuilding
{
public:
	int VisualCharacter(short, HouseClass *) const override { return 5; }
};

void Test_Colour()
{
	world.Reset();
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	// Tiles 20 (two variants), 21 (the clear tile) and 22 (20's second
	// variant): each piece has 13 levels of two colours.
	static IsometricTileTypeClass tiles[3];
	static unsigned short blocks[3][2][26];
	static unsigned short * pieces[3][2];
	for (int t = 0; t < 3; ++t) {
		for (int piece = 0; piece < 2; ++piece) {
			for (int i = 0; i < 26; ++i) {
				blocks[t][piece][i] = static_cast<unsigned short>(0x1000 * (t + 1) + 0x100 * piece + i);
			}
			pieces[t][piece] = blocks[t][piece];
		}
		tiles[t].CellColors.Items = pieces[t];
		tiles[t].CellColors.Count = 2;
		tiles[t].CellColors.Capacity = 2;
		tiles[t].VariantCount = 1;
	}
	static IsometricTileTypeClass * tileItems[23] = {};
	tileItems[20] = &tiles[0];
	tileItems[21] = &tiles[1];
	tileItems[22] = &tiles[2];
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, tileItems, 23);
	int const savedClear = IsometricTileTypeClass::ClearTile;
	IsometricTileTypeClass::ClearTile = 21;

	CellClass & cell = world.At(5, 5);
	bool flag = true;
	// The ground: piece 1 of tile 20 at level 3: its words 6 and 7.
	cell.IsoTileTypeIndex = 20;
	cell.SubTileIndex = 1;
	cell.Level = 3;
	Check("GetColour: the tile's two colours", cell.GetColour(&flag, false) == 0x11061107u && !flag);
	cell.Level = 12;
	Check("GetColour: level 12", cell.GetColour(&flag, false) == 0x11181119u);
	// Levels 13 and 14 (and a negative one): the executable reads behind
	// (before) the tile's 13 levels, garbage in the game; FIX
	// CellColourLevelBound shows level 12 for them, level 0 below.
	if constexpr (Fixes::Enabled) {
		cell.Level = 13;
		Check("GetColour: level 13 shows level 12 (fix)", cell.GetColour(&flag, false) == 0x11181119u);
		cell.Level = 14;
		Check("GetColour: level 14 shows level 12 (fix)", cell.GetColour(&flag, false) == 0x11181119u);
		cell.Level = -1;
		Check("GetColour: a negative level shows level 0 (fix)", cell.GetColour(&flag, false) == 0x11001101u);
	}
	cell.Level = 0;
	// A piece the tile lacks: the executable reads its colours' entry past
	// the list (garbage); FIX IsoTileCellColorsBound answers no colours.
	if constexpr (Fixes::Enabled) {
		cell.SubTileIndex = 5;
		Check("GetColour: a piece the tile lacks is black (fix)", cell.GetColour(&flag, false) == 0u);
	}
	// No tile: the clear tile.
	cell.SubTileIndex = 0;
	cell.IsoTileTypeIndex = 0xFFFF;
	Check("GetColour: no tile, the clear tile", cell.GetColour(&flag, false) == 0x20002001u);
	// A tile with two variants: the one GetTileVariant picks for the cell.
	cell.IsoTileTypeIndex = 20;
	tiles[0].VariantCount = 2;
	tiles[0].NextVariant = &tiles[2];
	// (GetTileVariant and GetVariant are verified on their own.)
	int const variant = cell.GetTileVariant(20, 2);
	Check("GetColour: the tile's variant",
		cell.GetColour(&flag, false) == (tiles[0].GetVariant(variant) == &tiles[0] ? 0x10001001u : 0x30003001u));
	tiles[0].VariantCount = 1;

	// A bridge head: overlay type 0x18's frame colour is black without a
	// picture, so its radar colour (248, 4, 8), packed 5-6-5: 0xF821.
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	overlayItems[0x18]->RadarColor = ColorStruct{248, 4, 8};
	Check("GetColour: a bridge head", cell.GetColour(&flag, false) == 0xF821F821u && !flag);
	Check("GetColour: a bridge head, terrain only", cell.GetColour(&flag, true) == 0xF821F821u);
	cell.Flags = 0;

	// A building: the owner's scheme colour, entry unknown_314 of its
	// palette, as a word or a byte.
	static BuildingTypeClass type;
	static HouseClass owner;
	owner.ColorSchemeIndex = 1;
	alignas(ColorScheme) static unsigned char schemeStorage[sizeof(ColorScheme)];
	ColorScheme * const scheme = reinterpret_cast<ColorScheme *>(schemeStorage);
	alignas(LightConvertClass) static unsigned char convertStorage[sizeof(LightConvertClass)];
	LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(convertStorage);
	static unsigned short words[32];
	static unsigned char bytes[32];
	words[16] = 0x1234;
	bytes[16] = 0x56;
	scheme->unknown_314 = 16;
	scheme->LightConvert = convert;
	convert->BytesPerPixel = 2;
	convert->PaletteData = words;
	ColorScheme * schemeItems[2] = {nullptr, scheme};
	LentArray<ColorScheme *> lentSchemes(ColorScheme::Array, schemeItems, 2);
	Game::IsActive = true;
	{
		FakeBuilding building;
		building.Type = &type;
		building.Owner = &owner;
		cell.FirstObject = &building;
		flag = true;
		Check("GetColour: a building, 16-bit", cell.GetColour(&flag, false) == 0x12341234u && !flag);
		convert->BytesPerPixel = 1;
		convert->PaletteData = bytes;
		Check("GetColour: a building, 8-bit", cell.GetColour(&flag, false) == 0x00560056u);
		// The ground instead: asked for, or the building does not show.
		Check("GetColour: terrain only", cell.GetColour(&flag, true) == 0x10001001u);
		type.Invisible = true;
		Check("GetColour: an Invisible type", cell.GetColour(&flag, false) == 0x10001001u);
		type.Invisible = false;
		type.InvisibleInGame = true;
		Check("GetColour: an InvisibleInGame type", cell.GetColour(&flag, false) == 0x10001001u);
		type.InvisibleInGame = false;
		cell.FirstObject = nullptr;
		building.Owner = nullptr;
	}
	{
		Hidden hidden;
		hidden.Type = &type;
		hidden.Owner = &owner;
		cell.FirstObject = &hidden;
		Check("GetColour: a hidden building", cell.GetColour(&flag, false) == 0x10001001u);
		cell.FirstObject = nullptr;
		hidden.Owner = nullptr;
	}
	Game::IsActive = false;
	std::printf("note: GetColour's bridge colour from a picture (OverlayTypeClass::GetFrameColor) is not pinned\n");

	for (IsometricTileTypeClass & tile : tiles) {
		tile.CellColors.Items = nullptr;
		tile.CellColors.Count = 0;
		tile.CellColors.Capacity = 0;
		tile.NextVariant = nullptr;
	}
	IsometricTileTypeClass::ClearTile = savedClear;
	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
}

void Test_ResetAll()
{
	world.Reset();
	FakeSurface surface;
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &surface;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	int const converts = ConvertClass::Array.Count;

	// Two lights to throw away.
	LightConvertClass::Array.Clear();
	LightConvertClass * const old1 = LightConvertClass::InitLightConvert(1000, 1000, 1000);
	LightConvertClass * const old2 = LightConvertClass::InitLightConvert(600, 600, 600);
	Check("ResetAll: two lights to start with", old1 != nullptr && old2 != nullptr && LightConvertClass::Array.Count == 2);
	alignas(LightConvertClass) static unsigned char storage[sizeof(LightConvertClass)];
	LightConvertClass * const stale = reinterpret_cast<LightConvertClass *>(storage);
	// The first cells the map's iterator visits.
	world.At(1, 4).LightConvert = stale;
	world.At(2, 3).LightConvert = stale;
	MapClass::InvalidCell.LightConvert = stale;
	MapClass::InvalidCell.MapCoords = CellStruct{-1, -1};

	LightConvertClass::ResetAll();
	Check("ResetAll: one light left", LightConvertClass::Array.Count == 1);
	if (LightConvertClass::Array.Count == 1) {
		LightConvertClass * const made = LightConvertClass::Array.Items[0];
		Check("ResetAll: a new plain one", made != nullptr && made->Color1[0] == 1000 && made->Color1[1] == 1000
			&& made->Color1[2] == 1000);
		Check("ResetAll: the stand-in cell takes it", MapClass::InvalidCell.LightConvert == made && made->RefCount == 1
			&& MapClass::InvalidCell.Intensity == 0x10000u && MapClass::InvalidCell.Intensity_Normal == 1000);
		Check("ResetAll: the map's cells forget theirs", world.At(1, 4).LightConvert == nullptr
			&& world.At(2, 3).LightConvert == nullptr);
		Check("ResetAll: the old ones left the palette list", ConvertClass::Array.Count == converts + 1);
		MapClass::InvalidCell.LightConvert = nullptr;
		delete made;
	}
	LightConvertClass::Array.Clear();
	ScreenSurface::Primary = savedPrimary;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		// The overlay decides the ground by itself, so that
		// RecalcAttributes needs no tile.
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	overlays[0x7E].IsVeins = true;
	overlays[0x7F].IsVeins = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);

	Test_VeinNeighbours();
	Test_CanGrow();
	Test_ActivateVeins();
	Test_GrowVeins();
	Test_KillStranded();
	Test_BlowUpBridge();
	Test_LayBridge();
	Test_Lighting();
	Test_LightOnMap();
	Test_GroundBuildable();
	Test_Colour();
	Test_ResetAll();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

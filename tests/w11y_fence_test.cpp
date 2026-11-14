// BuildingClass laser fences (wave 11a, BuildingClass work).
// VERIFIES 0x452BB0 (BuildingClass::FindLaserFencePost (?))
// VERIFIES 0x4533A0 (BuildingClass::CreateEndPost)
// VERIFIES 0x453060 (BuildingClass::RemoveLaserFence (?))
// VERIFIES 0x453240 (BuildingClass::RemoveLaserFenceAt (?))
//
// Expected values by hand from the pseudocode and the disassembly: the
// frames a fence takes are the constants of CreateEndPost (lit: first,
// middle, last per direction; dark: 8 east-west, 12 north-south).
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000);   // only compared
HouseClass * const Theirs = reinterpret_cast<HouseClass *>(0x2000);

// A fence post or section standing on a cell.
struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, int x, int y, unsigned short facing = 0)
	{
		Type = type;
		Owner = Ours;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		HasPower = true;
		StuffEnabled = true;
		PrimaryFacing.SetCurrent(DirStruct{facing, 0});
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing()
	{
		// Off the cell again (it is the first object unless a test put
		// something in front).
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this); // the destructor is real (tests/fakes.h)
	}
	CellClass * Cell;
};

unsigned short const East = 0x4000; // a section lying east-west
unsigned short const North = 0;     // a section lying north-south

BuildingTypeClass & PostType()
{
	static BuildingTypeClass type;
	type.LaserFencePost = true;
	type.GuardRange = 4 * 256; // four cells
	return type;
}

BuildingTypeClass & FenceType()
{
	static BuildingTypeClass type;
	type.LaserFence = true;
	return type;
}

BuildingTypeClass & PlainType()
{
	static BuildingTypeClass type;
	return type;
}

void Test_FindLaserFencePost()
{
	Standing a(&PostType(), 5, 5);
	Standing f1(&FenceType(), 6, 5, East);
	Standing f2(&FenceType(), 7, 5, East);
	Standing b(&PostType(), 8, 5);
	// East of a: two sections, then the post.
	Check("find: the first building ends the search unless told to go through fences",
		a.FindLaserFencePost(2, false, -1) == nullptr);
	Check("find: through the owner's fence to the post", a.FindLaserFencePost(2, true, -1) == &b);
	Check("find: a range of two cells stops short", a.FindLaserFencePost(2, true, 2) == nullptr);
	Check("find: a range of three reaches it", a.FindLaserFencePost(2, true, 3) == &b);
	Check("find: no range, nothing", a.FindLaserFencePost(2, true, 0) == nullptr);
	Check("find: nothing the other way", a.FindLaserFencePost(6, true, -1) == nullptr);
	// The post's own reach is its GuardRange in cells, at least one.
	PostType().GuardRange = 2 * 256;
	Check("find: the post's reach is its GuardRange", a.FindLaserFencePost(2, true, -1) == nullptr);
	PostType().GuardRange = 0;
	Check("find: a reach of at least one cell", b.FindLaserFencePost(6, false, -1) == nullptr
		&& f2.FindLaserFencePost(2, false, -1) == &b);
	PostType().GuardRange = 4 * 256;
	// A section lying the other way, or another house's, ends the walk.
	f2.PrimaryFacing.SetCurrent(DirStruct{North, 0});
	Check("find: a section lying the other way ends the walk", a.FindLaserFencePost(2, true, -1) == nullptr);
	f2.PrimaryFacing.SetCurrent(DirStruct{East, 0});
	f1.Owner = Theirs;
	Check("find: another house's section ends the walk", a.FindLaserFencePost(2, true, -1) == nullptr);
	f1.Owner = Ours;
	b.Owner = Theirs;
	Check("find: another house's post is not found", a.FindLaserFencePost(2, true, -1) == nullptr);
	b.Owner = Ours;
	// The post right beside is found without going through anything, and
	// a building that is neither post nor fence ends the search.
	Check("find: the neighbour post", f2.FindLaserFencePost(2, false, 1) == &b);
	Standing plain(&PlainType(), 5, 6);
	Standing far(&PostType(), 5, 7);
	Check("find: another building in the way", a.FindLaserFencePost(4, true, -1) == nullptr);
}

void Test_CreateEndPost()
{
	static WarheadTypeClass warhead;
	world.Rules.C4Warhead = &warhead;
	// East-west fence of two sections between two working posts.
	{
		Standing a(&PostType(), 5, 5);
		Standing f1(&FenceType(), 6, 5, East);
		Standing f2(&FenceType(), 7, 5, East);
		Standing b(&PostType(), 8, 5);
		FakeTechno unit(AbstractType::Unit);
		unit.Health = 50;
		FakeTechno bullet(AbstractType::Bullet);
		bullet.Health = 50;
		f1.NextObject = &unit;
		unit.NextObject = &bullet;
		f1.LaserFenceFrame = 12;
		f2.LaserFenceFrame = 12;
		f1.NeedsRedraw = false;
		f2.NeedsRedraw = false;
		a.CreateEndPost(false);
		// Direction east: first 1, middle 0, last 2.
		Check("post: lit, the first section", f1.LaserFenceFrame == 1 && f1.NeedsRedraw);
		Check("post: lit, the last section", f2.LaserFenceFrame == 2 && f2.NeedsRedraw);
		Check("post: what stands in the fence takes its own health as damage", unit.DamagesReceived == 1
			&& unit.LastDamage == 50 && unit.LastDamageWarhead == &warhead && unit.LastDamageAttacker == &f1
			&& unit.LastDamageIgnoredDefenses && unit.LastDamagePreventedEscape && unit.LastDamageHouse == nullptr
			&& unit.LastDamageDistance == 0);
		Check("post: only units, aircraft and infantry", bullet.DamagesReceived == 0 && f1.DamagesReceived == 0);
		// Not forced and already lit: left alone.
		f1.LaserFenceFrame = 7;
		a.CreateEndPost(false);
		Check("post: a lit fence is left alone unless forced", f1.LaserFenceFrame == 7 && unit.DamagesReceived == 1);
		a.CreateEndPost(true);
		Check("post: forced", f1.LaserFenceFrame == 1 && unit.DamagesReceived == 2);
		// From the other post, direction west: first 2, middle 0, last 1.
		b.CreateEndPost(true);
		Check("post: from the other end", f2.LaserFenceFrame == 2 && f1.LaserFenceFrame == 1);
		// The post goes dark: 8 for an east-west fence, nothing hurt.
		a.HasPower = false;
		a.CreateEndPost(false);
		Check("post: dark, frame 8 east-west", f1.LaserFenceFrame == 8 && f2.LaserFenceFrame == 8
			&& unit.DamagesReceived == 3);
		a.CreateEndPost(false);
		Check("post: a dark fence is left alone unless forced", f1.LaserFenceFrame == 8);
		// The other post not working is dark as well.
		a.HasPower = true;
		b.StuffEnabled = false;
		f1.LaserFenceFrame = 1;
		a.CreateEndPost(true);
		Check("post: the far post switched off, dark", f1.LaserFenceFrame == 8 && f2.LaserFenceFrame == 8);
		b.StuffEnabled = true;
		// A post being sold holds nothing up; one that is dead or in limbo
		// does nothing at all.
		a.CurrentMission = Mission::Selling;
		f1.LaserFenceFrame = 1;
		a.CreateEndPost(true);
		Check("post: being sold, dark", f1.LaserFenceFrame == 8);
		a.CurrentMission = Mission::Guard;
		f1.LaserFenceFrame = 12;
		a.IsAlive = false;
		a.CreateEndPost(true);
		a.IsAlive = true;
		a.InLimbo = true;
		a.CreateEndPost(true);
		a.InLimbo = false;
		Check("post: a dead post or one in limbo does nothing", f1.LaserFenceFrame == 12);
		f1.NextObject = nullptr;
		unit.NextObject = nullptr;
	}
	// One section between the posts: the frame that is both ends (3
	// east-west, 7 north-south).
	{
		Standing a(&PostType(), 5, 5);
		Standing f(&FenceType(), 6, 5, East);
		Standing b(&PostType(), 7, 5);
		a.CreateEndPost(true);
		Check("post: a single east-west section", f.LaserFenceFrame == 3);
	}
	{
		Standing a(&PostType(), 5, 5);
		Standing f(&FenceType(), 5, 6, North);
		Standing b(&PostType(), 5, 7);
		a.CreateEndPost(true);
		Check("post: a single north-south section", f.LaserFenceFrame == 7);
		b.HasPower = false;
		a.CreateEndPost(true);
		Check("post: dark, frame 12 north-south", f.LaserFenceFrame == 12);
	}
	// North-south, three sections: south of a first 6, middle 4, last 5;
	// north of b first 5, middle 4, last 6.
	{
		Standing a(&PostType(), 5, 4);
		Standing f1(&FenceType(), 5, 5, North);
		Standing f2(&FenceType(), 5, 6, North);
		Standing f3(&FenceType(), 5, 7, North);
		Standing b(&PostType(), 5, 8);
		a.CreateEndPost(true);
		Check("post: southward frames", f1.LaserFenceFrame == 6 && f2.LaserFenceFrame == 4 && f3.LaserFenceFrame == 5);
		b.CreateEndPost(true);
		Check("post: northward frames", f3.LaserFenceFrame == 5 && f2.LaserFenceFrame == 4 && f1.LaserFenceFrame == 6);
		// A section of the wrong lie beside the post is no fence of its.
		f1.PrimaryFacing.SetCurrent(DirStruct{East, 0});
		f1.LaserFenceFrame = 99;
		a.CreateEndPost(true);
		Check("post: a section lying the other way is not touched", f1.LaserFenceFrame == 99);
	}
	// Not a post: nothing.
	{
		Standing a(&PlainType(), 5, 5);
		Standing f(&FenceType(), 6, 5, East);
		f.LaserFenceFrame = 99;
		a.CreateEndPost(true);
		Check("post: only a post", f.LaserFenceFrame == 99);
	}
	world.Rules.C4Warhead = nullptr;
}

void Test_RemoveLaserFence()
{
	static WarheadTypeClass warhead;
	world.Rules.C4Warhead = &warhead;
	int const destroyed = DestroyedObjects.Count;
	{
		Standing a(&PostType(), 5, 5);
		Standing f1(&FenceType(), 6, 5, East);
		Standing f2(&FenceType(), 7, 5, East);
		Standing b(&PostType(), 8, 5);
		// Blown up: each section takes its own health from the C4 warhead.
		f1.Health = 80;
		f2.Health = 60;
		a.RemoveLaserFence(2, true);
		Check("remove: blown up", f1.DamagesReceived == 1 && f1.LastDamage == 80 && f1.LastDamageWarhead == &warhead
			&& f1.LastDamageAttacker == nullptr && f1.LastDamageIgnoredDefenses && f1.LastDamagePreventedEscape
			&& f2.DamagesReceived == 1 && f2.LastDamage == 60 && f1.UnInits == 0);
		Check("remove: the post at the end is not a section", b.DamagesReceived == 0 && b.UnInits == 0);
		// Removed: UnInit each, as far as the reach goes.
		PostType().GuardRange = 256;
		a.RemoveLaserFence(2, false);
		Check("remove: one cell of reach", f1.UnInits == 1 && f2.UnInits == 0);
		PostType().GuardRange = 4 * 256;
		a.RemoveLaserFence(2, false);
		Check("remove: both sections", f1.UnInits == 2 && f2.UnInits == 1 && b.UnInits == 0);
		// Another house's section, or one lying the other way, ends it.
		f1.Owner = Theirs;
		a.RemoveLaserFence(2, false);
		Check("remove: another house's section ends the walk", f1.UnInits == 2 && f2.UnInits == 1);
		f1.Owner = Ours;
		// Only a post does this.
		f1.RemoveLaserFence(2, false);
		Check("remove: only a post", f2.UnInits == 1);
	}
	{
		// From a section: the post its facing points to (east) takes the
		// fence down westward.
		Standing a(&PostType(), 5, 5);
		Standing f1(&FenceType(), 6, 5, East);
		Standing f2(&FenceType(), 7, 5, East);
		Standing b(&PostType(), 8, 5);
		CellStruct const at{6, 5};
		BuildingClass::RemoveLaserFenceAt(&at);
		Check("remove at: the east post takes down the fence back to the cell", f1.UnInits == 1 && f2.UnInits == 1
			&& a.UnInits == 0 && b.UnInits == 0);
		// No building, or no fence, on the cell: nothing.
		CellStruct const empty{9, 9};
		BuildingClass::RemoveLaserFenceAt(&empty);
		CellStruct const post{5, 5};
		BuildingClass::RemoveLaserFenceAt(&post);
		Check("remove at: only a fence section", f1.UnInits == 1 && a.UnInits == 0);
	}
	{
		// A fence that ends in nothing loses only the section itself.
		Standing f1(&FenceType(), 6, 5, East);
		Standing f2(&FenceType(), 7, 5, East);
		CellStruct const at{6, 5};
		BuildingClass::RemoveLaserFenceAt(&at);
		Check("remove at: no post at the end, the section alone", f1.UnInits == 1 && f2.UnInits == 0);
	}
	{
		// So does one that ends in another building.
		Standing f1(&FenceType(), 6, 5, East);
		Standing plain(&PlainType(), 7, 5);
		CellStruct const at{6, 5};
		BuildingClass::RemoveLaserFenceAt(&at);
		Check("remove at: another building at the end, the section alone", f1.UnInits == 1 && plain.UnInits == 0);
	}
	DestroyedObjects.Count = destroyed;
	world.Rules.C4Warhead = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	Game::IsActive = true; // CellClass::GetBuilding looks at the cells only in a running game
	Test_FindLaserFencePost();
	Test_CreateEndPost();
	Test_RemoveLaserFence();
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

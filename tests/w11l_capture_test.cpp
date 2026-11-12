// Mind control (wave 11b, lower range).
// VERIFIES 0x471890 (CaptureManagerClass::CaptureManagerClass)
// VERIFIES 0x4729C0 (CaptureManagerClass::~CaptureManagerClass)
// VERIFIES 0x472140 (CaptureManagerClass::FreeAll)
// VERIFIES 0x471FF0 (CaptureManagerClass::FreeUnit)
// VERIFIES 0x471F90 (CaptureManagerClass::ForgetUnit (?))
// VERIFIES 0x472330 (CaptureManagerClass::SetOriginalOwnerToCivilian (?))
// VERIFIES 0x471D40 (CaptureManagerClass::CaptureUnit)
// VERIFIES 0x472160 (CaptureManagerClass::DrawLinks)
// VERIFIES 0x4728E0 (CaptureManagerClass::Save)
// VERIFIES 0x472720 (CaptureManagerClass::Load)
//
// Expected values by hand from the disassembly. DecideUnitFate (0x4723B0)
// and ObjectClass::DrawALinkTo (0x704E40) are pending seams: handlers note
// what they were given. The ring animation is real (the wave 10a world).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "side/sideclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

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

// Frees the animations made since (AnimClass has no converted destructor).
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

// A controller whose FLH answers the weapon index it was asked for.
class Controller : public FakeTechno
{
public:
	using FakeTechno::FakeTechno;
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		Weapons.push_back(weaponIndex);
		*result = CoordStruct{weaponIndex * 10 + base.X, 7, 9};
		return result;
	}
	mutable std::vector<int> Weapons;
};

ControlNode * Node(TechnoClass * unit, HouseClass * owner)
{
	ControlNode * const node = new ControlNode;
	node->Unit = unit;
	node->OriginalOwner = owner;
	return node;
}

struct Fate
{
	CaptureManagerClass * Manager;
	TechnoClass * Unit;
};

void Test_ConstructAndDestroy()
{
	int const before = CaptureManagerClass::Array.Count;
	{
		CaptureManagerClass manager;
		Check("ctor: one unit, nobody's, delay 30", manager.MaxControlNodes == 1 && manager.Owner == nullptr
			&& !manager.InfiniteMindControl && !manager.OverloadDeathSoundPlayed && manager.OverloadPipState == 0
			&& manager.OverloadDamageDelay == 0x1E && manager.ControlNodes.Count == 0
			&& manager.ControlNodes.CapacityIncrement == 10);
		Check("ctor: registered", CaptureManagerClass::Array.Count == before + 1
			&& CaptureManagerClass::Array.Items[before] == &manager);
	}
	Check("dtor: unregistered", CaptureManagerClass::Array.Count == before);
}

void Test_Free()
{
	HouseClass houseA;
	HouseClass houseB;
	HouseClass houseC;
	UnitTypeClass type;
	type.MindClearedSound = -1;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno first(AbstractType::Unit);
	first.TypePtr = &type;
	first.Owner = &houseA;
	FakeTechno second(AbstractType::Unit);
	second.TypePtr = &type;
	second.Owner = &houseA;
	FakeAnim ring;

	std::vector<Fate> fates;
	Pending::Handler fate(0x4723B0, [&](CaptureManagerClass * self, TechnoClass * unit) {
		fates.push_back(Fate{self, unit});
	});

	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.ControlNodes.AddItem(Node(&first, &houseB));
	manager.ControlNodes.AddItem(Node(&second, &houseC));
	first.MindControlledBy = &controller;
	first.MindControlRingAnim = &ring;
	second.MindControlledBy = &controller;

	Check("free: null refused", !manager.FreeUnit(nullptr));
	Check("free: an unknown unit is no failure", manager.FreeUnit(&controller) && manager.ControlNodes.Count == 2);
	Check("free: the first", manager.FreeUnit(&first));
	Check("free: back to its house, announced", first.OwningHousesSet == 1 && first.LastOwningHouseSet == &houseB
		&& first.LastOwningHouseAnnounce);
	Check("free: the ring went", ring.UnInits == 1 && first.MindControlRingAnim == nullptr);
	Check("free: no longer controlled, the node gone", first.MindControlledBy == nullptr && manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &second);
	Check("free: the fate decided", fates.size() == 1 && fates[0].Manager == &manager && fates[0].Unit == &first);

	// FreeAll: what is left, from the last node.
	manager.ControlNodes.AddItem(Node(&first, &houseC));
	fates.clear();
	manager.FreeAll();
	Check("free all: every node, the last first", manager.ControlNodes.Count == 0 && fates.size() == 2
		&& fates[0].Unit == &first && fates[1].Unit == &second);
	Check("free all: each to its own house", first.LastOwningHouseSet == &houseC && second.LastOwningHouseSet == &houseC);

	// ForgetUnit: every node of the unit goes, the unit keeps its house.
	manager.ControlNodes.AddItem(Node(&first, &houseB));
	manager.ControlNodes.AddItem(Node(&second, &houseB));
	manager.ControlNodes.AddItem(Node(&first, &houseC));
	int const sets = first.OwningHousesSet;
	fates.clear();
	Check("forget: true", manager.ForgetUnit(&first));
	Check("forget: both nodes of the unit gone, nothing else done", manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &second && first.OwningHousesSet == sets && fates.empty());
	Check("forget: unknown unit, still true", manager.ForgetUnit(&controller) && manager.ControlNodes.Count == 1);
	manager.ForgetUnit(&second);
}

void Test_Civilian()
{
	HouseClass houseA;
	HouseClass civilian;
	HouseClass civilian2;
	HouseTypeClass soviet;
	HouseTypeClass neutral;
	soviet.SideIndex = 0;
	neutral.SideIndex = 1;
	houseA.Type = &soviet;
	civilian.Type = &neutral;
	civilian2.Type = &neutral;
	FakeTechno unit(AbstractType::Unit);
	FakeTechno other(AbstractType::Unit);

	SideClass sides[2];
	std::strcpy(sides[0].ID, "Soviet");
	std::strcpy(sides[1].ID, "civilian");
	SideClass * sideItems[2] = {&sides[0], &sides[1]};
	LentArray<SideClass *> lentSides(SideClass::Array, sideItems, 2);
	HouseClass * houses[3] = {&houseA, &civilian, &civilian2};
	HouseClass ** const oldItems = HouseClass::ArrayItems;
	int const oldCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;

	CaptureManagerClass manager;
	ControlNode a{&unit, &houseA, {}};
	ControlNode b{&other, &houseA, {}};
	ControlNode c{&unit, &houseA, {}};
	ControlNode * nodes[3] = {&a, &b, &c};
	manager.ControlNodes.SetCapacity(3, nodes);
	manager.ControlNodes.Count = 3;
	Check("civilian: found", manager.SetOriginalOwnerToCivilian(&unit));
	Check("civilian: the first civilian house, the unit's nodes only", a.OriginalOwner == &civilian
		&& c.OriginalOwner == &civilian && b.OriginalOwner == &houseA);

	// No house of the Civilian side: false, nothing changed.
	civilian.Type = &soviet;
	civilian2.Type = &soviet;
	a.OriginalOwner = &houseA;
	Check("civilian: none", !manager.SetOriginalOwnerToCivilian(&unit) && a.OriginalOwner == &houseA);
	// No Civilian side at all: -1 matches no house either.
	std::strcpy(sides[1].ID, "Allied");
	Check("civilian: no such side", !manager.SetOriginalOwnerToCivilian(&unit));

	manager.ControlNodes.Count = 0;
	manager.ControlNodes.SetCapacity(0);
	HouseClass::ArrayItems = oldItems;
	HouseClass::ArrayCount = oldCount;
}

void Test_Capture(World & world)
{
	Cleanup cleanup;
	HouseClass houseA;
	HouseClass houseB;
	UnitTypeClass type;
	type.MindControlRingOffset = 100;
	AnimTypeClass ringType;
	std::strcpy(ringType.ID, "MINDANIM");
	ringType.End = 10;
	ringType.LoopEnd = 8;
	ringType.Rate = 1;
	world.Rules.ControlledAnimationType = &ringType;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno target(AbstractType::Unit);
	target.Owner = &houseB;
	target.TypePtr = &type;
	target.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	FakeTechno earlier(AbstractType::Unit);
	earlier.Owner = &houseA;
	earlier.TypePtr = &type;

	std::vector<Fate> fates;
	Pending::Handler fate(0x4723B0, [&](CaptureManagerClass * self, TechnoClass * unit) {
		fates.push_back(Fate{self, unit});
	});

	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.MaxControlNodes = 1;
	manager.ControlNodes.AddItem(Node(&earlier, &houseB));
	type.MindClearedSound = -1;

	Check("capture: null refused", !manager.CaptureUnit(nullptr));
	target.SetOwningHouseResult = false;
	Check("capture: a refused change of hands", !manager.CaptureUnit(&target));
	Check("capture: a one-unit controller let the earlier unit go first", manager.ControlNodes.Count == 0
		&& earlier.LastOwningHouseSet == &houseB && fates.size() == 1 && fates[0].Unit == &earlier);
	target.SetOwningHouseResult = true;
	fates.clear();
	Unsorted::CurrentFrame = 100;
	Check("capture: taken", manager.CaptureUnit(&target));
	Check("capture: to the controller's house, announced", target.LastOwningHouseSet == &houseA
		&& target.LastOwningHouseAnnounce);
	Check("capture: one node with the original house", manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &target && manager.ControlNodes.Items[0]->OriginalOwner == &houseB);
	// MERGE: MindControlAttackLineFrames is not declared in RulesClass yet,
	// so the timer is started with 0 frames.
	Check("capture: the link timer started now", manager.ControlNodes.Items[0]->LinkDrawTimer.StartTime == 100
		&& manager.ControlNodes.Items[0]->LinkDrawTimer.TimeLeft == 0);
	Check("capture: controlled by the controller", target.MindControlledBy == &controller);
	Check("capture: stopped (Guard)", target.CurrentMission == Mission::Guard);
	Check("capture: the fate decided", fates.size() == 1 && fates[0].Unit == &target);
	AnimClass * const ring = target.MindControlRingAnim;
	Check("capture: the ring follows the unit", ring != nullptr && ring->Type == &ringType && ring->OwnerObject == &target);
	Check("capture: not on a building, no ZAdjust", ring == nullptr || ring->ZAdjust == 0);

	// A simple deployer deploying (Unload) keeps its mission. (Selling and
	// being built are refused by CanCapture before the test is reached.)
	manager.MaxControlNodes = 3;
	UnitTypeClass deployerType;
	deployerType.IsSimpleDeployer = true;
	deployerType.MindClearedSound = -1;
	FakeUnit deployer;
	deployer.Type = &deployerType;
	deployer.Owner = &houseB;
	deployer.Location = target.Location;
	deployer.CurrentMission = Mission::Unload;
	deployer.QueuedMission = Mission::None;
	Check("capture: a deploying simple deployer", manager.CaptureUnit(&deployer) && manager.ControlNodes.Count == 2);
	Check("capture: it keeps deploying", deployer.CurrentMission == Mission::Unload && deployer.QueuedMission == Mission::None);
	deployerType.IsSimpleDeployer = false;
	deployer.MindControlRingAnim = nullptr;

	for (int i = manager.ControlNodes.Count - 1; i >= 0; --i) {
		delete manager.ControlNodes.Items[i];
	}
	manager.ControlNodes.Count = 0;
	target.MindControlRingAnim = nullptr;
	world.Rules.ControlledAnimationType = nullptr;
}

void Test_DrawLinks()
{
	HouseClass houseA;
	houseA.Color = ColorStruct{10, 20, 30};
	UnitTypeClass type;
	type.LeptonMindControlOffset = 40;
	Controller controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno selected(AbstractType::Unit);
	selected.TypePtr = &type;
	selected.Location = CoordStruct{100, 200, 300};
	selected.IsSelected = true;
	FakeTechno timed(AbstractType::Unit);
	timed.TypePtr = &type;
	timed.Location = CoordStruct{400, 500, 600};
	FakeTechno quiet(AbstractType::Unit);
	quiet.TypePtr = &type;

	CaptureManagerClass manager;
	manager.Owner = &controller;
	ControlNode a{&selected, nullptr, {}};
	ControlNode b{&quiet, nullptr, {}};
	ControlNode c{&timed, nullptr, {}};
	a.LinkDrawTimer.StartTime = -1;
	b.LinkDrawTimer.StartTime = -1;
	c.LinkDrawTimer.StartTime = -1;
	c.LinkDrawTimer.TimeLeft = 5;
	ControlNode * nodes[3] = {&a, &b, &c};
	manager.ControlNodes.SetCapacity(3, nodes);
	manager.ControlNodes.Count = 3;

	struct Link
	{
		ObjectClass * Self;
		int From[3];
		int To[3];
		ColorStruct Color;
	};
	std::vector<Link> links;
	Pending::Handler draw(0x704E40, [&](ObjectClass * self, int sx, int sy, int sz, int dx, int dy, int dz, ColorStruct color) {
		links.push_back(Link{self, {sx, sy, sz}, {dx, dy, dz}, color});
	});
	manager.DrawLinks();
	// From the last node: the timed one (index 2), then the selected one
	// (index 0); the quiet one has neither.
	Check("links: two, the last node first", links.size() == 2 && controller.Weapons.size() == 2
		&& controller.Weapons[0] == -3 && controller.Weapons[1] == -1);
	if (links.size() == 2) {
		Check("links: from the FLH", links[0].From[0] == -30 && links[0].From[1] == 7 && links[0].From[2] == 9
			&& links[1].From[0] == -10);
		Check("links: to the unit raised by its offset", links[0].To[0] == 400 && links[0].To[1] == 500
			&& links[0].To[2] == 640 && links[1].To[0] == 100 && links[1].To[2] == 340);
		Check("links: in the house colour, drawn by the controller", links[0].Self == &controller
			&& links[0].Color.R == 10 && links[0].Color.G == 20 && links[0].Color.B == 30);
	}

	// The controller selected: every link.
	links.clear();
	controller.IsSelected = true;
	manager.DrawLinks();
	Check("links: all while the controller is selected", links.size() == 3);

	manager.ControlNodes.Count = 0;
	manager.ControlNodes.SetCapacity(0);
}

// A stream over a byte vector: written at the end, read from the start.
struct MemStream : IStream
{
	long Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Cursor + count > Bytes.size()) {
			return static_cast<long>(0x80004005u);
		}
		std::memcpy(buffer, Bytes.data() + Cursor, count);
		Cursor += count;
		if (read != nullptr) {
			*read = count;
		}
		return 0;
	}
	long Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Cursor = 0;
};

unsigned Word(std::vector<unsigned char> const & bytes, std::size_t offset)
{
	return static_cast<unsigned>(bytes[offset]) | static_cast<unsigned>(bytes[offset + 1]) << 8
		| static_cast<unsigned>(bytes[offset + 2]) << 16 | static_cast<unsigned>(bytes[offset + 3]) << 24;
}

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

bool Swizzled(void * field, unsigned id)
{
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		if (old.Items[i].Pointer == field && old.Items[i].ID == id) {
			return true;
		}
	}
	return false;
}

void Test_SaveLoad()
{
	HouseClass houseA;
	HouseClass houseB;
	FakeTechno controller(AbstractType::Infantry);
	FakeTechno first(AbstractType::Unit);
	FakeTechno second(AbstractType::Unit);
	CaptureManagerClass saved;
	saved.Owner = &controller;
	saved.MaxControlNodes = 3;
	saved.InfiniteMindControl = true;
	saved.OverloadPipState = 2;
	saved.OverloadDamageDelay = 17;
	ControlNode a{&first, &houseA, {}};
	ControlNode b{&second, &houseB, {}};
	ControlNode * nodes[2] = {&a, &b};
	saved.ControlNodes.SetCapacity(2, nodes);
	saved.ControlNodes.Count = 2;

	MemStream stream;
	Check("save: S_OK", saved.Save(&stream, 0) == 0);
	// The id (4 bytes) and the 0x50-byte image, then the count and per node
	// the original owner and the unit.
	std::size_t const tail = 4 + 0x50;
	Check("save: the image", stream.Bytes.size() == tail + 4 + 2 * 8 && Word(stream.Bytes, 4 + 0x3C) == 3
		&& stream.Bytes[4 + 0x40] == 1 && Word(stream.Bytes, 4 + 0x44) == 2 && Word(stream.Bytes, 4 + 0x48) == Id(&controller)
		&& Word(stream.Bytes, 4 + 0x4C) == 17);
	Check("save: the nodes", Word(stream.Bytes, tail) == 2 && Word(stream.Bytes, tail + 4) == Id(&houseA)
		&& Word(stream.Bytes, tail + 8) == Id(&first) && Word(stream.Bytes, tail + 12) == Id(&houseB)
		&& Word(stream.Bytes, tail + 16) == Id(&second));

	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	Unsorted::CurrentFrame = 250;
	{
		CaptureManagerClass loaded;
		Check("load: S_OK", loaded.Load(&stream) == 0);
		Check("load: the fields", loaded.MaxControlNodes == 3 && loaded.InfiniteMindControl && loaded.OverloadPipState == 2
			&& loaded.OverloadDamageDelay == 17);
		Check("load: two new nodes, timers run out", loaded.ControlNodes.Count == 2
			&& loaded.ControlNodes.Items[0] != &a && loaded.ControlNodes.Items[0]->LinkDrawTimer.StartTime == 250
			&& loaded.ControlNodes.Items[0]->LinkDrawTimer.TimeLeft == 0);
		if (loaded.ControlNodes.Count == 2) {
			Check("load: five pointers swizzled", SwizzleManagerClass::Instance.Swizzles_Old.Count == 5
				&& Swizzled(&loaded.Owner, Id(&controller))
				&& Swizzled(&loaded.ControlNodes.Items[0]->OriginalOwner, Id(&houseA))
				&& Swizzled(&loaded.ControlNodes.Items[0]->Unit, Id(&first))
				&& Swizzled(&loaded.ControlNodes.Items[1]->OriginalOwner, Id(&houseB))
				&& Swizzled(&loaded.ControlNodes.Items[1]->Unit, Id(&second)));
		}
		for (int i = 0; i < loaded.ControlNodes.Count; ++i) {
			delete loaded.ControlNodes.Items[i];
		}
		loaded.ControlNodes.Count = 0;
	}
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();

	// A short stream: the read failure is handed on.
	MemStream empty;
	CaptureManagerClass broken;
	Check("load: a failed read", static_cast<int>(broken.Load(&empty)) < 0);

	saved.ControlNodes.Count = 0;
	saved.ControlNodes.SetCapacity(0);
}

} // namespace

int main()
{
	static World world;
	Test_ConstructAndDestroy();
	Test_Free();
	Test_Civilian();
	Test_Capture(world);
	Test_DrawLinks();
	Test_SaveLoad();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

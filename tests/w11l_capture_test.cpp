// Mind control (wave 11b, lower range).
// VERIFIES 0x471890 (CaptureManagerClass::CaptureManagerClass)
// VERIFIES 0x4729C0 (CaptureManagerClass::~CaptureManagerClass)
// VERIFIES 0x4719A0 (CaptureManagerClass::~CaptureManagerClass, the plain destructor: the same body)
// VERIFIES 0x472140 (CaptureManagerClass::FreeAll)
// VERIFIES 0x471FF0 (CaptureManagerClass::FreeUnit)
// VERIFIES 0x471F90 (CaptureManagerClass::ForgetUnit (?))
// VERIFIES 0x472330 (CaptureManagerClass::SetOriginalOwnerToCivilian (?))
// VERIFIES 0x471D40 (CaptureManagerClass::CaptureUnit)
// VERIFIES 0x472160 (CaptureManagerClass::DrawLinks)
// VERIFIES 0x4728E0 (CaptureManagerClass::Save)
// VERIFIES 0x472720 (CaptureManagerClass::Load)
//
// Expected values by hand from the disassembly. DecideUnitFate (0x4723B0,
// converted in wave 12a and verified by w12a_capture_test) is real: with
// every AICapture table of the rules {0, 0, 0, 100} it queues Hunt for a
// unit of a computer house, which marks the fate as decided. The links
// (ObjectClass::DrawALinkTo, converted in wave 12a) are drawn on a
// recording surface: their end dots tell which link went where (the
// screen points from the converted TacticalClass::CoordsToClient). The
// ring animation is real (the wave 10a world).
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "mission/missioncontrolclass.h"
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
				// Out of the drawing layers first: a later Submit sorts
				// against what the layers hold.
				DisplayClass::Instance.Remove(anim);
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

// A surface that records the dots filled and counts the lines drawn.
class Canvas : public Surface
{
public:
	struct Fill
	{
		RectangleStruct Rect;
		unsigned Color;
	};
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(Fill{rect, color});
		return true;
	}
	bool DrawLine(Point2D const *, Point2D const *, unsigned) override
	{
		++Lines;
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	std::vector<Fill> Fills;
	int Lines = 0;
};

// Whether `rect` is the 3 x 3 dot of a link end at `coords`.
bool Dot(RectangleStruct const & rect, CoordStruct const & coords)
{
	Point2D point;
	TacticalClass::Instance->CoordsToClient(&coords, &point);
	point.Y += DSurface::ViewBounds.Y;
	return rect.X == point.X - 2 && rect.Y == point.Y - 2 && rect.Width == 3 && rect.Height == 3;
}

ControlNode * Node(TechnoClass * unit, HouseClass * owner)
{
	ControlNode * const node = new ControlNode;
	node->Unit = unit;
	node->OriginalOwner = owner;
	return node;
}

// Every AICapture table {0, 0, 0, 100}: whatever the case, a roll of 1 to
// 100 picks choice 4, Hunt (DecideUnitFate queues it with slot 122). The
// controller's house needs a country for its money (Available_Money).
struct HuntTables
{
	explicit HuntTables(HouseClass & controllerHouse)
	{
		RulesClass & rules = *RulesClass::Instance;
		for (DynamicVectorClass<int> * table : {&rules.AICaptureNormal, &rules.AICaptureWounded,
				 &rules.AICaptureLowPower, &rules.AICaptureLowMoney}) {
			table->Clear();
			for (int chance : {0, 0, 0, 100}) {
				table->AddItem(chance);
			}
		}
		controllerHouse.Type = &Country;
	}
	~HuntTables()
	{
		RulesClass & rules = *RulesClass::Instance;
		rules.AICaptureNormal.Clear();
		rules.AICaptureWounded.Clear();
		rules.AICaptureLowPower.Clear();
		rules.AICaptureLowMoney.Clear();
	}
	HouseTypeClass Country;
};

// Whether DecideUnitFate ran for `unit` since its queue was emptied.
bool Decided(TechnoClass const & unit)
{
	return unit.QueuedMission == Mission::Hunt;
}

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

	HuntTables hunt(houseA);
	first.QueuedMission = Mission::None;
	second.QueuedMission = Mission::None;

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
	Check("free: the fate decided", Decided(first) && !Decided(second));

	// FreeAll: what is left, from the last node.
	manager.ControlNodes.AddItem(Node(&first, &houseC));
	first.QueuedMission = Mission::None;
	manager.FreeAll();
	Check("free all: every node, the last first", manager.ControlNodes.Count == 0 && Decided(first) && Decided(second));
	Check("free all: each to its own house", first.LastOwningHouseSet == &houseC && second.LastOwningHouseSet == &houseC);

	// ForgetUnit: every node of the unit goes, the unit keeps its house.
	manager.ControlNodes.AddItem(Node(&first, &houseB));
	manager.ControlNodes.AddItem(Node(&second, &houseB));
	manager.ControlNodes.AddItem(Node(&first, &houseC));
	int const sets = first.OwningHousesSet;
	first.QueuedMission = Mission::None;
	Check("forget: true", manager.ForgetUnit(&first));
	Check("forget: both nodes of the unit gone, nothing else done", manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &second && first.OwningHousesSet == sets && !Decided(first));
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
	// Infantry: CaptureUnit reads UnitClass::Type of a unit, which a
	// FakeTechno does not have (the deploying unit below is a FakeUnit).
	FakeTechno target(AbstractType::Infantry);
	target.Owner = &houseB;
	target.TypePtr = &type;
	target.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	FakeTechno earlier(AbstractType::Unit);
	earlier.Owner = &houseA;
	earlier.TypePtr = &type;

	HuntTables hunt(houseA);
	target.QueuedMission = Mission::None;
	earlier.QueuedMission = Mission::None;

	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.MaxControlNodes = 1;
	manager.ControlNodes.AddItem(Node(&earlier, &houseB));
	type.MindClearedSound = -1;

	Check("capture: null refused", !manager.CaptureUnit(nullptr));
	target.SetOwningHouseResult = false;
	Check("capture: a refused change of hands", !manager.CaptureUnit(&target));
	Check("capture: a one-unit controller let the earlier unit go first", manager.ControlNodes.Count == 0
		&& earlier.LastOwningHouseSet == &houseB && Decided(earlier) && !Decided(target));
	target.SetOwningHouseResult = true;
	Unsorted::CurrentFrame = 100;
	world.Rules.MindControlAttackLineFrames = 15;
	Check("capture: taken", manager.CaptureUnit(&target));
	Check("capture: to the controller's house, announced", target.LastOwningHouseSet == &houseA
		&& target.LastOwningHouseAnnounce);
	Check("capture: one node with the original house", manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &target && manager.ControlNodes.Items[0]->OriginalOwner == &houseB);
	// MindControlAttackLineFrames (+0x310) frames.
	Check("capture: the link timer started now", manager.ControlNodes.Items[0]->LinkDrawTimer.StartTime == 100
		&& manager.ControlNodes.Items[0]->LinkDrawTimer.TimeLeft == 15);
	world.Rules.MindControlAttackLineFrames = 0;
	Check("capture: controlled by the controller", target.MindControlledBy == &controller);
	Check("capture: stopped (Guard)", target.CurrentMission == Mission::Guard);
	Check("capture: the fate decided", Decided(target));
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
	houseB.IsHumanPlayer = true; // DecideUnitFate leaves a human house's unit alone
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

// Library Alpha 6 (RockPatch 1.08 SE): a capture armed by an
// IsPermaControlled=true MindControl warhead takes the target for good, as
// the Psychic Dominator: no node and no controller, MindControlledByAUnit,
// the PermaControlledAnimationType ring; a one-unit controller keeps its
// linked unit. Unarmed (Alpha 5, or no MindControl), nothing changes.
void Test_PermaCapture(World & world)
{
	Cleanup cleanup;
	HouseClass houseA;
	HouseClass houseB;
	UnitTypeClass type;
	type.MindControlRingOffset = 100;
	type.MindClearedSound = -1;
	AnimTypeClass ringType;
	std::strcpy(ringType.ID, "PERMANIM");
	ringType.End = 10;
	ringType.LoopEnd = 8;
	ringType.Rate = 1;
	world.Rules.PermaControlledAnimationType = &ringType;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno target(AbstractType::Infantry);
	target.Owner = &houseB;
	target.TypePtr = &type;
	target.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	target.QueuedMission = Mission::None;
	FakeTechno earlier(AbstractType::Unit);
	earlier.Owner = &houseA;
	earlier.TypePtr = &type;
	earlier.QueuedMission = Mission::None;
	HuntTables hunt(houseA);

	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.MaxControlNodes = 1;
	manager.ControlNodes.AddItem(Node(&earlier, &houseB));

	WarheadTypeClass * const warhead = new WarheadTypeClass("W11LPERM"); // never deleted
	CCINIClass ini;
	ini.WriteString("W11LPERM", "IsPermaControlled", "true");
	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Library::Read_Warhead_Type(warhead, &ini);
	warhead->MindControl = true;
	Library::Alpha6::Arm_Perma(warhead);
	Check("perma: alpha5 does not read the key", !Library::Alpha6::Perma_Armed());
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_Warhead_Type(warhead, &ini);
	warhead->MindControl = false;
	Library::Alpha6::Arm_Perma(warhead);
	Check("perma: not without MindControl", !Library::Alpha6::Perma_Armed());
	warhead->MindControl = true;
	Library::Alpha6::Arm_Perma(warhead);
	Check("perma: armed", Library::Alpha6::Perma_Armed());
	Check("perma: taken", manager.CaptureUnit(&target));
	Check("perma: one capture only", !Library::Alpha6::Perma_Armed());
	Check("perma: to the controller's house, announced", target.LastOwningHouseSet == &houseA
		&& target.LastOwningHouseAnnounce);
	Check("perma: no node, no controller; the linked unit kept", manager.ControlNodes.Count == 1
		&& manager.ControlNodes.Items[0]->Unit == &earlier && target.MindControlledBy == nullptr
		&& target.MindControlledByAUnit);
	Check("perma: stopped (Guard), the fate decided", target.CurrentMission == Mission::Guard && Decided(target));
	AnimClass * const ring = target.MindControlRingAnim;
	Check("perma: the permanent ring follows it", ring != nullptr && ring->Type == &ringType
		&& ring->OwnerObject == &target && ring->ZAdjust == 0);

	for (int i = manager.ControlNodes.Count - 1; i >= 0; --i) {
		delete manager.ControlNodes.Items[i];
	}
	manager.ControlNodes.Count = 0;
	target.MindControlRingAnim = nullptr;
	world.Rules.PermaControlledAnimationType = nullptr;
	Library::Clear();
}

// Library Gamma 1 (Ares 0.1): MindControl.Permanent=yes with MindControl
// as the Psychic Dominator: one controlled by another is let go and taken,
// a permanent one taken again (its ring replaced), no node limit; the
// iron-curtained and one's own still refused. Alpha 6's key is not read.
void Test_PermaCaptureGamma1(World & world)
{
	Cleanup cleanup;
	HouseClass houseA;
	HouseClass houseB;
	HouseClass houseC;
	UnitTypeClass type;
	type.MindControlRingOffset = 100;
	type.MindClearedSound = -1;
	AnimTypeClass ringType;
	std::strcpy(ringType.ID, "G1PERMANIM");
	ringType.End = 10;
	ringType.LoopEnd = 8;
	ringType.Rate = 1;
	world.Rules.PermaControlledAnimationType = &ringType;
	FakeTechno controller(AbstractType::Infantry);
	controller.Owner = &houseA;
	FakeTechno rival(AbstractType::Infantry);
	rival.Owner = &houseC;
	FakeTechno target(AbstractType::Infantry);
	target.Owner = &houseC;
	target.TypePtr = &type;
	target.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	target.QueuedMission = Mission::None;
	FakeTechno first(AbstractType::Unit);
	first.Owner = &houseA;
	first.TypePtr = &type;
	FakeTechno second(AbstractType::Unit);
	second.Owner = &houseA;
	second.TypePtr = &type;
	HuntTables hunt(houseA);
	houseB.Type = &hunt.Country; // the houses' money (DecideUnitFate)
	houseC.Type = &hunt.Country;

	CaptureManagerClass manager;
	manager.Owner = &controller;
	manager.MaxControlNodes = 2;
	manager.ControlNodes.AddItem(Node(&first, &houseB));
	manager.ControlNodes.AddItem(Node(&second, &houseB));
	CaptureManagerClass rivalManager;
	rivalManager.Owner = &rival;
	rival.CaptureManager = &rivalManager;
	rivalManager.MaxControlNodes = 3;
	rivalManager.ControlNodes.AddItem(Node(&target, &houseB));
	target.MindControlledBy = &rival;

	WarheadTypeClass * const warhead = new WarheadTypeClass("G1PERM"); // never deleted
	CCINIClass ini;
	ini.WriteString("G1PERM", "IsPermaControlled", "true");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(warhead, &ini);
	warhead->MindControl = true;
	Library::Alpha6::Arm_Perma(warhead);
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: Alpha 6's key not read", !Library::Alpha6::Perma_Armed() && !Library::Gamma1::Perma_Armed());
	ini.WriteString("G1PERM", "MindControl.Permanent", "yes");
	Library::Read_Warhead_Type(warhead, &ini);
	warhead->MindControl = false;
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: not without MindControl", !Library::Gamma1::Perma_Armed());
	warhead->MindControl = true;
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: armed", Library::Gamma1::Perma_Armed() && !manager.CanCapture(&target));
	Check("gamma1 perma: taken past the node limit, from its controller", manager.CaptureUnit(&target));
	Check("gamma1 perma: one capture only", !Library::Gamma1::Perma_Armed());
	Check("gamma1 perma: the rival let it go", rivalManager.ControlNodes.Count == 0);
	Check("gamma1 perma: to the controller's house, no node, no controller", target.LastOwningHouseSet == &houseA
		&& manager.ControlNodes.Count == 2 && target.MindControlledBy == nullptr && target.MindControlledByAUnit);
	AnimClass * const ring = target.MindControlRingAnim;
	Check("gamma1 perma: the permanent ring", ring != nullptr && ring->Type == &ringType && ring->OwnerObject == &target);

	// Taken again by another house: the old ring goes.
	CaptureManagerClass rivalPerma;
	rivalPerma.Owner = &rival;
	rivalPerma.MaxControlNodes = 0;
	target.Owner = &houseA;
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: a permanent one taken again", rivalPerma.CaptureUnit(&target)
		&& target.LastOwningHouseSet == &houseC && target.MindControlRingAnim != nullptr
		&& target.MindControlRingAnim != ring);
	target.Owner = &houseC;
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: not one's own", !rivalPerma.CaptureUnit(&target) && !Library::Gamma1::Perma_Armed());
	target.Owner = &houseB;
	target.IronCurtainTimer.Start(100);
	Library::Gamma1::Arm_Perma(warhead);
	Check("gamma1 perma: not the iron-curtained", !rivalPerma.CaptureUnit(&target));
	target.IronCurtainTimer.TimeLeft = 0;

	for (int i = manager.ControlNodes.Count - 1; i >= 0; --i) {
		delete manager.ControlNodes.Items[i];
	}
	manager.ControlNodes.Count = 0;
	rival.CaptureManager = nullptr;
	target.MindControlRingAnim = nullptr;
	world.Rules.PermaControlledAnimationType = nullptr;
	Library::Clear();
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

	// The links on a recording surface, the view moved over them, the
	// colours packed 8:8:8.
	Canvas canvas;
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &canvas;
	int const shifts[3] = {Drawing::RedShiftLeft, Drawing::GreenShiftLeft, Drawing::BlueShiftLeft};
	Drawing::RedShiftLeft = 16;
	Drawing::GreenShiftLeft = 8;
	Drawing::BlueShiftLeft = 0;
	Point2D const savedPos = TacticalClass::Instance->TacticalPos;
	TacticalClass::Instance->TacticalPos = Point2D{-320, -200};
	manager.DrawLinks();
	// From the last node: the timed one (index 2), then the selected one
	// (index 0); the quiet one has neither. Each link: a dot at each end,
	// 32 pieces.
	Check("links: two, the last node first", canvas.Fills.size() == 4 && canvas.Lines == 64
		&& controller.Weapons.size() == 2 && controller.Weapons[0] == -3 && controller.Weapons[1] == -1);
	if (canvas.Fills.size() == 4) {
		Check("links: from the FLH", Dot(canvas.Fills[0].Rect, CoordStruct{-30, 7, 9})
			&& Dot(canvas.Fills[2].Rect, CoordStruct{-10, 7, 9}));
		Check("links: to the unit raised by its offset", Dot(canvas.Fills[1].Rect, CoordStruct{400, 500, 640})
			&& Dot(canvas.Fills[3].Rect, CoordStruct{100, 200, 340}));
		Check("links: in the house colour", canvas.Fills[0].Color == (10u << 16 | 20u << 8 | 30u)
			&& canvas.Fills[3].Color == (10u << 16 | 20u << 8 | 30u));
	}

	// The controller selected: every link.
	canvas.Fills.clear();
	controller.IsSelected = true;
	manager.DrawLinks();
	Check("links: all while the controller is selected", canvas.Fills.size() == 6);
	TacticalClass::Instance->TacticalPos = savedPos;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::GreenShiftLeft = shifts[1];
	Drawing::BlueShiftLeft = shifts[2];
	DSurface::Composite = savedComposite;

	manager.ControlNodes.Count = 0;
	manager.ControlNodes.SetCapacity(0);
}

// A stream over a byte vector: written at the end, read from the start.
struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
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
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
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
	Test_PermaCapture(world);
	Test_PermaCaptureGamma1(world);
	Test_DrawLinks();
	Test_SaveLoad();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

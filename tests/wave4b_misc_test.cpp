// VERIFIES 0x410410 (AbstractClass::ComputeCRC), 0x4104F0 (GetDestination),
// 0x410540 (GetCenterCoords), 0x410490 (GetOwningHouseIndex), 0x410440
// (IsDead), 0x4C2C10 (EBolt::~EBolt), 0x4C2B40 (GetSourceCoords), 0x4A9770
// (DisplayClass::Remove), 0x4308B0 (BeaconClass::VisibleToPlayer), 0x436BE0
// (BuildingLightClass::SetBehaviour), 0x4370B0 (WhatAmI), 0x4369E0
// (GetType), 0x4369F0 (InWhichLayer), 0x4399A0 (BounceClass::GetCoords),
// 0x4399E0 (GetDrawingMatrix), 0x459F60 (CoordStruct ==), 0x487EE0
// (RectangleStruct - Point2D), 0x4C1B50 (Point2D magnitude), 0x48E5A0
// (ControlClass::Action), 0x48E620 (Draw), 0x48E600 (MakePeer), 0x48E610
// (GetID), 0x48E570 (copy), 0x420960 (AlphaShapeClass constructor), 0x420E70
// (PointerExpired), 0x420D80 (WhatAmI), 0x4CA580 (FactoryClass::
// PointerExpired), 0x41B910 (AircraftClass::IsStrange). Expected values
// worked out by hand from the pseudocode and disassembly.
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "alphashape/alphashapeclass.h"
#include "beacon/beaconclass.h"
#include "bounce/bounceclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "ebolt/ebolt.h"
#include "factory/factoryclass.h"
#include "graphics/matrix3d.h"
#include "graphics/shpstruct.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "ui/controlclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class RecordingGadget : public GadgetClass
{
public:
	RecordingGadget() : GadgetClass(0, 0, 10, 10, 0, false) {}
	bool Draw(bool forced) override
	{
		++Draws;
		LastForced = forced;
		return true;
	}
	void PeerToPeer(unsigned flags, unsigned * key, GadgetClass * sendTo) override
	{
		++Peers;
		PeerFlags = flags;
		PeerKey = *key;
		PeerFrom = sendTo;
	}
	int Draws = 0;
	bool LastForced = true;
	int Peers = 0;
	unsigned PeerFlags = 0;
	unsigned PeerKey = 0;
	GadgetClass * PeerFrom = nullptr;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// AbstractClass
	{
		FakeTechno techno(AbstractType::Unit);
		techno.UniqueID = 1234;
		techno.Dirty = true;
		CRCEngine expected;
		expected(1234);
		expected(true);
		CRCEngine actual;
		techno.AbstractClass::ComputeCRC(actual);
		Check("ComputeCRC feeds the id and the dirty flag", actual() == expected());
		techno.Location = CoordStruct{7, 8, 9};
		CoordStruct coords;
		techno.GetDestination(&coords, nullptr);
		Check("GetDestination is the position", coords == CoordStruct{7, 8, 9});
		techno.GetCenterCoords(&coords);
		Check("GetCenterCoords is the position", coords == CoordStruct{7, 8, 9});
		Check("GetOwningHouseIndex without a house", techno.AbstractClass::GetOwningHouseIndex() == -1);
		CellClass cell;
		Check("quirk: the base answers dead (a cell does not override it)", cell.IsDead());
	}

	// EBolt
	{
		FakeUnit tank;
		tank.Location = CoordStruct{100, 200, 300};
		CoordStruct coords;
		{
			EBolt bolt;
			bolt.GetSourceCoords(&coords);
			Check("no owner: the zero position", coords == CoordStruct{0, 0, 0});
			bolt.Owner = &tank;
			bolt.WeaponSlot = 1;
			tank.ElectricBolt = &bolt;
			bolt.GetSourceCoords(&coords);
			Check("the owner's firing position (the fake's GetFLH is its Location)", coords == CoordStruct{100, 200, 300});
		}
		Check("the destructor unhooks the owner", tank.ElectricBolt == nullptr);
	}

	// DisplayClass::Remove
	{
		DisplayClass display;
		FakeTechno a(AbstractType::Unit), b(AbstractType::Unit), c(AbstractType::Unit);
		for (LayerClass & layer : LayerArray) {
			layer.Clear();
		}
		LayerArray[2].AddItem(&a);
		LayerArray[2].AddItem(&b);
		LayerArray[2].AddItem(&c);
		b.LastLayer = Layer::Ground;
		display.Remove(&b);
		Check("removed from its layer", LayerArray[2].Count == 2 && LayerArray[2].Items[0] == &a && LayerArray[2].Items[1] == &c
			&& b.LastLayer == Layer::None);
		// Wrong LastLayer: every layer is swept, every occurrence goes.
		LayerArray[3].AddItem(&a);
		LayerArray[3].AddItem(&a);
		a.LastLayer = Layer::Underground;
		display.Remove(&a);
		Check("swept out of every layer", LayerArray[2].Count == 1 && LayerArray[2].Items[0] == &c && LayerArray[3].Count == 0
			&& a.LastLayer == Layer::None);
		display.Remove(&c);
		Check("no LastLayer: left alone", LayerArray[2].Count == 1);
		display.Remove(nullptr);
		for (LayerClass & layer : LayerArray) {
			layer.Clear();
		}
	}

	// BeaconClass::VisibleToPlayer
	{
		HouseClass player, other;
		player.ArrayIndex = 0;
		other.ArrayIndex = 1;
		HouseClass * houses[2] = {&player, &other};
		HouseClass::ArrayItems = houses;
		HouseClass::ArrayCount = 2;
		HouseClass::CurrentPlayer = &player;
		BeaconClass beacon;
		beacon.HouseID = 1;
		Check("no house: hidden", !beacon.VisibleToPlayer());
		beacon.Bitfield = BeaconClass::HasHouse;
		Check("not allied: hidden", !beacon.VisibleToPlayer());
		player.Allies = 1u << 1;
		Check("allied one way: hidden", !beacon.VisibleToPlayer());
		other.Allies = 1u << 0;
		Check("allied both ways: shown", beacon.VisibleToPlayer());
		other.Defeated = true;
		Check("a defeated house's beacon is hidden", !beacon.VisibleToPlayer());
		other.Defeated = false;
		beacon.HouseID = 0;
		Check("the player's own", beacon.VisibleToPlayer());
		HouseClass::ArrayItems = nullptr;
		HouseClass::ArrayCount = 0;
		HouseClass::CurrentPlayer = nullptr;
	}

	// BuildingLightClass::SetBehaviour
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		CellClass centre, corner, far;
		centre.MapCoords = CellStruct{10, 10};
		corner.MapCoords = CellStruct{11, 11};
		far.MapCoords = CellStruct{13, 10};
		cells[10 * 0x200 + 10] = &centre;
		cells[11 * 0x200 + 11] = &corner;
		cells[10 * 0x200 + 13] = &far;
		HouseClass us, them;
		us.ArrayIndex = 0;
		them.ArrayIndex = 1;
		FakeBuilding tower;
		tower.Owner = &us;
		FakeBuildingLight light;
		light.OwnerObject = &tower;
		light.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
		light.Speed = 3.5;
		FakeTechno friendlyTank(AbstractType::Unit), enemyTank(AbstractType::Unit), enemySoldier(AbstractType::Infantry),
			tooFar(AbstractType::Unit);
		friendlyTank.Owner = &us;
		enemyTank.Owner = &them;
		enemySoldier.Owner = &them;
		tooFar.Owner = &them;
		friendlyTank.Location = light.Location;
		enemyTank.Location = CoordStruct{11 * 256 + 128, 11 * 256 + 128, 0};
		enemySoldier.Location = CoordStruct{10 * 256 + 200, 10 * 256 + 128, 0};
		tooFar.Location = CoordStruct{13 * 256, 10 * 256, 0};
		centre.FirstObject = &friendlyTank;
		friendlyTank.NextObject = &enemySoldier;
		corner.FirstObject = &enemyTank;
		far.FirstObject = &tooFar;
		light.SetBehaviour(SpotlightBehaviour::Sweep);
		Check("Sweep: speed zeroed, no following", light.Speed == 0.0 && light.BehaviourMode == SpotlightBehaviour::Sweep
			&& light.FollowingObject == nullptr);
		light.SetBehaviour(SpotlightBehaviour::Follow);
		Check("Follow picks the nearest enemy in the 3x3", light.FollowingObject == &enemySoldier
			&& light.BehaviourMode == SpotlightBehaviour::Follow);
		centre.FirstObject = &friendlyTank;
		friendlyTank.NextObject = nullptr;
		light.SetBehaviour(SpotlightBehaviour::Follow);
		Check("then the one in the corner cell", light.FollowingObject == &enemyTank);
		corner.FirstObject = nullptr;
		light.SetBehaviour(SpotlightBehaviour::Follow);
		Check("nobody in range keeps the old object", light.FollowingObject == &enemyTank);
		Check("the other slots", light.WhatAmI() == AbstractType::BuildingLight && light.GetType() == nullptr
			&& light.InWhichLayer() == Layer::Air);
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	// BounceClass
	{
		BounceClass bounce;
		bounce.Coords = Vector3D<float>{10.75f, -3.5f, 1e9f};
		CoordStruct coords;
		bounce.GetCoords(&coords);
		Check("GetCoords truncates each float", coords.X == 10 && coords.Y == -3 && coords.Z == 1000000000);
		bounce.CurrentAngle = Quaternion{0.0f, 0.0f, 0.0f, 1.0f};
		Matrix3D matrix;
		bounce.GetDrawingMatrix(&matrix);
		Check("the identity quaternion draws the identity", matrix.row[0][0] == 1.0f && matrix.row[1][1] == 1.0f
			&& matrix.row[2][2] == 1.0f && matrix.row[0][1] == 0.0f && matrix.row[1][0] == 0.0f && matrix.row[2][3] == 0.0f);
	}

	// The structure operators
	{
		Check("CoordStruct ==", CoordStruct{1, 2, 3} == CoordStruct{1, 2, 3} && !(CoordStruct{1, 2, 3} == CoordStruct{1, 2, 4}));
		RectangleStruct const moved = RectangleStruct{10, 20, 30, 40} - Point2D{3, 5};
		Check("RectangleStruct - Point2D", moved.X == 7 && moved.Y == 15 && moved.Width == 30 && moved.Height == 40);
		Check("Point2D magnitude 3-4-5", Magnitude(Point2D{3, 4}) == 5);
		Check("Point2D magnitude truncates", Magnitude(Point2D{1, 1}) == 1 && Magnitude(Point2D{-10, 0}) == 10);
	}

	// ControlClass
	{
		ControlClass control(0x123, 1, 2, 3, 4, static_cast<unsigned>(GadgetFlag::RightPress), false);
		RecordingGadget peer;
		Check("GetID", control.GetID() == 0x123);
		Check("no peer yet", control.SendTo == nullptr);
		control.MakePeer(&peer);
		Check("MakePeer", control.SendTo == &peer);
		control.Draw(true);
		Check("Draw draws the peer unforced", peer.Draws == 1 && !peer.LastForced);
		unsigned key = 99;
		control.Action(0, &key, KeyModifier::None);
		Check("no input leaves the key alone", key == 99 && peer.Peers == 1 && peer.PeerFlags == 0 && peer.PeerFrom == &control);
		control.Action(static_cast<unsigned>(GadgetFlag::LeftPress), &key, KeyModifier::None);
		Check("a press gives the id with bit 15", key == 0x8123 && peer.PeerKey == 0x8123);
		control.Action(static_cast<unsigned>(GadgetFlag::RightRelease), &key, KeyModifier::None);
		Check("a right release on a right-press gadget adds bit 14", key == 0xC123);
		ControlClass plain(0, 1, 2, 3, 4, 0, false);
		plain.Action(static_cast<unsigned>(GadgetFlag::RightRelease), &key, KeyModifier::None);
		Check("an id of 0 gives 0", key == 0);
		ControlClass copy(control);
		Check("the copy keeps id and peer", copy.ID == 0x123 && copy.SendTo == &peer && copy.X == 1 && copy.Height == 4);
	}

	// AlphaShapeClass and FactoryClass::PointerExpired
	{
		BuildingTypeClass type;
		SHPStruct image{0, 30, 40, 1};
		type.AlphaImage = &image;
		FakeObject object;
		object.TypePtr = &type;
		AlphaShapeClass::Array.Clear();
		int const before = PointerExpiredNotification::NotifyInvalidObject.Array.Count;
		AlphaShapeClass shape(&object, 5, 6);
		Check("attached with the image's size", shape.AttachedTo == &object && shape.AlphaImage == &image
			&& shape.Rect.X == 5 && shape.Rect.Y == 6 && shape.Rect.Width == 30 && shape.Rect.Height == 40
			&& !shape.IsObjectGone);
		Check("registered in both lists", AlphaShapeClass::Array.Count == 1 && AlphaShapeClass::Array.Items[0] == &shape
			&& PointerExpiredNotification::NotifyInvalidObject.Array.Count == before + 1);
		Check("WhatAmI", shape.WhatAmI() == AbstractType::AlphaShape);
		Check("the blend table", AlphaShapeClass::BlendTableBuilt && AlphaShapeClass::BlendTable[0x7F7F] == 127
			&& AlphaShapeClass::BlendTable[0xFFFF] == 255 && AlphaShapeClass::BlendTable[0x0100] == 0
			&& AlphaShapeClass::BlendTable[0x40FF] == 128 && AlphaShapeClass::BlendTable[0xFF40] == 128);
		FakeObject other;
		shape.PointerExpired(&other, true);
		Check("another object expiring changes nothing", !shape.IsObjectGone);
		shape.PointerExpired(&object, true);
		Check("the attached object expiring orphans the shape", shape.IsObjectGone);
		AlphaShapeClass::Array.Clear();
		PointerExpiredNotification::NotifyInvalidObject.Array.RemoveItem(before);

		FactoryClass factory;
		FakeTechno product(AbstractType::Unit);
		factory.Object = &product;
		factory.PointerExpired(&other, true);
		Check("the factory keeps a product that did not expire", factory.Object == &product);
		factory.PointerExpired(&product, true);
		Check("and forgets one that did", factory.Object == nullptr);

		// A type that is no missile (the executable takes a null type for
		// one, the rules' V3Rocket and DMisl being null, and asks its
		// locomotor).
		AircraftTypeClass planeType;
		FakeAircraft plane;
		plane.Type = &planeType;
		Check("an aircraft is strange while on the floor (not placed: false)", !plane.IsStrange());
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

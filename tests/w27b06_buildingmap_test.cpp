// BuildingClass helpers that read the map or the tactical view (wave 27,
// batch b06), on the wave 10a world. Expected values by hand from the
// disassembly:
// - 0x453D60 / 0x453DC0 (slots 60 / 61): the cell of the coordinates
//   (X and Y each divided by 256 toward zero: cdq, and 0xFF, add, sar 8,
//   kept as words) from 0x5657A0; the dword at +0x124 (OccupationFlags)
//   with bit 0x80 set / cleared (`or cl, 0x80` / `and cl, 0x7F`: the
//   other bits stay).
// - 0x455B90: the cell under Location (0x565730), its neighbours 0, 2,
//   4, 6 (0x481810) in turn; a neighbour's building (0x47C520, only in a
//   running game) whose type is a FirestormWall (+0x16C0), not in limbo
//   (+0x81) and alive (+0x90) sets bit (direction >> 1).
// - 0x457A10: slot 110's answer (EAX: its X and Y words) plus each
//   offset of the type's foundation (type slot 36 with 0: the type's
//   FoundationData list, up to 0x7FFF, 0x7FFF; 16-bit sums); false at
//   the first cell (0x5657A0) without Fogged (+0x140 & 0x400000), true
//   after the last.
// - 0x452940: slot 18's answer less the cell's 0x480A30 coordinates;
//   dx*dx + dz*dz + dy*dy through Math::sqrt (0x4CAC40) and _ftol, at
//   most PsychicDetectionRadius (+0x170C) << 8 (setle).
// - 0x4517D0: slot 43's answer (EAX, copied once); for each of the 21
//   Anims (+0x55C) not null, the slot's BuildingAnim Position (+0xF7C +
//   0x44 * slot) through TacticalClass::PixelToCoords (0x6D2360) plus that
//   answer, given to the animation's slot 109 (+0x1B4).
// - 0x43EEB0: nothing for the turret already up (+0x5FC) or a type with
//   TurretAnimIsVoxel (+0x16C5); otherwise DestroyNthAnim(9) (0x451E40)
//   and, unless -1, PlayAnim (0x451890) of the type's ImageFile (+0x1F8)
//   with "_" (0x818D7C) and the letter 'B' + turret in slot 9, damaged,
//   garrisoned and delay 0, then the turret recorded; for -1 the old
//   number stays.
// The animation positions are asked of TacticalClass::PixelToCoords and
// the cell coordinates of CellClass::GetCellCoords, the distance of
// Math::sqrt (each separately verified).
// VERIFIES 0x453D60
// VERIFIES 0x453DC0
// VERIFIES 0x455B90
// VERIFIES 0x457A10
// VERIFIES 0x452940
// VERIFIES 0x4517D0
// VERIFIES 0x43EEB0
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "trigger/destroyedobjects.h"

#include <algorithm>
#include <cstring>
#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

CoordStruct const Poison{-7777, -7777, -7777};

bool SameCoords(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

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

// The animations made since go again (AnimClass has no converted
// destructor: a deleted one stays listed).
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

// A building whose coordinate slots, when scripted, answer a buffer of
// their own and poison the one they are given.
class Probe : public FakeBuilding
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		if (!Scripted) {
			return BuildingClass::GetCoords(result);
		}
		++CoordsAsked;
		*result = Poison;
		Own = Answer;
		return &Own;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		if (!Scripted) {
			return BuildingClass::GetRenderCoords(result);
		}
		++RenderAsked;
		*result = Poison;
		OwnRender = RenderAnswer;
		return &OwnRender;
	}
	CellStruct * GetMapCoords(CellStruct * result) const override
	{
		if (!Scripted) {
			return BuildingClass::GetMapCoords(result);
		}
		++CellAsked;
		*result = CellStruct{-5000, -5000};
		OwnCell = CellAnswer;
		return &OwnCell;
	}
	bool Scripted = false;
	CoordStruct Answer{0, 0, 0};
	CoordStruct RenderAnswer{0, 0, 0};
	CellStruct CellAnswer{0, 0};
	mutable CoordStruct Own{0, 0, 0};
	mutable CoordStruct OwnRender{0, 0, 0};
	mutable CellStruct OwnCell{0, 0};
	mutable int CoordsAsked = 0;
	mutable int RenderAsked = 0;
	mutable int CellAsked = 0;
};

void Leave(Probe & building)
{
	for (AnimClass *& anim : building.Anims) {
		anim = nullptr;
	}
	Retire(building);
}

// A building standing in a cell's object chain.
struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, int x, int y)
	{
		Type = type;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing() override
	{
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this);
	}
	CellClass * Cell;
};

void TestOccupationBits()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	struct Row
	{
		CoordStruct Coords;
		int X;
		int Y;
	};
	// Toward zero: -255 is cell 0, 6 * 256 + 255 still cell 6.
	Row const rows[] = {
		{CoordStruct{5 * 256 + 10, 6 * 256 + 255, 0}, 5, 6},
		{CoordStruct{-255, 3 * 256, 77}, 0, 3},
		{CoordStruct{7 * 256, -1, -5}, 7, 0},
		{CoordStruct{15 * 256 + 255, 15 * 256 + 255, 0}, 15, 15},
	};
	for (Row const & row : rows) {
		world.Reset();
		CellClass & cell = world.At(row.X, row.Y);
		cell.OccupationFlags = 0x1234561B;
		cell.AltOccupationFlags = 0x22;
		world.At(row.X == 0 ? 1 : row.X - 1, row.Y).OccupationFlags = 0x5;
		building.BuildingClass::MarkAllOccupationBits(row.Coords);
		char what[96];
		std::snprintf(what, sizeof what, "Mark: cell (%d, %d) takes 0x80", row.X, row.Y);
		CheckIs(what, cell.OccupationFlags, 0x1234569B);
		Check("Mark: the bridge bits and the neighbour stay", cell.AltOccupationFlags == 0x22
			&& world.At(row.X == 0 ? 1 : row.X - 1, row.Y).OccupationFlags == 0x5);
		building.BuildingClass::MarkAllOccupationBits(row.Coords);
		CheckIs("Mark: again, the same", cell.OccupationFlags, 0x1234569B);
		building.BuildingClass::UnmarkAllOccupationBits(row.Coords);
		std::snprintf(what, sizeof what, "Unmark: cell (%d, %d) loses 0x80 only", row.X, row.Y);
		CheckIs(what, cell.OccupationFlags, 0x1234561B);
		cell.OccupationFlags = 0xFFFFFFFF;
		building.BuildingClass::UnmarkAllOccupationBits(row.Coords);
		CheckIs("Unmark: from all bits", cell.OccupationFlags, 0xFFFFFF7F);
		Check("Unmark: the neighbour stays", world.At(row.X == 0 ? 1 : row.X - 1, row.Y).OccupationFlags == 0x5);
	}
	world.Reset();
	Leave(building);
}

void TestFirestormFlags()
{
	world.Reset();
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding answers nothing otherwise
	BuildingTypeClass wall;
	wall.FirestormWall = true;
	BuildingTypeClass plain;
	Probe building;
	building.Type = &wall;
	building.Location = CoordStruct{6 * 256 + 3, 6 * 256 + 250, 0}; // cell (6, 6)

	CheckIs("FW flags: nothing around", building.BuildingClass::GetFWFlags(), 0);
	{
		// North (6, 5) bit 0, south (6, 7) bit 2.
		Standing north(&wall, 6, 5);
		Standing south(&wall, 6, 7);
		CheckIs("FW flags: north and south", building.BuildingClass::GetFWFlags(), 0x5);
		{
			Standing east(&wall, 7, 6);
			Standing west(&wall, 5, 6);
			CheckIs("FW flags: all four", building.BuildingClass::GetFWFlags(), 0xF);
			east.InLimbo = true;
			CheckIs("FW flags: east in limbo", building.BuildingClass::GetFWFlags(), 0xD);
			east.InLimbo = false;
			west.IsAlive = false;
			CheckIs("FW flags: west dead", building.BuildingClass::GetFWFlags(), 0x7);
			west.IsAlive = true;
			west.Type = &plain;
			CheckIs("FW flags: west no wall", building.BuildingClass::GetFWFlags(), 0x7);
			west.Type = &wall;
		}
		// The diagonals are not looked at.
		Standing northEast(&wall, 7, 5);
		Standing southWest(&wall, 5, 7);
		CheckIs("FW flags: diagonals not counted", building.BuildingClass::GetFWFlags(), 0x5);
		// Only the first building in a cell is asked.
		Standing over(&plain, 6, 5);
		CheckIs("FW flags: the first building of the cell", building.BuildingClass::GetFWFlags(), 0x4);
	}
	{
		// West alone (bit 3), seen from a building on the cell's edge.
		Standing west(&wall, 5, 6);
		CheckIs("FW flags: west", building.BuildingClass::GetFWFlags(), 0x8);
		// Outside a game the cells answer no building.
		Game::IsActive = false;
		CheckIs("FW flags: no game, no buildings", building.BuildingClass::GetFWFlags(), 0);
		Game::IsActive = true;
	}
	Game::IsActive = active;
	Leave(building);
}

void TestAllFogged()
{
	world.Reset();
	BuildingTypeClass type;
	// The foundation list (FoundationData): 2x2.
	CellStruct square[5] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationData = square;
	Probe building;
	building.Type = &type;
	building.Scripted = true;
	building.CellAnswer = CellStruct{5, 6};
	unsigned const fogged = static_cast<unsigned>(CellFlag::Fogged);
	auto fog = [&](int x, int y) { world.At(x, y).Flags |= fogged; };
	fog(5, 6);
	fog(6, 6);
	fog(5, 7);
	Check("IsAllFogged: one of four clear", !building.BuildingClass::IsAllFogged() && building.CellAsked == 1);
	fog(6, 7);
	Check("IsAllFogged: all four fogged", building.BuildingClass::IsAllFogged());
	world.At(5, 6).Flags = 0x1 | 0x2;
	Check("IsAllFogged: other bits do not count", !building.BuildingClass::IsAllFogged());
	world.At(5, 6).Flags = fogged | 0x10;
	Check("IsAllFogged: fogged among others", building.BuildingClass::IsAllFogged());
	// One cell, (9, 9), then one up and left of the answer (16-bit sums:
	// 0xFFFF is -1).
	CellStruct single[3] = {{0, 0}, {0x7FFF, 0x7FFF}, {0, 0}};
	type.FoundationData = single;
	building.CellAnswer = CellStruct{9, 9};
	Check("IsAllFogged: one cell clear", !building.BuildingClass::IsAllFogged());
	fog(9, 9);
	Check("IsAllFogged: one cell fogged", building.BuildingClass::IsAllFogged());
	CellStruct back[3] = {{0, 0}, {static_cast<short>(-1), static_cast<short>(-1)}, {0x7FFF, 0x7FFF}};
	type.FoundationData = back;
	Check("IsAllFogged: (8, 8) clear", !building.BuildingClass::IsAllFogged());
	fog(8, 8);
	Check("IsAllFogged: (9, 9) and (8, 8) fogged", building.BuildingClass::IsAllFogged());
	// A list of the terminator alone: true without a cell.
	type.FoundationData = nullptr;
	building.CellAnswer = CellStruct{2, 2};
	Check("IsAllFogged: no cells, true", building.BuildingClass::IsAllFogged());
	world.Reset();
	Leave(building);
}

void TestPsychicRange()
{
	world.Reset();
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	building.Scripted = true;
	CellClass const & cell = world.At(6, 6);
	CoordStruct there;
	cell.GetCellCoords(&there);
	struct Row
	{
		int DX;
		int DY;
		int DZ;
		int Radius;
	};
	Row const rows[] = {
		{0, 0, 0, 0}, {1, 0, 0, 0}, {1000, 0, 0, 5}, {2000, 0, 0, 5}, {1280, 0, 0, 5},
		{1281, 0, 0, 5}, {1279, 0, 0, 5}, {0, 1281, 0, 5}, {0, 0, 1281, 5}, {-900, 900, 0, 5},
		{-900, 900, 400, 5}, {700, -800, 600, 5}, {1400, 0, 0, 6}, {-1537, 0, 0, 6}, {0, -1536, 0, 6},
		{1100, 1100, 1100, 8}, {1100, 1100, 1100, 7},
	};
	for (Row const & row : rows) {
		building.Answer = CoordStruct{there.X + row.DX, there.Y + row.DY, there.Z + row.DZ};
		type.PsychicDetectionRadius = row.Radius;
		double const sum = static_cast<double>(row.DX) * row.DX + static_cast<double>(row.DZ) * row.DZ
			+ static_cast<double>(row.DY) * row.DY;
		int const distance = FPU::Ftol(Math::sqrt(sum));
		bool const expected = distance <= row.Radius * 256;
		char what[128];
		std::snprintf(what, sizeof what, "psychic range: (%d, %d, %d) radius %d (distance %d)", row.DX, row.DY,
			row.DZ, row.Radius, distance);
		building.CoordsAsked = 0;
		Check(what, building.BuildingClass::IsInPsychicDetectionRange(&cell) == expected && building.CoordsAsked == 1);
	}
	// The table root: 1400 comes out 1399, inside six cells' 1536 either
	// way; 1537 is past it.
	CheckIs("Math::sqrt: 1400 squared", FPU::Ftol(Math::sqrt(1400.0 * 1400.0)), 1399);
	Leave(building);
}

class Placed : public FakeAnim
{
public:
	void SetLocation(CoordStruct const & coords) override
	{
		++Moves;
		At = coords;
	}
	int Moves = 0;
	CoordStruct At{0, 0, 0};
};

void TestAnimPositions()
{
	BuildingTypeClass type;
	Probe building;
	building.Type = &type;
	building.Scripted = true;
	building.RenderAnswer = CoordStruct{3000, 4000, 25};
	Point2D const pixels[21] = {
		{0, 0}, {10, 5}, {-12, 30}, {40, -8}, {7, 7}, {100, 50}, {-60, 20}, {3, -40}, {22, 11}, {-5, -5},
		{64, 32}, {0, 90}, {-90, 0}, {15, 15}, {30, -30}, {-45, 45}, {8, 120}, {1, 1}, {-1, -1}, {200, 100}, {-33, 17},
	};
	Placed anims[21];
	for (int i = 0; i < 21; ++i) {
		type.BuildingAnim[i].Position = pixels[i];
		building.Anims[i] = i % 4 == 2 ? nullptr : &anims[i];
	}
	building.BuildingClass::UpdateAnimPositions();
	CheckIs("anim positions: slot 43 asked once", building.RenderAsked, 1);
	for (int i = 0; i < 21; ++i) {
		char what[64];
		std::snprintf(what, sizeof what, "anim positions: slot %d", i);
		if (i % 4 == 2) {
			Check(what, anims[i].Moves == 0);
			continue;
		}
		CoordStruct offset;
		world.Tactical.PixelToCoords(&offset, pixels[i]);
		Check(what, anims[i].Moves == 1
			&& SameCoords(anims[i].At, 3000 + offset.X, 4000 + offset.Y, 25 + offset.Z));
	}
	Leave(building);
}

AnimTypeClass * typeItems[4];

// A picture that records its deletion.
std::vector<void const *> deleted;

class Marked : public FakeAnim
{
public:
	~Marked() override { deleted.push_back(this); }
};

bool Deleted(void const * anim)
{
	return std::find(deleted.begin(), deleted.end(), anim) != deleted.end();
}

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[4];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

void TestWallTowerTurret()
{
	Cleanup cleanup;
	AnimTypeClass & b = Named(0, "GATOWR_B");
	AnimTypeClass & c = Named(1, "GATOWR_C");
	AnimTypeClass & d = Named(2, "GATOWR_D");
	AnimTypeClass & plain = Named(3, "GATOWR");
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = typeItems;
	AnimTypeClass::ArrayCount = 4;
	bool const active = Game::IsActive;

	BuildingTypeClass type;
	std::strcpy(type.ImageFile, "GATOWR");
	type.Strength = 100;
	Probe building;
	building.Type = &type;
	building.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	building.Health = 100;
	building.WallTowerTurret = -1;
	AnimClass *& slot = building.Anims[static_cast<int>(BuildingAnimSlot::Turret)];

	// The turret already up: nothing.
	building.BuildingClass::SetWallTowerTurret(-1);
	Check("wall tower: -1 again, nothing", slot == nullptr && AnimClass::Array.Count == cleanup.Anims);

	// Turret 0 is "_B" in slot 9.
	building.BuildingClass::SetWallTowerTurret(0);
	AnimClass * const first = slot;
	Check("wall tower: turret 0 plays GATOWR_B", first != nullptr && first->Type == &b);
	CheckIs("wall tower: turret 0 recorded", building.WallTowerTurret, 0);
	Check("wall tower: not damaged", !building.IsDamaged);

	// The same turret: nothing.
	building.BuildingClass::SetWallTowerTurret(0);
	Check("wall tower: the same turret, nothing", slot == first && Alive(first));

	// Turret 2: the picture in the slot is deleted (one of the test's
	// own, which records it), "_D" comes.
	Marked * const m1 = new Marked;
	slot = m1;
	deleted.clear(); // (a new picture may take a deleted one's memory)
	building.BuildingClass::SetWallTowerTurret(2);
	AnimClass * const second = slot;
	Check("wall tower: the old picture deleted", Deleted(m1));
	Check("wall tower: turret 2 plays GATOWR_D", second != nullptr && second->Type == &d);
	CheckIs("wall tower: turret 2 recorded", building.WallTowerTurret, 2);

	// A voxel turret type: nothing at all.
	Marked * const m2 = new Marked;
	slot = m2;
	deleted.clear();
	type.TurretAnimIsVoxel = true;
	building.BuildingClass::SetWallTowerTurret(1);
	Check("wall tower: voxel turret, nothing", slot == m2 && !Deleted(m2) && building.WallTowerTurret == 2);
	type.TurretAnimIsVoxel = false;

	// Turret 1 is "_C".
	building.BuildingClass::SetWallTowerTurret(1);
	AnimClass * const third = slot;
	Check("wall tower: turret 1 plays GATOWR_C", third != nullptr && third->Type == &c && Deleted(m2));
	CheckIs("wall tower: turret 1 recorded", building.WallTowerTurret, 1);

	// -1: the picture goes, the number stays.
	Marked * const m3 = new Marked;
	slot = m3;
	deleted.clear();
	building.BuildingClass::SetWallTowerTurret(-1);
	Check("wall tower: -1 takes the picture down", slot == nullptr && Deleted(m3));
	CheckIs("wall tower: -1 not recorded", building.WallTowerTurret, 1);
	(void)plain;

	// A letter past the named ones: the old picture goes, nothing comes,
	// the number is recorded all the same.
	Marked * const m4 = new Marked;
	slot = m4;
	deleted.clear();
	building.BuildingClass::SetWallTowerTurret(5); // "GATOWR_G"
	Check("wall tower: an unknown letter, the slot empty", slot == nullptr && Deleted(m4));
	CheckIs("wall tower: an unknown letter recorded", building.WallTowerTurret, 5);

	building.BuildingClass::DestroyNthAnim(BuildingAnimSlot::All);
	Game::IsActive = active;
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
	Leave(building);
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	TestOccupationBits();
	TestFirestormFlags();
	TestAllFogged();
	TestPsychicRange();
	TestAnimPositions();
	TestWallTowerTurret();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

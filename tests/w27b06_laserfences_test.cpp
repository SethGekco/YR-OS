// BuildingClass::BuildLaserFences (?) (wave 27, batch b06) on the wave 10a
// world, with the laser fence fixture of tests/w11l_occupants_test.cpp.
// Expected values by hand from the disassembly (0x4529E0): nothing during
// scenario setup (0xA8E7AC not 0), for a type that is no LaserFencePost
// (+0x16BE), a dead building (+0x90) or one in limbo (+0x81); otherwise
// BuildLaserFence (0x452DC0) with 0, 2, 4 and 6 in turn (north, east,
// south, west) and CreateEndPost (0x4533A0) with 1 (forced). The fences
// and their frames are those the two (separately verified) make: a section
// on each cell between this post and the next one, then, the posts both
// holding the fence, the forced lit frame of a fence of one section: 7
// north and south, 3 east and west (an unforced call leaves a new section,
// frame 0, of an online post as it is).
// VERIFIES 0x4529E0
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "trigger/destroyedobjects.h"

#include <algorithm>
#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000); // only compared

// A post standing in its cell's object chain; its power is scripted.
struct Post : FakeBuilding
{
	Post(BuildingTypeClass * type, int x, int y)
	{
		Type = type;
		Owner = Ours;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		StuffEnabled = true;
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Post() override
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
	bool IsPowerOnline() const override { return Online; }
	bool Online = true;
	CellClass * Cell;
};

struct Fence
{
	std::vector<CoordStruct> At;
	std::vector<HouseClass *> Owners;
};
Fence fence;

// A section stands where it is put, facing the way it is told.
class Section : public FakeBuilding
{
public:
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		fence.At.push_back(coords);
		Location = coords;
		InLimbo = false;
		IsAlive = true;
		PrimaryFacing.SetCurrent(DirStruct{static_cast<unsigned short>(static_cast<unsigned>(facing) << 8), 0});
		Cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
		return true;
	}
	~Section() override;
	CellClass * Cell = nullptr;
};

std::vector<Section *> made;

Section::~Section()
{
	if (Cell != nullptr) {
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
	}
	made.erase(std::remove(made.begin(), made.end(), this), made.end());
	Retire(*this);
}

class SectionType : public BuildingTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		fence.Owners.push_back(owner);
		Section * const section = new Section;
		section->Type = this;
		section->Owner = owner;
		made.push_back(section);
		return section;
	}
};

void Forget_Sections()
{
	std::vector<Section *> const left = made;
	for (Section * section : left) {
		delete section;
	}
	fence = Fence{};
}

Section * SectionAt(int x, int y)
{
	for (Section * section : made) {
		if (section->Cell == &world.At(x, y)) {
			return section;
		}
	}
	return nullptr;
}

bool At(CoordStruct const & coords, int x, int y)
{
	return coords.X == x * 256 + 128 && coords.Y == y * 256 + 128 && coords.Z == 0;
}

void Test_BuildLaserFences()
{
	static BuildingTypeClass postType;
	postType.LaserFencePost = true;
	postType.GuardRange = 4 * 256;
	static BuildingTypeClass plainType;
	static SectionType sectionType;
	sectionType.LaserFence = true;
	BuildingTypeClass * types[2] = {&plainType, &sectionType};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 2);
	int const init = Unsorted::ScenarioInit;
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding answers nothing otherwise
	int const destroyed = DestroyedObjects.Count;

	// A post at (5, 5) with posts two cells away each way.
	Post a(&postType, 5, 5);
	Post north(&postType, 5, 3);
	Post east(&postType, 7, 5);
	Post south(&postType, 5, 7);
	Post west(&postType, 3, 5);

	// Nothing: during setup, for no post, dead, in limbo.
	Unsorted::ScenarioInit = 1;
	a.BuildingClass::BuildLaserFences();
	Check("fences: not during setup", fence.Owners.empty() && made.empty());
	Unsorted::ScenarioInit = 0;
	a.Type = &plainType;
	a.BuildingClass::BuildLaserFences();
	a.Type = &postType;
	Check("fences: not from a building that is no post", fence.Owners.empty() && made.empty());
	a.IsAlive = false;
	a.BuildingClass::BuildLaserFences();
	a.IsAlive = true;
	Check("fences: not from a dead post", fence.Owners.empty() && made.empty());
	a.InLimbo = true;
	a.BuildingClass::BuildLaserFences();
	a.InLimbo = false;
	Check("fences: not from a post in limbo", fence.Owners.empty() && made.empty());

	// North, east, south and west in turn, then the forced end post.
	a.BuildingClass::BuildLaserFences();
	Check("fences: four sections for the owner", fence.Owners.size() == 4
		&& std::count(fence.Owners.begin(), fence.Owners.end(), Ours) == 4);
	Check("fences: north, east, south, west", fence.At.size() == 4 && At(fence.At[0], 5, 4) && At(fence.At[1], 6, 5)
		&& At(fence.At[2], 5, 6) && At(fence.At[3], 4, 5));
	Section * const n = SectionAt(5, 4);
	Section * const e = SectionAt(6, 5);
	Section * const s = SectionAt(5, 6);
	Section * const w = SectionAt(4, 5);
	Check("fences: the forced end post lights them: 7, 3, 7, 3", n != nullptr && e != nullptr && s != nullptr
		&& w != nullptr && n->LaserFenceFrame == 7 && e->LaserFenceFrame == 3 && s->LaserFenceFrame == 7
		&& w->LaserFenceFrame == 3);
	Forget_Sections();

	// The posts east and west gone: the fences north and south only.
	{
		east.Type = &plainType;
		west.Type = &plainType;
		a.BuildingClass::BuildLaserFences();
		east.Type = &postType;
		west.Type = &postType;
		Check("fences: north and south only", fence.At.size() == 2 && At(fence.At[0], 5, 4) && At(fence.At[1], 5, 6));
		Section * const n2 = SectionAt(5, 4);
		Section * const s2 = SectionAt(5, 6);
		Check("fences: north and south lit", n2 != nullptr && s2 != nullptr && n2->LaserFenceFrame == 7
			&& s2->LaserFenceFrame == 7);
		Forget_Sections();
	}

	DestroyedObjects.Count = destroyed;
	Unsorted::ScenarioInit = init;
	Game::IsActive = active;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	static OverlayTypeClass * overlayItems[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);
	Test_BuildLaserFences();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

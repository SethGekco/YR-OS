// Library Gamma 1 (Ares 0.1): the Type 2 fixes of part (d)'s last third:
// alpha light facings, jumpjet shadows on the ground, vehicles paradropped
// on the cell's centre.

#include "w10a_world.h"
#include "fakes.h"

#include "alphashape/alphashapeclass.h"
#include "graphics/shpstruct.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "tactical/tacticalclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestAlphaFrame()
{
	SHPStruct image;
	std::memset(static_cast<void *>(&image), 0, sizeof image);
	image.Width = 8;
	image.Height = 8;
	image.Frames = 9; // 8 facings after frame 0
	FakeUnit unit;
	DirStruct north;
	north.Raw = 0;
	north.Padding = 0;
	unit.PrimaryFacing.SetCurrent(north);
	AlphaShapeClass shape;
	shape.AttachedTo = &unit;
	shape.AlphaImage = &image;

	Library::Clear();
	Check("gamemd: frame 0", Library::Gamma1::Alpha_Frame(&shape) == 0);
	Library::Select(Library::Id::Gamma1);
	// gamemd's 8-facing SHP vehicle frame for raw 0 is 1; the last 8 of 9
	// frames start at 1.
	Check("gamma1: raw 0, facing frame 1 of the last 8", Library::Gamma1::Alpha_Frame(&shape) == 2);
	DirStruct east;
	east.Raw = 0x4000;
	east.Padding = 0;
	unit.PrimaryFacing.SetCurrent(east);
	Check("gamma1: raw 0x4000, facing frame 3", Library::Gamma1::Alpha_Frame(&shape) == 4);
	DirStruct last;
	last.Raw = 0xC000;
	last.Padding = 0;
	unit.PrimaryFacing.SetCurrent(last);
	Check("gamma1: raw 0xC000, facing frame 7", Library::Gamma1::Alpha_Frame(&shape) == 8);
	image.Frames = 4;
	DirStruct west;
	west.Raw = 0xA000; // frame 3 of 4: frame 0 an eighth of a turn before raw 0
	west.Padding = 0;
	unit.PrimaryFacing.SetCurrent(west);
	Check("gamma1: four frames, four facings", Library::Gamma1::Alpha_Frame(&shape) == 3);
	image.Frames = 1;
	Check("gamma1: one frame", Library::Gamma1::Alpha_Frame(&shape) == 0);
	image.Frames = 9;
	shape.IsObjectGone = true;
	Check("gamma1: its object gone, the first facing", Library::Gamma1::Alpha_Frame(&shape) == 1);
	shape.IsObjectGone = false;
	Check("gamma1: no shape", Library::Gamma1::Alpha_Frame(nullptr) == 0);

	if (TacticalClass::Instance == nullptr) {
		Library::Gamma1::Move_Alpha_Lights(); // no view: nothing moved
		Check("gamma1: no view, the light stays", shape.Rect.X == 0 && shape.Rect.Y == 0);
	}
	Library::Clear();
	shape.AttachedTo = nullptr;
	shape.AlphaImage = nullptr;
}

void TestShadowAndDrop()
{
	UnitTypeClass & type = *new UnitTypeClass("G1D3JUMP"); // kept: types outlive the arrays
	type.JumpJet = true;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{2 * 256 + 128, 2 * 256 + 128, 600};
	unit.Height = 600; // the fakes' GetHeight
	bool const airborne = unit.GetHeight() > 0;
	Check("the test unit is in the air", airborne);

	Library::Clear();
	Check("gamemd: no ground shadow", !Library::Gamma1::Ground_Shadow(&unit));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: a jumpjet in the air", Library::Gamma1::Ground_Shadow(&unit));
	int const drop = Library::Gamma1::Shadow_Drop(&unit);
	Check("gamma1: the shadow is lower", drop > 0
		&& drop == TacticalClass::AdjustForZ(600) - TacticalClass::AdjustForZ(600 - unit.GetHeight()));
	unit.IsOnCarryall = true;
	Check("gamma1: not on a carryall", !Library::Gamma1::Ground_Shadow(&unit));
	unit.IsOnCarryall = false;
	type.JumpJet = false;
	Check("gamma1: not another vehicle", !Library::Gamma1::Ground_Shadow(&unit));
	type.BalloonHover = true;
	Check("gamma1: a BalloonHover one", Library::Gamma1::Ground_Shadow(&unit));
	unit.Location.Z = 0;
	unit.Height = 0;
	Check("gamma1: on the ground, gamemd's shadow", !Library::Gamma1::Ground_Shadow(&unit));

	FakeInfantry soldier;
	Check("gamma1: a vehicle on the centre", Library::Gamma1::Centred_Drop(&unit));
	Check("gamma1: infantry on their spot", !Library::Gamma1::Centred_Drop(&soldier));
	Library::Clear();
	Check("gamemd: a vehicle on an infantry spot", !Library::Gamma1::Centred_Drop(&unit));
}

} // namespace

int main()
{
	static World world;
	TestAlphaFrame();
	TestShadowAndDrop();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

// Library Delta 4 (Phobos 0.4): voxel body multi-section shadows
// (artmd.ini ShadowIndices=, ShadowIndex.Frame=, ShadowIndices.Frame=;
// -1 the frame shown) and vehicle turret shadows ([AudioVisual]
// DrawTurretShadow=, artmd.ini TurretShadow=). The sections are recorded
// as they would be drawn, each with the motion frame RenderVoxelShadow
// would take for it. Also the uncached air shadow of a vehicle a
// locomotor warhead lifts (Lifted_Shadow). The hooks (UnitClass::DrawAsVXL, AircraftClass's
// drawing, TechnoClass::RenderVoxelShadow and DrawVoxelShadow's cache) are
// checked by the code review.

#include "w10a_world.h"

#include "graphics/motlib.h"
#include "graphics/voxlib.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W10a;

namespace Library {
namespace Delta4 {
extern void (*Shadow_Drawer)(FootClass *, VoxelStruct const *, int, RectangleStruct const *, Point2D const *,
	Matrix3D const *, Surface *, Point2D);
} // namespace Delta4
} // namespace Library

namespace {

struct Section
{
	int Index;
	int Frame;
};
std::vector<Section> drawn;

void Record(FootClass * foot, VoxelStruct const * voxel, int section, RectangleStruct const *, Point2D const *,
	Matrix3D const *, Surface *, Point2D)
{
	drawn.push_back(Section{section, Library::Delta4::Shadow_Frame(foot, voxel, section)});
}

UnitTypeClass & Vehicle(char const * id)
{
	UnitTypeClass & type = *new UnitTypeClass(id); // kept
	std::strcpy(type.ImageFile, id);
	return type;
}

} // namespace

int main()
{
	static World world;
	Library::Delta4::Shadow_Drawer = Record;
	static MotLib motion;
	motion.FrameCount = 4;
	static MotLib turretMotion;
	static VoxLib turretVoxel;

	UnitTypeClass & copter = Vehicle("D4SHCOPTER");
	copter.MainVoxel.HVA = &motion;
	UnitTypeClass & tank = Vehicle("D4SHTANK");
	tank.MainVoxel.HVA = &motion;
	tank.ShadowIndex = 1;
	tank.Turret = true;
	tank.TurretVoxel.VXL = &turretVoxel;
	tank.TurretVoxel.HVA = &turretMotion;
	UnitTypeClass & plain = Vehicle("D4SHPLAIN");
	plain.MainVoxel.HVA = &motion;
	plain.Turret = true;
	plain.TurretVoxel.VXL = &turretVoxel;
	plain.TurretVoxel.HVA = &turretMotion;
	INIClass & art = CCINIClass::INI_Art;
	art.WriteString("D4SHCOPTER", "ShadowIndices", "0,2");
	art.WriteString("D4SHCOPTER", "ShadowIndices.Frame", "3");
	art.WriteString("D4SHTANK", "ShadowIndex.Frame", "-1");
	art.WriteString("D4SHTANK", "TurretShadow", "yes");
	CCINIClass rules;
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&copter, &tank, &plain}) {
			Library::Delta4::Read_Shadow_Keys(type, &rules);
		}
	};
	FakeUnit flier;
	flier.Type = &copter;
	flier.WalkedFramesSoFar = 6;
	FakeUnit gun;
	gun.Type = &tank;
	gun.WalkedFramesSoFar = 7;
	RectangleStruct const bounds{0, 0, 640, 400};
	Point2D const at{100, 100};
	Matrix3D matrix{};

	read(Library::Id::Delta3);
	Check("delta3: gamemd's one shadow at frame 0", !Library::Delta4::Section_Shadows(&flier, &copter, &bounds, &at,
		&matrix, nullptr, Point2D{0, 0}) && Library::Delta4::Shadow_Frame(&gun, &tank.MainVoxel, 1) == 0
		&& !Library::Delta4::Turret_Shadowed(&tank));

	read(Library::Id::Delta4);
	drawn.clear();
	Check("sections: drawn here", Library::Delta4::Section_Shadows(&flier, &copter, &bounds, &at, &matrix, nullptr,
		Point2D{0, 0}));
	// The first at frame 3, the second at the frame shown (6 of 4: 2).
	Check("sections: each listed, at its frame", drawn.size() == 2 && drawn[0].Index == 0 && drawn[0].Frame == 3
		&& drawn[1].Index == 2 && drawn[1].Frame == 2);
	Check("sections: none given, gamemd's", !Library::Delta4::Section_Shadows(&gun, &tank, &bounds, &at, &matrix,
		nullptr, Point2D{0, 0}));
	Check("ShadowIndex.Frame=-1: the frame shown (7 of 4: 3), uncached",
		Library::Delta4::Shadow_Frame(&gun, &tank.MainVoxel, 1) == 3 && Library::Delta4::Frame_Uncached(&gun));
	Check("another section or voxel: frame 0", Library::Delta4::Shadow_Frame(&gun, &tank.MainVoxel, 0) == 0
		&& Library::Delta4::Shadow_Frame(&gun, &tank.TurretVoxel, 1) == 0 && !Library::Delta4::Frame_Uncached(&flier));
	Check("turret: TurretShadow=yes, not the rules' no", Library::Delta4::Turret_Shadowed(&tank)
		&& !Library::Delta4::Turret_Shadowed(&plain) && !Library::Delta4::Turret_Shadowed(&copter));
	rules.WriteString("AudioVisual", "DrawTurretShadow", "yes");
	read(Library::Id::Delta4);
	Check("turret: DrawTurretShadow=yes, a turreted vehicle", Library::Delta4::Turret_Shadowed(&plain)
		&& !Library::Delta4::Turret_Shadowed(&copter));

	// A vehicle a locomotor warhead holds or has let go: its air shadow
	// not cached (the hook in UnitClass::DrawAsVXL, for keys carrying the
	// height bits, is checked by the code review).
	gun.IsAttackedByLocomotor = true;
	Check("lifted: not cached", Library::Delta4::Lifted_Shadow(&gun));
	gun.IsAttackedByLocomotor = false;
	gun.IsLetGoByLocomotor = true;
	Check("let go, falling: not cached", Library::Delta4::Lifted_Shadow(&gun));
	gun.IsLetGoByLocomotor = false;
	Check("not held: cached", !Library::Delta4::Lifted_Shadow(&gun));
	read(Library::Id::Delta3);
	gun.IsAttackedByLocomotor = true;
	Check("lifted, delta3: cached as gamemd", !Library::Delta4::Lifted_Shadow(&gun));
	gun.IsAttackedByLocomotor = false;

	Library::Clear();
	Check("cleared", !Library::Delta4::Turret_Shadowed(&tank) && Library::Delta4::Shadow_Frame(&gun, &tank.MainVoxel, 1) == 0);
	for (UnitTypeClass * type : {&copter, &tank, &plain}) {
		type->MainVoxel.HVA = nullptr;
		type->TurretVoxel.VXL = nullptr;
		type->TurretVoxel.HVA = nullptr;
	}
	RetireVehicle(flier);
	RetireVehicle(gun);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

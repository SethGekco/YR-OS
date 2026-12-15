// Library Delta 4 (Phobos 0.4): voxel body multi-section shadows and
// vehicle turret shadows (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// artmd.ini ShadowIndices= (a vehicle's or aircraft's: the body sections
// whose shadows are drawn; ShadowIndex='s alone when not given),
// ShadowIndex.Frame= (0: the motion frame ShadowIndex='s shadow takes) and
// ShadowIndices.Frame= (one a section, -1 for those not given): -1 is the
// frame shown (WalkedFramesSoFar, as the body is drawn). Section_Shadows
// (UnitClass::DrawAsVXL, AircraftClass's drawing: in place of gamemd's one
// shadow) draws each listed section, none from the shadow cache;
// Shadow_Frame (TechnoClass::RenderVoxelShadow: in place of gamemd's frame
// 0) answers the frame; Frame_Uncached (with HeightShadowScaling's) keeps a
// shadow of the frame shown out of the cache.
//
// [AudioVisual] DrawTurretShadow= (no) and artmd.ini TurretShadow= (the
// rules'): Turret_Shadowed (UnitClass::DrawAsVXL, after the body's shadow):
// a turreted vehicle with a turret voxel draws its turret's shadow as well,
// from the body's shadow moved and turned as the turret is (TurretOffset=,
// the turret's facing less the body's). Modelled: the turret's section 0
// at its frame 0, not cached; none for a vehicle with several turrets.

#include "library/delta4.h"

#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "types/technotypeclass.h"
#include "graphics/motlib.h"
#include "graphics/voxlib.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct ShadowKeys
{
	std::vector<int> Sections; // ShadowIndices=
	std::vector<int> Frames;   // ShadowIndices.Frame=
	int IndexFrame = 0;        // ShadowIndex.Frame=
	int Turret = -1;           // TurretShadow= (-1: the rules')
};

std::unordered_map<TechnoTypeClass const *, ShadowKeys> shadows;
bool turretShadows = false; // [AudioVisual] DrawTurretShadow=
bool pending = false;       // a section's shadow being drawn
int pendingFrame = 0;

void Read_Numbers(INIClass & ini, char const * section, char const * key, std::vector<int> & numbers)
{
	char value[256];
	if (ini.ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	numbers.clear();
	for (char * part = value; part != nullptr;) {
		char * const comma = std::strchr(part, ',');
		if (comma != nullptr) {
			*comma = 0;
		}
		char * end = nullptr;
		long const number = std::strtol(part, &end, 10);
		if (end != part) {
			numbers.push_back(static_cast<int>(number));
		}
		part = comma != nullptr ? comma + 1 : nullptr;
	}
}

ShadowKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (shadows.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = shadows.find(type);
	return found != shadows.end() ? &found->second : nullptr;
}

int Frame_Of(TechnoClass const * techno, VoxelStruct const * voxel, int frame)
{
	if (voxel == nullptr || voxel->HVA == nullptr || voxel->HVA->FrameCount == 0) {
		return 0;
	}
	if (frame == -1) {
		bool const foot = (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
		frame = foot ? static_cast<FootClass const *>(techno)->WalkedFramesSoFar : 0;
	}
	int const count = static_cast<int>(voxel->HVA->FrameCount);
	frame %= count;
	return frame < 0 ? frame + count : frame;
}

void Draw_Section(FootClass * foot, VoxelStruct const * voxel, int section, RectangleStruct const * bounds,
	Point2D const * at, Matrix3D const * matrix, Surface * target, Point2D point)
{
	foot->DrawLocomotorShadow(voxel, section, -1, nullptr, bounds, at, matrix, true, target, point);
}

} // namespace

// Where a section's shadow goes (a test may watch it).
void (*Shadow_Drawer)(FootClass *, VoxelStruct const *, int, RectangleStruct const *, Point2D const *, Matrix3D const *,
	Surface *, Point2D) = &Draw_Section;

void Read_Shadow_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	turretShadows = ini->ReadBool("AudioVisual", "DrawTurretShadow", turretShadows);
}

void Read_Shadow_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	(void)ini;
	if (!In_Series() || type == nullptr || type->ImageFile[0] == '\0') {
		return;
	}
	INIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	if (!art.Exists(image, "ShadowIndices") && !art.Exists(image, "ShadowIndex.Frame")
		&& !art.Exists(image, "ShadowIndices.Frame") && !art.Exists(image, "TurretShadow")) {
		return;
	}
	ShadowKeys & keys = shadows[type];
	Read_Numbers(art, image, "ShadowIndices", keys.Sections);
	Read_Numbers(art, image, "ShadowIndices.Frame", keys.Frames);
	keys.IndexFrame = art.ReadInteger(image, "ShadowIndex.Frame", keys.IndexFrame);
	if (art.Exists(image, "TurretShadow")) {
		keys.Turret = art.ReadBool(image, "TurretShadow", false) ? 1 : 0;
	}
}

bool Section_Shadows(FootClass * foot, TechnoTypeClass * art, RectangleStruct const * bounds, Point2D const * at,
	Matrix3D const * matrix, Surface * target, Point2D point)
{
	if (!In_Series() || foot == nullptr || art == nullptr) {
		return false;
	}
	ShadowKeys const * const keys = Keys_Of(art);
	if (keys == nullptr || keys->Sections.empty()) {
		return false;
	}
	for (std::size_t i = 0; i < keys->Sections.size(); ++i) {
		pending = true;
		pendingFrame = i < keys->Frames.size() ? keys->Frames[i] : -1;
		Shadow_Drawer(foot, &art->MainVoxel, keys->Sections[i], bounds, at, matrix, target, point);
	}
	pending = false;
	return true;
}

int Shadow_Frame(TechnoClass const * techno, VoxelStruct const * voxel, int section)
{
	if (!In_Series() || techno == nullptr) {
		return 0;
	}
	if (pending) {
		return Frame_Of(techno, voxel, pendingFrame);
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	ShadowKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || voxel != &type->MainVoxel || section != type->ShadowIndex) {
		return 0;
	}
	return Frame_Of(techno, voxel, keys->IndexFrame);
}

bool Frame_Uncached(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	ShadowKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys != nullptr && keys->IndexFrame == -1;
}

bool Turret_Shadowed(TechnoTypeClass const * art)
{
	if (!In_Series() || art == nullptr || !art->Turret || art->TurretVoxel.VXL == nullptr || art->TurretVoxel.HVA == nullptr) {
		return false;
	}
	ShadowKeys const * const keys = Keys_Of(art);
	return keys != nullptr && keys->Turret >= 0 ? keys->Turret == 1 : turretShadows;
}

void Reset_Shadows()
{
	shadows.clear();
	turretShadows = false;
	pending = false;
	pendingFrame = 0;
}

} // namespace Delta4
} // namespace Library

// Library Delta 3 (Phobos 0.3), batch d-5c: laser trails. Trail types are
// art sections (listed under [LaserTrailTypes]): IsHouseColor=, Color=
// (255,0,0), FadeDuration= (64), Thickness= (4), SegmentLength= (128),
// IgnoreVertical=, IsIntense=, CloakVisible=; Delta 4 (Phobos 0.4)
// CloakVisible.DetectedOnly= (no): a CloakVisible= trail of a cloaked
// techno only where the player at this computer detects it (Delta 4's
// Text_Hidden: not hidden to that player); Delta 4 DropPodOnly= (no): a
// trail drawn only while its techno falls in a drop pod, where a
// soldier's other trails are not drawn (Delta 4's Pod_Falling); Delta 6
// (Phobos 0.5) IsHideable= (yes): whether RA2MD.INI [Phobos]
// HideLaserTrailEffects= hides it (Delta 6's Trail_Hidden). A
// TechnoType's art
// LaserTrailN.Type=, LaserTrailN.FLH=, LaserTrailN.IsOnTurret= (N from 0
// until a Type is missing); a projectile's art LaserTrail.Types=; a
// VoxelAnim's rules LaserTrail.Types=. delta3.h.

#include "library/delta3.h"
#include "library/delta6.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "foot/footclass.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "object/objectclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

struct TrailType
{
	bool HouseColor = false;            // IsHouseColor=
	ColorStruct Color{255, 0, 0};       // Color=
	int Fade = 64;                      // FadeDuration=
	int Thickness = 4;                  // Thickness=
	int Segment = 128;                  // SegmentLength=
	bool IgnoreVertical = false;        // IgnoreVertical=
	bool Intense = false;               // IsIntense=
	bool CloakVisible = false;          // CloakVisible=
	bool DetectedOnly = false;          // CloakVisible.DetectedOnly= (Delta 4)
	bool DropPodOnly = false;           // DropPodOnly= (Delta 4)
	bool Hideable = true;               // IsHideable= (Delta 6)
};

struct TrailSpec
{
	TrailType const * Type = nullptr;
	CoordStruct FLH{};                  // LaserTrailN.FLH= (technos)
	bool OnTurret = false;              // LaserTrailN.IsOnTurret=
};

struct TrailState
{
	bool HasLast = false;
	CoordStruct Last{};
};

std::unordered_map<std::string, TrailType> trailTypes;               // by upper-case name
std::unordered_map<ObjectTypeClass const *, std::vector<TrailSpec>> specs; // by object type
std::unordered_map<ObjectClass const *, std::vector<TrailState>> states;

std::string Upper(char const * text)
{
	std::string name(text);
	for (char & c : name) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return name;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

void Read_Color(INIClass & ini, char const * section, char const * key, ColorStruct & color)
{
	if (!ini.Exists(section, key)) {
		return;
	}
	char value[64];
	ini.ReadString(section, key, "", value, sizeof(value));
	int r = 0;
	int g = 0;
	int b = 0;
	if (std::sscanf(value, "%d,%d,%d", &r, &g, &b) == 3) {
		auto clamp = [](int v) { return static_cast<unsigned char>(v < 0 ? 0 : v > 255 ? 255 : v); };
		color = ColorStruct{clamp(r), clamp(g), clamp(b)};
	}
}

// The trail type of an art section, read (again) each time a type names
// it; null for "none" or an empty name.
TrailType const * Trail_Type(char const * name)
{
	if (name == nullptr || *name == '\0' || Upper(name) == "NONE") {
		return nullptr;
	}
	TrailType & type = trailTypes[Upper(name)];
	INIClass & art = CCINIClass::INI_Art;
	type.HouseColor = art.ReadBool(name, "IsHouseColor", type.HouseColor);
	Read_Color(art, name, "Color", type.Color);
	type.Fade = art.ReadInteger(name, "FadeDuration", type.Fade);
	type.Thickness = art.ReadInteger(name, "Thickness", type.Thickness);
	type.Segment = art.ReadInteger(name, "SegmentLength", type.Segment);
	type.IgnoreVertical = art.ReadBool(name, "IgnoreVertical", type.IgnoreVertical);
	type.Intense = art.ReadBool(name, "IsIntense", type.Intense);
	type.CloakVisible = art.ReadBool(name, "CloakVisible", type.CloakVisible);
	type.DetectedOnly = Delta_Series() >= 4 && art.ReadBool(name, "CloakVisible.DetectedOnly", type.DetectedOnly);
	type.DropPodOnly = Delta_Series() >= 4 && art.ReadBool(name, "DropPodOnly", type.DropPodOnly);
	type.Hideable = Delta_Series() < 6 || art.ReadBool(name, "IsHideable", type.Hideable);
	return &type;
}

// LaserTrail.Types= (a list) of a section.
void Read_Type_List(INIClass & ini, char const * section, ObjectTypeClass const * owner)
{
	if (section == nullptr || !ini.Exists(section, "LaserTrail.Types")) {
		return;
	}
	char value[512];
	ini.ReadString(section, "LaserTrail.Types", "", value, sizeof(value));
	std::vector<TrailSpec> list;
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		if (TrailType const * const type = Trail_Type(Trim(word))) {
			TrailSpec spec;
			spec.Type = type;
			list.push_back(spec);
		}
	}
	if (list.empty()) {
		specs.erase(owner);
	} else {
		specs[owner] = std::move(list);
	}
}

// Where a techno's trail starts: its FLH on the body or the turret, as
// TechnoClass::GetFLH turns a weapon's (without the burst's mirroring).
CoordStruct Techno_Point(TechnoClass const * techno, TrailSpec const & spec)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	Matrix3D matrix;
	DirStruct buffer;
	auto direction = [](DirStruct const & facing) {
		return static_cast<int>((((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F) - 8;
	};
	double const step = -0.19634954084936207; // -pi/16 a direction
	FootClass const * const foot = (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		? static_cast<FootClass const *>(techno) : nullptr;
	int const body = direction(techno->PrimaryFacing.Current());
	bool const drawn = foot != nullptr && foot->Locomotor != nullptr;
	if (drawn) {
		matrix = foot->Locomotor->Draw_Matrix(nullptr);
	} else {
		Matrix3D_MakeIdentity(&matrix);
		Matrix3D_RotateZ(&matrix, static_cast<float>(body * step));
	}
	if (spec.OnTurret) {
		int const turret = direction(*techno->TurretFacing(&buffer));
		Matrix3D_Translate(&matrix, static_cast<float>(type->TurretOffset), Delta2::Turret_Lateral(type), Delta2::Turret_Height(type));
		Matrix3D_RotateZ(&matrix, static_cast<float>((turret - body) * step));
	}
	Matrix3D_Translate(&matrix, static_cast<float>(spec.FLH.X), static_cast<float>(spec.FLH.Y),
		static_cast<float>(spec.FLH.Z));
	Vector3D<float> const origin(0.0f, 0.0f, 0.0f);
	Vector3D<float> offset;
	Matrix3D_MatrixApply(&offset, &matrix, &origin);
	CoordStruct coordBuffer;
	CoordStruct const * const coords = techno->GetRenderCoords(&coordBuffer);
	return CoordStruct{coords->X + static_cast<int>(offset.X), coords->Y - static_cast<int>(offset.Y),
		coords->Z + static_cast<int>(offset.Z)};
}

void Draw_Segment(TrailType const & type, HouseClass const * house, CoordStruct const & from, CoordStruct const & to)
{
	ColorStruct const inner = type.HouseColor && house != nullptr ? house->LaserColor : type.Color;
	// The glow at half, as a house-colour laser's.
	ColorStruct const outer{static_cast<unsigned char>(inner.R >> 1), static_cast<unsigned char>(inner.G >> 1),
		static_cast<unsigned char>(inner.B >> 1)};
	LaserDrawClass * const laser = new (std::nothrow) LaserDrawClass(from, to, 0, 1, inner, outer,
		ColorStruct{0, 0, 0}, type.Fade, false, true, 1.0f, 0.0f);
	if (laser != nullptr) {
		laser->IsHouseColor = true;
		laser->Thickness = type.Thickness;
		laser->IsSupported = type.Intense;
	}
}

} // namespace

void Read_Techno_Trails(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return;
	}
	INIClass & art = CCINIClass::INI_Art;
	char const * const image = type->ImageFile;
	std::vector<TrailSpec> list;
	for (int index = 0; index < 64; ++index) {
		char key[48];
		std::snprintf(key, sizeof key, "LaserTrail%d.Type", index);
		if (!art.Exists(image, key)) {
			break;
		}
		char name[64];
		art.ReadString(image, key, "", name, sizeof(name));
		TrailSpec spec;
		spec.Type = Trail_Type(Trim(name));
		std::snprintf(key, sizeof key, "LaserTrail%d.FLH", index);
		CoordStruct read;
		CoordStruct zero{0, 0, 0};
		spec.FLH = art.ReadPoint3D(read, image, key, zero);
		std::snprintf(key, sizeof key, "LaserTrail%d.IsOnTurret", index);
		spec.OnTurret = art.ReadBool(image, key, false);
		if (spec.Type != nullptr) {
			list.push_back(spec);
		}
	}
	ObjectTypeClass const * const owner = type;
	if (list.empty()) {
		specs.erase(owner);
	} else {
		specs[owner] = std::move(list);
	}
}

void Read_Projectile_Trails(BulletTypeClass const * type)
{
	if (In_Series() && type != nullptr) {
		Read_Type_List(CCINIClass::INI_Art, type->ImageFile, type);
	}
}

void Read_Voxel_Trails(VoxelAnimTypeClass const * type, INIClass * ini)
{
	if (In_Series() && type != nullptr && ini != nullptr) {
		Read_Type_List(*ini, type->ID, type);
	}
}

void Update_Foot_Trails(FootClass * foot)
{
	if (Delta6::In_Series()) {
		Update_Trails(foot);
	}
}

void Update_Trails(ObjectClass * object)
{
	if (specs.empty() || object == nullptr || !In_Series()) {
		return;
	}
	auto const found = specs.find(object->GetType());
	if (found == specs.end()) {
		return;
	}
	std::vector<TrailSpec> const & list = found->second;
	std::vector<TrailState> & trail = states[object];
	trail.resize(list.size());
	// Off the map or in limbo the trail breaks.
	if (object->InLimbo || !object->IsOnMap) {
		for (TrailState & state : trail) {
			state.HasLast = false;
		}
		return;
	}
	TechnoClass const * const techno = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass const *>(object) : nullptr;
	HouseClass const * house = nullptr;
	if (techno != nullptr) {
		house = techno->Owner;
	} else if (object->WhatAmI() == AbstractType::Bullet) {
		house = Bullet_House(static_cast<BulletClass const *>(object));
	} else if (object->WhatAmI() == AbstractType::VoxelAnim) {
		house = static_cast<VoxelAnimClass const *>(object)->OwnerHouse;
	}
	bool const cloaked = techno != nullptr && techno->CloakState != 0;
	// Delta 4: falling in a drop pod.
	bool const podded = techno != nullptr && Delta4::Pod_Falling(techno);
	bool const soldier = techno != nullptr && techno->WhatAmI() == AbstractType::Infantry;
	for (std::size_t index = 0; index < list.size(); ++index) {
		TrailSpec const & spec = list[index];
		TrailState & state = trail[index];
		CoordStruct const point = techno != nullptr ? Techno_Point(techno, spec) : object->Location;
		if (!state.HasLast) {
			state.HasLast = true;
			state.Last = point;
			continue;
		}
		double const dx = point.X - state.Last.X;
		double const dy = point.Y - state.Last.Y;
		double const dz = point.Z - state.Last.Z;
		if (std::sqrt(dx * dx + dy * dy + dz * dz) < static_cast<double>(spec.Type->Segment)) {
			continue;
		}
		bool const vertical = point.X == state.Last.X && point.Y == state.Last.Y;
		bool const shown = spec.Type->CloakVisible && !(spec.Type->DetectedOnly && Delta4::Text_Hidden(techno));
		bool const podHidden = spec.Type->DropPodOnly ? !podded : podded && soldier;
		if (!(spec.Type->IgnoreVertical && vertical) && !(cloaked && !shown) && !podHidden
			&& !Delta6::Trail_Hidden(spec.Type->Hideable)) {
			Draw_Segment(*spec.Type, house, state.Last, point);
		}
		state.Last = point;
	}
}

void Break_Trails(ObjectClass const * object)
{
	auto const found = states.empty() ? states.end() : states.find(object);
	if (found != states.end()) {
		for (TrailState & state : found->second) {
			state.HasLast = false;
		}
	}
}

void Forget_Trails(ObjectClass const * object)
{
	if (!states.empty()) {
		states.erase(object);
	}
}

void Reset_Trails()
{
	trailTypes.clear();
	specs.clear();
	states.clear();
}

} // namespace Delta3
} // namespace Library

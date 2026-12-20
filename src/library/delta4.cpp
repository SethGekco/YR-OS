// Library Delta 4 (Phobos 0.4 and 0.4.0.1): what the series' changes to
// Delta 1 to 3 share; delta4.h.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "game/globals.h"
#include "graphics/matrix3dmath.h"
#include "locomotion/locomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "cell/cellclass.h"
#include "tactical/tacticalclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/timer.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

// Warheads with EffectsRequireVerses=no.
std::unordered_set<WarheadTypeClass const *> versesFree;
// Animations with ExtraShadow=no.
std::unordered_set<AnimTypeClass const *> shadowless;

int Distance(CoordStruct const & a, CoordStruct const & b)
{
	double const dx = static_cast<double>(a.X - b.X);
	double const dy = static_cast<double>(a.Y - b.Y);
	double const dz = static_cast<double>(a.Z - b.Z);
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

} // namespace

bool In_Series()
{
	return Delta_Series() >= 4;
}

bool Effects_Reach(WarheadTypeClass const * warhead, TechnoClass const * techno)
{
	// Delta 6 AffectsBelowPercent=, .AbovePercent=, AffectsVeterancy= (0.5).
	if (!Delta6::Warhead_Affects(warhead, techno)) {
		return false;
	}
	if (!In_Series() || warhead == nullptr || techno == nullptr || versesFree.count(warhead) != 0) {
		return true;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return true;
	}
	// Verses through the armor as the damage goes (Ares' armors too):
	// none of 100 points through it is a Verses of 0.
	int const armor = Delta2::Armor_Of(techno, type->Armor, warhead);
	return MapClass::GetTotalDamage(100, warhead, armor, 0) != 0;
}

namespace {

// The projectile's detonation that applied the effects (Effects_Applied).
WarheadTypeClass const * appliedWarhead = nullptr;
CoordStruct appliedAt{0, 0, 0};
int appliedFrame = -1;
int held = 0;

} // namespace

void Effects_Applied(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	if (!In_Series()) {
		return;
	}
	appliedWarhead = warhead;
	appliedAt = coords;
	appliedFrame = Unsorted::CurrentFrame;
}

void Hold_Area_Effects(bool hold)
{
	held += hold ? 1 : -1;
	if (held < 0) {
		held = 0;
	}
}

void Area_Effects(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * source, HouseClass * house)
{
	if (!In_Series() || warhead == nullptr || held > 0) {
		return;
	}
	if (appliedWarhead == warhead && appliedFrame == Unsorted::CurrentFrame && appliedAt.X == coords.X
		&& appliedAt.Y == coords.Y && appliedAt.Z == coords.Z) {
		appliedWarhead = nullptr; // the projectile's own damage area
		return;
	}
	++held;
	Delta3::Warhead_Effects(warhead, coords, source, house, nullptr);
	--held;
}

bool Spread_Reaches(TechnoClass const * techno, CoordStruct const & centre, int reach)
{
	CoordStruct at;
	techno->GetCoords(&at);
	if (Distance(centre, at) <= reach) {
		return true;
	}
	if (!In_Series() || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	CellStruct buffer;
	CellStruct const here = *techno->GetMapCoords(&buffer);
	for (CellStruct const * offset = static_cast<BuildingClass const *>(techno)->GetFoundationData(false);
		 offset != nullptr && (offset->X != 0x7FFF || offset->Y != 0x7FFF); ++offset) {
		CoordStruct const cell{(here.X + offset->X) * 256 + 128, (here.Y + offset->Y) * 256 + 128, at.Z};
		if (Distance(centre, cell) <= reach) {
			return true;
		}
	}
	return false;
}

LightConvertClass * Alt_Palette(AnimClass const * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr || !anim->Type->AltPalette) {
		return nullptr;
	}
	// Without an owner, [AudioVisual] AnimRemapDefaultColorScheme='s.
	int const index = anim->Owner != nullptr ? anim->Owner->ColorSchemeIndex : Anim_Default_Scheme();
	if (index < 0 || index >= ColorScheme::Array.Count || ColorScheme::Array.Items[index] == nullptr) {
		return nullptr;
	}
	return ColorScheme::Array.Items[index]->LightConvert;
}

ConvertClass * Tiled_Palette(AnimTypeClass const * type, ConvertClass * stock)
{
	if (!In_Series() || type == nullptr) {
		return stock;
	}
	ConvertClass * const custom = Gamma2::Custom_Palette(type->ID);
	return custom != nullptr ? custom : stock;
}

bool Extra_Shadow(AnimTypeClass const * type)
{
	return type == nullptr || shadowless.count(type) == 0;
}

Point2D const * Shp_Turret_At(UnitClass const * unit, Point2D const * centre)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr) {
		return centre;
	}
	TechnoTypeClass const * const type = unit->Type;
	float const forward = static_cast<float>(type->TurretOffset);
	float const lateral = Library::Delta2::Turret_Lateral(type);
	float const height = Library::Delta2::Turret_Height(type);
	if (forward == 0.0f && lateral == 0.0f && height == 0.0f) {
		return centre;
	}
	// GetFLH's turn: the locomotor's draw matrix (the body's facing), or
	// the body's facing about Z without one.
	Matrix3D matrix;
	if (unit->Locomotor != nullptr) {
		matrix = unit->Locomotor->Draw_Matrix(nullptr);
	} else {
		Matrix3D_MakeIdentity(&matrix);
		// The body's facing as one of 32 counted from east (GetFLH's).
		int const body = static_cast<int>((((static_cast<unsigned>(unit->PrimaryFacing.Current().Raw) >> 10) + 1) >> 1) & 0x1F) - 8;
		Matrix3D_RotateZ(&matrix, static_cast<float>(static_cast<double>(body) * -0.19634954084936207));
	}
	Matrix3D_Translate(&matrix, forward, lateral, height);
	Vector3D<float> const origin(0.0f, 0.0f, 0.0f);
	Vector3D<float> place;
	Matrix3D_MatrixApply(&place, &matrix, &origin);
	// The matrix's Y points the other way from the map's.
	CoordStruct buffer;
	CoordStruct const at = *unit->GetRenderCoords(&buffer);
	CoordStruct const turret{at.X + static_cast<int>(place.X), at.Y - static_cast<int>(place.Y), at.Z + static_cast<int>(place.Z)};
	Point2D from{};
	Point2D to{};
	TacticalClass::Instance->CoordsToScreen(&from, &at);
	TacticalClass::Instance->CoordsToScreen(&to, &turret);
	static Point2D shifted;
	shifted = Point2D{centre->X + to.X - from.X, centre->Y + to.Y - from.Y};
	return &shifted;
}

bool Emp_Turret(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr || !unit->IsUnderEMP()) {
		return false;
	}
	// Held where it points now: desired and start both there, the turn's
	// timer stopped (SetCurrent, given the facing it is at, only stops the
	// timer, leaving the old desired facing as the current one).
	FacingClass & turret = unit->SecondaryFacing;
	DirStruct const now = turret.Current();
	turret.DesiredFacing = now;
	turret.StartFacing = now;
	turret.RotationTimer.StartTime = Unsorted::CurrentFrame;
	turret.RotationTimer.TimeLeft = 0;
	return true;
}

double Emp_Wobble(ObjectClass const * object, double step)
{
	if (!In_Series() || object == nullptr) {
		return step;
	}
	TechnoClass const * const techno = AbstractClass::AsTechno(const_cast<ObjectClass *>(object));
	return techno != nullptr && techno->IsUnderEMP() ? 0.0 : step;
}

bool Still_Matrix(LocomotionClass * locomotor, VoxelIndexKey * key, Matrix3D * matrix, bool teleport)
{
	// Sloped_Draw_Matrix asks the base matrix of LocomotionClass, which
	// asks here first: not again while inside.
	static bool inside = false;
	if (!In_Series() || inside || locomotor == nullptr || locomotor->LinkedTo == nullptr) {
		return false;
	}
	if (teleport && dynamic_cast<TeleportLocomotionClass *>(locomotor) == nullptr) {
		return false;
	}
	ObjectClass * const object = locomotor->LinkedTo;
	CoordStruct const where = object->Location;
	CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y});
	int ramp = static_cast<int>(cell->SlopeIndex);
	if (teleport && (object->OnBridge || object->GetHeight() > 0)) {
		ramp = 0;
	}
	CDTimerClass const tipped{};
	inside = true;
	*matrix = locomotor->Sloped_Draw_Matrix(key, ramp, ramp, tipped, 0);
	inside = false;
	return true;
}

bool Grounded_Facing()
{
	return In_Series();
}

bool Jumpjet_Faces(UnitClass const * unit)
{
	if (unit == nullptr || unit->Type == nullptr || unit->Type->TurretSpins || unit->Target == nullptr) {
		return false;
	}
	UnitClass * const self = const_cast<UnitClass *>(unit);
	WeaponStruct const * const weapon = self->GetWeapon(self->SelectWeapon(unit->Target));
	return weapon != nullptr && weapon->WeaponType != nullptr && !weapon->WeaponType->OmniFire;
}

void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Damage_Keys(warhead, ini);
	Read_Detonation_Keys(warhead, ini);
	Read_Revenge_Warhead(warhead, ini);
	Read_Effect_Warhead(warhead, ini);
	Read_Light_Keys(warhead, ini);
	Read_Crate_Keys(warhead, ini);
	Read_Warhead_Converts(warhead, ini);
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "EffectsRequireVerses")) {
		return;
	}
	if (ini->ReadBool(warhead->ID, "EffectsRequireVerses", versesFree.count(warhead) == 0)) {
		versesFree.erase(warhead);
	} else {
		versesFree.insert(warhead);
	}
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	Read_Anim_Sounds(type, ini);
	Read_Fire_Keys(type, ini);
	Read_Anim_Visibility(type, ini);
	Read_Anim_System(type, ini);
	if (type != nullptr) {
		Read_Impact_Keys(type, type->ID, ini);
	}
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ExtraShadow")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ExtraShadow", shadowless.count(type) == 0)) {
		shadowless.erase(type);
	} else {
		shadowless.insert(type);
	}
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (type->WhatAmI() == AbstractType::BuildingType) {
		Read_Building_Damage(static_cast<BuildingTypeClass const *>(type), ini);
	}
	Read_Techno_Weapons(type, ini);
	Read_Techno_Sounds(type, ini);
	Read_Crush_Keys(type, ini);
	Read_Building_Keys(type, ini);
	Read_Repair_Keys(type, ini);
	Read_Fix_Keys(type, ini);
	Read_Tunnel_Keys(type, ini);
	Read_Curtain_Keys(type, ini);
	Read_Revenge_Keys(type, ini);
	Read_Effect_Techno(type, ini);
	Read_Death_Keys(type, ini);
	Read_Looks_Keys(type, ini);
	Read_Spawn_Keys(type, ini);
	Read_Landing_Keys(type, ini);
	Read_Wake_Keys(type, ini);
	Read_Chrono_Sphere_Keys(type, ini);
	Read_Parallel_Keys(type, ini);
	Read_Income_Keys(type, ini);
	Read_Building_Type_Keys(type, ini);
	Read_Obstacle_Keys(type, ini);
	Read_Deploy_Ammo_Keys(type, ini);
	Read_Build_Limit_Keys(type, ini);
	Read_Flh_Keys(type, ini);
	Read_Insignia_Keys(type, ini);
	Read_Disguise_Keys(type, ini);
	Read_Zone_Keys(type, ini);
	Read_Pod_Keys(type, ini);
	Read_Owner_Converts(type, ini);
	Read_Tint_Keys(type, ini);
	Read_Digit_Keys(type, ini);
	Read_Pip_Keys(type, ini);
	Read_Shadow_Keys(type, ini);
}

void Reset()
{
	versesFree.clear();
	shadowless.clear();
	Reset_Damage();
	Reset_Detonation();
	Reset_Weapons();
	Reset_Pods();
	Reset_Converts();
	Reset_Tints();
	Reset_Impacts();
	Reset_Bursts();
	Reset_Digits();
	Reset_Pips();
	Reset_Shadows();
	Reset_Colors();
	Reset_Missions();
	Reset_Briefing();
	Reset_Weeds();
	Reset_Attached();
	Reset_Technos();
	Reset_Toggles();
	Reset_Production();
	Reset_Repair();
	Reset_Particles();
	Reset_Fixes();
	Reset_Curtain();
	Reset_Surface();
	Reset_Revenge();
	Reset_Death();
	Reset_Looks();
	Reset_Income();
	Reset_Designators();
	Reset_Variables();
	Reset_Terrain_Looks();
	Reset_Insignias();
	Reset_Disguise();
	Reset_Sparkles();
	Reset_Lights();
	Reset_Fires();
	Reset_Anim_Visibility();
	Reset_Anim_Systems();
	Reset_Charge();
	Reset_Strafe();
	Reset_Crate_Keys();
	Reset_Zone_Keys();
	Reset_Return_Keys();
	Reset_Speed();
	Reset_Super_Launch();
	Reset_Build_Limits();
	Reset_Skirmish();
	Reset_Spawns();
	Reset_Landing();
	Reset_Anims();
	Reset_Building_Type_Keys();
	Reset_Obstacles();
	Reset_Deploy_Ammo();
	Reset_Flh();
}

} // namespace Delta4
} // namespace Library

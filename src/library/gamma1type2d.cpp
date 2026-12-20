#include "library/gamma1.h"

#include "aircraft/aircraftclass.h"
#include "alphashape/alphashapeclass.h"
#include "audio/voxclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "capture/capturemanagerclass.h"
#include "file/rawfileclass.h"
#include "foot/footclass.h"
#include "graphics/shpstruct.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/beta4.h"
#include "library/gamma2.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "mission/missioncontrolclass.h"
#include "mix/mixfileclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's Type 2 fixes of part (d)
// (gamma1.h).

namespace Library {
namespace Gamma1 {

namespace {

std::vector<std::string> EarlyArchives; // kept for the run
int AllowParallelAIQueues = -1; // not given: no (Gamma 1), yes (Gamma 2)

} // namespace

bool Fresh_Pkt()
{
	return In_Series();
}

void Open_Expansions()
{
	if (!In_Series()) {
		return;
	}
	// As MixFileClass::Bootstrap opens them, from 99 down.
	for (int number = 99; number >= 0; --number) {
		char name[64];
		std::snprintf(name, sizeof name, "EXPANDMD%02d.MIX", number);
		bool exists;
		{
			RawFileClass file(name);
			exists = file.Exists(false);
		}
		if (!exists) {
			continue;
		}
		MixFileClass * const mix = new (std::nothrow) MixFileClass(name, &MixFileClass::ArchiveKey);
		if (mix == nullptr) {
			continue;
		}
		MixFileClass::Array.AddItem(mix);
		EarlyArchives.emplace_back(name);
	}
}

bool Opened_Early(char const * name)
{
	if (name == nullptr) {
		return false;
	}
	for (std::string const & early : EarlyArchives) {
		if (Platform_Stricmp(early.c_str(), name) == 0) {
			return true;
		}
	}
	return false;
}

bool Whole_Base_Lists()
{
	return In_Series();
}

void Low_Power_Past_Three(HouseClass * house)
{
	if (!Whole_Base_Lists() || house == nullptr || HouseClass::LowPowerSpoken != 0) {
		return;
	}
	DynamicVectorClass<BuildingTypeClass *> const & yards = RulesClass::Instance->BuildConst;
	bool first = false;
	bool later = false;
	for (int i = 0; i < yards.Count; ++i) {
		BuildingTypeClass const * const type = yards.Items[i];
		if (type != nullptr && house->ActiveBuildingTypes.GetItemCount(type->ArrayIndex) > 0) {
			(i < 3 ? first : later) = true;
		}
	}
	if (first || !later) {
		return; // gamemd's own test speaks, or there is nothing to say
	}
	VoxClass::Play("EVA_LowPower");
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	WideChar const * const text = StringTable::LoadString("TXT_LOW_POWER", nullptr, __FILE__, __LINE__);
	MessageListClass::Instance.AddMessage(nullptr, 0, text, house->ColorSchemeIndex, 0x4046, timeout, false);
	HouseClass::LowPowerSpoken = 1;
}

void Read_General(CCINIClass * ini)
{
	Read_Sides(ini); // the rules' and a map's
	Gamma2::Read_List_Index(ini); // Gamma 2's [Country] ListIndex=
	Read_Side_Faces(ini);
	Read_Weapon_List(ini);
	Read_Armor_Types(ini);
	Read_Generic_Prerequisites(ini);
	Read_Electrocuted(ini);
	if (ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	if (ini->Exists("GlobalControls", "AllowParallelAIQueues")) {
		AllowParallelAIQueues = ini->ReadBool("GlobalControls", "AllowParallelAIQueues", AllowParallelAIQueues == 1) ? 1 : 0;
	}
	Gamma2::Read_Build_Limits(ini); // Gamma 2's AllowBypassBuildLimit=
	Gamma2::Read_Debug_Keys(ini);   // and DebugKeysEnabled=
	Gamma2::Read_Engineer(ini);     // [General] EngineerDamage= and the rest
}

bool Parallel_Blocked(BuildingClass const * factory)
{
	// Gamma 2 (0.2): yes by default.
	bool const allowed = AllowParallelAIQueues == -1 ? Gamma_Series() >= 2 : AllowParallelAIQueues == 1;
	if (!In_Series() || allowed || factory == nullptr || factory->Owner == nullptr) {
		return false;
	}
	HouseClass const * const house = factory->Owner;
	for (int i = 0; i < house->Buildings.Count; ++i) {
		BuildingClass const * const other = house->Buildings.Items[i];
		if (other == nullptr || other == factory || other->Factory == nullptr || other->Type == nullptr) {
			continue;
		}
		if (other->Type->Factory == factory->Type->Factory && other->Type->Naval == factory->Type->Naval) {
			return true;
		}
	}
	return false;
}

bool Hide_Links(CaptureManagerClass const * manager)
{
	if (!In_Series() || manager == nullptr || manager->Owner == nullptr
		|| (manager->Owner->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	ParasiteClass const * const parasite = static_cast<FootClass const *>(manager->Owner)->ParasiteImUsing;
	return parasite != nullptr && parasite->Victim != nullptr;
}

bool Air_To_Air(AircraftClass * aircraft)
{
	if (!In_Series() || aircraft == nullptr) {
		return false;
	}
	for (int index = 0; index < 2; ++index) {
		WeaponStruct const * const slot = aircraft->GetWeapon(index);
		WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
		if (weapon != nullptr && weapon->Projectile != nullptr && weapon->Projectile->AA) {
			return true;
		}
	}
	return false;
}

bool Spares_Unwarpable(TechnoClass * target)
{
	if (!In_Series() || target == nullptr) {
		return false;
	}
	TechnoTypeClass const * const type = target->GetTechnoType();
	return type != nullptr && !type->Warpable;
}

bool Swims(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || type->SpeedType < 0 || type->SpeedType >= 8 || type->SpeedType == 3) {
		return false;
	}
	return GroundType::Array[static_cast<int>(LandType::Water)].Cost[type->SpeedType] > 0.0f;
}

bool Gate_On_Wall(BuildingTypeClass const * type, int overlay)
{
	if (!In_Series() || type == nullptr || !type->Gate || overlay < 0 || overlay >= OverlayTypeClass::Array.Count) {
		return false;
	}
	OverlayTypeClass const * const wall = OverlayTypeClass::Array.Items[overlay];
	return wall != nullptr && wall->Wall;
}

void Eject_Trainees(BuildingClass * building)
{
	if (!In_Series() || building == nullptr || building->Type == nullptr
		|| (!building->Type->Hospital && !building->Type->Armory)) {
		return;
	}
	for (FootClass * trainee = building->Passengers.RemoveFirstPassenger(); trainee != nullptr;
		 trainee = building->Passengers.RemoveFirstPassenger()) {
		++Unsorted::ScenarioInit;
		trainee->OnBridge = building->OnBridge;
		CoordStruct out = building->Location;
		CoordStruct ground;
		out.Z = building->GetCell()->GetCoords(&ground)->Z;
		DirType const facing = static_cast<DirType>((((building->PrimaryFacing.Current().Raw >> 7) + 1) >> 1) & 0xFF);
		if (!building->NoCrew && trainee->Unlimbo(out, facing)) {
			trainee->QueueMission(Mission::Guard, false);
			trainee->Scatter(CoordStruct{0, 0, 0}, true, false);
		} else {
			trainee->RegisterDestruction(nullptr);
			trainee->UnInit();
		}
		--Unsorted::ScenarioInit;
	}
}

namespace {

std::unordered_map<AlphaShapeClass const *, int> AlphaFrames; // the frame each light was last drawn with

// Where ObjectClass::Unlimbo puts `object`'s alpha light: its client point
// plus the view's corner, less half the image.
Point2D Alpha_Corner(ObjectClass * object, SHPStruct const * image)
{
	CoordStruct buffer;
	CoordStruct where = *object->GetCoords(&buffer);
	Point2D point;
	TacticalClass::Instance->CoordsToClient(&where, &point);
	point.X += TacticalClass::Instance->TacticalPos.X;
	point.Y += TacticalClass::Instance->TacticalPos.Y;
	return Point2D{point.X - image->Width / 2, point.Y - image->Height / 2};
}

void Redraw(RectangleStruct const & rect)
{
	if (Unsorted::ScenarioInit != 0) {
		return;
	}
	RectangleStruct area = rect;
	area.X -= TacticalClass::Instance->TacticalPos.X;
	area.Y -= TacticalClass::Instance->TacticalPos.Y;
	TacticalClass::Instance->RegisterDirtyArea(area, true);
}

} // namespace

int Alpha_Frame(AlphaShapeClass const * shape)
{
	if (!In_Series() || shape == nullptr || shape->AlphaImage == nullptr || shape->AlphaImage->Frames <= 1) {
		return 0;
	}
	int const frames = shape->AlphaImage->Frames;
	int facings = 1;
	while (facings * 2 <= frames) {
		facings *= 2;
	}
	int const first = frames - facings;
	if (shape->IsObjectGone || shape->AttachedTo == nullptr
		|| (shape->AttachedTo->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return first;
	}
	unsigned const raw = static_cast<TechnoClass const *>(shape->AttachedTo)->PrimaryFacing.Current().Raw;
	// Frame 0 north: an eighth of a turn on, then rounded to the nearest.
	unsigned const turned = (raw + 0x2000u) & 0xFFFFu;
	return first + static_cast<int>(((turned * static_cast<unsigned>(facings) + 0x8000u) >> 16) & static_cast<unsigned>(facings - 1));
}

void Move_Alpha_Lights()
{
	if (!In_Series() || TacticalClass::Instance == nullptr) {
		AlphaFrames.clear();
		return;
	}
	std::unordered_map<AlphaShapeClass const *, int> frames;
	for (int i = 0; i < AlphaShapeClass::Array.Count; ++i) {
		AlphaShapeClass * const shape = AlphaShapeClass::Array.Items[i];
		if (shape == nullptr || shape->IsObjectGone || shape->AttachedTo == nullptr || shape->AttachedTo->InLimbo) {
			continue;
		}
		ObjectClass * const object = shape->AttachedTo;
		// Gamma 5 (0.5): an animation's light follows it ("supported since
		// Ares 0.5"); before, it stays where gamemd put it.
		if (Gamma_Series() < 5 && object->WhatAmI() == AbstractType::Anim) {
			continue;
		}
		if (shape->AlphaImage == nullptr && object->GetType() != nullptr) {
			shape->AlphaImage = object->GetType()->AlphaImage;
		}
		if (shape->AlphaImage == nullptr) {
			continue;
		}
		int frame = Alpha_Frame(shape);
		// Gamma 8 (0.C): a light going off or on is redrawn as a turn is.
		if (Gamma8::Alpha_Light_Hidden(shape)) {
			frame = -1 - frame;
		}
		frames[shape] = frame;
		auto const last = AlphaFrames.find(shape);
		bool const turned = last != AlphaFrames.end() && last->second != frame;
		Point2D const corner = Alpha_Corner(object, shape->AlphaImage);
		bool const moved = corner.X != shape->Rect.X || corner.Y != shape->Rect.Y;
		if (!moved && !turned) {
			continue;
		}
		Redraw(shape->Rect);
		shape->Rect.X = corner.X;
		shape->Rect.Y = corner.Y;
		Redraw(shape->Rect);
	}
	AlphaFrames.swap(frames);
}

bool Ground_Shadow(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Unit || techno->IsOnCarryall) {
		return false;
	}
	UnitTypeClass const * const type = static_cast<UnitClass const *>(techno)->Type;
	if (type == nullptr || (!type->JumpJet && !type->BalloonHover) || type->SmallVisceroid || type->LargeVisceroid) {
		return false;
	}
	return techno->GetHeight() > 0;
}

int Shadow_Drop(TechnoClass const * techno)
{
	if (techno == nullptr) {
		return 0;
	}
	int const z = techno->GetZ();
	return TacticalClass::AdjustForZ(z) - TacticalClass::AdjustForZ(z - techno->GetHeight());
}

bool Centred_Drop(FootClass const * passenger)
{
	// Beta 4 (NPatch Extended's fix 93, its first part): the same.
	return (In_Series() || Beta4::Fix(93)) && passenger != nullptr && passenger->WhatAmI() != AbstractType::Infantry;
}

void Reset_Type2d()
{
	AllowParallelAIQueues = -1;
	AlphaFrames.clear();
}

} // namespace Gamma1
} // namespace Library

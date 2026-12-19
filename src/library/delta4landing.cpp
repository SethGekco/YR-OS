// Library Delta 4 (Phobos 0.4): the aircraft's landing direction
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// The facing an aircraft turns to as it comes down (FlyLocomotionClass's
// approach, which asks the aircraft's Landing_Direction in eighths). On
// a building: the building's AircraftDockingDir(N)= for the dock it has
// (AircraftDockingDir= and AircraftDockingDir0= alike, the one for a
// dock without its own), else the aircraft's LandingDir=, else
// [AudioVisual] PoseDir= (0.4's fix: not the building's own facing).
// Elsewhere, carrying no one: LandingDir= (0 to 255); a negative one
// keeps an AirportBound=no aircraft's own facing. PoseDir= is in eighths
// (0 north, 2 east), the two keys a whole turn in 256. A spawned aircraft
// headed for its spawner faces as the spawner's body does (0.4's fix;
// gamemd: its Landing_Direction).
//
// 0.4's bugs, kept before Delta 6 (0.5's migration notes): a landing
// direction above 255 is clamped to 255, and in the field an aircraft
// without LandingDir= takes PoseDir= (eighths) as 256ths. Delta 6 wraps
// the direction as PoseDir= does, lands in the field facing [AudioVisual]
// PoseDir.Field= (32 times PoseDir=: gamemd's) and reads
// AircraftDockingDir.DefaultToPoseDir= (no: a building's dock without a
// direction gives the building's facing again, gamemd's).

#include "library/delta4.h"
#include "library/delta5.h"
#include "library/delta6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> landingDirs;               // LandingDir=
std::unordered_map<TechnoTypeClass const *, std::vector<int>> dockingDirs;  // AircraftDockingDir(N)= (-1: none)
std::unordered_map<TechnoTypeClass const *, bool> dockToPose;               // AircraftDockingDir.DefaultToPoseDir= (Delta 6)
int poseField = INT_MIN;                                                    // [AudioVisual] PoseDir.Field= (Delta 6)
bool defaultToPose = true;                                                  // [AudioVisual] AircraftDockingDir.DefaultToPoseDir=

int Docking_Dir(TechnoTypeClass const * type, int index)
{
	auto const found = dockingDirs.find(type);
	if (found == dockingDirs.end()) {
		return -1;
	}
	std::vector<int> const & dirs = found->second;
	if (index > 0 && index < static_cast<int>(dirs.size()) && dirs[index] >= 0) {
		return dirs[index];
	}
	return dirs.empty() ? -1 : dirs[0];
}

// `text` begins with `prefix`, ASCII case ignored.
bool Starts_With(char const * text, char const * prefix)
{
	for (; *prefix != '\0'; ++text, ++prefix) {
		int a = static_cast<unsigned char>(*text);
		int b = static_cast<unsigned char>(*prefix);
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return false;
		}
	}
	return true;
}

// A landing direction (256ths) as the facing's word: 0.4 clamped it to
// 0..255, 0.5 (Delta 6) wraps it.
int Raw(int dir)
{
	if (!Delta6::In_Series()) {
		dir = std::clamp(dir, 0, 255);
	}
	return (dir & 0xFF) << 8;
}

int Pose_Dir()
{
	return RulesClass::Instance != nullptr ? RulesClass::Instance->PoseDir : 0;
}

} // namespace

int Landing_Facing(TechnoClass * techno, int eighths)
{
	int const stock = eighths << 13;
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Aircraft) {
		return stock;
	}
	AircraftClass * const aircraft = static_cast<AircraftClass *>(techno);
	TechnoClass * const spawner = aircraft->SpawnOwner;
	if (spawner != nullptr && aircraft->Destination == static_cast<AbstractClass *>(spawner)) {
		return static_cast<int>(spawner->PrimaryFacing.Current().Raw);
	}
	auto const own = landingDirs.find(aircraft->GetTechnoType());
	int const landing = own != landingDirs.end() ? own->second : INT_MIN;
	if (aircraft->HasAnyLink()) {
		TechnoClass * const link = aircraft->GetNthLink(0);
		if (link == nullptr || link->WhatAmI() != AbstractType::Building) {
			return stock;
		}
		BuildingClass const * const dock = static_cast<BuildingClass const *>(link);
		int const index = dock->Type->NumberOfDocks == 1 ? 0 : dock->FindLinkIndex(aircraft);
		int const dir = Docking_Dir(dock->Type, index);
		if (dir >= 0) {
			return Raw(dir);
		}
		if (landing >= 0) {
			return Raw(landing);
		}
		if (Delta6::In_Series()) {
			auto const toPose = dockToPose.find(dock->Type);
			if (!(toPose != dockToPose.end() ? toPose->second : defaultToPose)) {
				return stock;
			}
		}
		return RulesClass::Instance != nullptr ? RulesClass::Instance->PoseDir << 13 : stock;
	}
	if (aircraft->Passengers.FirstPassenger != nullptr) {
		return stock;
	}
	if (landing == INT_MIN) {
		// LandingDir='s default, PoseDir=: 0.4 read it as 256ths; Delta 6
		// PoseDir.Field=.
		if (Delta6::In_Series()) {
			return Raw(poseField != INT_MIN ? poseField : Pose_Dir() * 32);
		}
		return Raw(Pose_Dir());
	}
	if (landing < 0) {
		return aircraft->Type->AirportBound ? stock : static_cast<int>(aircraft->PrimaryFacing.Current().Raw);
	}
	return Raw(landing);
}

void Read_Landing_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	AbstractType const kind = type->WhatAmI();
	if (kind == AbstractType::AircraftType && ini->Exists(section, "LandingDir")) {
		auto const found = landingDirs.find(type);
		landingDirs[type] = ini->ReadInteger(section, "LandingDir", found != landingDirs.end() ? found->second : 0);
	}
	if (kind != AbstractType::BuildingType) {
		return;
	}
	if (Delta6::Given(ini, section, "AircraftDockingDir.DefaultToPoseDir")) {
		auto const found = dockToPose.find(type);
		dockToPose[type] = ini->ReadBool(section, "AircraftDockingDir.DefaultToPoseDir",
			found != dockToPose.end() ? found->second : defaultToPose);
	}
	// Every AircraftDockingDirN= the section has (any number of docks, as
	// gamemd's NumberOfDocks=); AircraftDockingDir0= over the plain key.
	static char const plainKey[] = "AircraftDockingDir";
	std::size_t const plainLength = sizeof(plainKey) - 1;
	int const keys = ini->GetKeyCount(section);
	// LIBRARY Delta5 (Phobos 0.4.0.2): 0.4.0.1 read the docks' directions
	// anew for every INI holding the section, so a map redefining the
	// building lost those its own section did not give again; 0.4.0.2
	// keeps them.
	if (keys > 0 && !Delta5::In_Series()) {
		dockingDirs.erase(type);
	}
	for (int k = 0; k < keys; ++k) {
		char const * const key = ini->GetKeyName(section, k);
		if (key == nullptr || !Starts_With(key, plainKey)) {
			continue;
		}
		char const * const digits = key + plainLength;
		int index = 0;
		bool numbered = *digits != '\0';
		for (char const * c = digits; *c != '\0'; ++c) {
			if (*c < '0' || *c > '9' || index > 0xFFFF) {
				numbered = false;
				index = -1;
				break;
			}
			index = index * 10 + (*c - '0');
		}
		if (index < 0 || (!numbered && ini->Exists(section, "AircraftDockingDir0"))) {
			continue;
		}
		std::vector<int> & dirs = dockingDirs[type];
		if (static_cast<int>(dirs.size()) <= index) {
			dirs.resize(index + 1, -1);
		}
		dirs[index] = ini->ReadInteger(section, key, dirs[index]);
	}
}

void Read_Landing_Rules(CCINIClass * ini)
{
	if (!Delta6::In_Series() || ini == nullptr) {
		return;
	}
	if (ini->Exists("AudioVisual", "PoseDir.Field")) {
		poseField = ini->ReadInteger("AudioVisual", "PoseDir.Field", 0);
	}
	defaultToPose = ini->ReadBool("AudioVisual", "AircraftDockingDir.DefaultToPoseDir", defaultToPose);
}

void Reset_Landing()
{
	landingDirs.clear();
	dockingDirs.clear();
	dockToPose.clear();
	poseField = INT_MIN;
	defaultToPose = true;
}

} // namespace Delta4
} // namespace Library

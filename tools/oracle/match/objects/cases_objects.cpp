// The prototypes of the method cases (prototypes.h): one object per class,
// built the conversion's way, as a test would build it. Each run copies it
// byte for byte, so it is never destroyed and its vectors are shared.
#include "prototypes.h"

#include <cmath>

namespace Match {

template<>
RulesClass * Prototype<RulesClass>()
{
	static RulesClass * const prototype = [] {
		RulesClass * rules = new RulesClass(); // 0x665650's defaults
		// [General] TeamDelays, one per difficulty (AssignHandicap).
		for (int delay : {1000, 2000, 3000})
			rules->TeamDelays.AddItem(delay);
		return rules;
	}();
	return prototype;
}

template<>
ScenarioClass * Prototype<ScenarioClass>()
{
	static ScenarioClass * const prototype = new ScenarioClass(ScenarioClass::InitTag{}); // 0x6832C0
	return prototype;
}

// A real engine has staged 0 to 3 bytes.
template<>
void Sanitize<CRCEngine>(CRCEngine & crc)
{
	crc.Index &= 3;
}

// The types the world has, made once and kept in their arrays: four
// tiberiums (TiberiumClass::Array) of the values the game's rules give.
std::vector<TiberiumClass *> const & Tiberiums()
{
	static std::vector<TiberiumClass *> const all = [] {
		std::vector<TiberiumClass *> made;
		char const * const ids[] = {"Riparius", "Cruentus", "Vinifera", "Aboreus"};
		int const values[] = {25, 50, 25, 100};
		for (int i = 0; i < 4; ++i) {
			TiberiumClass * tiberium = new TiberiumClass(ids[i]);
			tiberium->Value = values[i];
			made.push_back(tiberium);
		}
		return made;
	}();
	return all;
}

// The techno types the world has, made once the conversion's way and kept
// (each joins its own array, TechnoTypeClass's, ObjectTypeClass's and
// AbstractTypeClass's): a few of each kind with their constructors'
// values; the ids are only names.
void Techno_Types()
{
	static bool const made = [] {
		for (char const * id : {"GACNST", "GAPOWR", "GAPILE", "GAWEAP", "NAPOWR"})
			new BuildingTypeClass(id);
		for (char const * id : {"AMCV", "MTNK", "HARV"})
			new UnitTypeClass(id);
		for (char const * id : {"E1", "ENGINEER", "DOG"})
			new InfantryTypeClass(id);
		new AircraftTypeClass("ORCA");
		return true;
	}();
	(void)made;
}

void Install_World(Scene & s)
{
	s.Install(RulesClass::Instance);
	s.Install(ScenarioClass::Instance);
	s.Point(HouseClass::CurrentPlayer);
	Tiberiums();
	Techno_Types();
	// Every type in AbstractTypeClass::Array, adopted as its kind: the
	// globals sync then names their images in every type array (which the
	// headers place), and a pointer argument to a type may name one.
	for (int i = 0; i < AbstractTypeClass::Array.Count; ++i) {
		AbstractTypeClass * const type = AbstractTypeClass::Array.Items[i];
		switch (type->WhatAmI()) {
		case AbstractType::BuildingType:
			s.Adopt<BuildingTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<BuildingTypeClass *>(type));
			break;
		case AbstractType::UnitType:
			s.Adopt<UnitTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<UnitTypeClass *>(type));
			break;
		case AbstractType::InfantryType:
			s.Adopt<InfantryTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<InfantryTypeClass *>(type));
			break;
		case AbstractType::AircraftType:
			s.Adopt<AircraftTypeClass, TechnoTypeClass, ObjectTypeClass, AbstractTypeClass>(static_cast<AircraftTypeClass *>(type));
			break;
		case AbstractType::Tiberium:
			s.Adopt<TiberiumClass, AbstractTypeClass>(static_cast<TiberiumClass *>(type));
			break;
		default:
			break;
		}
	}
}

// The rules' SpeakDelay (minutes) stays from 0 to 1000: the frames it makes
// go to GameOptionsClass::GetAnimSpeed, where a negative count (or one
// Ftol overflows) reads the executable's image far from the table, which
// the conversion holds only around it (Modelling, gameoptionsclass.cpp).
template<>
void Sanitize<RulesClass>(RulesClass & rules)
{
	double const delay = rules.SpeakDelay;
	if (!(delay >= 0.0 && delay <= 1000.0))
		rules.SpeakDelay = delay == delay ? std::fmod(std::fabs(delay), 1000.0) : 2.0;
}

// The scenario's random generator walks its 250 words by Next1 and Next2,
// which Randomizer::Random (0x65C780) reads and writes the table by
// unchecked: random ones wrote its next number into other objects.
template<>
void Sanitize<ScenarioClass>(ScenarioClass & scenario)
{
	int constexpr words = static_cast<int>(sizeof scenario.Random.Table / sizeof scenario.Random.Table[0]);
	for (int * index : {&scenario.Random.Next1, &scenario.Random.Next2})
		if (*index < 0 || *index >= words)
			*index = static_cast<int>(static_cast<unsigned>(*index) % static_cast<unsigned>(words));
}

// A house's indexes into the type arrays name a type there or none (-1),
// and its planning path index one of its paths: the code reads them
// unchecked.
template<>
void Sanitize<HouseClass>(HouseClass & house)
{
	auto keep = [](int & index, int count) {
		if (index < -1 || index >= count)
			index = count > 0 ? static_cast<int>(static_cast<unsigned>(index) % static_cast<unsigned>(count)) : -1;
	};
	keep(house.ProducingBuildingTypeIndex, BuildingTypeClass::Array.Count);
	keep(house.ProducingUnitTypeIndex, UnitTypeClass::Array.Count);
	keep(house.ProducingInfantryTypeIndex, InfantryTypeClass::Array.Count);
	keep(house.ProducingAircraftTypeIndex, AircraftTypeClass::Array.Count);
	// the enemy: a house of the array or none (AI_Think reads
	// HouseClass::Array by it unchecked)
	keep(house.EnemyHouseIndex, HouseClass::Array.Count);
	// the AI difficulty: one of the rules' three (Become_Computer hands
	// 2 - it to AssignHandicap, which indexes Difficulties[3] unchecked;
	// Update indexes TeamDelays by it)
	keep(house.AIDifficulty, 3);
	if (house.AIDifficulty < 0)
		house.AIDifficulty = 0;
	// the planning path being edited: one of the twelve (0x502290 indexes
	// PlanningPaths with it unchecked)
	int constexpr paths = static_cast<int>(sizeof house.PlanningPaths / sizeof house.PlanningPaths[0]);
	if (house.SelectedPathIndex < 0 || house.SelectedPathIndex >= paths)
		house.SelectedPathIndex = static_cast<int>(static_cast<unsigned>(house.SelectedPathIndex) % paths);
}

// A techno type's SpeedType is one of the eight the ground costs have a
// column for (GroundType::Cost[8], read unchecked by CellClass::
// IsClearToMove).
void Sanitize_Techno(TechnoTypeClass & type)
{
	if (type.SpeedType < 0 || type.SpeedType > 7)
		type.SpeedType = static_cast<int>(static_cast<unsigned>(type.SpeedType) % 8u);
}

// A building type's foundation is one the parser lists (0 to 21): the
// size tables (0x8192B8, 0x819310) are read unchecked.
template<>
void Sanitize<BuildingTypeClass>(BuildingTypeClass & type)
{
	Sanitize_Techno(type);
	int const shape = static_cast<int>(type.Shape);
	if (shape < 0 || shape > static_cast<int>(Foundation::_0x0))
		type.Shape = static_cast<Foundation>(static_cast<unsigned>(shape) % 22u);
}

template<>
void Sanitize<UnitTypeClass>(UnitTypeClass & type)
{
	Sanitize_Techno(type);
}

template<>
void Sanitize<InfantryTypeClass>(InfantryTypeClass & type)
{
	Sanitize_Techno(type);
}

template<>
void Sanitize<AircraftTypeClass>(AircraftTypeClass & type)
{
	Sanitize_Techno(type);
}

// A type class's prototype: the first of its kind the world made, which
// each run copies (the copy is in no array; the original is adopted with
// the others).
template<>
BuildingTypeClass * Prototype<BuildingTypeClass>()
{
	Techno_Types();
	return BuildingTypeClass::Array.Count > 0 ? BuildingTypeClass::Array.Items[0] : nullptr;
}

template<>
UnitTypeClass * Prototype<UnitTypeClass>()
{
	Techno_Types();
	return UnitTypeClass::Array.Count > 0 ? UnitTypeClass::Array.Items[0] : nullptr;
}

template<>
InfantryTypeClass * Prototype<InfantryTypeClass>()
{
	Techno_Types();
	return InfantryTypeClass::Array.Count > 0 ? InfantryTypeClass::Array.Items[0] : nullptr;
}

template<>
AircraftTypeClass * Prototype<AircraftTypeClass>()
{
	Techno_Types();
	return AircraftTypeClass::Array.Count > 0 ? AircraftTypeClass::Array.Items[0] : nullptr;
}

template<>
TiberiumClass * Prototype<TiberiumClass>()
{
	return Tiberiums().front();
}

template<>
HouseTypeClass * Prototype<HouseTypeClass>()
{
	static HouseTypeClass * const prototype = new HouseTypeClass();
	return prototype;
}

template<>
HouseClass * Prototype<HouseClass>()
{
	static HouseClass * const prototype = [] {
		HouseClass * house = new HouseClass();
		house->Type = Prototype<HouseTypeClass>();
		return house;
	}();
	return prototype;
}

} // namespace Match

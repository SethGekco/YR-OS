#pragma once

// The executable's small name tables and their lookups (wave 15a): the
// helpers the INI readers and writers of game kinds call (edges, speed
// types, layers, ground kinds, categories, build categories, veteran
// abilities, the house type bits). Each lookup is a __fastcall with its
// argument in ECX in the original. The names are chosen by behavior (?).
namespace NameTables {

// The edges a team or reinforcement comes from (the pointer table at
// 0x7E1B60): North, East, South, West, Air (0 .. 4).
extern char const * const Edges[5];

// The movement kinds (0x81DA58): Foot, Track, Wheel, Hover, Winged,
// Float, Amphibious, FloatBeach (0 .. 7).
extern char const * const SpeedTypes[8];

// The layers (0x81DA78): Underground, Surface, Ground, Air, Top (0 .. 4).
extern char const * const Layers[5];

// The unit categories (0x81B7C8): eleven pairs of a long name and a short
// one ("Soldier"/"Soldier" .. "Air Transport"/"AirLift").
struct CategoryPair
{
	char const * Long;
	char const * Short;
};
extern CategoryPair const Categories[11];

// The build categories (0x819288): six pairs of a name and its value
// (DontCare 0, Tech 1, Power 3, Resource 2, Infrastructure 4, Combat 5).
struct BuildCatPair
{
	char const * Name;
	int Value;
};
extern BuildCatPair const BuildCats[6];

// The veteran abilities (0x8463B8), in AbilitiesStruct's order: FASTER
// .. CRUSHER (0 .. 17).
extern char const * const Abilities[18];

// The edge named `name` (compared without case); -1 for null or an
// unknown name.
int EdgeFromName(char const * name);

// The bit of the country named `name` (HouseTypeClass::FindIndexOfName):
// 1 << its index (the shift count masked to five bits, as shl does); 0
// for an unknown name.
unsigned HouseTypeBit(char const * name);

// Ground kind `index`'s name (GroundType::LandNames), "<none>" for an
// index outside the twelve (compared unsigned).
char const * LandTypeName(int index);

// The movement kind named `name`; -1 for null or an unknown name.
int SpeedTypeFromName(char const * name);

// Movement kind `index`'s name, "<none>" outside the eight (unsigned).
char const * SpeedTypeName(int index);

// The layer named `name`; -1 for null or an unknown name.
int LayerFromName(char const * name);

// Layer `index`'s name, "<none>" outside the five (unsigned).
char const * LayerName(int index);

// Category `index`'s short name, "<none>" outside the eleven (unsigned).
char const * CategoryName(int index);

// (?) Category `index`'s long name, "<none>" outside the eleven
// (unsigned). No caller in the executable.
char const * CategoryLongName(int index);

// (?) Edge `index`'s name, "None" outside the five (unsigned). No caller in
// the executable.
char const * EdgeName(int index);

// The category whose short or long name (the short one asked first) is
// `name`; -1 for null or an unknown name.
int CategoryFromName(char const * name);

// The name of the first build category whose value is `value`; the first
// name ("DontCare") when none has it.
char const * BuildCatName(int value);

// The value of the build category named `name`; 0 when none is.
int BuildCatFromName(char const * name);

// The ability named `name`; -1 for an unknown name. The name is not
// checked for null.
int AbilityFromName(char const * name);

} // namespace NameTables

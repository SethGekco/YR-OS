#include "library/beta2.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "wave/waveclass.h"

#include <cstring>

// Not game functions: library Beta 2's custom beams
// (NPatch_Docs_Custom_beams.htm, NPatch_Docs_BVG.htm); beta2.h.

namespace Library {
namespace Beta2 {

namespace {

// A weapon's IsBeam= and BeamValue=, by its ID.
struct BeamKeys
{
	char ID[0x18 + 1];
	bool IsBeam;
	int Value;
};
DynamicVectorClass<BeamKeys *> Beams;

// The beam value of the ripple being drawn (Drawing_Beam).
int Drawn = 0;

BeamKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Beams.Count; ++index) {
		if (std::strcmp(Beams.Items[index]->ID, id) == 0) {
			return Beams.Items[index];
		}
	}
	return nullptr;
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini)
{
	char const * const section = weapon->ID;
	char value[0x20];
	bool const beam = ini->ReadString(section, "IsBeam", "", value, sizeof(value)) != 0;
	bool const number = ini->ReadString(section, "BeamValue", "", value, sizeof(value)) != 0;
	if (!beam && !number) {
		return;
	}
	BeamKeys * keys = Keys_Of(section);
	if (keys == nullptr) {
		keys = new BeamKeys;
		std::memset(keys->ID, 0, sizeof(keys->ID));
		std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
		keys->IsBeam = false;
		keys->Value = 0;
		Beams.AddItem(keys);
	}
	if (beam) {
		keys->IsBeam = ini->ReadBool(section, "IsBeam", keys->IsBeam);
	}
	if (number) {
		keys->Value = ini->ReadInteger(section, "BeamValue", keys->Value);
	}
	if (keys->IsBeam) {
		// The beam is gamemd's sonic wave ("like magnetron and sonic
		// beams"): fired, aimed and drawn as IsSonic=yes, in its colours.
		weapon->IsSonic = true;
	}
}

int Beam_Value_Of(WeaponTypeClass const * weapon)
{
	if (!In_Series() || weapon == nullptr || Beams.Count == 0) {
		return -1;
	}
	BeamKeys const * const keys = Keys_Of(weapon->ID);
	return keys != nullptr && keys->IsBeam ? keys->Value & 0x7F : -1;
}

int Beam_Value(WaveClass const * wave)
{
	if (!In_Series() || wave == nullptr || wave->Type != WaveType::Sonic || wave->Owner == nullptr
		|| Beams.Count == 0) {
		return -1;
	}
	// The firer's first weapon, as gamemd's wave takes its damage
	// (WaveClass::DamageArea).
	WeaponStruct * const slot = wave->Owner->GetWeapon(0);
	return slot != nullptr ? Beam_Value_Of(slot->WeaponType) : -1;
}

bool Beam_Damages_Along(WaveClass const * wave)
{
	int const value = Beam_Value(wave);
	return value == -1 || (value & 0x40) != 0;
}

int Beam_Channel(int value, int channel, int color, int raise)
{
	int const shift = 2 * channel;
	if ((value & (1 << shift)) == 0) {
		return color;
	}
	int const change = (color * raise) >> 8;
	if ((value & (2 << shift)) != 0) {
		int const raised = color + change;
		return raised > 255 ? 255 : raised;
	}
	int const lowered = color - change;
	return lowered < 0 ? 0 : lowered;
}

void Drawing_Beam(int value)
{
	Drawn = value;
}

int Drawn_Beam()
{
	return Drawn;
}

void Reset_Beams()
{
	for (int index = 0; index < Beams.Count; ++index) {
		delete Beams.Items[index];
	}
	Beams.Clear();
	Drawn = 0;
}

} // namespace Beta2
} // namespace Library

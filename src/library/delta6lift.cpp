// Library Delta 6 (Phobos 0.5): jumpjet keys on a locomotor warhead;
// delta6.h.
//
// [Warhead] JumpjetTurnRate=, JumpjetSpeed=, JumpjetClimb=, JumpjetCrash=,
// JumpjetHeight=, JumpjetAccel=, JumpjetWobbles=, JumpjetNoWobbles= and
// JumpjetDeviation= on an IsLocomotor= warhead whose Locomotor= is the
// jumpjet's: the jumpjet locomotor the warhead puts on its victim takes
// them in place of the victim type's (each one not given keeps the
// type's, as Link_To_Object copied it). The height keeps gamemd's floor
// of two levels; the turn rate is the locomotor's facing's too, as
// Link_To_Object makes it. Modelled: the values are the locomotor's for as
// long as it rides on the victim (a later Link_To_Object, which nothing
// calls on a riding locomotor, would give the type's back).
//
// 0.5-alpha2's fix "JumpjetSpeed not updating after type conversion": a
// foot whose type changes (Gamma 11's Change_Type, which Delta 4's
// conversions use) and that moves with its own jumpjet locomotor (not one
// a warhead put on it) takes the new type's JumpjetSpeed=. Before Delta 6
// it keeps the old type's (0.4's bug). Modelled: the speed only, the one
// value the changelog names.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "ini/iniclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "platform/com.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <optional>
#include <type_traits>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Lift_Keys
{
	std::optional<int> TurnRate;
	std::optional<int> Speed;
	std::optional<float> Climb;
	std::optional<float> Crash;
	std::optional<int> Height;
	std::optional<float> Accel;
	std::optional<float> Wobbles;
	std::optional<bool> NoWobbles;
	std::optional<int> Deviation;
};

std::unordered_map<WarheadTypeClass const *, Lift_Keys> lifts;

template<class T>
void Read_One(INIClass * ini, char const * section, char const * key, std::optional<T> & value)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	if constexpr (std::is_same_v<T, bool>) {
		value = ini->ReadBool(section, key, value.value_or(false));
	} else if constexpr (std::is_same_v<T, int>) {
		value = ini->ReadInteger(section, key, value.value_or(0));
	} else {
		value = static_cast<float>(ini->ReadDouble(section, key, value.value_or(0.0f)));
	}
}

} // namespace

void Read_Lift_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const id = warhead->ID;
	Lift_Keys keys = lifts.count(warhead) != 0 ? lifts[warhead] : Lift_Keys{};
	Read_One(ini, id, "JumpjetTurnRate", keys.TurnRate);
	Read_One(ini, id, "JumpjetSpeed", keys.Speed);
	Read_One(ini, id, "JumpjetClimb", keys.Climb);
	Read_One(ini, id, "JumpjetCrash", keys.Crash);
	Read_One(ini, id, "JumpjetHeight", keys.Height);
	Read_One(ini, id, "JumpjetAccel", keys.Accel);
	Read_One(ini, id, "JumpjetWobbles", keys.Wobbles);
	Read_One(ini, id, "JumpjetNoWobbles", keys.NoWobbles);
	Read_One(ini, id, "JumpjetDeviation", keys.Deviation);
	if (keys.TurnRate || keys.Speed || keys.Climb || keys.Crash || keys.Height || keys.Accel || keys.Wobbles
		|| keys.NoWobbles || keys.Deviation) {
		lifts[warhead] = keys;
	}
}

void Lift_Locomotor(FootClass * victim, WarheadTypeClass const * warhead)
{
	if (!In_Series() || victim == nullptr || warhead == nullptr || lifts.empty()
		|| !Platform_SameId(warhead->Locomotor, ClassIds::JumpjetLocomotion)) {
		return;
	}
	auto const found = lifts.find(warhead);
	if (found == lifts.end()) {
		return;
	}
	auto * const jumpjet = dynamic_cast<JumpjetLocomotionClass *>(victim->Locomotor);
	if (jumpjet == nullptr) {
		return; // it did not take
	}
	Lift_Keys const & keys = found->second;
	if (keys.TurnRate) {
		jumpjet->TurnRate = *keys.TurnRate;
		jumpjet->LocomotionFacing.SetROT(*keys.TurnRate);
	}
	if (keys.Speed) {
		jumpjet->Speed = *keys.Speed;
	}
	if (keys.Climb) {
		jumpjet->Climb = *keys.Climb;
	}
	if (keys.Crash) {
		jumpjet->Crash = *keys.Crash;
	}
	if (keys.Height) {
		int const floor = InitialValues::g_abc5e8 * 2; // the jumpjet's copy of the level height, twice
		jumpjet->Height = *keys.Height <= floor ? floor : *keys.Height;
	}
	if (keys.Accel) {
		jumpjet->Accel = *keys.Accel;
	}
	if (keys.Wobbles) {
		jumpjet->Wobbles = *keys.Wobbles;
	}
	if (keys.NoWobbles) {
		jumpjet->NoWobbles = *keys.NoWobbles;
	}
	if (keys.Deviation) {
		jumpjet->Deviation = *keys.Deviation;
	}
}

void Jumpjet_Converted(TechnoClass * techno, TechnoTypeClass const * to)
{
	if (!In_Series() || techno == nullptr || to == nullptr
		|| (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(techno);
	if (foot->LocomotorSource != nullptr) {
		return; // a warhead's locomotor rides on it
	}
	if (auto * const jumpjet = dynamic_cast<JumpjetLocomotionClass *>(foot->Locomotor)) {
		jumpjet->Speed = to->JumpjetSpeed;
	}
}

void Reset_Lift()
{
	lifts.clear();
}

} // namespace Delta6
} // namespace Library

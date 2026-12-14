// Library Gamma 7 (Ares 0.B): damaging airborne units; gamma7.h.
// [Warhead] DamageAirThreshold=, [General] DamageAirConsiderBridges=
// (new/warheads/damageair).

#include "library/gamma7.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<WarheadTypeClass const *, int> AirThreshold; // DamageAirThreshold=
bool ConsiderBridges = false; // DamageAirConsiderBridges=

} // namespace

void Read_Air_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "DamageAirThreshold")) {
		return;
	}
	AirThreshold[warhead] = ini->ReadInteger(warhead->ID, "DamageAirThreshold", 0);
}

void Read_Air_General(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr) {
		ConsiderBridges = ini->ReadBool("General", "DamageAirConsiderBridges", ConsiderBridges);
	}
}

bool Damages_Air(WarheadTypeClass const * warhead, int height, bool onBridge, int bridgeHeight)
{
	if (!In_Series()) {
		return height > 0;
	}
	if (onBridge && ConsiderBridges) {
		height -= bridgeHeight;
	}
	int threshold = 0;
	if (warhead != nullptr && !AirThreshold.empty()) {
		auto const found = AirThreshold.find(warhead);
		if (found != AirThreshold.end()) {
			threshold = found->second;
		}
	}
	return height > threshold;
}

void Reset_Air()
{
	AirThreshold.clear();
	ConsiderBridges = false;
}

} // namespace Gamma7
} // namespace Library

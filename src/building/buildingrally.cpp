// BuildingClass: the rally point of a factory. Converted from the
// disassembly.
#include "building/buildingclass.h"

#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "target/targetclass.h"

// gamemd 0x443860 BuildingClass::SetRallypoint(CellStruct*, bool)
void BuildingClass::SetRallypoint(CellStruct const * cell, bool playEffect)
{
	MapClass & map = MapClass::Instance;
	bool const bridge = ((map.GetCellAt(*cell)->Flags >> 8) & 1) != 0; // +0x140, 0x100
	int speedType = 0; // Foot
	MovementZone movementZone = MovementZone::Normal;
	if (Type->Factory == AbstractType::AircraftType) { // +0xEB8
		speedType = 4; // Winged
		movementZone = MovementZone::Fly;
	}
	if (Type->Naval) { // +0xCCE
		speedType = 6; // Amphibious
		movementZone = MovementZone::AmphibiousCrusher;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta4 fix 17 (NPatch Extended): on water only.
		if (Library::Beta4::Water_Rally(this)) {
			speedType = 5; // Float
			movementZone = MovementZone::Water;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): a WaterBound one's vehicle's.
		speedType = Library::Delta4::Undeploy_Speed(this, speedType);
		movementZone = static_cast<MovementZone>(Library::Delta4::Undeploy_Zone(this, static_cast<int>(movementZone)));
	}
	// The building's own cell (each coordinate divided by 256 toward zero).
	CellStruct const own{static_cast<short>((Location.X + ((Location.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((Location.Y + ((Location.Y >> 31) & 0xFF)) >> 8)}; // +0x9C
	int const zone = map.GetMovementZoneType(own, movementZone, bridge);
	CellStruct const anywhere{0, 0};
	CellStruct found;
	map.NearByLocation(found, *cell, speedType, zone, movementZone, bridge, 1, 1, false, false, false, true,
		anywhere, false, false);

	if (found.X == 0 && found.Y == 0) { // the zero cell at 0x89C818
		// LIBRARY Delta4 [Basic] MCVRedeploys= (Phobos 0.4): in a campaign.
		if (Type->ConstructionYard && Owner->IsControlledByHuman() // +0x16B9; +0x21C
			&& ((SessionClass::Instance.GameMode != 0 // 0xA8B238
				&& Unsorted::MCVRedeploy)           // 0xA8B320
				|| (Library::Points && Library::Delta4::Campaign_Redeploys()))
			&& MindControlledBy == nullptr) {       // +0x2C0
			// The building's own position, read as a point.
			CoordStruct centre;
			GetCoords(&centre); // slot 18
			CellClass * const under = map.GetTargetCell(Point2D{centre.X, centre.Y});
			EventClass const event(GetOwningHouseIndex(), EventType::Archive, TargetClass(this), TargetClass(under)); // slot 14
			EventClass::OutList.Add(event); // inlined: 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
			return;
		}
	} else {
		EventClass const event(GetOwningHouseIndex(), EventType::Archive, TargetClass(this),
			TargetClass(map.GetCellAt(found)));
		EventClass::OutList.Add(event);
	}

	if (playEffect && Owner->IsControlledByCurrentPlayer() && !Type->ConstructionYard
		&& !Type->ResourceDestination) { // +0x5ED
		VoxClass::Play("EVA_NewRallyPointEstablished", -1, -1); // the string at 0x818E58
	}
}

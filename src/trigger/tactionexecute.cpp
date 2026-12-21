// TActionClass::Execute, the dispatch of a trigger action by its kind
// (wave 11a). Converted from the pseudocode and, for the object each call
// is made on, from the disassembly.
#include "trigger/tactionclass.h"

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma12.h"
#include "library/gamma7.h"
#include "library/delta6.h"
#include "library/library.h"
#include "trigger/tactioncoords.h"

#include "base/baseclass.h"
#include "building/buildingclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "pending/seams_execute.h"
#include "radar/radarclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

// gamemd 0x6DD8B0 TActionClass::Execute(HouseClass *, ObjectClass *, TriggerClass *, CellStruct const &)
bool TActionClass::Execute(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell)
{
	// An attached object that is no longer alive (+0x90) is passed on as
	// none.
	if (object != nullptr && !object->IsAlive) {
		object = nullptr;
	}
	// The executable's switch (kinds 1 to 0x91 through the table at
	// 0x6DFDEC) carries most handlers inlined; where a case is the same
	// instructions as a handler that also exists on its own, the handler is
	// called here and the comment says "inlined". The cases without a
	// handler of their own are written out.
	switch (ActionKind) { // +0x2C
	case 0x01: // inlined
		return WinnerIs(house, object, trigger, cell);
	case 0x02: // inlined
		return LoserIs(house, object, trigger, cell);
	case 0x03: // inlined
		return EnableProductionForHouse(house, object, trigger, cell);
	case 0x04: // inlined
		return CreateTeam(house, object, trigger, cell);
	case 0x05: // inlined
		return DestroyAllInstancesOfTeam(house, object, trigger, cell);
	case 0x06: // inlined
		return AllToHunt(house, object, trigger, cell);
	case 0x07: // inlined
		return SpawnTeam(house, object, trigger, cell);
	case 0x08:
		return DiplayDropFlare(house, object, trigger, cell);
	case 0x09: // inlined
		return FireSale(house, object, trigger, cell);
	case 0x0A: // inlined
		return PlayMovie(house, object, trigger, cell);
	case 0x0B: // inlined
		return PrintMessage(house, object, trigger, cell);
	case 0x0C: // inlined
		return DeleteTrigger(house, object, trigger, cell);
	case 0x0D: // inlined
		return EnableAutocreateForHouse(house, object, trigger, cell);
	case 0x0E:
		return SwitchAttachedObjectsToHouse(house, object, trigger, cell);
	// 0x0F (AllowWin) has no code of its own: the table sends it to the
	// common "true".
	case 0x10: // inlined
		return RevealAllMap(house, object, trigger, cell);
	case 0x11:
		return RevealAroundWaypoint(house, object, trigger, cell);
	case 0x12:
		return RevealZoneOfWaypoint(house, object, trigger, cell);
	case 0x13: // inlined
		return PlayAudio(house, object, trigger, cell);
	case 0x14: // inlined
		return PlayTheme(house, object, trigger, cell);
	case 0x15: // inlined
		return PlayEVA(house, object, trigger, cell);
	case 0x16: // inlined
		return ForceTrigger(house, object, trigger, cell);
	case 0x17: // inlined
		return MissionTimerStart(house, object, trigger, cell);
	case 0x18: // inlined
		return MissionTimerStop(house, object, trigger, cell);
	case 0x19: // inlined
		return MissionTimerExtend(house, object, trigger, cell);
	case 0x1A: // inlined
		return MissionTimerShorten(house, object, trigger, cell);
	case 0x1B: // inlined
		return MissionTimerStartWithText(house, object, trigger, cell);
	case 0x1C: // inlined
		return GlobalSet(house, object, trigger, cell);
	case 0x1D: // inlined
		return GlobalClear(house, object, trigger, cell);
	case 0x1E: // inlined
		return SetAutoBaseBuilding(house, object, trigger, cell);
	case 0x1F: // inlined
		return GrowShroud(house, object, trigger, cell);
	case 0x20:
		return DestroyAttached(house, object, trigger, cell);
	case 0x21: // inlined
		return Grant1ShotSW(house, object, trigger, cell);
	case 0x22: // inlined
		return GrantPermanentSW(house, object, trigger, cell);
	case 0x23: // inlined
		return SetTargetCell(house, object, trigger, cell);
	case 0x24:
		return SwitchAllObjectsToHouse(house, object, trigger, cell);
	case 0x25: // inlined
		return MakeTwoHousesAlly(house, object, trigger, cell);
	case 0x26: // inlined
		return MakeTwoHousesEnemy(house, object, trigger, cell);
	case 0x27: // nothing
		return true;
	case 0x28:
		return ResizePlayerView(house, object, trigger, cell);
	case 0x29:
		return PlayAnimAtWP(house, object, trigger, cell);
	case 0x2A:
		return FireWeaponAtWP(house, object, trigger, cell);
	case 0x2B:
		return PlayVoxelAnimAtWP(house, object, trigger, cell);
	case 0x2C: // inlined
		return LightningStormStart(house, object, trigger, cell);
	case 0x2D: // inlined
		return LightningStormStop(house, object, trigger, cell);
	case 0x2E: // inlined
		return DisableUserInput(house, object, trigger, cell);
	case 0x2F: // inlined
		return EnableUserInput(house, object, trigger, cell);
	case 0x30: // inlined
		return PanToWaypoint(house, object, trigger, cell);
	case 0x31: // inlined
		return ZoomIn(house, object, trigger, cell);
	case 0x32: // inlined
		return ZoomOut(house, object, trigger, cell);
	case 0x33: // inlined
		return ReshroudMap(house, object, trigger, cell);
	case 0x34: // inlined
		return SetAttachedSpotlightBehaviour(house, object, trigger, cell);
	case 0x35:
		return EnableTrigger(house, object, trigger, cell);
	case 0x36: // inlined
		return DisableTrigger(house, object, trigger, cell);
	case 0x37: // inlined
		return RadarEventAdd(house, object, trigger, cell);
	case 0x38: // inlined
		return LocalSet(house, object, trigger, cell);
	case 0x39: // inlined
		return LocalClear(house, object, trigger, cell);
	case 0x3A:
		return StartMeteorShower(house, object, trigger, cell);
	case 0x3B: // inlined
		return ReduceTiberiumAt(house, object, trigger, cell);
	case 0x3C: // inlined
		return SellAttachedBuildings(house, object, trigger, cell);
	case 0x3D: // inlined
		return SendAttachedBuildingsOffline(house, object, trigger, cell);
	case 0x3E: // inlined
		return SendAttachedBuildingsOnline(house, object, trigger, cell);
	case 0x3F:
		return Apply100DamageAt(house, object, trigger, cell);
	case 0x40: // inlined
		return SmallLightFlashAt(house, object, trigger, cell);
	case 0x41: // inlined
		return MediumLightFlashAt(house, object, trigger, cell);
	case 0x42: // inlined
		return LargeLightFlashAt(house, object, trigger, cell);
	case 0x43: // inlined
		return PlayerWin(house, object, trigger, cell);
	case 0x44: // inlined
		return PlayerLose(house, object, trigger, cell);
	case 0x45: // inlined
		return EndScenario(house, object, trigger, cell);
	case 0x46: // inlined
		return DeleteTag(house, object, trigger, cell);
	case 0x47: // inlined
		return SetAmbientChangeStep(house, object, trigger, cell);
	case 0x48: // inlined
		return SetAmbientChangeRate(house, object, trigger, cell);
	case 0x49: // inlined
		return SetAmbientLevel(house, object, trigger, cell);
	case 0x4A: // inlined
		return EnableAITriggers(house, object, trigger, cell);
	case 0x4B: // inlined
		return DisableAITriggers(house, object, trigger, cell);
	case 0x4C: // inlined
		return SetRatioAITeam(house, object, trigger, cell);
	case 0x4D: // inlined
		return SetRatioAITeamAircraft(house, object, trigger, cell);
	case 0x4E: // inlined
		return SetRatioAITeamInfantry(house, object, trigger, cell);
	case 0x4F: // inlined
		return SetRatioAITeamUnits(house, object, trigger, cell);
	case 0x50: // inlined
		return SpawnTeamAtWP(house, object, trigger, cell);
	case 0x51:
		return WakeupAttachedObjects(house, object, trigger, cell);
	case 0x52: // inlined
		return WakeupAllIdle(house, object, trigger, cell);
	case 0x53: // inlined
		return WakeupAllHarmless(house, object, trigger, cell);
	case 0x54: // inlined
		return WakeupGroup(house, object, trigger, cell);
	case 0x55: // inlined
		return SetVeinGrowth(house, object, trigger, cell);
	case 0x56: // inlined
		return SetTiberiumGrowth(house, object, trigger, cell);
	case 0x57: // inlined
		return SetIceGrowth(house, object, trigger, cell);
	case 0x58: // inlined
		return ParticleAnimAtWP(house, object, trigger, cell);
	case 0x59: // inlined
		return RemoveParticleSystemsAt(house, object, trigger, cell);
	case 0x5A: // inlined
		return LightningStrikeAt(house, object, trigger, cell);
	case 0x5B: // inlined
		return BerserkAttachedInfantry(house, object, trigger, cell);
	case 0x5C: // nothing
	case 0x5D:
		if constexpr (Library::Points) {
			// LIBRARY Gamma7 (Ares 0.A): 92 and 93 switch the house's
			// firestorm on and off.
			Library::Gamma7::Firestorm_Action(house, ActionKind == 0x5C);
		}
		return true;
	case 0x5E: // inlined
		return IonBlastAtWP(house, object, trigger, cell);
	case 0x5F:
		return NukeAtWP(house, object, trigger, cell);
	case 0x60:
		return ChemLauncherAtWP(house, object, trigger, cell);
	case 0x61: // inlined
		return ToggleTrainCrate(house, object, trigger, cell);
	case 0x62: // inlined
		return PlayAudioAtRandomWP(house, object, trigger, cell);
	case 0x63: // inlined
		return PlayAudioAtSpecificWP(house, object, trigger, cell);
	case 0x64: // inlined
		return PlayMovieInSidebar(house, object, trigger, cell);
	case 0x65:
		return ReshroudMapAroundWaypoint(house, object, trigger, cell);
	case 0x66: // inlined
		return LightningStormAtWP(house, object, trigger, cell);
	case 0x67: // inlined
		return MissionTimerSetText(house, object, trigger, cell);
	case 0x68: // inlined
		return FlashTeamFor(house, object, trigger, cell);
	case 0x69: // inlined
		return TalkBubble(house, object, trigger, cell);
	case 0x6A: // inlined
		return SetTechLevelOfTechnoType(house, object, trigger, cell);
	case 0x6B: // inlined
		return ChronoInTeam(house, object, trigger, cell);
	case 0x6C: // inlined
		return CrateAtWP(house, object, trigger, cell);
	case 0x6D:
		return IronCurtainAtWP(house, object, trigger, cell);
	case 0x6E: // inlined
		return PauseScenarioFor(house, object, trigger, cell);
	case 0x6F: // inlined
		return EjectOccupantsOfFirstAttachedBuilding(house, object, trigger, cell);
	case 0x70: // inlined
		return JumpCameraToWaypoint(house, object, trigger, cell);
	case 0x71: // inlined
		return Cheer(house, object, trigger, cell);
	case 0x72:
		return SwitchToTab(house, object, trigger, cell);
	case 0x73:
		return FlashCameo(house, object, trigger, cell);
	case 0x74:
		return StopAudioAtSpecificWP(house, object, trigger, cell);
	case 0x75: // inlined
		return PlayMovieInSidebarPauseGame(house, object, trigger, cell);
	case 0x76:
		return ClearSmudges(house, object, trigger, cell);
	case 0x77:
		return DestroyAllObjectsOf(house, object, trigger, cell);
	case 0x78:
		return DestroyAllBuildingsOf(house, object, trigger, cell);
	case 0x79:
		return DestroyAllNonNavalUnitsOf(house, object, trigger, cell);
	case 0x7A:
		return DestroyAllNavalUnitsOf(house, object, trigger, cell);
	case 0x7B:
		return MindControlBuildingsOfHouse(house, object, trigger, cell);
	case 0x7C:
		return RelinquishMindControlOfBuildingsOfHouse(house, object, trigger, cell);
	case 0x7D:
		return SpawnBuilding(house, object, trigger, cell);
	case 0x7E:
		return RestoreStartingUnitsOf(house, object, trigger, cell);
	case 0x7F: // inlined
		return SetChronoScreenEffectState(house, object, trigger, cell);
	case 0x80:
		return TeleportAllHouseObjectTo(house, object, trigger, cell);
	case 0x81:
		return SetSWChargeLevel(house, object, trigger, cell);
	case 0x82:
		return RestoreStartingBuildingsOf(house, object, trigger, cell);
	case 0x83:
		return FlashBuildingsOfType(house, object, trigger, cell);
	case 0x84:
		return SetSWRechargeTime(house, object, trigger, cell);
	case 0x85:
		return ResetSWRechargeTime(house, object, trigger, cell);
	case 0x86:
		return ResetSW(house, object, trigger, cell);
	case 0x87:
		return SetPreferredTargetCell(house, object, trigger, cell);
	case 0x88:
		return ResetTargetCell(house, object, trigger, cell);
	case 0x89:
		return SetBaseCenter(house, object, trigger, cell);
	case 0x8A:
		return ResetBaseCenter(house, object, trigger, cell);
	case 0x8B:
		return RadarBlackout(house, object, trigger, cell);
	case 0x8C:
		return SetDefenseCell(house, object, trigger, cell);
	case 0x8D:
		return ResetDefenseCell(house, object, trigger, cell);
	case 0x8E:
		return SetTintRed(house, object, trigger, cell);
	case 0x8F:
		return SetTintGreen(house, object, trigger, cell);
	case 0x90:
		return SetTintBlue(house, object, trigger, cell);
	case 0x91: // inlined
		return JumpCameraHome(house, object, trigger, cell);
	default:
		if constexpr (Library::Points) {
			// LIBRARY Gamma12 (Ares 3.0): actions 146 to 149.
			int const answer = Library::Gamma12::Trigger_Action(this, trigger, object);
			if (answer != -1) {
				return answer != 0;
			}
			// LIBRARY Delta3 (Phobos 0.3): actions 500 to 506.
			int const third = Library::Delta3::Trigger_Action(this);
			if (third != -1) {
				return third != 0;
			}
			// LIBRARY Delta4 (Phobos 0.4): action 510.
			int const fourth = Library::Delta4::Trigger_Action(this);
			if (fourth != -1) {
				return fourth != 0;
			}
			// LIBRARY Delta6 (Phobos 0.5): actions 609 and 610.
			int const sixth = Library::Delta6::Trigger_Action(this, house);
			if (sixth != -1) {
				return sixth != 0;
			}
		}
		// Kind 0, AllowWin (0x0F) and everything above 0x91.
		return true;
	}
}

#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

struct IStream;

class HouseClass;
class ObjectClass;
struct ActionText;
class TagTypeClass;
class TeamTypeClass;
class TriggerClass;
class TriggerTypeClass;

// One action of a trigger type: an AbstractClass (0x24 bytes) followed by
// the chain link and the action's kind and arguments. Names from YRpp's
// TActionClass.h; only the fields the converted code reads are declared.
// Converted from gamemd 0x6E3B60 / 0x6E3EE0 and the handlers below.
// TriggerTypeClass::RemoveAction deletes an action through the virtual
// destructor.
class TActionClass : public AbstractClass
{
public:
	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (No class of the chain
	// packs fields of its own yet: MERGE.)
	long Save(IStream * stream, int clearDirty) override;

	// Slot 16 (+0x40): the action's index in its array.
	// gamemd 0x6E4650 TActionClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 10 (+0x28): `object` has died. A dead next action is skipped
	// over (the chain closes around it); a dead team type, trigger type or
	// tag type is forgotten. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): the base's words, then the next action's id, the
	// kind, the ids of the team type, the tag type and the trigger type,
	// and the value at +0x90.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x6E4630 TActionClass::Size() const
	int Size() const override { return 0x94; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x6E4640 TActionClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Action; }

	// Every action: the DynamicVectorClass<TActionClass*> at 0xB0E658.
	static DynamicVectorClass<TActionClass *> Array;

	// Performs the action for `house`, on behalf of `trigger`, with the
	// object and cell the event came from; true when it did something
	// (YRpp's name and signature). Pending (0x6DD8B0, 9,530 bytes, 138
	// callees): its handlers make animations and deal damage, which leads
	// back here through TagClass::RaiseEvent, so its definition is the
	// seam of runtime/pending.h until it is converted. A handler has the
	// signature bool(TActionClass *, HouseClass *, ObjectClass *,
	// TriggerClass *, CellStruct const *).
	bool Execute(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// An empty action (kind 0, no arguments), appended to Array (its
	// ArrayIndex found by searching it), NotifyInvalidType and
	// NotifyInvalidActionOrEvent.
	TActionClass();

	// Slot 8 (+0x20), the executable's deleting destructor with the body
	// inline: the action is announced as gone (to the actions and events),
	// then leaves NotifyInvalidType, NotifyInvalidActionOrEvent and Array.
	~TActionClass() override;

	// The action handlers the executable dispatches by kind (YRpp names;
	// the arguments are the acting house, the attached object, the trigger
	// and the trigger's cell). Each answers whether it was carried out.
	// RadarBlackout: a radar outage of Value frames for `house`; nothing
	// without a house.
	bool RadarBlackout(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DeleteTrigger: destroys every live trigger of TriggerType.
	bool DeleteTrigger(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DeleteTag: deletes every live tag of TagType.
	bool DeleteTag(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// WakeupAllIdle: every live, placed techno sleeping (mission Sleep)
	// that is not `house`'s is sent to Guard.
	bool WakeupAllIdle(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetVeinGrowth / SetTiberiumGrowth / SetIceGrowth: the scenario's flag
	// takes Value's low byte. ToggleTrainCrate flips the scenario's.
	bool SetVeinGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetTiberiumGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetIceGrowth(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ToggleTrainCrate(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// WakeupAttachedObjects: every techno but the buildings whose tag holds
	// `trigger`, alive and on the map, sleeping or harmless, goes to Guard.
	bool WakeupAttachedObjects(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// WakeupAllHarmless: every harmless foot of `house` goes to Guard.
	bool WakeupAllHarmless(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// WakeupGroup: every sleeping or harmless techno of group Value goes
	// to Guard.
	bool WakeupGroup(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// Uncovers the map around waypoint `Value` for the player:
	// MapClass::RevealArea2 twice (first lifting the shroud, then counting
	// the reveal) with the rules' RevealTriggerRadius, from the cell moved
	// up-left by half its level (four more for a bridge cell), at that
	// level's height. Nothing while the player's house is Visionary.
	// Always true.
	bool RevealAroundWaypoint(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SellAttachedBuildings: every placed building whose tag holds
	// `trigger` is sold (slot 104 with 1); whether there was one.
	bool SellAttachedBuildings(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// BerserkAttachedInfantry: the same for the infantry, who go berserk
	// (slot 325).
	bool BerserkAttachedInfantry(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetTargetCell (the ledger's name): the house's PreferredTargetType
	// (+0x54EC) takes Value; nothing without a house, true either way.
	bool SetTargetCell(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DestroyAllInstancesOfTeam: every team of TeamType is disbanded.
	bool DestroyAllInstancesOfTeam(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// LightningStormStop: asks a running storm to stop; false without one.
	bool LightningStormStop(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetAmbientChangeStep / SetAmbientChangeRate: the rule takes Value's
	// four bytes read as a float (the map writes these two as floats).
	bool SetAmbientChangeStep(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetAmbientChangeRate(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetAmbientLevel: the scenario's AmbientOriginal takes Value, and its
	// AmbientTarget too unless a lightning storm is running.
	bool SetAmbientLevel(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// IonBlastAtWP: an ion blast on the ground at the centre of the
	// waypoint's cell.
	bool IonBlastAtWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetTechLevelOfTechnoType: the last techno type whose ID is TechnoID
	// (case matters) takes Value as its TechLevel; every house rechecks
	// its tech tree, found or not.
	bool SetTechLevelOfTechnoType(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetSWChargeLevel / SetSWRechargeTime / ResetSWRechargeTime: the
	// house's superweapon number Value. The charge (Value2, 0 to 100
	// percent) is only set on a superweapon the house has.
	bool SetSWChargeLevel(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetSWRechargeTime(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ResetSWRechargeTime(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetPreferredTargetCell / SetDefenseCell / SetBaseCenter: the house
	// takes the waypoint's cell; false without a house or for a waypoint
	// at cell (0, 0). The Reset handlers clear what these set.
	bool SetPreferredTargetCell(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ResetTargetCell(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetDefenseCell(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ResetDefenseCell(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetBaseCenter(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool ResetBaseCenter(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// FlashBuildingsOfType: every building of the house whose type's ID is
	// TechnoID (case matters) flashes for Value frames.
	bool FlashBuildingsOfType(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// The house's AI team ratios take Value: SetRatioAITeam the trigger
	// team ratio, the others the aircraft, infantry and (handler
	// "Units") buildings ratios. True also without a house.
	bool SetRatioAITeam(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetRatioAITeamAircraft(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetRatioAITeamInfantry(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool SetRatioAITeamUnits(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// ResetSW: superweapon Value of the house starts over
	// (SuperClass::Reset); false without a house or with Value outside
	// its superweapons.
	bool ResetSW(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// RemoveParticleSystemsAt: every live particle system on the cell of
	// waypoint Waypoint is told to go (slot 62). Always true.
	bool RemoveParticleSystemsAt(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SetAttachedSpotlightBehaviour: every placed, living building with a
	// spotlight (the type's HasSpotlight and a light) whose tag holds
	// `trigger` gives its light behaviour Value. True when one did.
	bool SetAttachedSpotlightBehaviour(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SpawnBuilding: a new building of the type named TechnoID for
	// `house`, forced onto the cell of waypoint Waypoint (slot 292) and
	// placed (slot 311, false); one that cannot be put there goes away
	// again (slot 62). False without a house, a type or an object.
	bool SpawnBuilding(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// The house a house number of the map editor means for `trigger`'s
	// actions: none without a trigger; for 0x2325 (8997) the trigger's own
	// house (TriggerClass::GetHouse); none for -1; for a multiplayer slot
	// number (HouseClass::Index_IsMP) the house playing that slot
	// (FindByPlayerAt), else the house of that country
	// (FindByCountryIndex). A __stdcall static in the executable; the
	// handlers below carry it inlined, with Value as the number.
	static HouseClass * FindHouseByIndex(TriggerClass * trigger, int index);

	// The handlers that name a house by Value answer false when
	// FindHouseByIndex finds none, else do their one thing and answer
	// true:
	// EnableProductionForHouse sets Production, EnableAutocreateForHouse
	// AutocreateAllowed, EnableAITriggers / DisableAITriggers set and
	// clear AITriggersActive, FireSale sets AIMode 4 (sell everything);
	// Cheer, RestoreStartingUnitsOf (RespawnStartingForces),
	// RestoreStartingBuildingsOf (RespawnStartingBuildings),
	// DestroyAllBuildingsOf, DestroyAllNonNavalUnitsOf and
	// DestroyAllNavalUnitsOf call the house's method of that name.
	bool EnableProductionForHouse(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool FireSale(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool EnableAutocreateForHouse(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool EnableAITriggers(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool DisableAITriggers(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool Cheer(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool RestoreStartingUnitsOf(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool RestoreStartingBuildingsOf(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool DestroyAllBuildingsOf(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool DestroyAllNonNavalUnitsOf(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool DestroyAllNavalUnitsOf(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// SwitchAttachedObjectsToHouse: every techno (TechnoClass::Array) that
	// is alive, on the map and not in limbo and whose tag holds `trigger`
	// is given to the house Value names (slot 245, without announcement).
	// True when one was; false also when no house is found.
	bool SwitchAttachedObjectsToHouse(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// SmallLightFlashAt / MediumLightFlashAt / LargeLightFlashAt: a flash
	// (MapClass::FlashbangWarheadAt, not forced, no flags) at waypoint
	// Value with the rules' C4Warhead and a damage of 50, 100 or 300.
	// Always true.
	bool SmallLightFlashAt(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MediumLightFlashAt(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool LargeLightFlashAt(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// GlobalSet / GlobalClear / LocalSet / LocalClear: scenario variable
	// Value set or cleared. Always true.
	bool GlobalSet(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool GlobalClear(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool LocalSet(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool LocalClear(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// The mission timer (ScenarioClass::MissionTimer), in units of Value *
	// 15 frames; each tells the sidebar (TabClass::PingMissionTimer) and
	// answers true.
	// - MissionTimerStart: a stopped timer runs again from this frame; a
	//   running one is left alone and nothing is told.
	// - MissionTimerStop: a running timer keeps what is left and stops; a
	//   stopped one is left alone and nothing is told.
	// - MissionTimerExtend: what is left plus Value units, running from
	//   this frame.
	// - MissionTimerShorten: what is left less Value units, 0 when not
	//   more than that is left, running from this frame.
	// - MissionTimerStartWithText: Value units from this frame, and the
	//   caption emptied.
	// - MissionTimerSetText: the caption becomes Text (the label, at most
	//   31 characters) and its string-table value; an empty Text empties
	//   both.
	// The timer's clock word (+0x11EC) is left alone (the original stores
	// an uninitialized stack word there).
	bool MissionTimerStart(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MissionTimerStop(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MissionTimerExtend(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MissionTimerShorten(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MissionTimerStartWithText(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool MissionTimerSetText(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// PlayAudio: sound Value from the centre (panning 0x2000) at full
	// volume. Always true.
	bool PlayAudio(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// The handlers below read none of their four arguments and answer
	// true always.
	//
	// PlayAudioAtRandomWP: sound Value at the middle of a defined
	// waypoint's cell (height 0), tracked with flags 0
	// (VocClass::PlayAtPos); the waypoint is picked by one draw of the
	// scenario's generator among the defined ones, in index order. (The
	// executable gathers up to 400 cells in a buffer for 100; here the
	// buffer holds the 400. With no waypoint defined the draw is from 0 to
	// -1 and the cell read is an unfilled one: (0, 0) here.)
	bool PlayAudioAtRandomWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// PlayAudioAtSpecificWP: sound Value becomes the custom sound of the
	// building on waypoint Waypoint's cell, else of the terrain object
	// there (ObjectClass::SetCustomSound); with neither, or for the
	// undefined waypoint cell, it plays at the waypoint's position
	// (GetWaypointCoords3D), tracked with flags 1.
	bool PlayAudioAtSpecificWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// StopAudioAtSpecificWP: the reverse: the building's or terrain
	// object's custom sound is taken away (-1); otherwise the sounds
	// tracked at the waypoint's position with flag 1 end
	// (VocClass::EndTrackedAt).
	bool StopAudioAtSpecificWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// PlayTheme: theme Value is asked for next (ThemeClass::Queue).
	bool PlayTheme(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// PlayEVA: the announcer says line Value (VoxClass::PlayIndex, type 2,
	// priority -1).
	bool PlayEVA(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// DiplayDropFlare (YRpp's spelling): [General] DropZoneAnim plays once
	// (flags 0x600) at the middle of waypoint Waypoint's cell, on the
	// ground there (a bridge higher on a bridge cell), marked inert.
	// PlayAnimAtWP: the same with animation type number Value (not
	// checked against the array). A failed allocation makes nothing (the
	// original writes the inert flag through the null pointer).
	bool DiplayDropFlare(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool PlayAnimAtWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// ForceTrigger: every trigger of TriggerType fires its actions
	// (TriggerClass::FireActions with no object and the undefined waypoint
	// cell); nothing without a TriggerType.
	bool ForceTrigger(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// IronCurtainAtWP: [General] IronCurtainInvokeAnim plays once 5
	// leptons above the middle of waypoint Waypoint's cell, and every
	// object on that cell and its eight neighbours (the first nine
	// entries of the cell-spread table) is put under the iron curtain for
	// [General] IronCurtainDuration frames (slot 85, no source, not a
	// force shield).
	bool IronCurtainAtWP(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// CreateTeam: a team of TeamType for no particular owner
	// (TeamTypeClass::CreateTeam(null)), made with Unsorted::ScenarioInit
	// raised by one for the call. Always true.
	bool CreateTeam(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// FlashTeamFor: every team of TeamType flashes for Value frames.
	// Always true.
	bool FlashTeamFor(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	// EnableTrigger: every trigger of TriggerType that exists at the
	// scenario's difficulty (ScenarioClass::Difficulty1 against the
	// type's three Difficulty flags; a difficulty outside 0..2 passes) is
	// switched on and its timers are reset. DisableTrigger: every trigger
	// of TriggerType is switched off, whatever the difficulty. Always
	// true. (DisableTrigger, 0x6E2B70, is named after YRpp's action 54.)
	bool EnableTrigger(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);
	bool DisableTrigger(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// RadarEventAdd: a radar event of kind Value on the cell of waypoint
	// Waypoint (RadarEventClass::Create). Always true.
	bool RadarEventAdd(HouseClass * house, ObjectClass * object, TriggerClass * trigger, CellStruct const & cell);

	// (?) The building on the cell under `coords`, else its terrain object
	// (a tree); null for none and for cell (0, 0). A __fastcall with the
	// coordinates in ECX; action 99 asks it what to damage.
	static ObjectClass * FindBuildingOrTerrainAt(CoordStruct const & coords);

	// Action kinds the converted code names (YRpp TriggerAction).
	enum : int
	{
		AllowWin = 0x0F,
	};

	// How an action kind's arguments are parsed (team, trigger, waypoint,
	// number, ...): a small code per kind, 0 for kinds the table does not
	// list. YRpp: GetMode.
	static int GetMode(int actionKind);

	// A flag word per kind: 2 for the handful of kinds the table lists, else
	// 0. YRpp: GetFlags.
	static int GetFlags(int actionKind);

	int ArrayIndex = -1;                  // +0x24
	TActionClass * NextAction = nullptr;  // +0x28
	int ActionKind = 0;                   // +0x2C YRpp TriggerAction
	TeamTypeClass * TeamType = nullptr;   // +0x30
	int Param3 = 0;                       // +0x34  (YRpp: also Bounds.X)
	int Param4 = 0;                       // +0x38
	int Param5 = 0;                       // +0x3C
	int Param6 = 0;                       // +0x40
	int Waypoint = 0;                     // +0x44
	int Value2 = 0;                       // +0x48  multipurpose
	TagTypeClass * TagType = nullptr;     // +0x4C
	TriggerTypeClass * TriggerType = nullptr; // +0x50
	char TechnoID[0x19] = {};             // +0x54
	char Text[0x20] = {};                 // +0x6D
	int Value = 0;                        // +0x90  multipurpose
};

// (?) A 32-byte text the action code hands around by value (the theme and
// movie names of TActionClass::Execute). Named by behavior.
struct ActionText
{
	// (?) At most 31 characters of `text`, the rest zero-filled as strncpy
	// does; null empties the text (only its first byte is written).
	void Set(char const * text);

	// (?) Takes `source`'s 32 bytes (unless it is this object) and hands a
	// copy of the result back in `result`.
	ActionText * Assign(ActionText * result, ActionText const * source);

	char Text[0x20];  // +0x00
};

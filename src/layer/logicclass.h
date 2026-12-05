#pragma once

#include "layer/layerclass.h"

class AbstractClass;
class TagClass;

// The list of objects whose logic runs every frame (YRpp LogicClass, a
// LayerClass). Converted: RemoveObject, AddObject, PointerGotInvalid and
// (wave 17b) Update.
class LogicClass : public LayerClass
{
public:
	// Slot 0 (+0x00), the deleting destructor: the same body as
	// LayerClass's (the vector's destructor in line).
	~LogicClass() override;

	// The one instance (YRpp LogicClass::Instance).
	static LogicClass Instance; // 0x87F778

	// The tags the frame's logic raises its own events on (LogicClass::Update
	// walks it first; a tag whose type's flags have bit 0x10 is listed). The
	// generated vector at 0x8B40C8, under a name chosen by behavior.
	static DynamicVectorClass<TagClass *> & LogicTags; // 0x8B40C8

	// (?) Where LogicClass::Update (0x55AFB0) stands in LogicTags while it
	// walks them; the tag destructor pulls it back so that the walk does
	// not skip a tag. Named by behavior.
	static int LogicTagIndex; // 0xA83CDC

	// Slot 7 (+0x1C): true at once for an object already in the list (its
	// IsInLogic flag); else LayerClass::AddObject, setting the flag when
	// that succeeds.
	bool AddObject(ObjectClass * object, bool sorted) override;

	// Slot 10 (+0x28): a tag that is going away is taken out of LogicTags,
	// every occurrence of it. Anything that is not a tag, and null, changes
	// nothing; the second parameter is not read.
	virtual void PointerGotInvalid(AbstractClass * object, bool removed);

	// Takes `object` out of the list when it is in it (its IsInLogic
	// flag), closing the gap, and clears the flag.
	void RemoveObject(ObjectClass * object);

	// YRpp LogicClass::Update: the logic of one frame (Game::MainLoop
	// calls it on Instance), in this order:
	// - one more frame counted this second (Game::FramesThisSecond);
	// - every tag of LogicTags (LogicTagIndex walks them; the count read
	//   again each time) raises, through TagClass::RaiseEvent with no
	//   object, the zero cell (0xABCCD8), no force and no source, the
	//   first of these that fires, stopping there: 0x32 when a crate was
	//   picked up (the scenario's PickedUpAnyCrate), 0x1B, 0x1C, 0x24 and
	//   0x25 when a variable changed (VariablesChanged), 0x2D and 0x2E when
	//   the ambient light changed (AmbientChanged), 0xD, 0x33, and 0xE when
	//   the scenario's MissionTimer runs and has no time left;
	// - a running MissionTimer with no time left is stopped (TimeLeft 0)
	//   and the sidebar redrawn (MapClass::RedrawSidebar 2);
	// - the scenario's VariablesChanged, BridgeDestroyed, AmbientChanged
	//   and PickedUpAnyCrate cleared;
	// - with [General] ShroudGrow and a ShroudRate other than 0 (a NaN
	//   counts as 0, as the x87 compare does), an expired ShroudRegrowTimer
	//   starts again for ShroudRate * 900 frames (chopped, truncated) and
	//   the shroud grows (DisplayClass::GrowShroud); every 120th frame the
	//   map's reshroud runs (MapClass::ApplyReshroud);
	// - under the FogOfWar flag (SpecialFlags 0x1000) with a FogRate other
	//   than 0, an expired FogTimer starts again for FogRate * 900 frames
	//   and the fog comes back a step (0x4ACBC0);
	// - while AmbientCurrent is not AmbientTarget and AmbientChangeRate is
	//   not 0, an expired AmbientTimer starts again: for
	//   NukeAmbientChangeRate frames while the nuke flash fades in or out
	//   or the chrono effect runs, for DominatorAmbientChangeRate during a
	//   psychic dominator, else for AmbientChangeRate * 900; a negative
	//   AmbientTarget becomes 0, AmbientCurrent moves toward it by
	//   AmbientChangeStep * 100 (chopped, truncated) without passing it,
	//   AmbientChanged is set, the cells relit (ScenarioClass::
	//   UpdateCellLighting) and the sidebar redrawn (mode 1);
	// - the tiberium types grow and spread (0x722C40, 0x7221B0), the bomb
	//   list and the kamikaze tracker update;
	// - every team runs its frame (slot 23), from a copy of TeamClass::Array
	//   made first (a DynamicVectorClass<TeamClass*> grown by 10); the disk
	//   lasers, last first; the spotlights, laser drawings and the
	//   lightning storm; the radiation sites, last first; six of the light
	//   sources' pending light converts (LightSourceClass::
	//   UpdateLightConverts 6, not forced); the EM pulses; every object of
	//   this list; in a network game (GameMode not 0 or 5) the animations
	//   of the list at 0xA83E00; the ion blasts; the orphaned alpha shapes
	//   deleted; the map's crates (MapClass::UpdateCrates); the tactical
	//   view; the factories; every house (null entries skipped);
	// - the view follows the object to follow (DisplayClass::
	//   GetObjectToFollow) to its Location (TacticalClass::
	//   SetTacticalPosition).
	// The AmbientTimer's and the other timers' clock words get an
	// uninitialized stack word in the executable; they are left as they are.
	void Update();

	// (?) A piece of Update on its own: the shroud's and the fog's
	// regrowth timers as Update runs them (ShroudGrow with a ShroudRate:
	// when ShroudRegrowTimer is out, it is started again for ShroudRate
	// minutes and the shroud grows; fog of war with a FogRate: the same
	// with FogTimer and the fog), then for every object of the list, from
	// the first, that is a FootClass with a locomotor and is not sinking:
	// the locomotor's Process (ILocomotion slot 16). No caller in the
	// executable. Named by behavior.
	void UpdateRegrowthAndLocomotors();

	// (?) Every object of eleven type lists that is in the logic
	// (ObjectClass::IsInLogic) given its Update (slot 23), each list from
	// its last item: animations, building lights, bullets, buildings,
	// aircraft, infantry, units, particle systems, terrain objects, voxel
	// animations and waves. Uses no list of its own. No caller in the
	// executable. Named by behavior.
	void UpdateTypeLists();
};

// VERIFIES 0x6914E0 (ScriptClass::ComputeCRC)
// VERIFIES 0x65B3B0 (RadSiteClass::ComputeCRC)
// VERIFIES 0x71A650 (TemporalClass::ComputeCRC)
// VERIFIES 0x6E4650 (TActionClass::GetArrayIndex)
// VERIFIES 0x71FA70 (TEventClass::GetArrayIndex)
// VERIFIES 0x6DD2C0 (TActionClass::PointerExpired)
// VERIFIES 0x71F800 (TEventClass::PointerExpired)
// VERIFIES 0x726690 (TriggerClass::PointerExpired)
// VERIFIES 0x71CFD0 (TerrainClass::PointerExpired)
// VERIFIES 0x71D150 (TerrainClass::GetType)
// VERIFIES 0x74F330 (VeinholeMonsterClass::InWhichLayer)
// VERIFIES 0x6B8130 (SpawnManagerClass::WhatAmI)
// VERIFIES 0x6CE200 (SuperClass::WhatAmI)
// VERIFIES 0x6CDFF0 (SuperClass::PointerExpired)
// Expected values by hand from the pseudocode: which pointers each
// PointerExpired clears, and the checksums against the base's own words
// fed to a second engine.
#include "fakes.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "radsite/radsiteclass.h"
#include "runtime/crc.h"
#include "spawn/spawnmanagerclass.h"
#include "super/superclass.h"
#include "team/scriptclass.h"
#include "temporal/temporalclass.h"
#include "terrain/terrainclass.h"
#include "terrain/veinholemonsterclass.h"
#include "trigger/tactionclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "w15a_cellmap.h"

#include <cstdio>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct FakeVeinhole : Concrete<VeinholeMonsterClass>
{
	ObjectTypeClass * GetType() const override { return nullptr; }
};

template <typename T>
T * As(AbstractClass * object)
{
	return reinterpret_cast<T *>(object);
}

} // namespace

int main()
{
	// Any AbstractClass serves as "the object that died".
	static ScriptClass dead;
	static ScriptClass other;

	// ScriptClass::ComputeCRC: the base's words, then CurrentMission.
	{
		static ScriptClass script;
		script.CurrentMission = 7;
		CRCEngine got;
		script.ComputeCRC(got);
		CRCEngine want;
		script.AbstractClass::ComputeCRC(want);
		want(7);
		Check("ScriptClass crc", got() == want());
		CRCEngine base;
		script.AbstractClass::ComputeCRC(base);
		Check("ScriptClass crc differs from the base", got() != base());
		// Through the slot.
		AbstractClass const & abstract = script;
		CRCEngine slot;
		abstract.ComputeCRC(slot);
		Check("ScriptClass crc through the slot", slot() == want());
	}

	// RadSiteClass / TemporalClass: only the base's words.
	{
		// Its destructor clears its base cell's site: a map of empty cells.
		W15aMap::NoCells map;
		RadSiteClass site;
		CRCEngine got;
		static_cast<AbstractClass const &>(site).ComputeCRC(got);
		CRCEngine want;
		site.AbstractClass::ComputeCRC(want);
		Check("RadSiteClass crc", got() == want());
	}
	{
		static TemporalClass temporal;
		CRCEngine got;
		static_cast<AbstractClass const &>(temporal).ComputeCRC(got);
		CRCEngine want;
		temporal.AbstractClass::ComputeCRC(want);
		Check("TemporalClass crc", got() == want());
	}

	// TActionClass.
	{
		static TActionClass first;
		static TActionClass second;
		static TActionClass third;
		first.ArrayIndex = 12;
		Check("TActionClass index", static_cast<AbstractClass const &>(first).GetArrayIndex() == 12);
		first.NextAction = &second;
		second.NextAction = &third;
		first.TeamType = As<TeamTypeClass>(&dead);
		first.TriggerType = As<TriggerTypeClass>(&other);
		first.TagType = As<TagTypeClass>(&other);
		AbstractClass & slot = first;
		slot.PointerExpired(&dead, true);
		Check("TActionClass team type forgotten", first.TeamType == nullptr);
		Check("TActionClass others kept",
			first.NextAction == &second && first.TriggerType == As<TriggerTypeClass>(&other)
			&& first.TagType == As<TagTypeClass>(&other));
		slot.PointerExpired(&other, false);
		Check("TActionClass trigger and tag types forgotten",
			first.TriggerType == nullptr && first.TagType == nullptr && first.NextAction == &second);
		slot.PointerExpired(&second, true);
		Check("TActionClass chain closes", first.NextAction == &third);
		slot.PointerExpired(&third, true);
		Check("TActionClass chain end", first.NextAction == nullptr);
		slot.PointerExpired(nullptr, true);
		Check("TActionClass null object", first.NextAction == nullptr);
	}

	// TEventClass.
	{
		static TEventClass first;
		static TEventClass second;
		static TEventClass third;
		first.ArrayIndex = 5;
		Check("TEventClass index", static_cast<AbstractClass const &>(first).GetArrayIndex() == 5);
		first.NextEvent = &second;
		second.NextEvent = &third;
		first.TeamType = As<TeamTypeClass>(&dead);
		AbstractClass & slot = first;
		slot.PointerExpired(&other, true);
		Check("TEventClass unrelated", first.NextEvent == &second && first.TeamType == As<TeamTypeClass>(&dead));
		slot.PointerExpired(&dead, true);
		Check("TEventClass team type forgotten", first.TeamType == nullptr && first.NextEvent == &second);
		slot.PointerExpired(&second, false);
		Check("TEventClass chain closes", first.NextEvent == &third);
		slot.PointerExpired(&third, false);
		slot.PointerExpired(nullptr, false);
		Check("TEventClass chain end", first.NextEvent == nullptr);
	}

	// TriggerClass.
	{
		static TriggerClass first;
		static TriggerClass second;
		static TriggerClass third;
		first.Type = As<TriggerTypeClass>(&dead);
		first.NextTrigger = &second;
		second.NextTrigger = &third;
		first.House = As<HouseClass>(&other);
		AbstractClass & slot = first;
		slot.PointerExpired(&dead, true);
		Check("TriggerClass type forgotten",
			first.Type == nullptr && first.NextTrigger == &second && first.House == As<HouseClass>(&other));
		slot.PointerExpired(&other, true);
		Check("TriggerClass house forgotten", first.House == nullptr && first.NextTrigger == &second);
		slot.PointerExpired(&second, true);
		Check("TriggerClass chain closes", first.NextTrigger == &third);
		slot.PointerExpired(&third, true);
		slot.PointerExpired(nullptr, true);
		Check("TriggerClass chain end", first.NextTrigger == nullptr);
	}

	// TerrainClass.
	{
		static FakeTerrain terrain;
		terrain.Type = As<TerrainTypeClass>(&dead);
		Check("TerrainClass type", terrain.GetType() == reinterpret_cast<ObjectTypeClass *>(As<TerrainTypeClass>(&dead)));
		AbstractClass & slot = terrain;
		slot.PointerExpired(&other, true);
		Check("TerrainClass unrelated", terrain.Type == As<TerrainTypeClass>(&dead));
		// ObjectClass's part: a dead next object is unlinked when removed.
		static FakeTerrain next;
		terrain.NextObject = &next;
		slot.PointerExpired(&next, true);
		Check("TerrainClass base handling", terrain.NextObject == nullptr && terrain.Type != nullptr);
		slot.PointerExpired(&dead, false);
		Check("TerrainClass type forgotten", terrain.Type == nullptr && terrain.GetType() == nullptr);
	}

	// VeinholeMonsterClass: no layer.
	{
		// Its destructor looks at the 5 x 5 cells around it: a map of
		// empty cells (each the map's InvalidCell).
		std::vector<CellClass *> noCells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = noCells.data();
		{
			FakeVeinhole monster;
			ObjectClass const & object = monster;
			Check("VeinholeMonsterClass layer", object.InWhichLayer() == Layer::None);
		}
		MapClass::Instance.Cells.Items = nullptr;
	}

	// SpawnManagerClass / SuperClass.
	{
		static SpawnManagerClass manager{};
		Check("SpawnManagerClass kind", static_cast<int>(manager.WhatAmI()) == 65
			&& manager.WhatAmI() == AbstractType::SpawnManager);
		AbstractClass const & managerBase = manager;
		Check("SpawnManagerClass is an AbstractClass", managerBase.WhatAmI() == AbstractType::SpawnManager
			&& managerBase.Size() == 0x74 && manager.UniqueID == -1);
		static SuperClass super{};
		Check("SuperClass kind", static_cast<int>(super.WhatAmI()) == 57 && super.WhatAmI() == AbstractType::Super);
		AbstractClass & superBase = super;
		Check("SuperClass is an AbstractClass", superBase.WhatAmI() == AbstractType::Super
			&& superBase.Size() == 0x80 && super.UniqueID == -1);
		// Addresses only: PointerExpired compares them and reads nothing.
		long long owner = 0, type = 0, anim = 0, unrelated = 0;
		auto const As = [](long long * address) { return reinterpret_cast<AbstractClass *>(address); };
		super.Owner = reinterpret_cast<HouseClass *>(&owner);
		super.Type = reinterpret_cast<SuperWeaponTypeClass *>(&type);
		super.Animation = reinterpret_cast<AnimClass *>(&anim);
		super.AnimationGotInvalid = false;
		superBase.PointerExpired(As(&unrelated), true);
		Check("SuperClass unrelated", super.Owner != nullptr && super.Type != nullptr
			&& super.Animation != nullptr && !super.AnimationGotInvalid);
		superBase.PointerExpired(As(&owner), true);
		Check("SuperClass owner forgotten", super.Owner == nullptr && super.Type != nullptr);
		superBase.PointerExpired(As(&type), false);
		Check("SuperClass type forgotten", super.Type == nullptr && super.Animation != nullptr
			&& !super.AnimationGotInvalid);
		superBase.PointerExpired(As(&anim), true);
		Check("SuperClass animation forgotten", super.Animation == nullptr && super.AnimationGotInvalid);
		// Quirk: with nothing left, a null object matches every member.
		super.AnimationGotInvalid = false;
		superBase.PointerExpired(nullptr, true);
		Check("SuperClass null object sets the flag", super.AnimationGotInvalid);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

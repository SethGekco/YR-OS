// BuildingLightClass (wave 11a, BuildingClass work).
// VERIFIES 0x435820 (BuildingLightClass::BuildingLightClass)
// VERIFIES 0x4370C0 (BuildingLightClass::~BuildingLightClass, slot 8)
// VERIFIES 0x435B50 (BuildingLightClass::~BuildingLightClass, the plain destructor: the same body)
// VERIFIES 0x437030 (BuildingLightClass::Limbo, slot 53)
// VERIFIES 0x4369C0 (BuildingLightClass::Save, slot 6)
// VERIFIES 0x436F40 (BuildingLightClass::ComputeCRC, slot 13)
// VERIFIES 0x436A40 (BuildingLightClass::MoveAround (?))
// VERIFIES 0x436E80 (BuildingLightClass::GetStrayStep (?))
//
// Expected values by hand from the pseudocode and the disassembly. The
// two positions use a facing whose angle is exactly zero (the facing word
// 0x3FFF), where the game's cosine is 1 and its sine 0, so the positions
// are the owner's X plus and minus the radii; the distances are asked of
// Math::sqrt (not exact, separately verified) with FPU::Ftol.
#include "w11y_common.h"

#include "buildinglight/buildinglightclass.h"
#include "layer/logicclass.h"
#include "library/library.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <type_traits>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// The two spotlight radii of the rules, when RulesClass declares them
// (YRpp's names); false when it does not (both then read 0).
template<class Rules>
bool SetRadii(Rules & rules, int movement, int location)
{
	if constexpr (requires { rules.SpotlightMovementRadius; rules.SpotlightLocationRadius; }) {
		rules.SpotlightMovementRadius = movement;
		rules.SpotlightLocationRadius = location;
		return true;
	} else {
		(void)movement;
		(void)location;
		return false;
	}
}

// A stream that counts what is written to it.
class Sink : public IStream
{
public:
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return 1; }
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		Bytes += count;
		++Writes;
		if (written != nullptr) {
			*written = count;
		}
		return Answer;
	}
	unsigned long Bytes = 0;
	int Writes = 0;
	long Answer = 0;
};

void Test_Constructor()
{
	static_assert(!std::is_abstract_v<BuildingLightClass>, "BuildingLightClass has no pure slot left");
	DynamicVectorClass<BuildingLightClass *> & lights = BuildingLightClass::Array;
	int const before = lights.Count;
	int const logicBefore = LogicClass::Instance.Count;

	// Without an owner: only the fresh object, listed.
	BuildingLightClass * const lone = new BuildingLightClass(nullptr);
	Check("ctor: listed in Array", lights.Count == before + 1 && lights.Items[before] == lone);
	Check("ctor: at rest", lone->Speed == 0.0 && lone->Acceleration == 0.0 && !lone->Direction
		&& lone->BehaviourMode == SpotlightBehaviour::None && lone->FollowingObject == nullptr
		&& lone->OwnerObject == nullptr && Same(lone->Origin, CoordStruct{0, 0, 0})
		&& Same(lone->Destination, CoordStruct{0, 0, 0}));
	Check("ctor: no owner, still in limbo", lone->InLimbo && !lone->IsInLogic);

	// With an owner facing so that the angle is zero. (The game is not
	// running, so ObjectClass::Unlimbo places nothing and the light stays
	// off the logic list.)
	bool const radii = SetRadii(world.Rules, 700, 300);
	if (!radii) {
		std::printf("note: RulesClass::SpotlightMovementRadius / SpotlightLocationRadius are not declared; the radii read 0\n");
	}
	int const movement = radii ? 700 : 0;
	int const location = radii ? 300 : 0;
	FakeTechno owner(AbstractType::Building);
	owner.Location = CoordStruct{2000, 3000, 40};
	owner.PrimaryFacing.SetCurrent(DirStruct{0x3FFF, 0});
	BuildingLightClass * const second = new BuildingLightClass(&owner);
	Check("ctor: the owner is kept", second->OwnerObject == &owner);
	Check("ctor: the near position ahead of the owner", Same(second->Destination, CoordStruct{2000 + location, 3000, 40}));
	Check("ctor: the far position behind it", Same(second->Origin, CoordStruct{2000 - movement, 3000, 40}));
	Check("ctor: the light stands at the near position", Same(second->Location, second->Destination));
	Check("ctor: sweeping", second->BehaviourMode == SpotlightBehaviour::Sweep && second->Speed == 0.0);
	Check("ctor: not placed while the game is not running", second->InLimbo && !second->IsInLogic
		&& LogicClass::Instance.Count == logicBefore);
	// The place in Array decides the direction: odd places turn the other
	// way.
	int const place = lights.Count - 1;
	Check("ctor: the direction is the place's oddness", second->Direction == (place % 2 != 0));
	BuildingLightClass * const third = new BuildingLightClass(&owner);
	Check("ctor: the next light turns the other way", third->Direction != second->Direction);

	// The destructor takes each out of Array again.
	std::uintptr_t const secondAddress = reinterpret_cast<std::uintptr_t>(second);
	delete second;
	bool listed = false;
	for (int i = 0; i < lights.Count; ++i) {
		listed = listed || reinterpret_cast<std::uintptr_t>(lights.Items[i]) == secondAddress;
	}
	Check("dtor: out of Array, the others close up", !listed && lights.Count == before + 2
		&& lights.Items[before] == lone && lights.Items[before + 1] == third);
	delete third;
	delete lone;
	Check("dtor: Array as before", lights.Count == before);
	SetRadii(world.Rules, 0, 0);
}

void Test_LimboAndDestructor()
{
	// A light leaving limbo in a game reaches ObjectClass::Unlimbo's read
	// of its missing type, a fault in the executable (FIX
	// ObjectUnlimboNoType); library Alpha 3 (RockPatch 1.06, "spotlights
	// work again") passes it, as the fix does.
	Library::Select(Library::Id::Alpha3);
	bool const oldActive = Game::IsActive;
	int const oldMode = SessionClass::Instance.GameMode;
	Game::IsActive = true;
	SessionClass::Instance.GameMode = 3;
	int const logicBefore = LogicClass::Instance.Count;
	{
		FakeBuildingLight light;
		// In limbo: ObjectClass's body refuses, nothing else happens.
		Check("limbo: refused in limbo", !light.BuildingLightClass::Limbo() && LogicClass::Instance.Count == logicBefore);
		Check("limbo: placed", light.BuildingLightClass::Unlimbo(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}, DirType::North)
			&& !light.InLimbo && light.IsInLogic && LogicClass::Instance.Count == logicBefore + 1);
		Check("limbo: into limbo and off the logic list", light.BuildingLightClass::Limbo() && light.InLimbo
			&& !light.IsInLogic && LogicClass::Instance.Count == logicBefore);
	}
	{
		// The destructor does the same for a light still on the map.
		BuildingLightClass * const light = new BuildingLightClass(nullptr);
		Check("dtor: placed", light->BuildingLightClass::Unlimbo(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}, DirType::North)
			&& light->IsInLogic && LogicClass::Instance.Count == logicBefore + 1);
		int const listed = BuildingLightClass::Array.Count;
		delete light;
		Check("dtor: a placed light leaves the logic list and Array", LogicClass::Instance.Count == logicBefore
			&& BuildingLightClass::Array.Count == listed - 1);
	}
	{
		// A building's light, made in a game (as BuildingClass::Unlimbo
		// makes it for HasSpotlight=yes): out of limbo, on the logic list,
		// sweeping.
		FakeTechno owner(AbstractType::Building);
		owner.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		BuildingLightClass * const light = new BuildingLightClass(&owner);
		Check("spotlight in a game: placed", !light->InLimbo && light->IsOnMap && light->IsInLogic
			&& LogicClass::Instance.Count == logicBefore + 1 && light->BehaviourMode == SpotlightBehaviour::Sweep
			&& light->LineTrailer == nullptr);
		delete light;
		Check("spotlight in a game: gone again", LogicClass::Instance.Count == logicBefore);
	}
	Game::IsActive = oldActive;
	SessionClass::Instance.GameMode = oldMode;
	World::Forget();
	Library::Clear();
}

void Test_SaveAndCRC()
{
	FakeBuildingLight light;
	BuildingLightClass & slot = light;
	// Save hands on Internal_Save's answer: the id, then Size() bytes.
	Sink sink;
	light.Dirty = true;
	Check("save: Internal_Save's answer", slot.Save(&sink, 1) == 0 && sink.Writes == 2 && sink.Bytes == 4 + 0xE8 && !light.Dirty);
	Sink failing;
	failing.Answer = static_cast<long>(static_cast<int>(0x80004005u));
	light.Dirty = true;
	Check("save: a failed write is handed on", static_cast<int>(slot.Save(&failing, 1)) == static_cast<int>(0x80004005u)
		&& failing.Writes == 1 && light.Dirty);
	Check("save: no stream", static_cast<int>(slot.Save(nullptr, 0)) == static_cast<int>(0x80004003u));

	// ComputeCRC: ObjectClass's part, then the fields in order.
	light.Speed = 1.5;
	light.Origin = CoordStruct{1, 2, 3};
	light.Destination = CoordStruct{4, 5, 6};
	light.Acceleration = -0.25;
	light.Direction = true;
	light.BehaviourMode = SpotlightBehaviour::Circle;
	CRCEngine expected;
	light.ObjectClass::ComputeCRC(expected);
	expected(1.5);
	expected(1);
	expected(2);
	expected(3);
	expected(4);
	expected(5);
	expected(6);
	expected(-0.25);
	expected(true);
	expected(2);
	CRCEngine got;
	slot.ComputeCRC(got);
	Check("crc: the fields in order, no pointers", got() == expected());
	// The followed object and the owner add their ids.
	FakeTechno owner(AbstractType::Building);
	FakeObject followed;
	light.FollowingObject = &followed;
	light.OwnerObject = &owner;
	expected(followed.Fetch_ID());
	expected(owner.Fetch_ID());
	CRCEngine withPointers;
	slot.ComputeCRC(withPointers);
	Check("crc: the ids of the followed object and the owner", withPointers() == expected());
	light.FollowingObject = nullptr;
	light.OwnerObject = nullptr;
}

void Test_MoveAroundAndStray()
{
	bool const radii = SetRadii(world.Rules, 1300, 300);
	int const movement = radii ? 1300 : 0;
	int const location = radii ? 300 : 0;
	FakeBuildingLight light;
	FakeTechno owner(AbstractType::Building);
	owner.Location = CoordStruct{5000, 6000, 10};
	owner.PrimaryFacing.SetCurrent(DirStruct{0x3FFF, 0});
	light.MoveAround(&owner);
	Check("move: the near position", Same(light.Destination, CoordStruct{5000 + location, 6000, 10}));
	Check("move: the far position", Same(light.Origin, CoordStruct{5000 - movement, 6000, 10}));
	Check("move: the light stands at the near position", Same(light.Location, light.Destination));

	// The stray step: the distance past the near radius in tenths of the
	// band between the radii ((1300 - 300) / 10 = 100 leptons a step).
	light.OwnerObject = &owner;
	light.Location = CoordStruct{5000, 6000, 10};
	CheckIs("stray: at the owner", light.GetStrayStep(), 0);
	light.Location = CoordStruct{5000 + 900, 6000, 10};
	int const distance = FPU::Ftol(Math::sqrt(900.0 * 900.0));
	if (radii) {
		CheckIs("stray: inside the near radius", (light.Location = CoordStruct{5000 + 200, 6000, 10}, light.GetStrayStep()), 0);
		light.Location = CoordStruct{5000 + 900, 6000, 10};
		CheckIs("stray: past the near radius", light.GetStrayStep(), (distance - 300) / 100);
		if constexpr (Fixes::Enabled) {
			// Fixed (SpotlightStrayStepZero): radii fewer than ten leptons
			// apart give a step of zero, which answers 0 (the executable
			// divides by it).
			SetRadii(world.Rules, 305, 300);
			CheckIs("stray: a band under ten leptons answers 0 (fixed)", light.GetStrayStep(), 0);
		}
	} else if constexpr (Fixes::Enabled) {
		// Both radii 0: the step is zero, which answers 0 (fixed).
		CheckIs("stray: no radii, a step of zero answers 0", light.GetStrayStep(), 0);
	}
	light.OwnerObject = nullptr;
	SetRadii(world.Rules, 0, 0);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_Constructor();
	Test_LimboAndDestructor();
	Test_SaveAndCRC();
	Test_MoveAroundAndStray();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

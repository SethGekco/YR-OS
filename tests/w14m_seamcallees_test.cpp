// VERIFIES 0x512680 (HouseTypeClass::FindOrAllocate)
// VERIFIES 0x5FEC70 (OverlayTypeClass::FindOrAllocate)
// VERIFIES 0x5233A0 (_com_ptr_t<IPiggyback>::operator=, LocomotionClass::AssignPiggyback)
// VERIFIES 0x525430 (INIClass::ReadSoundList (?))
//
// Wave 14b, middle range: four functions the upper range's seams wait for.
// Expected values by hand from the disassembly.
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "locomotion/locomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// --- 0x512680, 0x5FEC70 ------------------------------------------------------

// The HouseTypeClass destructor does not leave the list yet (as in
// w12m_housetypes_test).
void Forget(HouseTypeClass * type)
{
	int const index = HouseTypeClass::Array.FindItemIndex(type);
	if (index != -1) {
		HouseTypeClass::Array.RemoveItem(index);
	}
	delete type;
}

void TestHouseTypes()
{
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const before = HouseTypeClass::Array.Count;
	HouseTypeClass * const first = new HouseTypeClass("Ruritania");
	HouseTypeClass * const second = new HouseTypeClass("Freedonia");
	Check("house types: the none names", HouseTypeClass::FindOrAllocate("<none>") == nullptr
		&& HouseTypeClass::FindOrAllocate("NONE") == nullptr && HouseTypeClass::FindOrAllocate("<None>") == nullptr);
	Check("house types: found by ID, without case", HouseTypeClass::FindOrAllocate("freedonia") == second
		&& HouseTypeClass::FindOrAllocate("RURITANIA") == first && HouseTypeClass::Array.Count == before + 2);
	HouseTypeClass * const made = HouseTypeClass::FindOrAllocate("Sylvania");
	Check("house types: an unknown name is made", made != nullptr && made != first && made != second
		&& std::strcmp(made->ID, "Sylvania") == 0 && HouseTypeClass::Array.Count == before + 3
		&& HouseTypeClass::Array.Items[before + 2] == made);
	Check("house types: and found the next time", HouseTypeClass::FindOrAllocate("sylvania") == made
		&& HouseTypeClass::Array.Count == before + 3);
	Forget(made);
	Forget(second);
	Forget(first);
	Check("house types: gone again", HouseTypeClass::Array.Count == before);
	ScenarioClass::Instance = nullptr;
}

void TestOverlayTypes()
{
	int const before = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const gems = new OverlayTypeClass("W14MGEMS");
	Check("overlay types: the none names", OverlayTypeClass::FindOrAllocate("none") == nullptr
		&& OverlayTypeClass::FindOrAllocate("<NONE>") == nullptr);
	Check("overlay types: found by ID, without case", OverlayTypeClass::FindOrAllocate("w14mgems") == gems
		&& OverlayTypeClass::Array.Count == before + 1);
	OverlayTypeClass * const made = OverlayTypeClass::FindOrAllocate("W14MFENCE");
	Check("overlay types: an unknown name is made", made != nullptr && made != gems
		&& std::strcmp(made->ID, "W14MFENCE") == 0 && OverlayTypeClass::Array.Count == before + 2
		&& OverlayTypeClass::FindIndex("W14MFENCE") == before + 1);
	delete made;
	delete gems;
	Check("overlay types: gone again", OverlayTypeClass::Array.Count == before);
}

// --- 0x5233A0 -----------------------------------------------------------------

std::string events;

struct Rider final : IPiggyback
{
	explicit Rider(char name) : Name(name) {}
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void **) override { return 0; }
	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		events += '+';
		events += Name;
		return static_cast<unsigned long>(++References);
	}
	unsigned long OPENYR_SYSTEM_CALL Release() override
	{
		events += '-';
		events += Name;
		return static_cast<unsigned long>(--References);
	}
	long OPENYR_SYSTEM_CALL Begin_Piggyback(LocomotionClass *) override { return 0; }
	long OPENYR_SYSTEM_CALL End_Piggyback(LocomotionClass **) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override { return true; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return false; }
	char Name;
	int References = 1;
};

void TestAssign()
{
	Rider a('a');
	Rider b('b');
	IPiggyback * holder = nullptr;
	Check("assign: answers the holder", LocomotionClass::AssignPiggyback(&holder, &a) == &holder);
	Check("assign: into an empty holder, one reference more", holder == &a && events == "+a" && a.References == 2);
	events.clear();
	LocomotionClass::AssignPiggyback(&holder, &a);
	Check("assign: the same again, nothing", holder == &a && events.empty() && a.References == 2);
	LocomotionClass::AssignPiggyback(&holder, &b);
	Check("assign: another, its reference first, then the old one let go", holder == &b && events == "+b-a"
		&& a.References == 1 && b.References == 2);
	events.clear();
	LocomotionClass::AssignPiggyback(&holder, nullptr);
	Check("assign: none, the old one let go", holder == nullptr && events == "-b" && b.References == 1);
	events.clear();
	LocomotionClass::AssignPiggyback(&holder, nullptr);
	Check("assign: none over none, nothing", holder == nullptr && events.empty());
}

// --- 0x525430 -----------------------------------------------------------------

// The audio system started far enough that a sound gets its description
// (and so its name), as w9l_audio_test does.
void StartSystem()
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(16, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
	AudioEventClassTag::List.InitHead();
}

bool Is(DynamicVectorClass<int> const & list, std::initializer_list<int> values)
{
	if (list.Count != static_cast<int>(values.size())) {
		return false;
	}
	int i = 0;
	for (int value : values) {
		if (list.Items[i++] != value) {
			return false;
		}
	}
	return true;
}

void TestSoundList()
{
	StartSystem();
	VocClass * const bang = new VocClass("Bang");
	VocClass * const hum = new VocClass("Hum");
	VocClass * const tick = new VocClass("Tick");
	Check("sound list: three sounds", VocClass::Array.Count == 3 && VocClass::IndexOf(tick) == 2);

	INIClass ini;
	ini.WriteString("Audio", "Ticks", "tick,BANG,Nothing,hum,tick");
	ini.WriteString("Audio", "Cut", "hum,,bang");
	ini.WriteString("Audio", "Unknown", "Nothing");
	DynamicVectorClass<int> defaults;
	defaults.AddItem(7);
	defaults.AddItem(8);
	defaults.CapacityIncrement = 4;

	{
		DynamicVectorClass<int> list;
		Check("sound list: answers the result", ini.ReadSoundList(&list, "Audio", "Ticks", defaults) == &list);
		// Unknown names passed over; repeats kept; growth 10.
		Check("sound list: the indices in order", Is(list, {2, 0, 1, 2}) && list.CapacityIncrement == 10
			&& list.Capacity == 10 && list.IsAllocated);
	}
	{
		// strtok runs the two commas together: "hum", then "bang".
		DynamicVectorClass<int> list;
		ini.ReadSoundList(&list, "Audio", "Cut", defaults);
		Check("sound list: commas together are one", Is(list, {1, 0}));
	}
	{
		DynamicVectorClass<int> list;
		ini.ReadSoundList(&list, "Audio", "Unknown", defaults);
		Check("sound list: no sound known, an empty list", Is(list, {}) && list.CapacityIncrement == 10
			&& list.Capacity == 0 && list.Items == nullptr);
	}
	{
		DynamicVectorClass<int> list;
		ini.ReadSoundList(&list, "Audio", "Missing", defaults);
		Check("sound list: without a value, a copy of the defaults", Is(list, {7, 8}) && list.CapacityIncrement == 4
			&& list.Capacity == defaults.Capacity && list.Items != defaults.Items && list.IsAllocated);
		DynamicVectorClass<int> other;
		ini.ReadSoundList(&other, "Nowhere", "Ticks", defaults);
		Check("sound list: a missing section the same", Is(other, {7, 8}));
	}
	{
		// Only the first 127 characters of the value are read: the last
		// name is cut to "Bum".
		INIClass longIni;
		std::string value;
		for (int i = 0; i < 31; ++i) {
			value += "Hum,"; // 124 characters
		}
		value += "Bump";
		longIni.WriteString("Audio", "Long", value.c_str());
		VocClass * const bum = new VocClass("Bum");
		DynamicVectorClass<int> list;
		longIni.ReadSoundList(&list, "Audio", "Long", defaults);
		Check("sound list: 127 characters at most", list.Count == 32 && list.Items[30] == 1 && list.Items[31] == 3);
		delete bum;
	}
	delete tick;
	delete hum;
	delete bang;
}

} // namespace

int main()
{
	// Rules that outlive every type, never deleted (the type destructors
	// announce the death to them).
	RulesClass::Instance = new RulesClass;
	TestHouseTypes();
	TestOverlayTypes();
	TestAssign();
	TestSoundList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

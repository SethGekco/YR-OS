// VocClass's reading of sound(md).ini (wave 18, lower range): a sound's
// own section (ReadINI) and the [Defaults] and [SoundList] sections
// (ReadSoundList). Expected values by hand from the disassembly. The sound
// system is marked started and the sample index is the test's (three
// names). INIClass::ReadDouble parses single precision, so the numbers
// written are exact; the volume is that times the float 0.01
// (0.009999999776482582), times 0x4000, truncated: 50 gives
// 8191.9998 -> 8191, 80 gives 13107.1997 -> 13107, 60 gives 9830.3998 ->
// 9830. MinVolume is the product stored as a float, truncated: 30 gives
// 0.29999999329, the float just below 0.3f; 20 and 10 likewise the floats
// just below 0.2f and 0.1f.
// VERIFIES 0x750440
// VERIFIES 0x7510D0
#include "audio/audiocontroller.h"
#include "audio/audioidxdata.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <utility>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Write(CCINIClass & ini, char const * section, std::initializer_list<std::pair<char const *, char const *>> keys)
{
	for (auto const & key : keys) {
		ini.WriteString(section, key.first, key.second);
	}
}

AudioIDXEntry entries[3] = {};
AudioIDXData sampleIndex;

void StartSystem()
{
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	char const * const names[3] = {"alpha", "bravo", "charlie"};
	for (int i = 0; i < 3; ++i) {
		std::memset(entries[i].Name, 0, sizeof(entries[i].Name));
		std::strcpy(entries[i].Name, names[i]);
	}
	sampleIndex.Samples = entries;
	sampleIndex.SampleCount = 3;
	AudioIDXData::Instance = &sampleIndex;
}

float Below(float value)
{
	return std::nextafter(value, 0.0f);
}

void TestReadINI()
{
	CCINIClass ini;

	// No description, or no section: false, nothing read.
	VocClass * const bare = new VocClass("W18lNone");
	AudioEventClassTag * const kept = bare->EventClass;
	bare->EventClass = nullptr;
	Check("no description: false", !bare->ReadINI(ini));
	bare->EventClass = kept;
	Check("no section: false", !bare->ReadINI(ini) && kept->Limit == 3 && kept->Range == 10);

	// Everything given.
	Write(ini, "W18lBang", {{"Sounds", "alpha\t $bravo  "}, {"Volume", "50"}, {"VShift", "150"}, {"MinVolume", "30"},
		{"Priority", "HIGH"}, {"Attack", "4"}, {"Decay", "6"}, {"Control", "loop attack"}, {"Type", "GLOBAL screen"},
		{"Limit", "7"}, {"Loop", "2"}, {"Range", "12"}, {"Delay", "5 9"}, {"FShift", "-3"}});
	VocClass * const bang = new VocClass("W18lBang");
	AudioEventClassTag const & b = *bang->EventClass;
	Check("bang: true", bang->ReadINI(ini));
	Check("bang: two samples", b.NumSamples == 2 && b.SampleIndex[0] == 0 && b.SampleIndex[1] == 1 && b.SamplesOK == 1);
	Check("bang: volume 8191", b.Volume.GetTarget() == 8191u && b.Volume.Current == (8191 << 16));
	Check("bang: VShift cut to 100", b.VShift == 100);
	Check("bang: MinVolume the float below 0.3", b.MinVolume == Below(0.3f));
	Check("bang: Priority HIGH", b.Priority == 3);
	Check("bang: Control loop and attack; Attack kept, Decay cleared", b.Control == 0x21 && b.Attack == 4
		&& b.Decay == 0);
	Check("bang: Type from 0x20, GLOBAL and SCREEN", b.Type == 0x30);
	Check("bang: Limit, Loop, Range", b.Limit == 7 && b.Loop == 2 && b.Range == 12);
	Check("bang: Delay 5 9, FShift -3 twice", b.MinDelay == 5 && b.MaxDelay == 9 && b.MinFDelta == -3
		&& b.MaxFDelta == -3);

	// The defaults, from an empty section.
	Write(ini, "W18lQuiet", {{"Loop", "0"}});
	VocClass * const quiet = new VocClass("W18lQuiet");
	AudioEventClassTag const & q = *quiet->EventClass;
	Check("quiet: true", quiet->ReadINI(ini));
	Check("quiet: no samples", q.NumSamples == 0);
	Check("quiet: volume 80 -> 13107", q.Volume.GetTarget() == 13107u);
	Check("quiet: MinVolume the float below 0.2", q.MinVolume == Below(0.2f));
	Check("quiet: NORMAL, no Control, Type 0x20", q.Priority == 2 && q.Control == 0 && q.Type == 0x20 && q.Attack == 0
		&& q.Decay == 0);
	Check("quiet: Limit 5, Range 10, VShift 0", q.Limit == 5 && q.Range == 10 && q.VShift == 0);
	Check("quiet: no delays", q.MinDelay == 0 && q.MaxDelay == 0 && q.MinFDelta == 0 && q.MaxFDelta == 0);

	// The limits of the volumes; one delay number stands for both.
	Write(ini, "W18lQuiet", {{"Volume", "150"}, {"MinVolume", "150"}, {"Delay", "7"}, {"Control", "decay"}});
	quiet->ReadINI(ini);
	Check("loud: volume 1 -> 0x4000, MinVolume 1", q.Volume.GetTarget() == 0x4000u && q.MinVolume == 1.0f);
	Check("one delay: both", q.MinDelay == 7 && q.MaxDelay == 7);
	Check("decay: Decay 0 made 1", q.Control == 0x40 && q.Decay == 1 && q.Attack == 0);
	Write(ini, "W18lQuiet", {{"Volume", "-5"}, {"MinVolume", "0"}});
	quiet->ReadINI(ini);
	Check("silent: volume 0, MinVolume 0", q.Volume.GetTarget() == 0u && q.MinVolume == 0.0f);
	// A Control default of the [Defaults] kind: with no keyword the
	// default; with keywords 0 and the keywords.
	unsigned const oldControl = VocClass::DefaultControl;
	VocClass::DefaultControl = 0x80;
	Write(ini, "W18lQuiet", {{"Control", ""}});
	quiet->ReadINI(ini);
	Check("Control default", q.Control == 0x80);
	VocClass::DefaultControl = oldControl;
}

void TestReadSoundList()
{
	CCINIClass ini;
	int const oldPriority = VocClass::DefaultPriority;
	float const oldVolume = VocClass::DefaultVolume;
	float const oldMinimum = VocClass::DefaultMinVolume;
	unsigned const oldType = VocClass::DefaultType;
	int const oldRange = VocClass::DefaultRange;
	int const oldLimit = VocClass::DefaultLimit;
	unsigned const oldControl = VocClass::DefaultControl;

	// No [Defaults], no [SoundList]: the tracked sounds start afresh only.
	VocClass::TrackedCount = 4;
	VocClass::TrackedPeak = 9;
	VocClass::TrackedPool = nullptr;
	VocClass::ReadSoundList(&ini);
	Check("empty: a new pool, nothing tracked", VocClass::TrackedPool != nullptr && VocClass::TrackedCount == 0
		&& VocClass::TrackedPeak == 0 && VocClass::TrackedList.Next == &VocClass::TrackedList
		&& VocClass::TrackedList.Prev == &VocClass::TrackedList);
	Check("empty: the pool has blocks", VocClass::TrackedPool->Take() != nullptr);
	Check("empty: defaults kept", VocClass::DefaultVolume == 80.0f && VocClass::DefaultLimit == 5
		&& VocClass::DefaultType == 0x20 && VocClass::DefaultPriority == 2);

	Write(ini, "Defaults", {{"Volume", "60"}, {"MinVolume", "10"}, {"Priority", "LOW"}, {"Control", "random"},
		{"Type", "LOCAL"}, {"Limit", "9"}, {"Range", "20"}});
	Write(ini, "SoundList", {{"1", "W18lBang"}, {"2", "W18lFresh"}, {"3", ""}});
	Write(ini, "W18lFresh", {{"Sounds", "charlie"}});
	Write(ini, "W18lBang", {{"Limit", "11"}});
	int const before = VocClass::Array.Count;
	int const bangIndex = VocClass::FindIndex("W18lBang");
	VocClass::ReadSoundList(&ini);
	Check("defaults: read", VocClass::DefaultVolume == 60.0f && VocClass::DefaultMinVolume == 10.0f
		&& VocClass::DefaultPriority == 1 && VocClass::DefaultControl == 2 && VocClass::DefaultType == 0x40
		&& VocClass::DefaultLimit == 9 && VocClass::DefaultRange == 20);
	Check("list: one new sound", VocClass::Array.Count == before + 1 && bangIndex >= 0
		&& VocClass::FindIndex("W18lFresh") == before);
	AudioEventClassTag const & f = *VocClass::Array.Items[before]->EventClass;
	Check("fresh: its sample", f.NumSamples == 1 && f.SampleIndex[0] == 2 && std::strcmp(f.Name, "W18lFresh") == 0);
	Check("fresh: volume 60 -> 9830, MinVolume below 0.1", f.Volume.GetTarget() == 9830u && f.MinVolume == Below(0.1f));
	Check("fresh: the defaults' Control, Type, Limit, Range", f.Control == 2 && f.Type == 0x40 && f.Limit == 9
		&& f.Range == 20);
	// Quirk kept: the word NORMAL is Priority's default, so the [Defaults]
	// priority never reaches a sound.
	Check("fresh: priority NORMAL", f.Priority == 2);
	Check("bang: read again", VocClass::Array.Items[bangIndex]->EventClass->Limit == 11);

	// A [Defaults] Type with no keyword keeps the default; Control and
	// Type start from 0 and 0x20 when named.
	CCINIClass second;
	Write(second, "Defaults", {{"Type", ""}, {"Control", "all loop"}});
	VocClass::ReadSoundList(&second);
	Check("defaults again: Type kept, Control from 0", VocClass::DefaultType == 0x40 && VocClass::DefaultControl == 5);

	VocClass::DefaultPriority = oldPriority;
	VocClass::DefaultVolume = oldVolume;
	VocClass::DefaultMinVolume = oldMinimum;
	VocClass::DefaultType = oldType;
	VocClass::DefaultRange = oldRange;
	VocClass::DefaultLimit = oldLimit;
	VocClass::DefaultControl = oldControl;
}

} // namespace

int main()
{
	StartSystem();
	TestReadINI();
	TestReadSoundList();
	// The index's entries are the test's, not the heap's.
	AudioIDXData::Instance = nullptr;
	sampleIndex.Samples = nullptr;
	sampleIndex.SampleCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_vocini: all passed\n");
	return 0;
}

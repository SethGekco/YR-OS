// VERIFIES 0x407100 (VolumeStruct::Init),
// VERIFIES 0x407150 (VolumeStruct::Set),
// VERIFIES 0x407170 (VolumeStruct::Fade),
// VERIFIES 0x407070 (VolumeStruct::FadeOut),
// VERIFIES 0x4071A0 (VolumeStruct::SetRate),
// VERIFIES 0x4071C0 (VolumeStruct::Update),
// VERIFIES 0x4072B0 (VolumeStruct::GetTarget),
// VERIFIES 0x401000 (AudioLevelsTag::Init),
// VERIFIES 0x4072C0 (AudioListNode::InitHead),
// VERIFIES 0x4072D0 (AudioListNode::InitNode),
// VERIFIES 0x407420 (AudioListNode::AddTail),
// VERIFIES 0x407440 (AudioListNode::AddHead),
// VERIFIES 0x4072E0 (AudioListNode::AddSorted),
// VERIFIES 0x407450 (AudioListNode::Remove),
// VERIFIES 0x4073B0 (AudioListNode::Count),
// VERIFIES 0x4073C0 (AudioListNode::First),
// VERIFIES 0x4073E0 (AudioListNode::Next_),
// VERIFIES 0x407470 (AudioListNode::GetFirst),
// VERIFIES 0x407480 (AudioListNode::GetLast),
// VERIFIES 0x4074D0 (AudioPoolTag::Create),
// VERIFIES 0x407510 (AudioPoolTag::Destroy),
// VERIFIES 0x407520 (AudioPoolTag::Take),
// VERIFIES 0x407530 (AudioPoolTag::Give),
// VERIFIES 0x4063B0 (AudioEventClassTag::FindOrCreate),
// VERIFIES 0x4064A0 (AudioEventClassTag::AddSample),
// VERIFIES 0x406520 (AudioEventClassTag::SetAttack),
// VERIFIES 0x406530 (AudioEventClassTag::SetDecay),
// VERIFIES 0x406540 (AudioEventClassTag::SetPriority),
// VERIFIES 0x406550 (AudioEventClassTag::SetVolume),
// VERIFIES 0x406570 (AudioEventClassTag::SetControl),
// VERIFIES 0x4065C0 (AudioEventClassTag::SetType),
// VERIFIES 0x4065D0 (AudioEventClassTag::SetLimit),
// VERIFIES 0x4065E0 (AudioEventClassTag::SetRange),
// VERIFIES 0x4065F0 (AudioEventClassTag::SetMinVolume),
// VERIFIES 0x406600 (AudioEventClassTag::SetDelay),
// VERIFIES 0x406610 (AudioEventClassTag::SetFDelta),
// VERIFIES 0x406620 (AudioEventClassTag::SetVShift),
// VERIFIES 0x406640 (AudioEventClassTag::SetLoop),
// VERIFIES 0x406650 (AudioEventClassTag::LoopsForever),
// VERIFIES 0x405130 (AudioEventClassTag::GetRange),
// VERIFIES 0x405140 (AudioEventClassTag::GetMinVolume),
// VERIFIES 0x405160 (AudioEventClassTag::GetType),
// VERIFIES 0x405170 (AudioEventClassTag::GetName),
// VERIFIES 0x405190 (AudioEventTag::Create),
// VERIFIES 0x4052F0 (AudioEventTag::Stop),
// VERIFIES 0x4052E0 (AudioEventTag::SetFlag8),
// VERIFIES 0x4053E0 (AudioEventTag::Pause),
// VERIFIES 0x405430 (AudioEventTag::Resume),
// VERIFIES 0x4061D0 (AudioController::AdjustAudioEventVolume),
// VERIFIES 0x406270 (AudioController::AdjustAudioEventPanning),
// VERIFIES 0x750380 (VocClass constructor),
// VERIFIES 0x7514D0 (VocClass::FindIndex),
// VERIFIES 0x750AC0 (VocClass::VolumeAt),
// VERIFIES 0x7509E0 (VocClass::PlayAt) and
// VERIFIES 0x750920 (VocClass::PlayGlobal).
// Expected values worked out by hand from the disassembly, except the
// volumes of VolumeAt: those quotients (590/600, 410/600, 310/600, 40/600) and the
// level 16110 come from a small Python model of the game's chopped x87
// arithmetic (divide rounded toward zero to a double, stored toward zero
// to a float), given here as the float's bits.
#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "audio/volumestruct.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned long long now = 0;

unsigned long long Clock()
{
	return now;
}

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, 4);
	return bits;
}

int const Full = 0x40000000; // 0x4000 << 16

void TestVolumeStruct()
{
	// Init: the target at once, the default pace, the clock stamped.
	now = 500;
	VolumeStruct level;
	level.Init(0x4000);
	Check("Init: flags Immediate and Changed",
		level.Flags == (VolumeStruct::Immediate | VolumeStruct::Changed));
	Check("Init: at the target", level.Current == Full && level.Target == Full);
	Check("Init: the default pace", level.Step == 0x10624D && level.Duration == 1000 && level.LastTime == 500);
	// A level that already is there is not flagged Changed.
	VolumeStruct still;
	still.Flags = 0x80;
	still.Init(0);
	Check("Init: nothing to move", still.Flags == VolumeStruct::Immediate && still.Current == 0);
	// Storage that is not cleared keeps its Current as the start: with a
	// Current that is the target already, no Changed.
	VolumeStruct stale;
	stale.Current = 100 << 16;
	stale.Init(100);
	Check("Init: stale Current that matches", stale.Flags == VolumeStruct::Immediate && stale.Current == (100 << 16));

	// Set: only the target and the flag.
	VolumeStruct set;
	set.Flags = VolumeStruct::Changed;
	set.Current = 7;
	set.Set(0x1000);
	Check("Set", set.Flags == 3 && set.Target == 0x10000000 && set.Current == 7 && set.LastTime == 0);

	// Fade: Immediate cleared; the clock is stamped only when at rest.
	VolumeStruct fade;
	fade.Flags = 3;
	fade.Current = Full;
	fade.Target = Full;
	now = 900;
	fade.Fade(0x2000);
	Check("Fade from rest", fade.Flags == 2 && fade.Target == 0x20000000 && fade.Current == Full && fade.LastTime == 900);
	now = 950;
	fade.Fade(0x1000);
	Check("Fade while moving", fade.Target == 0x10000000 && fade.LastTime == 900);
	now = 990;
	fade.Current = fade.Target;
	fade.FadeOut();
	Check("FadeOut", fade.Target == 0 && fade.LastTime == 990 && (fade.Flags & 1) == 0);

	// SetRate: (range << 16) / duration, unsigned.
	VolumeStruct rate;
	rate.SetRate(0x4000, 1000, 0);
	Check("SetRate 0x4000 / 1000", rate.Step == 1073741 && rate.Duration == 1000);
	rate.SetRate(10, 1000, 0);
	Check("SetRate 10 / 1000", rate.Step == 655);
	rate.SetRate(1, 3, 2);
	Check("SetRate with a high half", rate.Step == 21845 && rate.Duration == ((2ull << 32) | 3));
	rate.SetRate(5, 0, 7);
	Check("SetRate: zero duration keeps the step", rate.Step == 21845 && rate.Duration == (7ull << 32));

	// Update.
	VolumeStruct move;
	move.Step = 1073741;
	move.Duration = 1000;
	move.LastTime = 1000;
	now = 1100;
	Check("Update at rest", move.Update() == 0 && move.Flags == 0 && move.LastTime == 1000);
	move.Target = Full;
	Check("Update: 100 ticks up", move.Update() == 1 && move.Current == 107374100 && move.Flags == 2 && move.LastTime == 1100);
	now = 3100; // 2000 ticks: only Duration of them count, which is past the target
	Check("Update: stops at the target", move.Update() == 1 && move.Current == Full && move.LastTime == 3100);
	move.Target = 0;
	move.Flags = 0;
	now = 3200;
	Check("Update: 100 ticks down", move.Update() == 1 && move.Current == Full - 107374100 && move.Flags == 2);
	now = 5000;
	Check("Update: down to the target", move.Update() == 1 && move.Current == 0);
	// Immediate: the jump, without the clock.
	move.Target = 123 << 16;
	move.Flags = VolumeStruct::Immediate;
	now = 6000;
	Check("Update: immediate", move.Update() == 1 && move.Current == (123 << 16) && move.Flags == 3 && move.LastTime == 5000);
	// The bound is a 64-bit comparison; the ticks used are a low half.
	VolumeStruct wide;
	wide.Step = 10;
	wide.Duration = (1ull << 32) + 5;
	wide.Target = 1000;
	wide.LastTime = 0;
	now = 1ull << 32; // not more than Duration: the low half of the ticks, 0
	Check("Update: low half of the ticks", wide.Update() == 1 && wide.Current == 0 && wide.Flags == 2);
	now = (2ull << 32) + 10; // more than Duration: its low half, 5
	Check("Update: low half of Duration", wide.Update() == 1 && wide.Current == 50);

	VolumeStruct target;
	target.Target = 0x12345678;
	Check("GetTarget", target.GetTarget() == 0x1234);
	target.Target = static_cast<int>(0x80010000u);
	Check("GetTarget: a logical shift", target.GetTarget() == 0x8001);

	// The three levels of an event.
	now = 7000;
	AudioLevelsTag levels;
	levels.Init();
	Check("levels: volume", levels.Volume.Current == Full && levels.Volume.Target == Full && levels.Volume.Step == 1073741
		&& levels.Volume.Duration == 1000 && levels.Volume.Flags == 3 && levels.Volume.LastTime == 7000);
	Check("levels: the middle one", levels.unknown_28.Current == (100 << 16) && levels.unknown_28.Step == 655
		&& levels.unknown_28.Flags == 3);
	Check("levels: panning", levels.Pan.Current == 0x20000000 && levels.Pan.Target == 0x20000000
		&& levels.Pan.Step == 1073741 && levels.Pan.Flags == 3);
}

void TestList()
{
	AudioListNode head;
	head.InitHead();
	Check("InitHead", head.Next == &head && head.Prev == &head && head.Key == reinterpret_cast<std::uintptr_t>(&head));
	Check("empty: Count", head.Count() == 0);
	Check("empty: First", AudioListNode::First(&head) == nullptr && head.GetFirst() == nullptr && head.GetLast() == nullptr);
	Check("First of no list", AudioListNode::First(nullptr) == nullptr && AudioListNode::Next_(nullptr) == nullptr);

	AudioListNode a, b, c;
	a.Key = 99;
	a.InitNode();
	Check("InitNode", a.Next == &a && a.Prev == &a && a.Key == 0);
	b.InitNode();
	c.InitNode();
	head.AddTail(&a);
	head.AddTail(&b);
	Check("AddTail", head.Next == &a && a.Next == &b && b.Next == &head && head.Prev == &b && b.Prev == &a && a.Prev == &head);
	head.AddHead(&c);
	Check("AddHead", head.Next == &c && c.Prev == &head && c.Next == &a && a.Prev == &c);
	Check("Count", head.Count() == 3);
	Check("First and GetFirst", AudioListNode::First(&head) == &c && head.GetFirst() == &c);
	Check("Next_", AudioListNode::Next_(&c) == &a && AudioListNode::Next_(&a) == &b && AudioListNode::Next_(&b) == nullptr);
	Check("GetLast", head.GetLast() == &b);
	a.Remove();
	Check("Remove", a.Next == &a && a.Prev == &a && c.Next == &b && b.Prev == &c && head.Count() == 2);
	// A node whose link is null ends First's answer as null too.
	AudioListNode loose;
	Check("First: a null link", AudioListNode::First(&loose) == nullptr && loose.GetFirst() == nullptr);

	// Sorted by key, signed, before the first entry that is not below.
	AudioListNode sorted;
	sorted.InitHead();
	AudioListNode k5, k3, k9, k3b, minus;
	k5.InitNode();
	k5.Key = 5;
	k3.InitNode();
	k3.Key = 3;
	k9.InitNode();
	k9.Key = 9;
	k3b.InitNode();
	k3b.Key = 3;
	minus.InitNode();
	minus.Key = static_cast<std::uintptr_t>(static_cast<std::intptr_t>(-1));
	Check("AddSorted into an empty list", sorted.AddSorted(&k5) == 0 && sorted.Next == &k5 && sorted.Prev == &k5);
	Check("AddSorted: a smaller key goes in front", sorted.AddSorted(&k3) == 0 && sorted.Next == &k3 && k3.Next == &k5);
	Check("AddSorted: the largest goes to the end", sorted.AddSorted(&k9) == 2 && sorted.Prev == &k9 && k5.Next == &k9);
	Check("AddSorted: before an equal key", sorted.AddSorted(&k3b) == 0 && sorted.Next == &k3b && k3b.Next == &k3);
	Check("AddSorted: keys are signed", sorted.AddSorted(&minus) == 0 && sorted.Next == &minus && minus.Next == &k3b);
	Check("AddSorted: five entries", sorted.Count() == 5);
}

void TestPool()
{
	AudioPoolTag * const pool = AudioPoolTag::Create(3, 40);
	Check("Create", pool != nullptr);
	unsigned char * const first = static_cast<unsigned char *>(pool->Take());
	unsigned char * const second = static_cast<unsigned char *>(pool->Take());
	unsigned char * const third = static_cast<unsigned char *>(pool->Take());
	Check("Take: three blocks in order", first != nullptr && second > first && third > second);
	Check("Take: blocks do not overlap", second - first >= 40 && third - second >= 40);
	Check("Take: aligned", reinterpret_cast<std::uintptr_t>(first) % alignof(std::max_align_t) == 0);
	Check("Take: none left", pool->Take() == nullptr && pool->Free == nullptr);
	std::memset(first, 0xEE, 40);
	std::memset(second, 0xEE, 40);
	std::memset(third, 0xEE, 40);
	pool->Give(second);
	pool->Give(first);
	Check("Give: last in, first out", pool->Take() == first && pool->Take() == second && pool->Take() == nullptr);
	AudioPoolTag::Destroy(pool);

	AudioPoolTag * const single = AudioPoolTag::Create(1, 8);
	void * const only = single->Take();
	Check("a pool of one", only != nullptr && single->Take() == nullptr);
	AudioPoolTag::Destroy(single);

	if constexpr (Fixes::Enabled) {
		// FIX AudioPoolEmptyCount: the executable links 0xFFFFFFFF items
		// past the block for a count of 0.
		AudioPoolTag * const empty = AudioPoolTag::Create(0, 8);
		Check("a pool of none", empty != nullptr && empty->Take() == nullptr);
		AudioPoolTag::Destroy(empty);
	}
}

void Name(AudioIDXEntry & entry, char const * name)
{
	std::memset(entry.Name, 0, sizeof(entry.Name));
	std::strcpy(entry.Name, name);
}

void TestEventClass()
{
	AudioController::SystemStarted = 0;
	Check("FindOrCreate: system down", AudioEventClassTag::FindOrCreate("bang") == nullptr);
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	now = 40;
	AudioEventClassTag * const bang = AudioEventClassTag::FindOrCreate("Bang");
	Check("FindOrCreate: made", bang != nullptr && AudioEventClassTag::List.Next == bang && bang->Next == &AudioEventClassTag::List);
	Check("FindOrCreate: defaults", bang->SamplesOK == 1 && bang->Control == 0 && bang->Type == 0x20 && bang->Limit == 3
		&& bang->Priority == 2 && bang->Range == 10 && bang->MinVolume == 0.2f && bang->Key == 0
		&& bang->NumSamples == 0 && bang->Loop == 0);
	Check("FindOrCreate: volume", bang->Volume.Current == Full && bang->Volume.Target == Full && bang->Volume.LastTime == 40);
	Check("FindOrCreate: name", std::strcmp(bang->Name, "Bang") == 0);
	Check("FindOrCreate: found again, whatever the case", AudioEventClassTag::FindOrCreate("bANG") == bang);
	AudioEventClassTag * const hum = AudioEventClassTag::FindOrCreate("0123456789012345678901234567890123456789");
	Check("FindOrCreate: a second one at the end", hum != bang && bang->Next == hum && hum->Next == &AudioEventClassTag::List);
	Check("FindOrCreate: the name is cut to 31", std::strcmp(hum->Name, "0123456789012345678901234567890") == 0);
	Check("FindOrCreate: the cut name is not found by the long one",
		AudioEventClassTag::FindOrCreate("0123456789012345678901234567890") == hum);

	// AddSample.
	AudioIDXEntry entries[2] = {};
	Name(entries[0], "alpha");
	Name(entries[1], "bravo");
	AudioIDXData index;
	index.Samples = entries;
	index.SampleCount = 2;
	AudioIDXData * const oldIndex = AudioIDXData::Instance;
	AudioIDXData::Instance = nullptr;
	Check("AddSample: no index", bang->AddSample("alpha") && bang->NumSamples == 0 && bang->SamplesOK == 1);
	AudioIDXData::Instance = &index;
	AudioController::SystemStarted = 0;
	Check("AddSample: system down", bang->AddSample("alpha") && bang->NumSamples == 0);
	AudioController::SystemStarted = 1;
	Check("AddSample: found", bang->AddSample("$#$Bravo") && bang->NumSamples == 1 && bang->SampleIndex[0] == 1);
	Check("AddSample: a second one", bang->AddSample("alpha") && bang->NumSamples == 2 && bang->SampleIndex[1] == 0
		&& bang->SamplesOK == 1);
	Check("AddSample: unknown spoils the sound", bang->AddSample("zulu") && bang->NumSamples == 2 && bang->SamplesOK == 0);
	bang->SamplesOK = 1;
	bang->NumSamples = 0x20;
	Check("AddSample: full", !bang->AddSample("alpha") && bang->NumSamples == 0x20);
	bang->NumSamples = 0;
	index.Samples = nullptr; // not the index's to free
	index.SampleCount = 0;
	AudioIDXData::Instance = oldIndex;

	// The setters.
	hum->SetAttack(4);
	hum->SetDecay(5);
	hum->SetPriority(3);
	hum->SetType(0x810);
	hum->SetLimit(9);
	hum->SetRange(22);
	hum->SetMinVolume(0.75f);
	hum->SetDelay(11, 12);
	hum->SetFDelta(-3, 6);
	hum->SetLoop(2);
	Check("setters", hum->Attack == 4 && hum->Decay == 5 && hum->Priority == 3 && hum->Type == 0x810 && hum->Limit == 9
		&& hum->Range == 22 && hum->MinVolume == 0.75f && hum->MinDelay == 11 && hum->MaxDelay == 12
		&& hum->MinFDelta == -3 && hum->MaxFDelta == 6 && hum->Loop == 2);
	hum->SetVShift(101);
	Check("SetVShift: above", hum->VShift == 100);
	hum->SetVShift(-1);
	Check("SetVShift: below", hum->VShift == 0);
	hum->SetVShift(37);
	Check("SetVShift", hum->VShift == 37);
	now = 77;
	hum->SetVolume(0x1000);
	Check("SetVolume: at once", hum->Volume.Current == 0x10000000 && hum->Volume.Target == 0x10000000
		&& hum->Volume.Flags == 3 && hum->Volume.LastTime == 40);
	// SetControl: Attack and Decay follow the bits.
	hum->SetControl(0x61);
	Check("SetControl: counts kept", hum->Control == 0x61 && hum->Attack == 4 && hum->Decay == 5);
	hum->SetControl(0x1);
	Check("SetControl: counts cleared", hum->Control == 1 && hum->Attack == 0 && hum->Decay == 0);
	hum->SetControl(0x60);
	Check("SetControl: counts started", hum->Attack == 1 && hum->Decay == 1);
	hum->SetControl(0x20);
	Check("SetControl: attack only", hum->Attack == 1 && hum->Decay == 0);

	hum->Control = 0x1;
	hum->Loop = 0;
	Check("LoopsForever", hum->LoopsForever());
	hum->Loop = 2;
	Check("LoopsForever: counted", !hum->LoopsForever());
	hum->Loop = 0;
	hum->Control = 0x100 | 0x2;
	Check("LoopsForever: no loop bit", !hum->LoopsForever());

	Check("getters", hum->GetRange() == 22 && hum->GetMinVolume() == 0.75f && hum->GetType() == 0x810
		&& hum->GetName() == hum->Name);
	AudioController::SystemStarted = 0;
	Check("getters: system down", hum->GetRange() == 0 && hum->GetMinVolume() == 0.0f && hum->GetType() == 0
		&& std::strcmp(hum->GetName(), "no events") == 0);
	AudioController::SystemStarted = 1;

	bang->Remove();
	hum->Remove();
	delete bang;
	delete hum;
}

void StartSystem(unsigned blocks)
{
	AudioController::SystemStarted = 1;
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 1;
	AudioEventTag::List.InitHead();
	AudioEventTag::Pool = AudioPoolTag::Create(blocks, sizeof(AudioEventTag));
	AudioEventTag::Count = 0;
	AudioEventTag::Peak = 0;
	AudioEventTag::NextStamp = 1;
}

void StopSystem()
{
	AudioPoolTag::Destroy(AudioEventTag::Pool);
	AudioEventTag::Pool = nullptr;
	AudioEventTag::List.InitHead();
	AudioEventTag::Count = 0;
	AudioEventTag::Ready = 0;
}

void TestEvents()
{
	StartSystem(2);
	AudioEventClassTag type;
	type.SamplesOK = 1;
	type.Volume.Current = Full;

	AudioEventTag::Enabled = 0;
	Check("Create: switched off", AudioEventTag::Create(&type) == nullptr);
	AudioEventTag::Enabled = 1;
	AudioEventTag::Ready = 0;
	Check("Create: not ready", AudioEventTag::Create(&type) == nullptr);
	AudioEventTag::Ready = 1;
	type.SamplesOK = 0;
	Check("Create: samples missing", AudioEventTag::Create(&type) == nullptr && AudioEventTag::Count == 0);
	type.SamplesOK = 1;

	AudioEventTag::NextStamp = 41;
	now = 900;
	AudioEventTag * const first = AudioEventTag::Create(&type);
	Check("Create", first != nullptr && first->Type == &type && first->Stamp == 41 && AudioEventTag::NextStamp == 42);
	Check("Create: counted", AudioEventTag::Count == 1 && AudioEventTag::Peak == 1);
	Check("Create: listed", AudioEventTag::List.Next == first && first->Next == &AudioEventTag::List && first->Key == 0);
	Check("Create: cleared", first->Flags == 0 && first->State == 0 && first->SampleCount == 0 && first->Channel == nullptr
		&& first->Controller == nullptr && first->PauseCount == 0 && first->DueTime == 0);
	Check("Create: levels", first->Levels.Volume.Current == Full && first->Levels.Pan.Current == 0x20000000
		&& first->Levels.unknown_28.Current == (100 << 16) && first->Levels.Volume.LastTime == 900);
	AudioEventTag * const second = AudioEventTag::Create(&type);
	Check("Create: a second", second != nullptr && second != first && second->Stamp == 42 && first->Next == second
		&& AudioEventTag::Count == 2 && AudioEventTag::Peak == 2);
	Check("Create: pool empty, nothing stopped", AudioEventTag::Create(&type) == nullptr && AudioEventTag::Count == 2);

	// A stopped event gives its block back; the new event gets it.
	first->Flags = 1;
	first->Stamp = 41;
	AudioController::SystemStarted = 0;
	Check("Create: no reclaiming while the system is down", AudioEventTag::Create(&type) == nullptr
		&& AudioEventTag::List.Next == first);
	AudioController::SystemStarted = 1;
	AudioEventTag * const third = AudioEventTag::Create(&type);
	Check("Create: reclaims a stopped event", third == first && third->Flags == 0 && third->Stamp == 43);
	Check("Create: reclaimed event is relinked at the end", AudioEventTag::List.Next == second && second->Next == third
		&& third->Next == &AudioEventTag::List && AudioEventTag::Count == 2 && AudioEventTag::Peak == 2);

	// A stopped event with flag 0x80 came from the heap and goes back
	// there; the pool gains nothing.
	AudioEventTag * const heap = new (::operator new(sizeof(AudioEventTag))) AudioEventTag{};
	heap->InitNode();
	heap->Flags = 0x81;
	AudioEventTag::List.AddTail(heap);
	++AudioEventTag::Count;
	Check("Create: a heap event is freed, not pooled", AudioEventTag::Create(&type) == nullptr
		&& AudioEventTag::Count == 2 && AudioEventTag::List.Count() == 2 && third->Next == &AudioEventTag::List);

	// Stop.
	AudioSampleTag sample;
	sample.UseCount = 3;
	second->Samples[0] = &sample;
	second->SampleCount = 1;
	second->State = 3;
	AudioController handle;
	handle.SetEvent(second, nullptr);
	second->Stop();
	Check("Stop", second->Flags == 1 && second->State == 4 && second->Stamp == 0 && second->SampleCount == 0
		&& second->Samples[0] == nullptr && sample.UseCount == 2 && second->Controller == nullptr);
	second->State = 9;
	second->Stamp = 5;
	second->Stop();
	Check("Stop: already stopped", second->State == 9 && second->Stamp == 5);
	handle.Event = nullptr;

	// Flag 8, pausing.
	third->SetFlag8();
	Check("SetFlag8", third->Flags == 8);
	third->State = 2;
	third->DueTime = 1000;
	now = 300;
	third->Pause();
	Check("Pause: the time left", third->PauseCount == 1 && third->DueTime == 700);
	now = 400;
	third->Pause();
	Check("Pause: nested", third->PauseCount == 2 && third->DueTime == 700);
	third->Resume();
	Check("Resume: still paused", third->PauseCount == 1 && third->DueTime == 700);
	now = 450;
	third->Resume();
	Check("Resume: due again", third->PauseCount == 0 && third->DueTime == 1150);
	third->Resume();
	Check("Resume: not paused", third->PauseCount == 0 && third->DueTime == 1150);
	third->PauseCount = -1;
	third->Resume();
	Check("Resume: a negative count ends at none", third->PauseCount == 0 && third->DueTime == 1600);
	third->State = 3;
	third->Pause();
	third->Resume();
	Check("Pause and Resume: not waiting", third->PauseCount == 0 && third->DueTime == 1600);

	// Volume: scaled by the type's own, at once unless playing.
	third->State = 0;
	type.Volume.Current = 0x20000000; // half
	now = 2000;
	AudioController::AdjustAudioEventVolume(third, 0x4000);
	Check("volume: scaled, at once", third->Levels.Volume.Target == 0x20000000 && third->Levels.Volume.Current == 0x20000000
		&& (third->Levels.Volume.Flags & 1) != 0);
	AudioController::AdjustAudioEventVolume(third, 0x5000);
	Check("volume: cut to full", third->Levels.Volume.Target == 0x20000000);
	type.Volume.Current = Full + 0xFFFF; // the fraction is dropped
	AudioController::AdjustAudioEventVolume(third, 0x1000);
	Check("volume: a quarter", third->Levels.Volume.Target == 0x10000000 && third->Levels.Volume.Current == 0x10000000);
	third->State = 3;
	AudioController::AdjustAudioEventVolume(third, 0x4000);
	Check("volume: a playing event fades", third->Levels.Volume.Target == Full && third->Levels.Volume.Current == 0x10000000
		&& (third->Levels.Volume.Flags & 1) == 0 && third->Levels.Volume.LastTime == 2000);

	// Panning: not scaled; no Update for an event that is not playing.
	third->State = 0;
	AudioController::AdjustAudioEventPanning(third, 0x1000);
	Check("panning: set", third->Levels.Pan.Target == 0x10000000 && third->Levels.Pan.Current == 0x20000000
		&& (third->Levels.Pan.Flags & 1) != 0);
	AudioController::AdjustAudioEventPanning(third, 0x4001);
	Check("panning: cut", third->Levels.Pan.Target == Full);
	third->State = 3;
	third->Levels.Pan.Current = Full;
	now = 2100;
	AudioController::AdjustAudioEventPanning(third, 0);
	Check("panning: a playing event fades", third->Levels.Pan.Target == 0 && (third->Levels.Pan.Flags & 1) == 0
		&& third->Levels.Pan.LastTime == 2100);

	StopSystem();
}

// A position that CoordsToClient puts at (30 * a, 15 * b) on the screen.
CoordStruct At(int a, int b)
{
	return CoordStruct{128 * (a + b), 128 * (b - a), 0};
}

void TestVoc()
{
	StartSystem(8);
	AudioEventClassTag::List.InitHead();
	int const before = VocClass::Array.Count;

	// Constructor and FindIndex.
	static VocClass bang("Bang");
	static VocClass hum("Hum");
	Check("constructor: listed", VocClass::Array.Count == before + 2 && VocClass::Array.Items[before] == &bang
		&& VocClass::Array.Items[before + 1] == &hum);
	Check("constructor: description", bang.EventClass != nullptr && std::strcmp(bang.EventClass->Name, "Bang") == 0
		&& hum.EventClass != bang.EventClass);
	AudioController::SystemStarted = 0;
	static VocClass silent("Silent");
	AudioController::SystemStarted = 1;
	Check("constructor: system down", silent.EventClass == nullptr && VocClass::Array.Items[before + 2] == &silent);
	Check("FindIndex", VocClass::FindIndex("hum") == before + 1 && VocClass::FindIndex("BANG") == before);
	Check("FindIndex: unknown and null", VocClass::FindIndex("none") == -1 && VocClass::FindIndex(nullptr) == -1);
	Check("FindIndex: a sound without a description", VocClass::FindIndex("invalid voc") == before + 2);
	AudioController::SystemStarted = 0;
	Check("FindIndex: system down", VocClass::FindIndex("hum") == -1 && VocClass::FindIndex("NO EVENTS") == before);
	AudioController::SystemStarted = 1;

	// VolumeAt against a 640 x 400 view at the map's origin.
	static TacticalClass tactical;
	TacticalClass * const oldTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{0, 0};
	RectangleStruct const oldBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	AudioEventClassTag * const type = bang.EventClass;
	type->Range = 10; // 600 pixels
	int pan = -1;

	// Local: the distance from the middle (320, 200). 10 across, 5 down
	// (doubled: 10): (600 - 10) / 600.
	type->Type = AudioEventClassTag::TypeLocal;
	float volume = VocClass::VolumeAt(At(11, 13), &pan, type);
	Check("VolumeAt: near the middle", Bits(volume) == 0x3F7BBBBB && pan == 8320);
	// Not Local: half the view is free. 610 across leaves 290; 5 down
	// leaves nothing: (600 - 290) / 600; panning 610 * 8192 / 640 + 8192.
	type->Type = 0;
	volume = VocClass::VolumeAt(At(31, 13), &pan, type);
	Check("VolumeAt: off the right edge", Bits(volume) == 0x3F044444 && pan == 16000);
	// The whole view is distance 0.
	volume = VocClass::VolumeAt(At(1, 1), &pan, type);
	Check("VolumeAt: anywhere on the screen", volume == 1.0f && pan == 4480);
	// 880 across leaves 560: 40 / 600; the panning stops at one width.
	volume = VocClass::VolumeAt(At(40, 13), &pan, type);
	Check("VolumeAt: panning held to the right", Bits(volume) == 0x3D888888 && pan == 16384);
	// 910 across leaves 590: 10 / 600 is below 0.05.
	pan = -1;
	volume = VocClass::VolumeAt(At(41, 13), &pan, type);
	Check("VolumeAt: too quiet", volume == 0.0f && pan == 0);
	// Out of range: silence, unless the type is Global.
	volume = VocClass::VolumeAt(At(-20, 13), &pan, type);
	Check("VolumeAt: out of range", volume == 0.0f && pan == 0);
	type->Type = AudioEventClassTag::TypeGlobal;
	type->MinVolume = 0.25f;
	volume = VocClass::VolumeAt(At(-20, 13), &pan, type);
	Check("VolumeAt: global, held to the left", volume == 0.25f && pan == 0);
	volume = VocClass::VolumeAt(At(31, 13), &pan, type);
	Check("VolumeAt: global but louder", Bits(volume) == 0x3F044444 && pan == 16000);
	// Vertical distance counts double: 295 down, not Local, leaves 95,
	// doubled 190: (600 - 190) / 600.
	type->Type = 0;
	volume = VocClass::VolumeAt(At(11, 33), &pan, type);
	Check("VolumeAt: vertical counts double", Bits(volume) == 0x3F2EEEEE && pan == 8320);
	// No range at all.
	type->Range = 0;
	volume = VocClass::VolumeAt(At(11, 13), &pan, type);
	Check("VolumeAt: no range", volume == 0.0f && pan == 0);
	type->Range = 10;
	// An odd view: the half pixel is truncated out of the distances but
	// stays in the panning. 9.5 across -> 9, 5.5 up -> 5 (doubled 10);
	// panning 9.5 * 8192 / 641 + 8192 = 8313.4.
	DSurface::ViewBounds = RectangleStruct{0, 0, 641, 401};
	type->Type = AudioEventClassTag::TypeLocal;
	volume = VocClass::VolumeAt(At(11, 13), &pan, type);
	Check("VolumeAt: odd view", Bits(volume) == 0x3F7BBBBB && pan == 8313);
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};

	// Shroud: silent on cell 0,0 and on a cell neither mapped nor
	// unfogged.
	std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const oldCells = MapClass::Instance.Cells.Items;
	int const oldCapacity = MapClass::Instance.Cells.Capacity;
	MapClass::Instance.Cells.Items = cells.data();
	MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
	static CellClass under;
	under.MapCoords = CellStruct{12, 1};
	cells[1 * 0x200 + 12] = &under;
	type->Type = AudioEventClassTag::TypeLocal | AudioEventClassTag::TypeShroud;
	under.AltFlags = 0;
	pan = -1;
	volume = VocClass::VolumeAt(At(11, 13), &pan, type); // leptons (3072, 256): cell 12, 1
	Check("VolumeAt: shrouded cell", volume == 0.0f && pan == 0);
	under.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	volume = VocClass::VolumeAt(At(11, 13), &pan, type);
	Check("VolumeAt: mapped cell", Bits(volume) == 0x3F7BBBBB && pan == 8320);
	under.AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
	volume = VocClass::VolumeAt(At(11, 13), &pan, type);
	Check("VolumeAt: unfogged cell", Bits(volume) == 0x3F7BBBBB);
	// (-1, -255) rounds toward zero to cell 0,0, which never sounds.
	volume = VocClass::VolumeAt(CoordStruct{-1, -255, 0}, &pan, type);
	Check("VolumeAt: the zero cell", volume == 0.0f && pan == 0);
	MapClass::Instance.Cells.Items = oldCells;
	MapClass::Instance.Cells.Capacity = oldCapacity;
	type->Type = AudioEventClassTag::TypeLocal;

	// PlayGlobal.
	AudioController handle;
	VocClass::VoicesEnabled = false;
	Check("PlayGlobal: voices off", VocClass::PlayGlobal(before, 0x1000, 0.5f, &handle) == nullptr
		&& AudioEventTag::Count == 0 && handle.EventType == nullptr);
	Check("PlayAt: voices off", VocClass::PlayAt(before, At(11, 13), &handle) == nullptr && AudioEventTag::Count == 0);
	VocClass::VoicesEnabled = true;
	now = 3000;
	AudioEventTag * const played = VocClass::PlayGlobal(before, 0x1000, 0.5f, &handle);
	Check("PlayGlobal: an event", played != nullptr && played->Type == type && AudioEventTag::Count == 1);
	Check("PlayGlobal: half volume at once", played->Levels.Volume.Current == 0x20000000);
	Check("PlayGlobal: panning asked for", played->Levels.Pan.Target == 0x10000000 && played->Levels.Pan.Current == 0x20000000);
	Check("PlayGlobal: the handle holds it", handle.Event == played && handle.EventType == type
		&& handle.Stamp == played->Stamp && played->Controller == &handle);
	Check("PlayGlobal: reuses the handle's event", VocClass::PlayGlobal(before, 0x3000, 2.0f, &handle) == played
		&& AudioEventTag::Count == 1 && played->Levels.Volume.Current == Full && played->Levels.Pan.Target == 0x30000000);
	// A negative volume is not below 0x4000 as an unsigned number.
	VocClass::PlayGlobal(before, 0x2000, 0.25f, &handle);
	Check("PlayGlobal: a quarter", played->Levels.Volume.Current == 0x10000000);
	VocClass::PlayGlobal(before, 0x2000, -0.25f, &handle);
	Check("PlayGlobal: a negative volume is full volume", played->Levels.Volume.Current == Full);
	// Another sound: the old event is stopped, a new one made.
	AudioEventTag * const other = VocClass::PlayGlobal(before + 1, 0x2000, 1.0f, &handle);
	Check("PlayGlobal: another sound", other != nullptr && other != played && (played->Flags & 1) != 0
		&& other->Type == hum.EventClass && handle.Event == other && handle.EventType == hum.EventClass
		&& AudioEventTag::Count == 2);
	// No such sound: the handle's event is stopped and the handle emptied.
	Check("PlayGlobal: index past the end", VocClass::PlayGlobal(VocClass::Array.Count, 0, 1.0f, &handle) == nullptr
		&& (other->Flags & 1) != 0 && handle.Event == nullptr && handle.EventType == nullptr);
	Check("PlayGlobal: negative index", VocClass::PlayGlobal(-1, 0, 1.0f, nullptr) == nullptr && AudioEventTag::Count == 2);
	// Without a handle: a new event every time.
	AudioEventTag * const loose = VocClass::PlayGlobal(before, 0, 1.0f);
	Check("PlayGlobal: no handle", loose != nullptr && loose->Controller == nullptr && AudioEventTag::Count == 3);

	// PlayAt: volume and panning from VolumeAt. 0.98333 * 16384 = 16110.
	AudioController spot;
	AudioEventTag * const heard = VocClass::PlayAt(before, At(11, 13), &spot);
	Check("PlayAt: an event", heard != nullptr && heard->Type == type && spot.Event == heard && spot.EventType == type);
	Check("PlayAt: volume and panning", heard->Levels.Volume.Current == (16110 << 16) && heard->Levels.Pan.Target == (8320 << 16));
	// Out of earshot: the handle's event is stopped; the handle keeps the
	// description but no event.
	Check("PlayAt: inaudible", VocClass::PlayAt(before, At(-40, 13), &spot) == nullptr && (heard->Flags & 1) != 0
		&& spot.Event == nullptr && spot.EventType == type);
	int const count = AudioEventTag::Count;
	Check("PlayAt: inaudible, nothing made", VocClass::PlayAt(before, At(-40, 13), nullptr) == nullptr
		&& AudioEventTag::Count == count);
	// No event to be had: null, and the handle is told so.
	AudioEventTag::Ready = 0;
	Check("PlayAt: no event to be had", VocClass::PlayAt(before, At(11, 13), &spot) == nullptr && spot.Event == nullptr
		&& spot.EventType == type && AudioEventTag::Count == count);
	AudioEventTag::Ready = 1;
	Check("PlayAt: no such sound", VocClass::PlayAt(VocClass::Array.Count, At(11, 13), &spot) == nullptr
		&& spot.EventType == nullptr);

	TacticalClass::Instance = oldTactical;
	DSurface::ViewBounds = oldBounds;
	StopSystem();
}

} // namespace

int main()
{
	Game::AudioGetTimeCallback = &Clock;
	TestVolumeStruct();
	TestList();
	TestPool();
	TestEventClass();
	TestEvents();
	TestVoc();
	Game::AudioGetTimeCallback = nullptr;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

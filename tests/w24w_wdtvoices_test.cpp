// VERIFIES 0x770270
// VERIFIES 0x770430
// VERIFIES 0x770550
// VERIFIES 0x770C10
// VERIFIES 0x7710B0
// VERIFIES 0x7712C0
// VERIFIES 0x7714B0
// VERIFIES 0x771620
// VERIFIES 0x771800
// VERIFIES 0x771850
// VERIFIES 0x7718A0
// VERIFIES 0x771900
// VERIFIES 0x771950
// VERIFIES 0x771970
// VERIFIES 0x771980
// VERIFIES 0x771990
// VERIFIES 0x7719C0
// VERIFIES 0x7719D0
// VERIFIES 0x771A00
// VERIFIES 0x771A30
// The World Domination Tour announcer (wave 24w): its voice lists read
// from an INI, the sounds picked ("WWD-Soviet" / "WWD_Allied" + two
// digits), the queue Say fills and Update speaks from, and its animation's
// slots. The sound system is not started, so VoxClass is never busy and
// plays nothing. Expected values by hand from the disassembly.
#include "ini/iniclass.h"
#include "runtime/systemtimer.h"
#include "wol/wdtvoices.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using WorldDominationTour::Voices;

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

std::vector<unsigned> List(DynamicVectorClass<unsigned> const & list)
{
	return std::vector<unsigned>(list.Items, list.Items + list.Count);
}

std::vector<std::string> Queue(Voices const & voices)
{
	std::vector<std::string> names;
	for (int i = 0; i < voices.Queue.Count; ++i) {
		names.emplace_back(voices.Queue.Items[i].PeekBuffer() != nullptr ? voices.Queue.Items[i].PeekBuffer() : "<null>");
	}
	return names;
}

using N = std::vector<unsigned>;
using Q = std::vector<std::string>;

void TestLoad(Voices & voices)
{
	Check("made: side and names", voices.Side == 3 && voices.Kinds[0].Name == "OldCycle"
		&& voices.Kinds[1].Name == "History" && voices.Kinds[2].Name == "Status" && voices.Kinds[3].Name == "Territory"
		&& voices.Kinds[4].Name == "Game" && voices.Kinds[5].Name == "Evacuate");
	Check("made: idle, nothing queued", voices.Idle && voices.Pending == 0 && voices.Queue.Count == 0
		&& voices.Stream == nullptr && voices.Timer.TimeLeft == 0 && voices.Startup.CapacityIncrement == 10);

	INIClass ini;
	ini.WriteString("VoiceOvers", "SOVOldCycleWin", "5");
	ini.WriteString("VoiceOvers", "SOVOldCycleWinEmphasis", "7");
	ini.WriteString("VoiceOvers", "SOVHistoryDraw", "1,2,3");
	ini.WriteString("VoiceOvers", "SOVTerritoryLose", "4");
	ini.WriteString("VoiceOvers", "ALLOldCycleWin", "99");
	ini.WriteString("VoiceOvers", "SOVStartup", "11");
	ini.WriteString("VoiceOvers", "SOVTerritorySelect", "12,13");
	Wstring section("VoiceOvers");
	voices.Load(ini, section); // 0x770550
	Check("load: the win voices and emphasis", List(voices.Kinds[0].Lists[0]) == N{5}
		&& List(voices.Kinds[0].Lists[1]) == N{7});
	Check("load: a list split at commas", List(voices.Kinds[1].Lists[4]) == N{1, 2, 3});
	Check("load: lose of Territory", List(voices.Kinds[3].Lists[2]) == N{4} && voices.Kinds[3].Lists[3].Count == 0);
	Check("load: no key, an empty list", voices.Kinds[0].Lists[2].Count == 0 && voices.Kinds[4].Lists[0].Count == 0);
	Check("load: Startup and TerritorySelect", List(voices.Startup) == N{11} && List(voices.TerritorySelect) == N{12, 13});

	// Kind::Load alone (0x7710B0) clears first.
	voices.Kinds[0].Lists[0].Items[0] = 77;
	voices.Kinds[0].Load(ini, section, 2, 0, Wstring("Win"));
	Check("kind: the allied side's", List(voices.Kinds[0].Lists[0]) == N{99} && voices.Kinds[0].Lists[1].Count == 0);
	voices.Kinds[0].Load(ini, section, 3, 0, Wstring("Win"));
}

void TestRandom(Voices & voices)
{
	Wstring name("old");
	Check("random: one number", Voices::Random_Sound(3, voices.Kinds[0].Lists[0], name) && name == "WWD-Soviet05");
	Check("random: allied", Voices::Random_Sound(2, voices.Kinds[0].Lists[0], name) && name == "WWD_Allied05");
	Check("random: none, the name released", !Voices::Random_Sound(3, voices.Kinds[5].Lists[0], name)
		&& name == nullptr);
	bool every = true;
	for (int i = 0; i < 20; ++i) {
		every = every && Voices::Random_Sound(3, voices.Kinds[1].Lists[4], name)
			&& (name == "WWD-Soviet01" || name == "WWD-Soviet02" || name == "WWD-Soviet03");
	}
	Check("random: one of the list", every);
}

void TestSay(Voices & voices)
{
	voices.Say(0, 0, true, true, 0); // 0x7712C0
	Check("say: the voice and its emphasis", Queue(voices) == Q{"WWD-Soviet05", "WWD-Soviet07"} && voices.Pending == 2);
	voices.Update(); // 0x771620
	Check("update: the first spoken, kept while it is said", Queue(voices) == Q{"WWD-Soviet05", "WWD-Soviet07"}
		&& !voices.Idle && voices.Pending == 2);
	voices.Update();
	Check("update: the next", Queue(voices) == Q{"WWD-Soviet07"} && !voices.Idle && voices.Pending == 1);
	voices.Update();
	Check("update: all said", voices.Queue.Count == 0 && voices.Idle && voices.Pending == 0);
	voices.Update();
	Check("update: nothing to say", voices.Queue.Count == 0 && voices.Idle);

	voices.Say(3, 1, false, false, 0);
	Check("say: not counted", Queue(voices) == Q{"WWD-Soviet04"} && voices.Pending == 0);
	voices.Say(0, true, 0); // 0x7714B0: Startup; the queue cut to Pending (0) first
	Check("say startup: the old ones cut", Queue(voices) == Q{"WWD-Soviet11"} && voices.Pending == 1);
	voices.Say(1, false, 0);
	Check("say territory select: after the counted one",
		voices.Queue.Count == 2 && Queue(voices)[0] == "WWD-Soviet11"
			&& (Queue(voices)[1] == "WWD-Soviet12" || Queue(voices)[1] == "WWD-Soviet13") && voices.Pending == 1);
	voices.Say(5, 0, true, true, 0);
	Check("say: no voices, nothing (the queue still cut)", Queue(voices) == Q{"WWD-Soviet11"} && voices.Pending == 1);
	voices.Say(0, 0, false, true, 300);
	Check("say: a delay", voices.Timer.TimeLeft == 300 && voices.Queue.Count == 2 && voices.Pending == 2);
	voices.Update();
	Check("update: waits for the delay", voices.Queue.Count == 2 && voices.Idle);
	voices.Timer.TimeLeft = 0;
}

void TestAnim(Voices & voices)
{
	Voices::Anim * const anim = voices.Make_Anim(); // 0x771800, 0x771850
	Check("anim: made", anim != nullptr && anim->Owner == &voices && anim->X == 0 && anim->Y == 0 && !anim->Visible
		&& anim->Timer.TimeLeft == 0);
	if (anim == nullptr) {
		return;
	}
	int const queued = voices.Queue.Count;
	Check("anim: update runs the announcer, never done", !anim->Update(nullptr, nullptr) && !voices.Idle
		&& voices.Queue.Count == queued); // 0x771970
	anim->Draw(nullptr, nullptr); // 0x771980
	Check("anim: draw runs it too", voices.Queue.Count == queued - 1);
	anim->DrawToBackground(0); // 0x7719D0
	Check("anim: so does drawing to the background", voices.Queue.Count == queued - 2);
	RectangleStruct rect{1, 2, 3, 4};
	Check("anim: the rectangle", anim->GetRect(&rect) == &rect); // 0x771990
	Check("anim: done when VoxClass is silent", anim->IsDone()); // 0x7719C0
	anim->Timer.TimeLeft = 50;
	anim->Timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	anim->Pause(); // 0x771900
	Check("anim: paused", anim->Timer.StartTime == -1 && anim->Timer.TimeLeft > 0);
	anim->Resume(); // 0x771950
	Check("anim: resumed", anim->Timer.StartTime != -1 && anim->Timer.TimeLeft > 0);
	anim->SetVisible(true); // 0x7718A0
	Check("anim: shown", anim->Visible);
	voices.Say(0, true, 0);
	voices.Timer.TimeLeft = 40;
	anim->SetVisible(false);
	Check("anim: hidden silences the announcer", !anim->Visible && voices.Queue.Count == 0
		&& voices.Timer.TimeLeft == 0);
	delete anim; // 0x771A30
}

} // namespace

int main()
{
	{
		Voices voices(3); // 0x770270
		TestLoad(voices);
		TestRandom(voices);
		TestSay(voices);
		TestAnim(voices);
		voices.Say(0, true, 0);
	} // 0x770430 with a sound queued
	{
		auto * const list = new DynamicVectorClass<unsigned>;
		list->SetCapacity(4, nullptr);
		list->Items[0] = 1;
		list->Count = 1;
		list->VectorClass<unsigned>::~VectorClass(); // 0x771A00, not through the vtable
		Check("vector: its block freed", list->Items == nullptr && !list->IsAllocated && list->Capacity == 0);
		::operator delete(list);
	}
	if (failures == 0) {
		std::printf("w24w_wdtvoices: ok\n");
	}
	return failures == 0 ? 0 : 1;
}

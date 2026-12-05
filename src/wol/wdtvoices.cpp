// The World Domination Tour selection screen's announcer (wol/
// wdtvoices.h), wave 24w.

#include "wol/wdtvoices.h"

#include <new>

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "ini/iniclass.h"
#include "runtime/randomizer.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "wol/names.h"
#include "wol/wdt.h"

using WorldDominationTour::Voices;

namespace
{

// The timer restarted now with `left` to go, as the bodies do in line. The
// Clock word is not written: the executable stores an uninitialized stack
// word there.
void Restart(CDTimerClass & timer, int left)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = left;
}

// AddItem in line on a list of voice numbers (`Count < Capacity`, or grown
// by CapacityIncrement through SetCapacity, slot 2, when the storage is its
// own or there is none).
void Add_Number(DynamicVectorClass<unsigned> & list, unsigned number)
{
	if (list.Count < list.Capacity
		|| ((list.IsAllocated || list.Capacity == 0) && list.CapacityIncrement > 0
			&& list.SetCapacity(list.Capacity + list.CapacityIncrement, nullptr))) {
		list.Items[list.Count++] = number;
	}
}

// The same for the sound queue: Count one up, then the new slot assigned
// (Wstring::operator= 0x7B4940).
void Add_Sound(DynamicVectorClass<Wstring> & queue, Wstring const & name)
{
	if (queue.Count < queue.Capacity
		|| ((queue.IsAllocated || queue.Capacity == 0) && queue.CapacityIncrement > 0
			&& queue.SetCapacity(queue.Capacity + queue.CapacityIncrement, nullptr))) {
		int const slot = queue.Count++;
		queue.Items[slot] = name;
	}
}

// The list at +0x37C + list * 0x18 (Say, Load_List, Pick_List_Voice): the
// two lists are adjacent members of one type, so `list` indexes them as the
// executable does (a `list` past 1 reads what follows; no caller passes
// one).
DynamicVectorClass<unsigned> & List_Of(Voices & voices, int list)
{
	DynamicVectorClass<unsigned> * numbers = &(&voices.Startup)[list];
	if constexpr (Fixes::Enabled) {
		// FIX WDTVoicesList: the executable reads a `list` other than 0 and 1
		// past the two lists; this takes TerritorySelect.
		numbers = list == 0 ? &voices.Startup : &voices.TerritorySelect;
	}
	return *numbers;
}

// The index Random_Sound picks: 0 for one number, else a draw of the game's
// generator (0x886B88) from 0 to Count - 1.
int Pick(DynamicVectorClass<unsigned> const & numbers)
{
	return numbers.Count == 1 ? 0 : Randomizer::Global.RandomRanged(0, numbers.Count - 1); // 0x65C7E0
}

} // namespace

// gamemd 0x770270 WorldDominationTour::Voices::Voices(int) (?)
Voices::Voices(int side) : Side(side)
{
	// The kinds (0x7B4620, the array constructor 0x4068F0 with 0x7719E0 for
	// the lists, "" assigned 0x7B48D0), the two lists (0x42DC50, the vtable
	// 0x7E37CC, CapacityIncrement 10, Count 0), Idle, Pending, the queue
	// (0x69D7C0, 0x7F12B4, 10, 0) and Stream: the members' initializers.
	Restart(Timer, 0); // +0x3AC, +0x3B4
	Audio::GetDevice(); // 0x407010; the answer is not kept
	Kinds[0].Name = Wstring("OldCycle");  // 0x8491C4; +0x04
	Kinds[1].Name = Wstring("History");   // 0x8491BC; +0x98
	Kinds[2].Name = Wstring("Status");    // 0x8491B4; +0x12C
	Kinds[3].Name = Wstring("Territory"); // 0x8489C0; +0x1C0
	Kinds[4].Name = Wstring("Game");      // 0x8491AC; +0x254
	Kinds[5].Name = Wstring("Evacuate");  // 0x8491A0; +0x2E8
}

// gamemd 0x770430 WorldDominationTour::Voices::~Voices() (?)
Voices::~Voices()
{
	if (Queue.Count > 0) { // +0x3D0
		VoxClass::Stop(true); // 0x7529A0
		Queue.Clear();        // slot 3
	}
	Restart(Timer, 0);
	if (Stream != nullptr) { // +0x3D8
		Stream->Destroy();    // 0x407A90
	}
	// Then the members: Queue's VectorClass destructor in line (the vtable
	// 0x7F1294, the strings and the block freed when owned: 0x40AFD0 with
	// ~Wstring, 0x7C8B3D), TerritorySelect's and Startup's (0x7E37EC, in
	// line), and each kind from the last: its lists (0x40AFD0 with
	// 0x771A00) and its name (0x7B46F0).
}

// gamemd 0x771A00 VectorClass<unsigned int>::~VectorClass() (the copy the voices of the tour destroy their lists with)
// The vtable 0x7E37EC, the block deleted when owned (0x7C8B3D), IsAllocated
// and Capacity cleared: the template's body (runtime/vectorclass.h), called
// for each of a kind's lists by the array destructor 0x40AFD0.
template VectorClass<unsigned int>::~VectorClass();

// gamemd 0x7710B0 WorldDominationTour::Voices::Kind::Load(INIClass &, Wstring &, int, int, Wstring const &) (?)
void Voices::Kind::Load(INIClass & ini, Wstring & section, int side, int outcome, Wstring const & outcomeName)
{
	Wstring key = (WOL::WDT_Side_Code(side) + Name) + outcomeName; // 0x7AF2A0, 0x7B64E0, 0x7B4ED0
	Wstring value;
	{
		Wstring empty(""); // 0x889F64
		ini.ReadString(section, key, empty, value); // 0x528C00
	}
	Read_Numbers(value, Lists[outcome * 2]); // +0x04 + outcome * 0x30
	key += "Emphasis"; // 0x849208; 0x7B4C20
	{
		Wstring empty("");
		ini.ReadString(section, key, empty, value);
	}
	Read_Numbers(value, Lists[outcome * 2 + 1]); // +0x1C + outcome * 0x30
}

// gamemd 0x770550 WorldDominationTour::Voices::Load(INIClass &, Wstring &) (?)
void Voices::Load(INIClass & ini, Wstring & section)
{
	for (Kind & kind : Kinds) {
		kind.Load(ini, section, Side, 0, Wstring("Win"));  // 0x83E188
		kind.Load(ini, section, Side, 1, Wstring("Lose")); // 0x83E180
		kind.Load(ini, section, Side, 2, Wstring("Draw")); // 0x8491E8
	}
	{
		Wstring key = WOL::WDT_Side_Code(Side) + Wstring("Startup"); // 0x8491E0; 0x7B64E0
		Wstring value;
		Wstring empty(""); // 0x889F64
		ini.ReadString(section, key, empty, value); // 0x528C00
		Read_Numbers(value, Startup); // +0x37C
	}
	{
		Wstring key = WOL::WDT_Side_Code(Side) + Wstring("TerritorySelect"); // 0x8491D0
		Wstring value;
		Wstring empty("");
		ini.ReadString(section, key, empty, value);
		Read_Numbers(value, TerritorySelect); // +0x394
	}
}

// gamemd 0x770C10 WorldDominationTour::Voices::Random_Sound(int, DynamicVectorClass<unsigned int> const &, Wstring &) (?)
bool Voices::Random_Sound(int side, DynamicVectorClass<unsigned> const & numbers, Wstring & name)
{
	name.ReleaseBuffer(); // 0x7B5340
	if (numbers.Count < 1) { // +0x10
		return false;
	}
	// WOL::WDT_Channel_Name in line (0x7B6320, "WWD-Soviet" 0x8491FC or
	// "WWD_Allied" 0x8491F0, 0x7B63C0, 0x7B4940); true.
	return WOL::WDT_Channel_Name(side, static_cast<int>(numbers.Items[Pick(numbers)]), name);
}

// gamemd 0x7712C0 WorldDominationTour::Voices::Say(int, int, bool, bool, int) (?)
void Voices::Say(int kind, int outcome, bool emphasis, bool counted, int delay)
{
	Cut_Queue();
	Wstring name;
	DynamicVectorClass<unsigned> & voices = Kinds[kind].Lists[outcome * 2]; // +0x08 + kind * 0x94 + outcome * 0x30
	if (!Random_Sound(Side, voices, name)) { // 0x770C10
		return;
	}
	if (!VoxClass::IsBusy()) { // 0x7529E0
		Restart(Timer, delay);
	}
	Add_Sound(Queue, name);
	if (counted) {
		++Pending;
	}
	if (!emphasis) {
		return;
	}
	name.ReleaseBuffer(); // 0x7B5340
	DynamicVectorClass<unsigned> & stress = Kinds[kind].Lists[outcome * 2 + 1];
	if (stress.Count <= 0) {
		return;
	}
	if (!WOL::WDT_Channel_Name(Side, static_cast<int>(stress.Items[Pick(stress)]), name)) { // 0x770CE0
		return;
	}
	Add_Sound(Queue, name);
	if (counted) {
		++Pending;
	}
}

// gamemd 0x7714B0 WorldDominationTour::Voices::Say(int, bool, int) (?)
void Voices::Say(int list, bool counted, int delay)
{
	Cut_Queue();
	Wstring name;
	name.ReleaseBuffer(); // 0x7B5340
	DynamicVectorClass<unsigned> * const numbers = &List_Of(*this, list); // +0x37C + list * 0x18 (see FIX WDTVoicesList)
	if (numbers->Count <= 0) {
		return;
	}
	if (!WOL::WDT_Channel_Name(Side, static_cast<int>(numbers->Items[Pick(*numbers)]), name)) { // 0x770CE0
		return;
	}
	if (!VoxClass::IsBusy()) {
		Restart(Timer, delay);
	}
	Add_Sound(Queue, name);
	if (counted) {
		++Pending;
	}
}

// gamemd 0x771620 WorldDominationTour::Voices::Update() (?)
void Voices::Update()
{
	if (Timer.GetSystemTimeLeft() != 0) { // in line: +0x3AC, +0x3B4
		return;
	}
	if (Queue.Count <= 0 || VoxClass::IsBusy()) { // +0x3D0; 0x7529E0
		return;
	}
	if (!Idle) { // +0x3B8
		if (Queue.Count > 0) {
			--Queue.Count;
			for (int i = 0; i < Queue.Count; ++i) {
				Queue.Items[i] = Queue.Items[i + 1]; // 0x7B4940
			}
		}
		if (Pending > 0) {
			--Pending;
		}
	}
	if (Queue.Count > 0) {
		VoxClass::PlayIndex(VoxClass::FindIndex(Queue.Items[0].PeekBuffer()), -1, -1); // 0x7B5400, 0x753250, 0x752480
		Idle = false;
		return;
	}
	Pending = 0;
	Idle = true;
}

// gamemd 0x7717F0 WorldDominationTour::Voices::Is_Busy() const (?)
bool Voices::Is_Busy() const
{
	return VoxClass::IsBusy(); // jmp 0x7529E0
}

// gamemd 0x771800 WorldDominationTour::Voices::Make_Anim() (?)
Voices::Anim * Voices::Make_Anim()
{
	return new (std::nothrow) Anim(this); // 0x7C8E17, 0x20 bytes; the constructor in line
}

// gamemd 0x771850 WorldDominationTour::Voices::Anim::Anim(WorldDominationTour::Voices *) (?)
Voices::Anim::Anim(Voices * owner)
{
	X = 0;
	Y = 0;
	Visible = false;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Owner = owner; // +0x1C
}

// gamemd 0x771890 WorldDominationTour::Voices::Anim::~Anim()
// gamemd 0x771A30 WorldDominationTour::Voices::Anim::~Anim() (deleting)
Voices::Anim::~Anim()
{
	// The vtable store (0x7F7354), then MSAnim's destructor (0x5CB6C0).
}

// gamemd 0x7718A0 WorldDominationTour::Voices::Anim::SetVisible(bool)
void Voices::Anim::SetVisible(bool visible)
{
	Visible = visible; // +0x0C
	if (visible) {
		return;
	}
	if (Owner->Queue.Count > 0) { // +0x1C, +0x3D0
		VoxClass::Stop(true);   // 0x7529A0
		Owner->Queue.Clear();   // slot 3
	}
	Restart(Owner->Timer, 0);
}

// gamemd 0x771900 WorldDominationTour::Voices::Anim::Pause()
void Voices::Anim::Pause()
{
	MSAnim::Pause(); // the same code as 0x5CEAD0
}

// gamemd 0x771950 WorldDominationTour::Voices::Anim::Resume()
void Voices::Anim::Resume()
{
	MSAnim::Resume(); // the same code as 0x5CEB20
}

// gamemd 0x771970 WorldDominationTour::Voices::Anim::Update(Surface *, RectangleStruct *)
bool Voices::Anim::Update(Surface * surface, RectangleStruct * dirty)
{
	(void)surface;
	(void)dirty;
	Owner->Update(); // 0x771620
	return false;
}

// gamemd 0x771980 WorldDominationTour::Voices::Anim::Draw(Surface *, RectangleStruct const *)
void Voices::Anim::Draw(Surface * surface, RectangleStruct const * clip)
{
	(void)surface;
	(void)clip;
	Owner->Update();
}

// gamemd 0x771990 WorldDominationTour::Voices::Anim::GetRect(RectangleStruct *)
RectangleStruct * Voices::Anim::GetRect(RectangleStruct * result)
{
	*result = RectangleStruct{0, 0, 0, 0};
	return result;
}

// gamemd 0x7719C0 WorldDominationTour::Voices::Anim::IsDone()
bool Voices::Anim::IsDone()
{
	return !VoxClass::IsBusy(); // 0x7529E0
}

// gamemd 0x7719D0 WorldDominationTour::Voices::Anim::DrawToBackground(int)
void Voices::Anim::DrawToBackground(int unused)
{
	(void)unused;
	Owner->Update();
}

// gamemd 0x770E10 WorldDominationTour::Voices::Kind::Kind() (?)
Voices::Kind::Kind()
{
	// Name made empty (0x7B4620); the six lists (the vtable 0x7E37EC, then
	// 0x7E37CC, CapacityIncrement 10, Count 0): the members' initializers.
	Name = ""; // 0x889F64; 0x7B48D0
}

// gamemd 0x7719E0 WorldDominationTour::Voices::Kind::Make_List(void *) (?)
void Voices::Kind::Make_List(void * storage)
{
	new (storage) DynamicVectorClass<unsigned>(); // the vtable 0x7E37CC, the five words; EAX 0
}

// gamemd 0x770E70 WorldDominationTour::Voices::Kind::Load(INIClass &, Wstring &, int) (?)
void Voices::Kind::Load(INIClass & ini, Wstring & section, int side)
{
	Load(ini, section, side, 0, Wstring("Win"));  // 0x83E188; 0x7710B0
	Load(ini, section, side, 1, Wstring("Lose")); // 0x83E180
	Load(ini, section, side, 2, Wstring("Draw")); // 0x8491E8
}

// gamemd 0x770F10 WorldDominationTour::Voices::Kind::Pick_Voice(int, int, Wstring &) (?)
bool Voices::Kind::Pick_Voice(int side, int outcome, Wstring & name)
{
	return Random_Sound(side, Lists[outcome * 2], name); // +0x04 + outcome * 0x30; 0x770C10's body in line
}

// gamemd 0x770FE0 WorldDominationTour::Voices::Kind::Pick_Emphasis(int, int, Wstring &) (?)
// gamemd 0x771010 WorldDominationTour::Voices::Kind::Pick_Emphasis(int, int, Wstring &) (?) (no function starts there: part of 0x770FE0)
bool Voices::Kind::Pick_Emphasis(int side, int outcome, Wstring & name)
{
	// 0x771010 on: the index 0 of a single number (`xor eax, eax`), then
	// the name made.
	return Random_Sound(side, Lists[outcome * 2 + 1], name); // +0x1C + outcome * 0x30
}

// gamemd 0x770850 WorldDominationTour::Voices::Load_List(INIClass &, Wstring &, int, Wstring const &) (?)
void Voices::Load_List(INIClass & ini, Wstring & section, int list, Wstring const & name)
{
	Wstring key = WOL::WDT_Side_Code(Side) + name; // 0x7AF2A0, 0x7B64E0
	Wstring value; // 0x7B4620
	{
		Wstring empty(""); // 0x889F64
		ini.ReadString(section, key, empty, value); // 0x528C00
	}
	Read_Numbers(value, List_Of(*this, list)); // in line (see FIX WDTVoicesList)
}

// gamemd 0x770970 WorldDominationTour::Voices::Pick_Voice(int, int, Wstring &) (?)
bool Voices::Pick_Voice(int kind, int outcome, Wstring & name)
{
	return Random_Sound(Side, Kinds[kind].Lists[outcome * 2], name); // +0x08 + kind * 0x94 + outcome * 0x30
}

// gamemd 0x770A50 WorldDominationTour::Voices::Pick_Emphasis(int, int, Wstring &) (?)
bool Voices::Pick_Emphasis(int kind, int outcome, Wstring & name)
{
	return Random_Sound(Side, Kinds[kind].Lists[outcome * 2 + 1], name); // +0x20 + kind * 0x94 + outcome * 0x30
}

// gamemd 0x770B30 WorldDominationTour::Voices::Pick_List_Voice(int, Wstring &) (?)
bool Voices::Pick_List_Voice(int list, Wstring & name)
{
	return Random_Sound(Side, List_Of(*this, list), name); // +0x37C + list * 0x18 (see FIX WDTVoicesList)
}

// gamemd 0x770D70 WorldDominationTour::Voices::Read_Numbers(Wstring const &, DynamicVectorClass<unsigned int> &) (?)
void Voices::Read_Numbers(Wstring const & value, DynamicVectorClass<unsigned> & list)
{
	list.Clear(); // slot 3
	Wstring token; // 0x7B4620
	for (int at = value.GetToken(0, ",", token); at != -1; at = value.GetToken(at, ",", token)) { // 0x7B5F10, 0x817F70
		Add_Number(list, static_cast<unsigned>(token.ToInteger())); // 0x7B6280
	}
}

// gamemd 0x770E60 WorldDominationTour::Voices::Assign(Wstring &, Wstring const &) (?)
Wstring & Voices::Assign(Wstring & target, Wstring const & source)
{
	return target = source; // 0x7B4940
}

// gamemd 0x771710 WorldDominationTour::Voices::Cut_Queue() (?)
void Voices::Cut_Queue()
{
	int index = Queue.Count; // +0x3D0
	while (Pending < index) { // +0x3BC
		--index;
		if (index < Queue.Count) {
			--Queue.Count;
			for (int i = index; i < Queue.Count; ++i) {
				Queue.Items[i] = Queue.Items[i + 1]; // 0x7B4940
			}
		}
	}
	if (Pending == 0) {
		Idle = true; // +0x3B8
	}
}

// gamemd 0x7717A0 WorldDominationTour::Voices::Silence() (?)
void Voices::Silence()
{
	if (Queue.Count > 0) { // +0x3D0
		VoxClass::Stop(true); // 0x7529A0
		Queue.Clear();        // slot 3
	}
	Restart(Timer, 0); // 0x6C8C40; +0x3AC, the Clock word not written
}

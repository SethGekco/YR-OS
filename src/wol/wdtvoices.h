#pragma once

// The World Domination Tour selection screen's announcer (wave 24w): the
// voice lists read from the tour's INI and the queue of sounds it speaks
// through VoxClass. The RTTI names are the executable's (ledger/
// vtables.tsv); the member names are chosen by behavior where marked (?).

#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"
#include "shell/msanim.h"

class AudioStream;
class INIClass;

namespace WorldDominationTour
{

// (?) The tour screen's announcer (the executable's
// WorldDominationTour::Voices, no vtable, 0x3DC bytes; the selection screen
// holds one at +0x58). Its kinds of announcement each have, per outcome
// (Win, Lose, Draw), a list of voice numbers and a list of emphasis voice
// numbers; a voice number n of side 3 is the sound "WWD-Soviet" + n in two
// digits, of any other side "WWD_Allied" + n (WOL::WDT_Channel_Name). The
// sounds to say wait in Queue; Update speaks them in turn. Named by
// behavior.
class Voices
{
public:
	// (?) One kind of announcement (0x94 bytes): its key word and six lists
	// of voice numbers (DynamicVectorClass<unsigned int>, vtable 0x7E37CC,
	// made by 0x7719E0 through the array constructor 0x4068F0): per outcome
	// the voices, then the emphasis voices. Named by behavior.
	struct Kind
	{
		// The name made empty (Wstring() then "" assigned; 0x770E10, in
		// line in 0x770270), the lists empty (CapacityIncrement 10).
		Kind();

		// (?) The element constructor of a kind's lists (0x7719E0) the
		// array constructor 0x4068F0 runs in the voices' constructor: an
		// empty DynamicVectorClass<unsigned> made in `storage` (Items null,
		// Capacity 0, initialized, not owned, Count 0, CapacityIncrement
		// 10). The executable answers 0. C++ makes the lists by itself, so
		// nothing converted calls it. Named by behavior.
		static void Make_List(void * storage);

		// (?) The lists of all three outcomes read (0x770E70; no caller):
		// Load for "Win", "Lose" and "Draw" (outcomes 0, 1, 2), as
		// Voices::Load does in line. Named by behavior.
		void Load(INIClass & ini, Wstring & section, int side);

		// (?) A random sound of outcome `outcome`'s voices (0x770F10) or
		// emphasis voices (0x770FE0, its tail cut off at 0x771010) for
		// `side`: Random_Sound's body in line. No caller. Named by
		// behavior.
		bool Pick_Voice(int side, int outcome, Wstring & name);
		bool Pick_Emphasis(int side, int outcome, Wstring & name);

		// (?) The lists of outcome `outcome` read from `ini` (0x7710B0): the
		// key WOL::WDT_Side_Code(side) + Name + `outcomeName` ("Win", "Lose"
		// or "Draw"), its value in `section` (default "") split at commas,
		// each token's number (Wstring::ToInteger) added to the voices
		// (cleared first, slot 3; in line, as AddItem: grown by
		// CapacityIncrement through SetCapacity when full); then the same
		// for the key + "Emphasis" into the emphasis voices. Named by
		// behavior.
		void Load(INIClass & ini, Wstring & section, int side, int outcome, Wstring const & outcomeName);

		Wstring Name;                           // +0x00
		DynamicVectorClass<unsigned> Lists[6];  // +0x04  [outcome * 2] voices, [outcome * 2 + 1] emphasis
	};

	// (?) The announcer's animation on the screen's engine (RTTI
	// WorldDominationTour::Voices::Anim, vtable 0x7F7354, 0x20 bytes): it
	// draws nothing; its steps run the announcer (Update). Named by
	// behavior.
	class Anim : public MSAnim
	{
	public:
		// (?) The animation of `owner` (0x771850): X and Y 0, hidden, the
		// timer started now with no time left (its Clock word not
		// written), Owner. Named by behavior.
		explicit Anim(Voices * owner);

		// Slot 0 (0x771A30, deleting): the vtable store and MSAnim's
		// destructor (0x5CB6C0).
		~Anim() override;

		// Slot 1 (0x7718A0): Visible; hiding it silences the announcer:
		// when something waits in the owner's Queue, VoxClass::Stop(true)
		// and the queue cleared (slot 3), then the owner's timer started now
		// with no time left (its Clock word not written: the executable
		// stores an uninitialized stack word there).
		void SetVisible(bool visible) override;

		// Slot 2 (0x771900): MSAnim's Pause again (the timer stopped with
		// the time it had left, 0 when it had run out).
		void Pause() override;

		// Slot 3 (0x771950): MSAnim's Resume again (a stopped timer started
		// now; its time left kept).
		void Resume() override;

		// Slot 4 (0x771970): the owner's Update; false (never done).
		// `dirty` is not written.
		bool Update(Surface * surface, RectangleStruct * dirty) override;

		// Slot 5 (0x771980): the owner's Update; nothing drawn.
		void Draw(Surface * surface, RectangleStruct const * clip) override;

		// Slot 6 (0x771990): `result` answered. Modelling: the executable
		// copies four uninitialized stack words into it, whatever the stack
		// held; here zeros.
		RectangleStruct * GetRect(RectangleStruct * result) override;

		// Slot 7 (0x7719C0): whether the announcer is silent (VoxClass::
		// IsBusy false).
		bool IsDone() override;

		// Slot 8 (0x7719D0): the owner's Update.
		void DrawToBackground(int unused) override;

		Voices * Owner = nullptr; // +0x1C
	};

	// (?) The announcer of side `side` (0x770270): Side, the six kinds
	// (their names "OldCycle", "History", "Status", "Territory", "Game"
	// and "Evacuate", assigned after), the Startup and TerritorySelect
	// voices (CapacityIncrement 10), the timer started now with no time
	// left, Idle set, nothing pending, an empty Queue, no Stream; the
	// sound device asked for (Audio::GetDevice, its answer not kept).
	// Named by behavior.
	explicit Voices(int side);

	// (?) The destructor (0x770430): when something waits in Queue,
	// VoxClass::Stop(true) and Queue cleared (slot 3); the timer started
	// now with no time left (its Clock word not written); Stream destroyed
	// (AudioStream::Destroy) when there is one; then the members (Queue's
	// strings, the two lists, each kind's lists and name, last to first).
	~Voices();

	Voices(Voices const &) = delete;
	Voices & operator=(Voices const &) = delete;

	// (?) The voices read from `ini`'s section `section` (0x770550): each
	// kind's lists for "Win", "Lose" and "Draw" (Kind::Load), then
	// Startup from the key WDT_Side_Code(Side) + "Startup" and
	// TerritorySelect from WDT_Side_Code(Side) + "TerritorySelect" (each
	// cleared first, slot 3; the value, default "", split at commas, each
	// token's number added in line as AddItem). Named by behavior.
	void Load(INIClass & ini, Wstring & section);

	// (?) A sound of `numbers` picked at random (0x770C10; a __fastcall:
	// `side` ECX, `numbers` EDX, `name` on the stack): `name` emptied
	// (Wstring::ReleaseBuffer); false without numbers; else the number at
	// index 0 for one number, Randomizer::Global.RandomRanged(0, Count - 1)
	// for more, and `name` its sound ("WWD-Soviet" for side 3, else
	// "WWD_Allied", then the number in two digits; WOL::WDT_Channel_Name's
	// text, in line). True. Named by behavior.
	static bool Random_Sound(int side, DynamicVectorClass<unsigned> const & numbers, Wstring & name);

	// (?) An announcement of kind `kind` for outcome `outcome` queued
	// (0x7712C0): Queue cut to its first Pending sounds (each removed from
	// the end as DeleteItem does in line; Idle set when Pending is 0); a
	// random sound of the kind's voices (Random_Sound): when there is one,
	// the timer restarted with `delay` (its Clock word not written) unless
	// VoxClass::IsBusy, the sound added to Queue (in line, as AddItem),
	// Pending one up when `counted`; then with `emphasis` a random sound of
	// the emphasis voices (in line as Random_Sound, through
	// WOL::WDT_Channel_Name) added the same way (no timer). Named by
	// behavior.
	void Say(int kind, int outcome, bool emphasis, bool counted, int delay);

	// (?) The same for the Startup (`list` 0) or TerritorySelect (1)
	// voices (0x7714B0; Random_Sound in line). Named by behavior.
	void Say(int list, bool counted, int delay);

	// (?) The announcer's step (0x771620): nothing while the timer runs
	// (its time left not used up); then, when Queue holds sounds and
	// VoxClass is not busy: unless Idle the sound just said is taken from
	// the front (the later ones moved down, Wstring assignment; the last
	// slot keeps its string) and Pending one down (when above 0); with a
	// sound left the first one is spoken (VoxClass::PlayIndex of
	// VoxClass::FindIndex of its text, type and priority -1) and Idle
	// cleared, else Pending 0 and Idle set. Named by behavior.
	void Update();

	// Wave 26 (w26b11): pieces the executable also has out of line, none
	// of them called but Read_Numbers and Cut_Queue (their bodies are in
	// line in Load, Kind::Load and Say). Named by behavior.

	// (?) List `list` (0 Startup, 1 TerritorySelect) read from the key
	// WDT_Side_Code(Side) + `name` (0x770850): as Load reads each, the
	// list at +0x37C + list * 0x18 (no bound: see FIX WDTVoicesList).
	void Load_List(INIClass & ini, Wstring & section, int list, Wstring const & name);

	// (?) A random sound for Side of kind `kind`'s outcome `outcome`
	// voices (0x770970) or emphasis voices (0x770A50), or of list `list`
	// (0x770B30; no bound: see FIX WDTVoicesList): Random_Sound's body in
	// line.
	bool Pick_Voice(int kind, int outcome, Wstring & name);
	bool Pick_Emphasis(int kind, int outcome, Wstring & name);
	bool Pick_List_Voice(int list, Wstring & name);

	// (?) `list` cleared (slot 3) and the numbers of `value` split at
	// commas (Wstring::GetToken with ",", each token's ToInteger) added to
	// it (in line, as AddItem): 0x770D70, a __fastcall (`value` ECX, `list`
	// EDX).
	static void Read_Numbers(Wstring const & value, DynamicVectorClass<unsigned> & list);

	// (?) `target` assigned `source` (0x770E60: Wstring::operator= with
	// `target` in ECX, `ret 4`); answers `target`.
	static Wstring & Assign(Wstring & target, Wstring const & source);

	// (?) Queue cut to its first Pending sounds, each removed from the end
	// as DeleteItem does (the later ones moved down, none are), Idle set
	// when Pending is 0 (0x771710).
	void Cut_Queue();

	// (?) The announcer silenced (0x7717A0): when something waits in
	// Queue, VoxClass::Stop(true) and Queue cleared (slot 3); the timer
	// started now with no time left (its Clock word not written).
	void Silence();

	// (?) Whether the announcer is still speaking (0x7717F0, a jump to
	// VoxClass::IsBusy 0x7529E0; `this` not read). Named by behavior.
	bool Is_Busy() const;

	// (?) A new Anim of this announcer (0x771800; 0x20 bytes, operator
	// new, its constructor in line); null when it fails. Named by
	// behavior.
	Anim * Make_Anim();

	// (?) The side the voices are of (WOL::WDT_Side_Code; 3 the Soviet
	// one).
	int Side = 0;                                   // +0x00
	Kind Kinds[6];                                  // +0x04
	// (?) The voices of the screen's opening (Say(0, ...)).
	DynamicVectorClass<unsigned> Startup;           // +0x37C  vtable 0x7E37CC
	// (?) The voices of a territory picked (Say(1, ...)).
	DynamicVectorClass<unsigned> TerritorySelect;   // +0x394
	// (?) The wait before the next sound (SystemTimer).
	CDTimerClass Timer;                             // +0x3AC  StartTime, Clock +0x3B0, TimeLeft +0x3B4
	// (?) Set when the sound at Queue's front was not spoken yet.
	bool Idle = true;                               // +0x3B8
	// (?) How many queued sounds stay when the next is queued.
	int Pending = 0;                                // +0x3BC
	// (?) The sounds to say, the first one being said.
	DynamicVectorClass<Wstring> Queue;              // +0x3C0  vtable 0x7F12B4; Count +0x3D0
	// (?) A stream the destructor destroys (nothing converted sets it).
	AudioStream * Stream = nullptr;                 // +0x3D8
};

} // namespace WorldDominationTour

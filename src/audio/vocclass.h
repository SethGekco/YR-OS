#pragma once

#include "audio/audiocontroller.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

struct IStream;
class INIClass;

// (?) A sound playing at a place that the game keeps up with the view
// (VocClass::PlayAtPos makes one, UpdateTracked revisits them), 0x34 bytes
// out of a pool: the sound system's list node, the handle on the event,
// where it plays, the flags the caller gave and a pause count. Named by
// behavior; YRpp does not declare it.
struct VocTrackedSound : AudioListNode // +0x00
{
	AudioController Controller; // +0x0C
	CoordStruct Coords{};       // +0x20
	unsigned Flags = 0;         // +0x2C  what PlayAtPos was given (EndTrackedAt tests a mask against it)
	int PauseCount = 0;         // +0x30  UpdateTracked passes a paused sound over

	// (?) PauseAllTracked's step for one sound (there in line): PauseCount
	// up, and the handle's event (when it still has one) paused. No
	// caller. Named by behavior.
	void Pause();

	// (?) ResumeAllTracked's step (there in line): for a paused sound,
	// PauseCount down (kept at 0 or more) and the handle's event resumed.
	// No caller. Named by behavior.
	void Resume();
};

// A sound effect of sound(md).ini as the game keeps it: four bytes, a
// pointer to the sound system's description of the sound (AudioEventClassTag
// in audio/audiocontroller.h). The layout YRpp's VocClass.h gives under
// this name (Control, Type, Volume, Range, ...) is that description's:
// the executable reaches it through the pointer here
// (`VocClass::Array[n]->EventClass`), and the INI reader (0x7510D0) asks
// operator new for 4 bytes per sound. No vtable.
class VocClass
{
public:
	// Lists the new sound in `Array` (when the vector takes it), then
	// finds or makes the description named `name`
	// (AudioEventClassTag::FindOrCreate: null while the sound system is
	// not started).
	explicit VocClass(char const * name);

	// (?) Takes the sound out of `Array` (the first entry that is it);
	// EventClass is left. DeleteAll has it in line. Named by behavior.
	~VocClass();

	// (?) Whether the sound has a description (EventClass). No caller.
	// Named by behavior.
	bool HasEventClass() const;

	// (?) The description's name, "Invalid Voc" without one. No caller.
	// Named by behavior.
	char const * GetName() const;

	// (?) Gives `controller` the description of the sound at `index` and
	// no event (AudioController::SetEvent); nothing for an index outside
	// `Array`. A __fastcall (`controller` in ECX, `index` in EDX). No
	// caller. Named by behavior.
	static void BindController(AudioController * controller, int index);

	// The index of the sound named `name` (compared without case) in
	// `Array`, -1 when there is none or `name` is null. A sound without a
	// description goes by the name "Invalid Voc", and every description
	// by "no events" while the sound system is not started.
	static int FindIndex(char const * name);

	// Plays sound `index` at `volume` (0.0 .. 1.0, times 0x4000 and
	// truncated; anything that is not below 0x4000 as an unsigned number,
	// a negative volume included, is full volume) and `panning` (0 left,
	// 0x2000 centre, 0x4000 right), wherever the view is. With a
	// `controller`: an event it still holds is reused when it plays this
	// same sound and stopped otherwise, and the controller then takes the
	// event that plays (or none) and the sound's description. Nothing
	// happens, and null is answered, while VoicesEnabled is off; an index
	// outside `Array` plays nothing but still stops and resets the
	// controller. Answers the event (YRpp declares void; the executable
	// leaves it in EAX).
	static AudioEventTag * PlayGlobal(int index, int panning, float volume, AudioController * controller = nullptr);

	// Plays sound `index` at `coords`: volume and panning come from
	// VolumeAt. A sound that cannot be heard there (volume 0) is not
	// started, and stopped when the controller still held it. Otherwise
	// as PlayGlobal.
	static AudioEventTag * PlayAt(int index, CoordStruct const & coords, AudioController * controller = nullptr);

	// (?) How loud (0.0 .. 1.0) a sound of description `type` at `coords`
	// is for the view, and its panning in `*panning` (0 .. 0x4000,
	// 0x2000 at the middle of the view; left at 0 when the answer is 0).
	// Named by behavior. A Shroud type is silent on the cell 0,0 and on a
	// cell that is neither mapped nor unfogged. The position is put on
	// the screen (TacticalClass::CoordsToClient) and its distance from
	// the middle of the battlefield view taken per axis, truncated; a
	// type that is not Local has half the view's width and height taken
	// off, so the whole view is distance 0. With the vertical distance
	// doubled, both must be below the type's Range times 60 pixels: the
	// volume falls linearly from 1 at distance 0 to 0 at that range. A
	// Global type is no quieter than its MinVolume; anything below 0.05
	// is silence. The panning is the horizontal offset, held to one view
	// width either side, times 0x2000 over that width, plus 0x2000.
	static float VolumeAt(CoordStruct const & coords, int * panning, AudioEventClassTag * type);

	// Plays sound `index` at `coords` as PlayAt does and keeps track of it
	// (YRpp declares this address as VoxClass::PlayAtPos and
	// VocClass::PlayAtPos; it is the sound effects' own): a
	// VocTrackedSound from TrackedPool takes the position and `flags`,
	// joins the end of TrackedList and holds the event, and TrackedCount
	// (and its peak) go up. Null, with nothing played, for a negative
	// index or when the pool has no block left. Answers PlayAt's event.
	static AudioEventTag * PlayAtPos(int index, CoordStruct const & coords, unsigned flags);

	// (?) Brings the sound `controller` holds up to date with the view,
	// for a sound playing at `coords` (which arrives in ECX, the handle in
	// EDX): null for no handle. Volume and panning come from VolumeAt for
	// the handle's sound. When it can be heard, the handle's event takes
	// them; a handle without an event gets a new one (marked with flag 8)
	// only for a sound that loops until it is ended, and only while
	// VoicesEnabled. When it cannot be heard, the event is stopped. The
	// handle then takes the event (or none) and keeps its sound. Answers
	// the event. Named by behavior.
	static AudioEventTag * UpdateAt(CoordStruct const & coords, AudioController * controller);

	// (?) Revisits every tracked sound: one that is not paused is brought
	// up to date (UpdateAt); one whose handle then holds no event leaves
	// the list and goes back to the pool, unless its sound loops until it
	// is ended (such a sound waits to be heard again). Named by behavior.
	static void UpdateTracked();

	// (?) Ends (AudioController::End: lets it fade) every tracked sound at
	// exactly `coords` whose flags share a bit with `mask`. The sounds
	// stay in the list until UpdateTracked finds them without an event.
	// Named by behavior.
	static void EndTrackedAt(CoordStruct const & coords, unsigned mask);

	// (?) Stops every tracked sound at once and gives all of them back to
	// the pool. Named by behavior.
	static void StopAllTracked();

	// (?) One more pause for every tracked sound (and for its event, when
	// the handle still holds one), and one less (never below none; only
	// sounds that are paused). Named by behavior.
	static void PauseAllTracked();
	static void ResumeAllTracked();

	// (?) Deletes every sound of `Array` and empties it, then stops and
	// returns every tracked sound and frees TrackedPool. Named by
	// behavior. A null entry at the front of the array, which the
	// executable would look at forever, ends the first part here.
	static void DeleteAll();

	// (?) The sound named `name` (compared without case, like FindIndex),
	// null for none, for a null name and for the name "<none>". Named by
	// behavior.
	static VocClass * Find(char const * name);

	// (?) The name of sound `index`: its description's (or "Invalid Voc"
	// without one); "<none>" for an index outside `Array`. Named by
	// behavior.
	static char const * GetName(int index);

	// (?) The index of `voc` in `Array`, -1 when it is not there. Named
	// by behavior.
	static int IndexOf(VocClass const * voc);

	// (?) Sets VoicesEnabled. Named by behavior.
	static void SetVoicesEnabled(bool enabled);

	// (?) Writes the tracked sounds to `stream` for a saved game: their
	// number, then for each one 16 bytes: the index in `Array` of the
	// sound its handle holds (found by name as FindIndex does; -1 for a
	// handle without a sound or a name that is not there) and the three
	// coordinates. Answers the HRESULT of the last write made; a failed
	// write ends the writing. Named by behavior.
	static long SaveTracked(IStream * stream);

	// (?) The tracked sounds back from a saved game (Game::Load_All calls
	// it; a __fastcall static, the stream in ECX): every tracked sound
	// stopped and returned (StopAllTracked's loop, inline) and the sound
	// effects halted (Audio::StopEffects); then the count and the 16-byte
	// records SaveTracked wrote. A record is played again only when its
	// index names a sound of `Array` with a description that loops forever:
	// tracked anew at its coordinates (flags 0, not paused) and played
	// there (PlayAt, the answer dropped). A failed read ends the reading
	// with its HRESULT; otherwise the answer is the last read's. Named by
	// behavior.
	static long LoadTracked(IStream * stream);

	// The tracked sounds (the ring head at 0xB1D320; the sound system's
	// start makes it a head), the pool their blocks come out of (0xB1D3A4,
	// made by the reader of sound(md).ini, ReadSoundList), how many
	// there are (0xB1D3A8) and the most there ever were (0xB1D3AC).
	static AudioListNode TrackedList;
	static AudioPoolTag * TrackedPool;
	static int TrackedCount;

	// (?) Reads sound(md).ini (the INI arrives in ECX). The tracked
	// sounds start afresh: the ring a head, a new pool of 200 blocks of
	// 0x3C bytes (the old one is not given back, as in the executable),
	// none counted. [Defaults], when the INI has it, sets the defaults
	// below: Volume and MinVolume (ReadDouble, stored as floats), Priority
	// (ParsePriority over "NORMAL"), Control (when it names anything: 0
	// with each keyword or-ed in), Type (likewise from 0x20), Limit and
	// Range. Then every key of [SoundList] whose value is not empty (read
	// into 32 bytes) names a sound: the one of `Array` with that name, or
	// a new one (the VocClass constructor, in line), reads its own section
	// (ReadINI). Named by behavior.
	static void ReadSoundList(INIClass * ini);

	// (?) Reads the sound's own section, the description's name: false,
	// with nothing read, without a description or a section of that name.
	// Sounds (each name split on space, tab and newline, AddSample);
	// Volume (default DefaultVolume) times 0.01, cut to 0 .. 1, times
	// 0x4000 and truncated; VShift (0); MinVolume (default
	// DefaultMinVolume) times 0.01 as a float, 1 above 1 and 0 at 0 or
	// below; Priority (ParsePriority over DefaultPriority, "NORMAL" by
	// default); Attack and Decay (0); Control (DefaultControl when it names
	// nothing, else 0 with each keyword or-ed in, ParseControl); Type
	// (likewise DefaultType, else 0x20 with ParseType); Limit
	// (DefaultLimit); Loop (0); Range (DefaultRange); Delay and FShift
	// (each one or two numbers, atoi; the second defaults to the first,
	// both 0 for none) into SetDelay and SetFDelta. The INI's section
	// cache is reset first (INIClass::Reset). Named by behavior.
	bool ReadINI(INIClass & ini);

	// The defaults [Defaults] sets (ReadSoundList) and ReadINI falls back
	// on.
	static int DefaultPriority;      // 0x8464B0
	static float DefaultVolume;      // 0x8464B4  in percent
	static float DefaultMinVolume;   // 0x8464B8  in percent
	static unsigned DefaultType;     // 0x8464BC
	static int DefaultRange;         // 0x8464C0
	static int DefaultLimit;         // 0x8464C4
	static unsigned DefaultControl;  // 0xB1D3B0
	static int TrackedPeak;

	// Every sound (YRpp VocClass::Array, 0xB1D378): the generated
	// VocClass_Array of game/initialvalues.h.
	static DynamicVectorClass<VocClass *> & Array; // 0xB1D378

	// Whether sound effects play at all (YRpp, 0x8464AC); starts true.
	static bool VoicesEnabled;

	AudioEventClassTag * EventClass = nullptr; // +0x00
};

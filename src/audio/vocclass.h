#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

struct AudioController;
struct AudioEventClassTag;
struct AudioEventTag;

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

	// Every sound (YRpp VocClass::Array, 0xB1D378): the generated
	// VocClass_Array of game/initialvalues.h.
	static DynamicVectorClass<VocClass *> & Array;

	// Whether sound effects play at all (YRpp, 0x8464AC); starts true.
	static bool VoicesEnabled;

	AudioEventClassTag * EventClass = nullptr; // +0x00
};

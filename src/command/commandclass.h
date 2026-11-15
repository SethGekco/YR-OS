#pragma once

#include "core/basicstructures.h"
#include "runtime/indexclass.h"
#include "runtime/vectorclass.h"

// A keyboard command (YRpp CommandClass.h; vtable 0x7EBE3C, 9 slots, no
// fields): the hot keys the options dialog lists and Game::KeyboardProcess
// runs. Every command class (StopCommandClass and the others at
// 0x535xxx-0x538xxx) derives from it. Wave 17b, middle range.
class CommandClass
{
public:
	CommandClass() = default;

	// Slot 0, the deleting destructor (0x535D00): the vtable set back to
	// this class's; nothing else.
	virtual ~CommandClass();

	// Slot 1: the command's INI name (null here; the executable's entry is
	// the shared "answer 0" stub 0x4C9150).
	virtual char const * GetName() const;

	// Slot 2 (0x535CF0): the name shown, here whatever GetUIDescription
	// (slot 4) answers (a jump through the vtable).
	virtual WideChar const * GetUIName() const;

	// Slots 3 and 4: the category and the description shown (null here,
	// the shared stub 0x4C9150).
	virtual WideChar const * GetUICategory() const;
	virtual WideChar const * GetUIDescription() const;

	// Slot 5 (0x535BD0; YRpp PreventCombinationOverride): false. When true
	// for the key with its modifiers stripped, KeyboardProcess runs this
	// command and does not look for one bound to the key with them.
	virtual bool PreventCombinationOverride(unsigned key) const;

	// Slot 6 (0x535BE0; YRpp ExtraTriggerCondition): true for a key going
	// down (bit 0x800, the release, clear); Execute runs only then.
	virtual bool ExtraTriggerCondition(unsigned key) const;

	// Slot 7 (0x535BF0; YRpp CheckLoop55E020): false. When true,
	// KeyboardProcess swallows up to ten repeats of the same key waiting
	// in the input queue.
	virtual bool CheckLoop55E020(unsigned key) const;

	// Slot 8: the command's action (nothing here, the shared stub
	// 0x4C9150).
	virtual void Execute(unsigned key) const;

	// Every command (YRpp CommandClass::Array, 0x87F658).
	static DynamicVectorClass<CommandClass *> Array;

	// The commands bound to keys, by key (YRpp CommandClass::Hotkeys, an
	// IndexClass at 0x87F680; filled by 0x532150).
	static IndexClass<CommandClass *> Hotkeys;
};

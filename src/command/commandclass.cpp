#include "command/commandclass.h"

// CommandClass's own slots (vtable 0x7EBE3C). See command/commandclass.h.

// gamemd 0x40BDD0 CommandClass::Array initializer (?)
// gamemd 0x40BE10 CommandClass::Array exit routine (?)
DynamicVectorClass<CommandClass *> CommandClass::Array;  // 0x87F658
// gamemd 0x40BD70 CommandClass::Hotkeys initializer (?)
// gamemd 0x40BDA0 CommandClass::Hotkeys exit routine (?)
IndexClass<CommandClass *> CommandClass::Hotkeys;        // 0x87F680

// gamemd 0x535D00 CommandClass::~CommandClass()
CommandClass::~CommandClass()
{
}

// Slots 1, 3, 4 and 8 of the vtable hold the executable's shared "answer
// 0" stub (0x4C9150, converted as AbstractClass::Size); the bodies below
// are that stub for each slot.
char const * CommandClass::GetName() const
{
	return nullptr;
}

// gamemd 0x535CF0 CommandClass::GetUIName() const
WideChar const * CommandClass::GetUIName() const
{
	return GetUIDescription(); // jmp through slot 4 (+0x10)
}

WideChar const * CommandClass::GetUICategory() const
{
	return nullptr;
}

WideChar const * CommandClass::GetUIDescription() const
{
	return nullptr;
}

// gamemd 0x535BD0 CommandClass::PreventCombinationOverride(WWKey) const
bool CommandClass::PreventCombinationOverride(unsigned) const
{
	return false;
}

// gamemd 0x535BE0 CommandClass::ExtraTriggerCondition(WWKey) const
bool CommandClass::ExtraTriggerCondition(unsigned key) const
{
	return (~key >> 11 & 1) != 0; // not released (0x800)
}

// gamemd 0x535BF0 CommandClass::CheckLoop55E020(WWKey) const
bool CommandClass::CheckLoop55E020(unsigned) const
{
	return false;
}

void CommandClass::Execute(unsigned) const
{
}

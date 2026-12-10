#pragma once

#include "abstracttype/abstracttypeclass.h"
#include "runtime/vectorclass.h"

struct IStream;
class INIClass;

// One step of a team script. Names from YRpp's ScriptTypeClass.h.
struct ScriptActionNode
{
	// (?) Reads "action,argument" (sscanf "%d,%d"); a null text changes
	// nothing. Named by behavior.
	void FromString(char const * text);

	// (?) Writes "action,argument" into `buffer` and answers its length;
	// a null buffer answers 0. Named by behavior.
	int ToString(char * buffer) const;

	// (?) The kind of argument script action `action` takes (0x723D20, the
	// action in ECX; a switch through the byte table at 0x723E00 and the
	// jump table at 0x723DB0): 0 for none and for anything above 0x3B
	// (unsigned). Nothing calls it. Named by behavior.
	static int ArgumentKind(int action);

	int Action;    // +0x00
	int Argument;  // +0x04
};

// A team script as read from the INI: an AbstractTypeClass followed by the
// action table. The default constructor is the loading path (see
// AbstractTypeClass()).
class ScriptTypeClass : public AbstractTypeClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load); then
	// AbstractTypeClass's no-init constructor runs in place (0x410960, a
	// seam).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK). (AbstractTypeClass packs no
	// fields of its own yet: MERGE.)
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): announced as expired, out of Array, then
	// AbstractTypeClass's part.
	~ScriptTypeClass() override;

	// Slot 25 (+0x64): AbstractTypeClass's keys, then the actions "0" to
	// "49" of the script's section in key order (a key that is missing is
	// skipped). False without the section.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 26 (+0x68): AbstractTypeClass's keys, then the actions in use
	// as "0" ...; the keys up to "49" beyond them are removed. Always
	// true once the base wrote.
	bool SaveToINI(INIClass * ini) override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// [ScriptTypes]: every value is the ID of a script (found or made),
	// which reads itself (slot 25) and takes `global` as IsGlobal. A
	// __fastcall with the INI in ECX and `global` in EDX.
	static void LoadFromINIList(INIClass * ini, int global);

	// The executable's writer of the list is an empty function: scripts
	// are not written back by the scenario writer.
	static void SaveToINIList(INIClass * ini, int global);

	// (?) The script whose ID or Name (0x691B40), or whose Name
	// (0x691BB0), is `name`, case ignored; null for none or a null name.
	// __fastcalls nothing calls. Named by behavior.
	static ScriptTypeClass * FindByIDOrName(char const * name);
	static ScriptTypeClass * FindByName(char const * name);

	// gamemd 0x691F70 ScriptTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::ScriptType; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 10 (+0x28): a team type has died. Every action 18 holds an index
	// into TeamTypeClass::Array as its argument: indexes above the dead
	// type's move down by one, its own index becomes 0. Nothing happens
	// when the type is not in the array. `removed` is not read.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 12 (+0x30): the object's size in bytes.
	// Slot 13 (+0x34): AbstractTypeClass's part, then the number of
	// actions in use.
	void ComputeCRC(CRCEngine & crc) const override;

	// gamemd 0x691F80 ScriptTypeClass::Size() const
	int Size() const override { return 0x234; }

	// Slot 16 (+0x40).
	// gamemd 0x691F90 ScriptTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Every script type: the DynamicVectorClass<ScriptTypeClass*> at
	// 0x8B41C8.
	static DynamicVectorClass<ScriptTypeClass *> Array;

	// A script named `id` with no actions, appended to Array (its
	// ArrayIndex found by searching it).
	explicit ScriptTypeClass(char const * id);

	// The loading path (see AbstractTypeClass()).
	ScriptTypeClass() = default;

	// The type whose ID is `id` ignoring case, or a new one; null for the
	// names "none" and "<none>".
	static ScriptTypeClass * FindOrAllocate(char const * id);

	int ArrayIndex = -1;                      // +0x98
	int IsGlobal = 0;                         // +0x9C  an int in the executable (LoadFromINIList stores EDX)
	int ActionsCount = 0;                     // +0xA0 actions in use (at most 50)
	ScriptActionNode ScriptActions[50] = {};  // +0xA4
};

#pragma once

#include "abstract/abstractclass.h"
#include "runtime/vectorclass.h"
#include "team/scripttypeclass.h"

struct IStream;

// A team's progress through its script: an AbstractClass (0x24 bytes)
// followed by the type and the step, 0x30 bytes in all. Names from YRpp's
// ScriptClass.h. Converted from gamemd 0x691500 / 0x691540 / 0x691590 /
// 0x6915A0 / 0x6915B0 / 0x6913C0 / 0x691EC0.
class ScriptClass : public AbstractClass
{
public:
	// Slot 5 (+0x14): AbstractClass's part (Internal_Load), then the
	// type goes to the swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save); any answer
	// that is not a failure becomes 0 (S_OK).
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 8 (+0x20): announced as expired, out of Array, then
	// AbstractClass's part.
	~ScriptClass() override;

	// Not game functions: the saved-game image of the fields (see
	// AbstractClass::Pack_Image).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): the base's words, then the mission line being run.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x691ED0 ScriptClass::Size() const
	int Size() const override { return 0x30; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// gamemd 0x691EC0 ScriptClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Script; }

	// Every live script: the DynamicVectorClass<ScriptClass*> at 0x8872B0.
	static DynamicVectorClass<ScriptClass *> Array;

	// A script of `type` on no step (mission -1), appended to Array.
	explicit ScriptClass(ScriptTypeClass * type);

	// The loading path and the tests.
	ScriptClass() = default;

	// The action the script is on; {-1, 0} when it has none. The mission
	// index is not range-checked against the type's 50 actions.
	void GetCurrentAction(ScriptActionNode * buffer) const;

	// The action after the current one; {-1, 0} when the script ends there.
	void GetNextAction(ScriptActionNode * buffer) const;

	// Steps to the next action and reports whether it exists. Compared as
	// unsigned, so a mission of -1 steps to 0 and a negative count is
	// "has one".
	bool HasNextMission();

	// (?) Whether the step the script is on is one of the type's actions:
	// the mission compared unsigned against the action count, so a
	// mission of -1 is not. Named by behavior (HasNextMission without
	// the step).
	bool IsOnAction() const;

	// Both return true (the original returns 1).
	bool ClearMission();
	bool SetMission(int mission);

	ScriptTypeClass * Type = nullptr;  // +0x24
	int unknown_28 = 0;                // +0x28  (?) cleared by the constructor, read by nothing converted
	int CurrentMission = 0;            // +0x2C
};

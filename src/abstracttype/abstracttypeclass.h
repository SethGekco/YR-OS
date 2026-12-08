#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class INIClass;

// The base of every *TypeClass read from the INIs (YRpp AbstractTypeClass.h),
// 0x98 bytes in the executable: an AbstractClass (0x24) followed by the
// section name, the UI name and the display name. The vtable at 0x7E2000
// adds three slots to AbstractClass's: LoadTheaterSpecificArt, LoadFromINI
// and SaveToINI. WhatAmI stays pure: that vtable holds the pure-call stub
// in its slot.
class AbstractTypeClass : public AbstractClass
{
public:
	// Every type ever constructed, in construction order: the
	// DynamicVectorClass<AbstractTypeClass*> at 0xA8E968. The constructor
	// appends to it.
	static DynamicVectorClass<AbstractTypeClass *> Array; // 0xA8E968

	// A type named `id` (null: its own address as eight hex digits). Name
	// starts as a copy of the ID; the type is appended to Array.
	explicit AbstractTypeClass(char const * id);

	// Slot 8 (+0x20): the type leaves Array (the first entry that is this
	// type, found through the vector's FindItemIndex slot); a type that
	// never was in it (the loading path) changes nothing.
	~AbstractTypeClass() override;

	// Slot 13 (+0x34): AbstractClass's part, then the three names as C
	// strings (without their terminators): the ID, the display name, the
	// UI name's label. ObjectTypeClass's vtable holds this body too.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 24 (+0x60): loads the art a theater changes; nothing for the
	// base (a bare `ret 4`).
	// gamemd 0x410C20 AbstractTypeClass::LoadTheaterSpecificArt(TheaterType)
	virtual void LoadTheaterSpecificArt(int /*theater*/) {}

	// Slot 25 (+0x64): reads Name= and UIName= from the type's section;
	// false when the INI has no such section. The UI name label is resolved
	// through the string table (an empty label gives the empty string).
	virtual bool LoadFromINI(INIClass * ini);

	// Slot 26 (+0x68): clears the type's section and writes Name= (and
	// UIName= when there is a label). Always true.
	virtual bool SaveToINI(INIClass * ini);

	// Builds a type outside the INI path: the AbstractClass constructor and
	// zeroed fields, no registration in Array. It has no function of its own
	// in the executable (YRpp's noinit_t constructors are inlined into the
	// loading constructors of the derived classes); tests build types with
	// it, which is why it is the default constructor of the hierarchy.
	AbstractTypeClass() : AbstractClass() {}

	// The loading constructor (YRpp's noinit_t): AbstractClass's no-init
	// constructor, the four vtable pointers, then UIName resolved afresh
	// from the loaded label (ConstructNoInit).
	explicit AbstractTypeClass(NoInit tag);

	// The body of that constructor, run in place on a loaded type: the
	// Load slots of the derived types call 0x410960 on `this` and then
	// store their own vtables again. A C++ object cannot be constructed
	// over itself, so the body is this member, which the constructor calls
	// too. UIName becomes the string table's text for UINameLabel
	// (StringTable::LoadString, the debug arguments AbsType.cpp line 127),
	// or the empty string for an empty label. Nothing else changes.
	void ConstructNoInit();

	// Not game functions: AbstractClass's saved-game image extended by
	// the names at their offsets: the ID (+0x24), the UI name's label
	// (+0x3D), the UI name pointer's low 32 bits (+0x60) and the display
	// name (+0x64). Unpack_Image takes the three names back and leaves
	// UIName alone: the loading constructor (ConstructNoInit) resolves it
	// from the label, as the executable's does over the pointer it read.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Twenty-four characters of INI section name; a full-length ID has its
	// terminator in the byte at +0x3C (YRpp: zero_3C), declared here as the
	// array's last element so the ID is always a C string.
	// (?) Whether the type's ID is `id`, compared without case. Named by
	// behavior.
	bool IsNamed(char const * id) const;

	char ID[0x18 + 1] = {};         // +0x24
	char UINameLabel[0x20] = {};    // +0x3D  the CSF label of the UI name (UIName= key)
	WideChar const * UIName = nullptr; // +0x60  what the label resolved to; the constructor points it at an empty string
	char Name[0x31] = {};           // +0x64  the display name (Name= key); the constructor copies the ID into it
};

#pragma once

// The base of the game's connection managers (the RTTI name ConnManClass,
// vtable 0x7EC1D4, 16 slots: the deleting destructor 0x543100 and fifteen
// pure virtual slots, _purecall 0x4C9150; YRpp does not declare it).
// IPXManagerClass is the one class derived from it. Not polymorphic here,
// as IPXManagerClass is not (its table pointer is that class's
// VTablePlaceholder at +0x00); no fields of its own.
class ConnManClass
{
public:
	ConnManClass() = default;

	// Slot 0 (0x543100; with the flag the object is freed as well): the
	// table pointer is set to this class's, nothing else is done.
	~ConnManClass();
};

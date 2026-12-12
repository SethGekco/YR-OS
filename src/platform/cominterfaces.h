#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"

struct IStream;

// The COM interfaces the game's objects share, as the executable's RTTI
// names them: IUnknown, IPersist and IPersistStream (AbstractClass's
// hierarchy at +0x00, abstract/abstractclass.h; a locomotor's at +0x00 too,
// locomotion/locomotionclass.h). Every slot is __stdcall, `this` on the
// stack (OPENYR_SYSTEM_CALL), and pure: the executable's abstract classes
// hold the shared return-zero stub 0x4C9150 there. They are in a namespace
// of their own, so that a file can have the system's as well (the binary
// COM test does); no symbol the byte match reads names them.
namespace COM {

struct OPENYR_NOVTABLE IUnknown
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                       // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                      // +0x08
};

struct OPENYR_NOVTABLE IPersist : public IUnknown
{
	virtual long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const = 0; // +0x0C
};

struct OPENYR_NOVTABLE IPersistStream : public IPersist
{
	virtual long OPENYR_SYSTEM_CALL IsDirty() const = 0;                             // +0x10
	virtual long OPENYR_SYSTEM_CALL Load(IStream * stream) = 0;                      // +0x14
	virtual long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) = 0;      // +0x18
	virtual long OPENYR_SYSTEM_CALL GetSizeMax(unsigned long long * size) const = 0; // +0x1C
};

} // namespace COM

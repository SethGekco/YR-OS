#include "house/enumconnectionpointsclass.h"

#include "locomotion/locomotionclass.h"
#include "platform/storage.h"

#include <new>

namespace {

// IID_IEnumConnectionPoints, {B196B285-BAB4-101A-B69C-00AA00341D07}
// (0x7F7CE0).
ClassID const EnumConnectionPointsId{0xB196B285, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};

} // namespace

// gamemd 0x4A0C20 EnumConnectionPointsClass::EnumConnectionPointsClass(DynamicVectorClass<IConnectionPoint *> const &)
EnumConnectionPointsClass::EnumConnectionPointsClass(DynamicVectorClass<IConnectionPoint *> const & points)
	: Index(0)
	, RefCount(0)
	, Points(points) // in line (VectorClass::Clear 0x4A1330 on the empty vector first)
{
	for (int i = 0; i < Points.Count; ++i) { // +0x1C
		Points.Items[i]->AddRef(); // slot 1
	}
}

// Clone's copy, in line there (0x4A0B20); the same steps stand alone at
// 0x4A0CE0 (no caller).
// gamemd 0x4A0CE0 EnumConnectionPointsClass::EnumConnectionPointsClass(EnumConnectionPointsClass const &)
EnumConnectionPointsClass::EnumConnectionPointsClass(EnumConnectionPointsClass const & other)
	: Index(other.Index)
	, RefCount(0)
	, Points(other.Points)
{
	for (int i = 0; i < Points.Count; ++i) {
		Points.Items[i]->AddRef();
	}
}

// The deleting part of Release (0x4A09B0), in line there; the same steps
// stand alone at 0x4A0DB0 (no caller: the vtable has no destructor slot).
// gamemd 0x4A0DB0 EnumConnectionPointsClass::~EnumConnectionPointsClass()
EnumConnectionPointsClass::~EnumConnectionPointsClass()
{
	for (int i = 0; i < Points.Count; ++i) { // the count read again each step
		Points.Items[i]->Release(); // slot 2
	}
	Points.Clear(); // slot 3 of the vector
	// VectorClass's destructor in line, then operator delete (0x7C8B3D).
}

// gamemd 0x4A0920 EnumConnectionPointsClass::QueryInterface(IID const &, void **)
long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	void * found = nullptr;
	if (Platform_SameId(interfaceId, EnumConnectionPointsId) || Platform_SameId(interfaceId, Platform::UnknownId)) {
		found = static_cast<IEnumConnectionPoints *>(this);
	}
	*out = found;
	if (found == nullptr) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	AddRef(); // slot 1, through the vtable
	return 0;
}

// gamemd 0x4A0990 EnumConnectionPointsClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::AddRef()
{
	++LocomotionClass::LocomotorCount; // 0xABCD3C
	return static_cast<unsigned long>(++RefCount); // InterlockedIncrement
}

// gamemd 0x4A09B0 EnumConnectionPointsClass::Release()
unsigned long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::Release()
{
	--LocomotionClass::LocomotorCount; // 0xABCD3C
	long const left = --RefCount;     // InterlockedDecrement
	if (left == 0) {
		delete this;
	}
	return static_cast<unsigned long>(left);
}

// gamemd 0x4A0A50 EnumConnectionPointsClass::Next(unsigned long, IConnectionPoint **, unsigned long *)
long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::Next(unsigned long count, IConnectionPoint ** points, unsigned long * fetched)
{
	if (points == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	if (count >= 2 && fetched == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	if (fetched != nullptr) {
		*fetched = 0;
	}
	unsigned long given = 0;
	while (given < count && Index < Points.Count) { // +0x04, +0x1C
		IConnectionPoint * const point = Points.Items[Index]; // +0x10
		point->AddRef(); // slot 1
		*points++ = point;
		++Index;
		++given;
	}
	if (fetched != nullptr) {
		*fetched = given;
	}
	return given != 0 ? 0 : static_cast<long>(0x80004005u);
}

// gamemd 0x4A0AF0 EnumConnectionPointsClass::Skip(unsigned long)
long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::Skip(unsigned long count)
{
	Index += static_cast<int>(count);
	return 0;
}

// gamemd 0x4A0B10 EnumConnectionPointsClass::Reset()
long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::Reset()
{
	Index = 0;
	return 0;
}

// gamemd 0x4A0B20 EnumConnectionPointsClass::Clone(IEnumConnectionPoints **)
long OPENYR_SYSTEM_CALL EnumConnectionPointsClass::Clone(IEnumConnectionPoints ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u);
	}
	auto * const clone = new (std::nothrow) EnumConnectionPointsClass(*this); // operator new(0x24)
	if (clone == nullptr) {
		return static_cast<long>(0x8007000Eu); // E_OUTOFMEMORY
	}
	clone->AddRef(); // slot 1
	*out = clone;
	return 0;
}

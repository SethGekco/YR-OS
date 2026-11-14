#include "radbeam/radbeam.h"

DynamicVectorClass<RadBeam *> RadBeam::Array;

// gamemd 0x6593F0 RadBeam::RadBeam(RadBeamType) (?)
RadBeam::RadBeam(RadBeamType type)
	: Type(type)
{
	// The executable stores, in order: +0x18's low dword, +0x00, +0x04,
	// +0x08 (0), +0x09 (1), +0x0C, +0x10 (the type), +0x1C, the colour
	// bytes, both locations, +0x40, +0x48, +0x3C, +0x44, +0x4C, +0x50,
	// +0x54 (1), +0x58, +0x7C, +0xC0 to +0xC2. The member initializers
	// give the same values.
}

// gamemd 0x659110 RadBeam::Allocate(RadBeamType)
RadBeam * RadBeam::Allocate(RadBeamType type)
{
	// operator new(0xC8) and the constructor; a failed allocation would
	// store through null below in the original.
	RadBeam * const beam = new RadBeam(type);
	Array.AddItem(beam); // inlined; a failure to grow leaves it out
	// dec; neg; sbb; and 10; add 10: 10 for kind 1, 20 otherwise (fild,
	// fstp: exact).
	beam->unknown_18 = (type == RadBeamType::RadBeam) ? 10.0 : 20.0; // +0x18
	return beam;
}

// gamemd 0x659470 RadBeam::SetColor(ColorStruct const &)
void RadBeam::SetColor(ColorStruct const & color)
{
	Color = color; // +0x20; a word and a byte
}

// gamemd 0x659490 RadBeam::SetZAdjust(int) (?)
void RadBeam::SetZAdjust(int adjust)
{
	unknown_C = adjust; // +0x0C
}

// gamemd 0x6594A0 RadBeam::SetCoordsSource(CoordStruct const &)
void RadBeam::SetCoordsSource(CoordStruct const & location)
{
	SourceLocation = location; // +0x24
}

// gamemd 0x6594C0 RadBeam::SetCoordsTarget(CoordStruct const &)
void RadBeam::SetCoordsTarget(CoordStruct const & location)
{
	TargetLocation = location; // +0x30
}

// gamemd 0x6594E0 RadBeam::SetPeriod(int) (?)
void RadBeam::SetPeriod(int period)
{
	Period = period; // +0x3C
}

// gamemd 0x6594F0 RadBeam::SetAmplitude(double) (?)
void RadBeam::SetAmplitude(double amplitude)
{
	Amplitude = amplitude; // +0x40; both dwords copied
}

// gamemd 0x659510 RadBeam::SetUnknown48(double) (?)
void RadBeam::SetUnknown48(double value)
{
	unknown_48 = value; // +0x48
}

// gamemd 0x659530 RadBeam::SetUnknown50(int) (?)
void RadBeam::SetUnknown50(int value)
{
	unknown_50 = value; // +0x50
}

// gamemd 0x659540 RadBeam::SetUnknown54(int) (?)
void RadBeam::SetUnknown54(int value)
{
	unknown_54 = value; // +0x54
}

// gamemd 0x659550 RadBeam::SetUnknown58(bool) (?)
void RadBeam::SetUnknown58(bool value)
{
	unknown_58 = value; // +0x58
}

// The vector functions the executable holds for RadBeam * (Array's
// vtables): byte for byte the template bodies of runtime/vectorclass.h
// (tools/vectors.py compared each normalized pseudocode with the
// instantiation the template was converted from; ledger/vectors.tsv names
// it).
// gamemd 0x65A4A0 VectorClass<RadBeam *>::~VectorClass() (deleting)
// gamemd 0x65A4F0 DynamicVectorClass<RadBeam *>::~DynamicVectorClass() (deleting)
template VectorClass<RadBeam *>::~VectorClass();
// gamemd 0x65A240 VectorClass<RadBeam *>::operator==(VectorClass<RadBeam *> const &) const
template bool VectorClass<RadBeam *>::operator==(VectorClass<RadBeam *> const &) const;
// gamemd 0x65A280 VectorClass<RadBeam *>::SetCapacity(int, RadBeam * *)
template bool VectorClass<RadBeam *>::SetCapacity(int, RadBeam * *);
// gamemd 0x65A3C0 DynamicVectorClass<RadBeam *>::SetCapacity(int, RadBeam * *)
template bool DynamicVectorClass<RadBeam *>::SetCapacity(int, RadBeam * *);
// gamemd 0x65A330 VectorClass<RadBeam *>::Clear()
template void VectorClass<RadBeam *>::Clear();
// gamemd 0x65A1E0 DynamicVectorClass<RadBeam *>::Clear()
template void DynamicVectorClass<RadBeam *>::Clear();
// gamemd 0x65A360 VectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const
template int VectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const;
// gamemd 0x65A470 DynamicVectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const
template int DynamicVectorClass<RadBeam *>::FindItemIndex(RadBeam * const &) const;
// gamemd 0x65A3A0 VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const
// gamemd 0x65A210 VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RadBeam *>::GetItemIndex(RadBeam * const *) const;
// gamemd 0x65A230 VectorClass<RadBeam *>::GetItem(int) const
template RadBeam * VectorClass<RadBeam *>::GetItem(int) const;

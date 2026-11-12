#pragma once

// (?) The value of the hex digits `text` starts with, read up to the first
// character that is not one (isxdigit, 0x7C99B4); letters of either case
// (toupper, 0x7C97D3). A null text is 0. The map file's IDs ("01000000")
// are read with it as the old address the swizzle manager is told. A
// __fastcall with the text in ECX among AbstractTypeClass's code; its two
// callers are TaskForceClass::LoadFromINIList and
// TagTypeClass::LoadFromINIList. Named by behavior.
int HexIDValue(char const * text);

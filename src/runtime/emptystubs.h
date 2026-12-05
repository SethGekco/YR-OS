#pragma once

// The functions of 0x401000..0x4FFFFF whose bodies were compiled out
// (wave 25b, lower range): no call or jump reaches them and, but for the
// two element constructors (Self), no pointer in the executable names
// them; neither YRpp nor a vtable does, so their classes are unknown. Each is converted once per body;
// identical bodies share one definition (stacked markers). The functions
// around each address are named at the definitions. Named by behavior.
namespace EmptyStubs {

// (?) A lone `ret`: twelve copies (0x420360, 0x438E60, 0x4503E0,
// 0x48C8A0, 0x4A3650, 0x4A5090, 0x4C5EC0, 0x4C5ED0, 0x4C6170, 0x4CAEF0,
// 0x4CAF00, 0x4CAF10).
void Nothing();

// (?) `mov al, 1` and `ret` (0x4C91B0, after Expand_Dat_Exists): true.
bool True();

// (?) `xor eax, eax` and `ret` (0x4A3B30, before UI::GetResource): 0.
int Zero();

// (?) `mov eax, 0x80040000` and `ret` (0x403460, after AudioDeviceTag::
// Close): the sound system's failure code.
int Failure();

// (?) `mov al, 1` and `ret 4` (0x42E6C0, before BaseNodeClass::ShiftBy;
// 0x4A8410, after the function after CD::IsAvailable): one stack word
// dropped, true.
bool True1(int unused);

// (?) `mov eax, ecx` and `ret`: the object in ECX answered. The
// do-nothing element constructors the executable hands the vector
// constructor (Runtime::ConstructArray, 0x4068F0): 0x465D80 (between
// BuildingTypeClass::GetDeployFacing and WhatAmI) the CellStruct one the
// foundation lists' initializer runs (buildingtype/foundations.cpp),
// 0x4C2C30 (after EBolt's destructor) the CoordStruct one for the bolt
// parts' point arrays (ebolt/ebolt.cpp). C++ constructs those aggregates
// by itself, so nothing converted calls it.
void * Self(void * self);

// (?) `ret 8` (0x414A10, after AircraftClass::DrawIt): two stack words
// dropped, nothing read (a __stdcall, or a __thiscall member taking two;
// ECX is not read either).
void Ignore2(int first, int second);

// (?) `mov eax, 0x2EE` and `ret` (0x413590, between
// AircraftTrackerClass::Add and FootClass::Jumpjet_LocationClear): 750.
int Value750();

// (?) Two zero words stored at `result`, `result` answered, `ret 4`
// with ECX not read (0x430F60, between BeaconManagerClass::CanPlaceBeacon
// and SelectBeaconAt): a member that answers an eight-byte object of
// zeros (a Point2D?) through the hidden result pointer.
int * ZeroPair(int * result);

} // namespace EmptyStubs

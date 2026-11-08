#pragma once

// A country (YRpp HouseTypeClass). Only the field the converted functions
// touch is declared: the index the executable compares in
// HouseClass::FindByCountryIndex. YRpp lists ArrayIndex and ArrayIndex2
// next to each other here; +0xB8 is the one the executable reads.
class HouseTypeClass
{
public:
	int ArrayIndex = -1; // +0xB8
};

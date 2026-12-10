#include "house/houseclass.h"

#include "game/applicationclass.h"
#include "game/globals.h"
#include "house/enumconnectionpointsclass.h"
#include "housetype/housetypeclass.h"
#include "platform/com.h"
#include "platform/ime.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <new>

// The automation interfaces IHouse (+0x24) and IPublicHouse (+0x28): the
// entries the other house files have not converted. Each takes the
// interface pointer and subtracts its offset (the compiler's adjustment).

// gamemd 0x4F6E60 HouseClass::ID_Number() const
// gamemd 0x510AB0 HouseClass::ID_Number() const (the IPublicHouse thunk: the stacked pointer less 4, then 0x4F6E60)
long OPENYR_SYSTEM_CALL HouseClass::ID_Number() const
{
	return ArrayIndex; // +0x30 (+0x0C from the interface)
}

// gamemd 0x4F6950 HouseClass::Name() const
// gamemd 0x510AC0 HouseClass::Name() const (the IPublicHouse thunk into 0x4F6950)
WideChar * OPENYR_SYSTEM_CALL HouseClass::Name() const
{
	// MultiByteToWideChar (0x7E11C4) with MB_PRECOMPOSED into 32 units on
	// the stack, then SysAllocString (0x7E1368). A name of 32 bytes or
	// more does not fit: the buffer is handed over unterminated and read
	// on into the stack.
	WideChar wide[0x20];
	Platform::Multi_Byte_To_Wide(Type->Name, -1, wide, 0x20); // +0x34, +0x64
	if constexpr (Fixes::Enabled) {
		// FIX HouseNameUnterminated: the executable hands SysAllocString
		// the unterminated buffer of a name of 32 bytes or more, which
		// reads on into the stack (garbage C++ cannot reproduce); this cuts
		// the name to its first 31 characters.
		wide[0x1F] = 0;
	}
	return Platform_SysAllocString(wide);
}

// gamemd 0x4F6930 HouseClass::Get_Application() const
ApplicationClass * OPENYR_SYSTEM_CALL HouseClass::Get_Application() const
{
	void * application; // uninitialized: written by the QueryInterface
	Game::Application.ApplicationClass::QueryInterface(ApplicationClass::IID_IApplication, &application); // 0x429360 on 0x89A29C; 0x7E36C0
	return static_cast<ApplicationClass *>(application);
}

namespace {

// The bodies IHouse's and IPublicHouse's entries both hold (each compiled
// in line into both).
inline long Count_Category(HouseClass const * house, int category)
{
	long count = 0;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) { // 0xA8EC88, items 0xA8EC7C
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (techno->Owner == house && techno->GetTechnoType()->Category == category) { // +0x21C; slot 33, +0x3BC
			++count;
		}
	}
	return count;
}

inline long Category_Strength(HouseClass const * house, int category)
{
	long power = 0;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		// Here the type is asked of every techno, before the owner test.
		TechnoTypeClass const * const type = techno->GetTechnoType(); // slot 33
		if (techno->Owner == house && type->Category == category) { // +0x21C, +0x3BC
			power += type->Points + type->ThreatPosed; // +0x674, +0x670
		}
	}
	return power;
}

inline CellStruct * Base_Cell(HouseClass const * house, CellStruct * result)
{
	// GetBaseCenterCoords inlined twice, once for each coordinate (the
	// same cell both times).
	CoordStruct coords;
	house->GetBaseCenterCoords(&coords);
	result->X = static_cast<short>(coords.X / 256);
	house->GetBaseCenterCoords(&coords);
	result->Y = static_cast<short>(coords.Y / 256);
	return result;
}

} // namespace

// gamemd 0x4F6A20 HouseClass::Category_Quantity(int) const
long OPENYR_SYSTEM_CALL HouseClass::Category_Quantity(int category) const
{
	return Count_Category(this, category);
}

// gamemd 0x4F6A80 HouseClass::Public_Category_Quantity(int) const
long OPENYR_SYSTEM_CALL HouseClass::Public_Category_Quantity(int category) const
{
	return Count_Category(this, category);
}

// gamemd 0x4F6AE0 HouseClass::Category_Power(int) const
long OPENYR_SYSTEM_CALL HouseClass::Category_Power(int category) const
{
	return Category_Strength(this, category);
}

// gamemd 0x4F6B50 HouseClass::Public_Category_Power(int) const
long OPENYR_SYSTEM_CALL HouseClass::Public_Category_Power(int category) const
{
	return Category_Strength(this, category);
}

// gamemd 0x4F6BC0 HouseClass::Base_Center(CellStruct *) const
CellStruct * OPENYR_SYSTEM_CALL HouseClass::Base_Center(CellStruct * result) const
{
	return Base_Cell(this, result);
}

// gamemd 0x4F6D10 HouseClass::Public_Base_Center(CellStruct *) const
CellStruct * OPENYR_SYSTEM_CALL HouseClass::Public_Base_Center(CellStruct * result) const
{
	return Base_Cell(this, result);
}

// gamemd 0x4F6910 HouseClass::Is_Power_Satisfied() const (?)
bool OPENYR_SYSTEM_CALL HouseClass::Is_Power_Satisfied() const
{
	// Only AL is set: the rest of EAX keeps the interface pointer.
	return PowerOutput >= PowerDrain; // +0x53A4, +0x53A8
}

// gamemd 0x5024F0 HouseClass::EnumConnectionPoints(IEnumConnectionPoints **)
long OPENYR_SYSTEM_CALL HouseClass::EnumConnectionPoints(IEnumConnectionPoints ** out) const
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// operator new(0x24) (0x7C8E17), then the constructor (0x4A0C20) over
	// WaypointPath (+0x16064, +0x16038 from the interface).
	auto * const points = new (std::nothrow) EnumConnectionPointsClass(WaypointPath);
	if (points == nullptr) {
		return static_cast<long>(0x8007000Eu); // E_OUTOFMEMORY, `*out` untouched
	}
	points->AddRef(); // slot 1
	*out = points;
	return 0;
}

// gamemd 0x502550 HouseClass::FindConnectionPoint(REFIID, IConnectionPoint **)
long OPENYR_SYSTEM_CALL HouseClass::FindConnectionPoint(ClassID const & interfaceId, IConnectionPoint ** out) const
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	// The interface a point names, on the stack: not cleared between the
	// points (its answer is not looked at; a point that writes nothing
	// leaves the last one's, zero here before the first).
	ClassID named{};
	for (int i = 0; i < WaypointPath.Count; ++i) { // +0x16074 (+0x16048 from the interface)
		IConnectionPoint * const point = WaypointPath.Items[i]; // +0x16068
		if constexpr (Fixes::Enabled) {
			// FIX HouseFindPointNullEntry: the executable calls
			// GetConnectionInterface (slot 3) through a null entry (a
			// fault); this passes it over.
			if (point == nullptr) {
				continue;
			}
		}
		point->GetConnectionInterface(&named); // slot 3
		if (std::memcmp(&named, &interfaceId, sizeof named) == 0) { // repe cmpsd, 4 words
			*out = point;
			point->AddRef(); // slot 1
			return 0;
		}
	}
	return static_cast<long>(0x80040202u); // CONNECT_E_NOCONNECTION
}

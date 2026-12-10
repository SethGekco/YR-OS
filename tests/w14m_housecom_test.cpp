// VERIFIES 0x4F6E60 (HouseClass::ID_Number)
// VERIFIES 0x510AB0 (HouseClass::ID_Number, the IPublicHouse thunk)
// VERIFIES 0x4F6950 (HouseClass::Name)
// VERIFIES 0x510AC0 (HouseClass::Name, the IPublicHouse thunk)
// VERIFIES 0x4F6A20 (HouseClass::Category_Quantity)
// VERIFIES 0x4F6A80 (HouseClass::Public_Category_Quantity, the IPublicHouse copy)
// VERIFIES 0x4F6AE0 (HouseClass::Category_Power)
// VERIFIES 0x4F6B50 (HouseClass::Public_Category_Power, the IPublicHouse copy)
// VERIFIES 0x4F6BC0 (HouseClass::Base_Center)
// VERIFIES 0x4F6D10 (HouseClass::Public_Base_Center, the IPublicHouse copy)
// VERIFIES 0x4F6910 (HouseClass::Is_Power_Satisfied (?))
//
// Wave 14b, middle range: the house's automation entries. Expected values
// by hand from the pseudocode and the disassembly. The IPublicHouse
// entries are copies of IHouse's bodies (or thunks into them): each is
// called through its interface pointer too, the way the system calls them
// (the house's bases at +0x24 and +0x28).
#include "w10a_world.h"

#include "housetype/housetypeclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Same(WideChar const * text, char const * expected)
{
	std::size_t const length = std::strlen(expected);
	if (Platform_SysStringLen(text) != length) {
		return false;
	}
	for (std::size_t i = 0; i <= length; ++i) {
		if (text[i] != static_cast<WideChar>(static_cast<unsigned char>(expected[i]))) {
			return false;
		}
	}
	return true;
}

void TestIdAndName()
{
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.ArrayIndex = 7;
	Check("id: the array index", house.ID_Number() == 7);
	IHouse const & face = house;
	IPublicHouse const & open = house;
	Check("id: through either interface", face.ID_Number() == 7 && open.ID_Number() == 7);

	std::strcpy(country.Name, "Americans");
	WideChar * const name = house.Name();
	Check("name: the country's name, widened", name != nullptr && Same(name, "Americans"));
	Platform_SysFreeString(name);

	if constexpr (Fixes::Enabled) {
		// Fixed (HouseNameUnterminated): 40 characters do not fit the 32
		// units: the first 31 (the executable reads on into the stack).
		std::memset(country.Name, 'x', 40);
		country.Name[40] = '\0';
		WideChar * const cut = house.Name();
		Check("name: a long name cut to 31 (fixed)", cut != nullptr && Same(cut, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"));
		Platform_SysFreeString(cut);
	}
	country.Name[0] = '\0';
}

void TestCategories()
{
	static HouseTypeClass country;
	static HouseClass house;
	static HouseClass other;
	house.Type = &country;
	other.Type = &country;

	UnitTypeClass tank, harvester;
	tank.Category = 2;
	tank.ThreatPosed = 10;
	tank.Points = 3;
	harvester.Category = 5;
	harvester.ThreatPosed = 1;
	harvester.Points = 20;
	FakeUnit a, b, c, d;
	a.Type = &tank;
	b.Type = &tank;
	c.Type = &harvester;
	d.Type = &tank;
	a.Owner = &house;
	b.Owner = &house;
	c.Owner = &house;
	d.Owner = &other;
	TechnoClass * technos[4] = {&a, &b, &c, &d};
	LentArray<TechnoClass *> lent(TechnoClass::Array, technos, 4);

	Check("quantity: the house's tanks", house.Category_Quantity(2) == 2);
	Check("quantity: its harvester", house.Category_Quantity(5) == 1);
	Check("quantity: none of another category", house.Category_Quantity(3) == 0);
	Check("quantity: the other house's tank", other.Category_Quantity(2) == 1);
	// (10 + 3) per tank.
	Check("power: the tanks' threat and points", house.Category_Power(2) == 26);
	Check("power: the harvester's", house.Category_Power(5) == 21);
	Check("power: nothing of another category", house.Category_Power(3) == 0);
	Check("power: the other house's", other.Category_Power(2) == 13);

	// Through the interfaces: IHouse's entries and IPublicHouse's copies.
	IHouse const & face = house;
	IPublicHouse const & open = house;
	Check("quantity: through IHouse", face.Category_Quantity(2) == 2 && face.Category_Power(5) == 21);
	Check("quantity: IPublicHouse's copies", house.Public_Category_Quantity(2) == 2
		&& open.Public_Category_Quantity(5) == 1 && open.Public_Category_Power(2) == 26
		&& other.Public_Category_Power(2) == 13);

	LentArray<TechnoClass *> empty(TechnoClass::Array, technos, 0);
	Check("no technos: 0 and 0", house.Category_Quantity(2) == 0 && house.Category_Power(2) == 0);
}

void TestBaseCenter(World & world)
{
	world.Reset();
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	CellStruct result{9, 9};
	house.BaseCenter = CellStruct{0, 0};
	house.BaseSpawnCell = CellStruct{0, 0};
	Check("base: none, (0, 0)", house.Base_Center(&result) == &result && result.X == 0 && result.Y == 0);
	house.BaseSpawnCell = CellStruct{5, 6};
	house.Base_Center(&result);
	Check("base: the spawn cell without a centre", result.X == 5 && result.Y == 6);
	house.BaseCenter = CellStruct{7, 4};
	house.Base_Center(&result);
	Check("base: the centre first", result.X == 7 && result.Y == 4);
	CellStruct copy{9, 9};
	IPublicHouse const & open = house;
	Check("base: IPublicHouse's copy", open.Public_Base_Center(&copy) == &copy && copy.X == 7 && copy.Y == 4);
	CellStruct through{9, 9};
	IHouse const & face = house;
	Check("base: through IHouse", face.Base_Center(&through) == &through && through.X == 7 && through.Y == 4);
	house.BaseCenter = CellStruct{0, 0};
	house.BaseSpawnCell = CellStruct{0, 0};
}

void TestPower()
{
	static HouseTypeClass country;
	static HouseClass house;
	house.Type = &country;
	house.PowerOutput = 0;
	house.PowerDrain = 0;
	Check("power: nothing either way, satisfied", house.Is_Power_Satisfied());
	house.PowerOutput = 100;
	house.PowerDrain = 100;
	Check("power: equal, satisfied", house.Is_Power_Satisfied());
	house.PowerDrain = 101;
	Check("power: more drain, not", !house.Is_Power_Satisfied());
	IPublicHouse const & open = house;
	Check("power: through IPublicHouse", !open.Is_Power_Satisfied());
	house.PowerDrain = 0;
	house.PowerOutput = 0;
}

} // namespace

int main()
{
	static World theWorld;
	TestIdAndName();
	TestCategories();
	TestBaseCenter(theWorld);
	TestPower();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

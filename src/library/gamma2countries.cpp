// Not game functions: library Gamma 2 (Ares 0.2), [Country] ListIndex=
// (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

constexpr int DefaultListIndex = 100;

std::unordered_map<std::string, int> ListIndex; // by the country's ID, upper case

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

int Index_Of(int position)
{
	HouseTypeClass const * const country = HouseTypeClass::Array.Items[position];
	if (country == nullptr) {
		return DefaultListIndex;
	}
	auto const found = ListIndex.find(Upper(country->ID));
	return found != ListIndex.end() ? found->second : DefaultListIndex;
}

} // namespace

void Read_List_Index(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) {
		HouseTypeClass const * const country = HouseTypeClass::Array.Items[i];
		if (country == nullptr || country->ID[0] == 0 || !ini->Exists(country->ID, "ListIndex")) {
			continue;
		}
		ListIndex[Upper(country->ID)] = ini->ReadInteger(country->ID, "ListIndex", DefaultListIndex);
	}
}

int Listed_Country(int position, int count)
{
	if (!In_Series() || ListIndex.empty()) {
		return position;
	}
	std::vector<int> order;
	for (int i = 0; i < count && i < HouseTypeClass::Array.Count; ++i) {
		if (Index_Of(i) >= 0) {
			order.push_back(i);
		}
	}
	std::stable_sort(order.begin(), order.end(), [](int a, int b) { return Index_Of(a) < Index_Of(b); });
	return position >= 0 && position < static_cast<int>(order.size()) ? order[position] : -1;
}

void Reset_List_Index()
{
	ListIndex.clear();
}

} // namespace Gamma2
} // namespace Library

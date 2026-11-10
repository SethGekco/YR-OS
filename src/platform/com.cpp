#include "platform/com.h"

#include <cstring>
#include <vector>

namespace {

struct Registration
{
	ClassID Id;
	Platform_ComCreator Creator;
};

std::vector<Registration> & Registrations()
{
	static std::vector<Registration> list;
	return list;
}

} // namespace

bool Platform_SameId(ClassID const & left, ClassID const & right)
{
	return left.Data1 == right.Data1 && left.Data2 == right.Data2 && left.Data3 == right.Data3
		&& std::memcmp(left.Data4, right.Data4, sizeof left.Data4) == 0;
}

void Platform_RegisterComClass(ClassID const & classId, Platform_ComCreator creator)
{
	for (Registration & entry : Registrations()) {
		if (Platform_SameId(entry.Id, classId)) {
			entry.Creator = creator;
			return;
		}
	}
	Registrations().push_back(Registration{classId, creator});
}

void Platform_ClearComClasses()
{
	Registrations().clear();
}

long Platform_CoCreateInstance(ClassID const & classId, void * outer, unsigned /*context*/, ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	if (outer != nullptr) {
		return static_cast<long>(0x80040110u); // CLASS_E_NOAGGREGATION
	}
	for (Registration const & entry : Registrations()) {
		if (Platform_SameId(entry.Id, classId)) {
			return entry.Creator(interfaceId, out);
		}
	}
	return static_cast<long>(0x80040154u); // REGDB_E_CLASSNOTREG
}

long Platform_OleRun(void * unknown)
{
	return unknown != nullptr ? 0 : static_cast<long>(0x80070057u); // S_OK / E_INVALIDARG
}

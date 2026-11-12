// VERIFIES 0x6E5E70 (TagTypeClass::FindByNameOrID) and VERIFIES 0x727120
// (TriggerTypeClass::FindByNameOrID). Expected values worked out by hand:
// case-insensitive matches of the ID first, then the Name, against the
// arrays the test fills.
#include "trigger/tagtypeclass.h"
#include "trigger/triggertypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<class T>
void Name(T & type, char const * id, char const * name)
{
	std::strncpy(type.ID, id, sizeof(type.ID) - 1);
	std::strncpy(type.Name, name, sizeof(type.Name) - 1);
}

} // namespace

int main()
{
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TagTypeClass tags[3];
	Name(tags[0], "01000001", "Base Attack Tag");
	Name(tags[1], "01000002", "Reinforce");
	Name(tags[2], "01000003", "01000001");  // a Name that is another's ID
	TagTypeClass * tagItems[3] = {&tags[0], &tags[1], &tags[2]};
	TagTypeClass::ArrayItems = tagItems;
	TagTypeClass::ArrayCount = 3;
	Check("tag by ID", TagTypeClass::FindByNameOrID("01000002") == &tags[1]);
	Check("tag by name", TagTypeClass::FindByNameOrID("Reinforce") == &tags[1]);
	Check("tag by name, any case", TagTypeClass::FindByNameOrID("base attack tag") == &tags[0]);
	Check("tag: the ID match comes first", TagTypeClass::FindByNameOrID("01000001") == &tags[0]);
	Check("tag missing", TagTypeClass::FindByNameOrID("01000004") == nullptr);
	Check("tag prefix is not a match", TagTypeClass::FindByNameOrID("Reinf") == nullptr);
	Check("tag null", TagTypeClass::FindByNameOrID(nullptr) == nullptr);
	TagTypeClass::ArrayCount = 0;
	Check("tag empty array", TagTypeClass::FindByNameOrID("01000001") == nullptr);

	TriggerTypeClass triggers[2];
	Name(triggers[0], "02000001", "Win");
	Name(triggers[1], "02000002", "Lose");
	TriggerTypeClass * triggerItems[2] = {&triggers[0], &triggers[1]};
	TriggerTypeClass::ArrayItems = triggerItems;
	TriggerTypeClass::ArrayCount = 2;
	Check("trigger by ID", TriggerTypeClass::FindByNameOrID("02000001") == &triggers[0]);
	Check("trigger by name, any case", TriggerTypeClass::FindByNameOrID("LOSE") == &triggers[1]);
	Check("trigger: the first match wins", TriggerTypeClass::FindByNameOrID("win") == &triggers[0]);
	Check("trigger missing", TriggerTypeClass::FindByNameOrID("Draw") == nullptr);
	Check("trigger null", TriggerTypeClass::FindByNameOrID(nullptr) == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

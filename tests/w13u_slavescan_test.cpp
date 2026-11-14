// SlaveManagerClass::StartScanning (wave 13b, upper range). Expected values
// by hand from the disassembly of 0x6B0CC0: only a Ready manager changes;
// it turns Scanning with LastScanFrame 0x7FFFFFFF, and every node that is
// not Dead and has a slave has that slave guard (slot 244), from the last
// node down.
// VERIFIES 0x6B0CC0
#include "fakes.h"

#include "game/globals.h"
#include "rules/rulesclass.h"
#include "spawn/slavemanagerclass.h"

#include <cstdio>
#include <memory>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string order;

class CountingSlave : public FakeInfantry
{
public:
	explicit CountingSlave(char name) : Name(name) {}
	void Guard() override
	{
		++Guards;
		order += Name;
	}
	char Name;
	int Guards = 0;
};

} // namespace

int main()
{
	RulesClass * const savedRules = RulesClass::Instance;
	auto rules = std::make_unique<RulesClass>();
	RulesClass::Instance = rules.get();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 300;
	{
		CountingSlave a('a');
		CountingSlave b('b');
		CountingSlave c('c');
		SlaveControl n0{};
		SlaveControl n1{};
		SlaveControl n2{};
		SlaveControl n3{};
		SlaveControl * nodes[4] = {&n0, &n1, &n2, &n3};
		SlaveManagerClass manager{};
		LentNodes lentManager(manager.SlaveNodes);
		manager.SlaveNodes.Items = nodes;
		manager.SlaveNodes.Count = 4;
		n0.Slave = &a;
		n0.State = SlaveControl::Harvesting;
		n1.Slave = &b;
		n1.State = SlaveControl::Dead;
		n2.Slave = nullptr;
		n2.State = SlaveControl::Unknown;
		n3.Slave = &c;
		n3.State = SlaveControl::Unknown;

		for (int state : {int(SlaveManagerClass::Scanning), int(SlaveManagerClass::Working),
				int(SlaveManagerClass::PackingUp)}) {
			manager.State = state;
			manager.LastScanFrame = 7;
			manager.StartScanning();
			Check("not Ready: nothing", manager.State == state && manager.LastScanFrame == 7 && order.empty());
		}
		manager.State = SlaveManagerClass::Ready;
		manager.StartScanning();
		Check("Ready: Scanning, no scan planned", manager.State == SlaveManagerClass::Scanning
			&& manager.LastScanFrame == 0x7FFFFFFF);
		Check("the living slaves guard, last node first", order == "ca" && a.Guards == 1 && c.Guards == 1);
		Check("not the dead node's slave", b.Guards == 0);
		// Again: not Ready any more.
		manager.StartScanning();
		Check("again: nothing", order == "ca");
		// No nodes: the state alone.
		manager.SlaveNodes.Count = 0;
		manager.State = SlaveManagerClass::Ready;
		manager.StartScanning();
		Check("no nodes", manager.State == SlaveManagerClass::Scanning && order == "ca");
		manager.SlaveNodes.Count = 4;
		n0 = n1 = n2 = n3 = SlaveControl{};
	}
	Unsorted::CurrentFrame = savedFrame;
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

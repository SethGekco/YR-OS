// VERIFIES 0x724FA0 (ToolTipIndexClass::Is_Archive_Same)
// VERIFIES 0x724FC0 (ToolTipIndexClass::Search_For_Node)
// VERIFIES 0x725070 (ToolTipIndexClass::Search_Sorted)
// VERIFIES 0x7248C0 (ToolTipManager::Find)
// VERIFIES 0x724730 (ToolTipManager::Remove)
// VERIFIES 0x724580 (ToolTipManager::Add)
// VERIFIES 0x6CE0B0 (SuperClass::Reset)
// VERIFIES 0x6CB830 (SuperClass::StopPreclickAnim)
// VERIFIES 0x6CE020 (SuperClass::ComputeCRC)
// VERIFIES 0x62AF70 (ParasiteClass::~ParasiteClass)
// The tool tip manager's index by gadget id (with its signed sort under an
// unsigned search), the superweapon's restart and checksum, and the
// parasite's destructor. Expected values are worked out by hand from the
// pseudocode; the checksum is compared with an engine fed the same values
// by hand.
#include "fakes.h"

#include "anim/animclass.h"
#include "game/globals.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "runtime/crc.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "trigger/destroyedobjects.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

ToolTip MakeTip(unsigned id, int x, char const * text, bool flag)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{x, x + 1, x + 2, x + 3};
	tip.Text = text;
	tip.Unknown_18 = flag;
	return tip;
}

bool SameTip(ToolTip const & tip, unsigned id, int x, char const * text, bool flag)
{
	return tip.GadgetID == id && tip.Bounds.X == x && tip.Bounds.Y == x + 1 && tip.Bounds.Width == x + 2
		&& tip.Bounds.Height == x + 3 && tip.Text == text && tip.Unknown_18 == flag;
}

using Node = ToolTipIndexClass::Node;

void TestIndex()
{
	// 0x725070: the bare binary search, unsigned.
	{
		Node odd[3] = {{1, nullptr}, {5, nullptr}, {9, nullptr}};
		Check("search: three pairs, each found", ToolTipIndexClass::Search_Sorted(odd, 3, 1u) == &odd[0]
			&& ToolTipIndexClass::Search_Sorted(odd, 3, 5u) == &odd[1]
			&& ToolTipIndexClass::Search_Sorted(odd, 3, 9u) == &odd[2]);
		Check("search: absent ids", ToolTipIndexClass::Search_Sorted(odd, 3, 0u) == nullptr
			&& ToolTipIndexClass::Search_Sorted(odd, 3, 4u) == nullptr
			&& ToolTipIndexClass::Search_Sorted(odd, 3, 6u) == nullptr
			&& ToolTipIndexClass::Search_Sorted(odd, 3, 10u) == nullptr);
		Check("search: only `count` pairs are looked at", ToolTipIndexClass::Search_Sorted(odd, 2, 9u) == nullptr
			&& ToolTipIndexClass::Search_Sorted(odd, 2, 5u) == &odd[1]
			&& ToolTipIndexClass::Search_Sorted(odd, 1, 1u) == &odd[0]
			&& ToolTipIndexClass::Search_Sorted(odd, 1, 5u) == nullptr);
		Check("search: no pairs", ToolTipIndexClass::Search_Sorted(odd, 0, 1u) == nullptr);
		Node even[4] = {{1, nullptr}, {5, nullptr}, {9, nullptr}, {12, nullptr}};
		bool all = true;
		for (int i = 0; i < 4; ++i) {
			all = all && ToolTipIndexClass::Search_Sorted(even, 4, even[i].ID) == &even[i];
		}
		Check("search: four pairs, each found", all && ToolTipIndexClass::Search_Sorted(even, 4, 11u) == nullptr);
		// Ids of 0x80000000 and more are large numbers to the search.
		Node high[3] = {{1, nullptr}, {2, nullptr}, {0x80000000u, nullptr}};
		Check("search: unsigned order", ToolTipIndexClass::Search_Sorted(high, 3, 0x80000000u) == &high[2]
			&& ToolTipIndexClass::Search_Sorted(high, 3, 1u) == &high[0]);
		// ... and negative ones to the sort, which puts them first, where
		// the search does not look for them: 1 <= 0x80000000 sends it to
		// the right half.
		Node sorted[3] = {{0x80000000u, nullptr}, {1, nullptr}, {2, nullptr}};
		Check("search: a table in signed order misses the high id",
			ToolTipIndexClass::Search_Sorted(sorted, 3, 0x80000000u) == nullptr
			&& ToolTipIndexClass::Search_Sorted(sorted, 3, 1u) == &sorted[1]
			&& ToolTipIndexClass::Search_Sorted(sorted, 3, 2u) == &sorted[2]);
	}
	// The comparator the sort uses: signed.
	{
		Node const low{3, nullptr};
		Node const mid{7, nullptr};
		Node const high{0x80000000u, nullptr};
		Check("compare: plain ids", ToolTipIndexClass::Compare(&low, &mid) == -1
			&& ToolTipIndexClass::Compare(&mid, &low) == 1 && ToolTipIndexClass::Compare(&mid, &mid) == 0);
		Check("compare: 0x80000000 is the smallest", ToolTipIndexClass::Compare(&high, &low) == -1
			&& ToolTipIndexClass::Compare(&low, &high) == 1 && ToolTipIndexClass::Compare(&high, &high) == 0);
	}
	// 0x724FA0 and 0x724FC0 on a table built by hand (the destructor
	// frees it).
	{
		ToolTip a, b, c;
		ToolTipIndexClass index;
		index.IndexTable = static_cast<Node *>(::operator new(4 * sizeof(Node)));
		index.IndexTable[0] = Node{9, &a};
		index.IndexTable[1] = Node{1, &b};
		index.IndexTable[2] = Node{5, &c};
		index.IndexTable[3] = Node{0, nullptr};
		index.IndexCount = 3;
		index.IndexSize = 4;
		Check("archive: none", !index.Is_Archive_Same(9u) && !index.Is_Archive_Same(0u));
		index.Archive = &index.IndexTable[0];
		Check("archive: the pair found last", index.Is_Archive_Same(9u) && !index.Is_Archive_Same(1u));

		// The first search sorts, and the sort forgets the archive.
		Node * const found = index.Search_For_Node(5u);
		Check("search for: sorts first", index.IsSorted && index.IndexTable[0].ID == 1
			&& index.IndexTable[1].ID == 5 && index.IndexTable[2].ID == 9
			&& index.IndexTable[0].Data == &b && index.IndexTable[1].Data == &c && index.IndexTable[2].Data == &a);
		Check("search for: the pair", found == &index.IndexTable[1] && found->Data == &c);
		Check("search for: the sort forgets the archive", index.Archive == nullptr);
		Check("search for: the search does not set the archive", !index.Is_Archive_Same(5u));
		Check("search for: an absent id", index.Search_For_Node(4u) == nullptr);
		// A sorted table keeps its archive.
		index.Archive = &index.IndexTable[2];
		Check("search for: sorted already", index.Search_For_Node(1u) == &index.IndexTable[0]
			&& index.Archive == &index.IndexTable[2] && index.Is_Archive_Same(9u));
		// An empty table is not even sorted.
		index.IndexCount = 0;
		index.IsSorted = false;
		Check("search for: an empty table", index.Search_For_Node(1u) == nullptr && !index.IsSorted
			&& index.Archive == &index.IndexTable[2]);
	}
}

void TestToolTips()
{
	char const * const labelA = "TXT_A";
	char const * const labelB = "TXT_B";
	{
		ToolTipManager tips{};
		ToolTipIndexClass & index = tips.ToolTipIndex;
		ToolTip out = MakeTip(77, 700, labelB, true);

		// Nothing registered.
		Check("empty: nothing found", !tips.Find(5, &out) && !tips.Find(0, nullptr)
			&& SameTip(out, 77, 700, labelB, true));
		tips.Remove(5);
		Check("empty: nothing removed", tips.ToolTips.Count == 0 && index.IndexCount == 0);

		// 0x724580.
		ToolTip const thirty = MakeTip(30, 300, labelA, true);
		Check("add: 30", tips.Add(thirty));
		Check("add: the table starts at ten pairs", index.IndexSize == 10 && index.IndexCount == 1
			&& index.IndexTable != nullptr);
		Check("add: 10 and 20", tips.Add(MakeTip(10, 100, nullptr, false)) && tips.Add(MakeTip(20, 200, labelB, false)));
		Check("add: three tips", tips.ToolTips.Count == 3 && index.IndexCount == 3 && index.IndexSize == 10);
		Check("add: the stored tip is a copy", tips.ToolTips.Items[0] != &thirty
			&& SameTip(*tips.ToolTips.Items[0], 30, 300, labelA, true)
			&& SameTip(*tips.ToolTips.Items[1], 10, 100, nullptr, false)
			&& SameTip(*tips.ToolTips.Items[2], 20, 200, labelB, false));
		Check("add: the newest pair is last and the table counts as unsorted", !index.IsSorted
			&& index.IndexTable[2].ID == 20 && index.IndexTable[2].Data == tips.ToolTips.Items[2]);
		// A second tip for an id is refused; the search for it sorts the
		// table and remembers the pair.
		Check("add: 20 again is refused", !tips.Add(MakeTip(20, 999, labelA, true)));
		Check("add: the refusal sorted the table", index.IsSorted && index.IndexTable[0].ID == 10
			&& index.IndexTable[1].ID == 20 && index.IndexTable[2].ID == 30);
		Check("add: and remembers the pair", index.Archive == &index.IndexTable[1]);
		Check("add: nothing was stored", tips.ToolTips.Count == 3 && index.IndexCount == 3
			&& SameTip(*tips.ToolTips.Items[2], 20, 200, labelB, false));
		// The remembered pair answers before any search: with the table
		// marked unsorted a search would sort it and mark it sorted.
		index.IsSorted = false;
		Check("add: refused by the remembered pair", !tips.Add(MakeTip(20, 999, labelA, true)) && !index.IsSorted
			&& index.Archive == &index.IndexTable[1]);
		index.IsSorted = true;

		// 0x7248C0.
		Check("find: 10", tips.Find(10, &out) && SameTip(out, 10, 100, nullptr, false));
		Check("find: remembers the pair", index.Archive == &index.IndexTable[0]);
		Check("find: an absent id", !tips.Find(99, &out) && SameTip(out, 10, 100, nullptr, false)
			&& index.Archive == &index.IndexTable[0]);
		Check("find: without a place for the copy", tips.Find(30, nullptr) && index.Archive == &index.IndexTable[2]);
		Check("find: 30", tips.Find(30, &out) && SameTip(out, 30, 300, labelA, true));
		// The copy is the stored tip's, not the remembered id's: the
		// remembered pair answers without a search.
		index.IsSorted = false;
		Check("find: by the remembered pair", tips.Find(30, &out) && !index.IsSorted);
		index.IsSorted = true;

		// Eight more: the eleventh pair doubles the table.
		bool added = true;
		for (unsigned id = 40; id <= 100; id += 10) {
			added = added && tips.Add(MakeTip(id, static_cast<int>(id) * 10, labelA, false));
		}
		Check("add: ten tips fill the table", added && index.IndexCount == 10 && index.IndexSize == 10
			&& tips.ToolTips.Count == 10);
		Check("add: the eleventh doubles it", tips.Add(MakeTip(110, 1100, labelB, true)) && index.IndexCount == 11
			&& index.IndexSize == 20 && tips.ToolTips.Count == 11);
		Check("add: the new table forgets the remembered pair", index.Archive == nullptr);
		bool found = true;
		for (unsigned id = 10; id <= 110; id += 10) {
			ToolTip copy;
			found = found && tips.Find(id, &copy) && copy.GadgetID == id
				&& copy.Bounds.X == static_cast<int>(id) * 10;
		}
		Check("find: all eleven", found);
		Check("find: neighbours of the ids", !tips.Find(9, nullptr) && !tips.Find(11, nullptr)
			&& !tips.Find(111, nullptr) && !tips.Find(0x80000000u, nullptr));

		// 0x724730. The tip on screen goes away first.
		ToolTip * const twenty = tips.ToolTips.Items[2];
		ToolTip * const forty = tips.ToolTips.Items[3];
		Check("remove: the tips in the order added", twenty->GadgetID == 20 && forty->GadgetID == 40);
		tips.CurrentToolTip = twenty;
		tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 3, 4};
		tips.Remove(20);
		Check("remove: the tip on screen goes", tips.CurrentToolTip == nullptr
			&& tips.CurrentToolTipData.Dimension.X == 0 && tips.CurrentToolTipData.Dimension.Y == 0
			&& tips.CurrentToolTipData.Dimension.Width == 0 && tips.CurrentToolTipData.Dimension.Height == 0);
		Check("remove: one tip fewer", tips.ToolTips.Count == 10 && index.IndexCount == 10);
		Check("remove: the later tips move down", tips.ToolTips.Items[2] == forty
			&& tips.ToolTips.Items[1]->GadgetID == 10 && tips.ToolTips.Items[9]->GadgetID == 110);
		Check("remove: the pairs move down and the freed one is zeroed", index.IndexTable[0].ID == 10
			&& index.IndexTable[1].ID == 30 && index.IndexTable[9].ID == 110
			&& index.IndexTable[10].ID == 0 && index.IndexTable[10].Data == nullptr);
		Check("remove: forgets the remembered pair", index.Archive == nullptr);
		Check("remove: no longer found", !tips.Find(20, nullptr) && tips.Find(10, nullptr) && tips.Find(30, nullptr));
		// Another tip on screen stays.
		tips.CurrentToolTip = forty;
		tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 3, 4};
		tips.Remove(30);
		Check("remove: another tip stays on screen", tips.CurrentToolTip == forty
			&& tips.CurrentToolTipData.Dimension.X == 1 && tips.ToolTips.Count == 9 && index.IndexCount == 9
			&& tips.ToolTips.Items[0]->GadgetID == 10 && tips.ToolTips.Items[1] == forty);
		// An id that is not registered.
		tips.Remove(20);
		tips.Remove(999);
		Check("remove: an absent id changes nothing", tips.CurrentToolTip == forty && tips.ToolTips.Count == 9
			&& index.IndexCount == 9);
		// A removed id can be registered again.
		Check("add: 20 once more", tips.Add(MakeTip(20, 222, labelA, false)) && tips.Find(20, &out)
			&& SameTip(out, 20, 222, labelA, false) && tips.ToolTips.Count == 10);

		tips.CurrentToolTip = nullptr;
		for (unsigned id = 10; id <= 110; id += 10) {
			tips.Remove(id);
		}
		Check("remove: all gone", tips.ToolTips.Count == 0 && index.IndexCount == 0 && index.IndexSize == 20);
	}
	// Remove on a table that was never sorted.
	{
		ToolTipManager tips{};
		Check("unsorted: add 7 and 3", tips.Add(MakeTip(7, 70, nullptr, false)) && tips.Add(MakeTip(3, 30, nullptr, false)));
		ToolTip * const three = tips.ToolTips.Items[1];
		tips.Remove(7);
		Check("unsorted: 7 removed", tips.ToolTips.Count == 1 && tips.ToolTips.Items[0] == three
			&& tips.ToolTipIndex.IndexCount == 1 && tips.ToolTipIndex.IndexTable[0].ID == 3
			&& tips.ToolTipIndex.IndexTable[0].Data == three && tips.ToolTipIndex.IsSorted);
		tips.Remove(3);
		Check("unsorted: 3 removed", tips.ToolTips.Count == 0 && tips.ToolTipIndex.IndexCount == 0);
	}
	// The quirk: sorted signed, searched unsigned. An id of 0x80000000 or
	// more next to smaller ones is not found although it is registered.
	{
		ToolTipManager tips{};
		Check("quirk: add 1, 2 and 0x80000000", tips.Add(MakeTip(1, 10, nullptr, false))
			&& tips.Add(MakeTip(2, 20, nullptr, false)) && tips.Add(MakeTip(0x80000000u, 30, nullptr, false)));
		Check("quirk: the high id is not found", !tips.Find(0x80000000u, nullptr));
		Check("quirk: it was sorted to the front", tips.ToolTipIndex.IndexTable[0].ID == 0x80000000u
			&& tips.ToolTipIndex.IndexTable[1].ID == 1 && tips.ToolTipIndex.IndexTable[2].ID == 2);
		Check("quirk: the small ids are found", tips.Find(1, nullptr) && tips.Find(2, nullptr));
		tips.Remove(0x80000000u);
		Check("quirk: nor removed", tips.ToolTips.Count == 3);
		tips.Remove(1);
		tips.Remove(2);
		Check("quirk: alone it is found", tips.ToolTips.Count == 1 && tips.Find(0x80000000u, nullptr));
		tips.Remove(0x80000000u);
		Check("quirk: and removed", tips.ToolTips.Count == 0 && tips.ToolTipIndex.IndexCount == 0);
	}
}

bool TimerIs(CDTimerClass const & timer, int start, int left)
{
	return timer.StartTime == start && timer.TimeLeft == left;
}

void TestSuper()
{
	static SuperWeaponTypeClass type;
	static SuperClass super{};
	type.RechargeTime = 300;
	super.Type = &type;
	super.CustomChargeTime = -1;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	AbstractClass * const self = &super;
	{
		FakeAnim anim;
		int const before = watchers.Count;

		// 0x6CE0B0 with an animation and a running timer.
		anim.RemainingIterations = 5;
		super.Animation = &anim;
		watchers.AddItem(self);
		super.IsReady = true;
		super.CameoChargeState = 7;
		super.RechargeTimer.StartTime = 40;
		super.RechargeTimer.TimeLeft = 10;
		super.Reset();
		Check("reset: the animation ends after this loop", anim.RemainingIterations == 0);
		Check("reset: and is forgotten", super.Animation == nullptr && !super.AnimationGotInvalid);
		Check("reset: off the animation list", watchers.Count == before && watchers.FindItemIndex(self) == -1);
		Check("reset: not ready, no cameo state", !super.IsReady && super.CameoChargeState == -1);
		Check("reset: the timer restarts with the type's time", TimerIs(super.RechargeTimer, 100, 300));

		// A stopped timer stays stopped, with the full time.
		super.RechargeTimer.StartTime = -1;
		super.RechargeTimer.TimeLeft = 10;
		super.IsReady = true;
		super.Reset();
		Check("reset: a stopped timer stays stopped", TimerIs(super.RechargeTimer, -1, 300) && !super.IsReady);
		// The custom time, when there is one.
		super.CustomChargeTime = 120;
		super.RechargeTimer.StartTime = 40;
		super.Reset();
		Check("reset: the custom time", TimerIs(super.RechargeTimer, 100, 120));
		super.CustomChargeTime = 0;
		super.Reset();
		Check("reset: a custom time of 0", TimerIs(super.RechargeTimer, 100, 0));
		// A negative time: a running timer takes it as it is, a stopped
		// one ends with 0.
		super.CustomChargeTime = -5;
		super.Reset();
		Check("reset: a negative time on a running timer", TimerIs(super.RechargeTimer, 100, -5));
		super.RechargeTimer.StartTime = -1;
		super.Reset();
		Check("reset: a negative time on a stopped timer", TimerIs(super.RechargeTimer, -1, 0));
		super.CustomChargeTime = -1;

		// Without an animation the list is left alone ...
		watchers.AddItem(self);
		super.Reset();
		Check("reset: no animation, stays listed", watchers.Count == before + 1);
		// ... unless an earlier animation had died.
		super.AnimationGotInvalid = true;
		super.Reset();
		Check("reset: a dead animation's listing goes", watchers.Count == before && !super.AnimationGotInvalid);
		// Both: listed twice, both go.
		watchers.AddItem(self);
		watchers.AddItem(self);
		anim.RemainingIterations = 9;
		super.Animation = &anim;
		super.AnimationGotInvalid = true;
		super.Reset();
		Check("reset: both listings go", watchers.Count == before && watchers.FindItemIndex(self) == -1
			&& anim.RemainingIterations == 0 && super.Animation == nullptr && !super.AnimationGotInvalid);
		// Flagged and not listed: only the flag.
		super.AnimationGotInvalid = true;
		super.Reset();
		Check("reset: flagged but not listed", watchers.Count == before && !super.AnimationGotInvalid);

		// 0x6CB830.
		super.IsPresent = true;
		super.IsReady = false;
		super.IsSuspended = false;
		super.CameoChargeState = 7;
		super.ChargeDrainState = 5;
		super.RechargeTimer.StartTime = -1;
		super.RechargeTimer.TimeLeft = 10;
		Check("stop: present, not ready, not held", super.StopPreclickAnim(true));
		Check("stop: the timer runs with the full time, even if it was stopped",
			TimerIs(super.RechargeTimer, 100, 300) && super.CameoChargeState == -1);
		Check("stop: the drain state of a plain weapon is left", super.ChargeDrainState == 5);
		type.UseChargeDrain = true;
		super.CustomChargeTime = 55;
		Check("stop: the argument is not read", super.StopPreclickAnim(false));
		Check("stop: a charge-drain weapon starts over", super.ChargeDrainState == 0
			&& TimerIs(super.RechargeTimer, 100, 55));
		type.UseChargeDrain = false;
		super.CustomChargeTime = -1;

		// Held: only a two-click weapon restarts.
		super.IsSuspended = true;
		super.CameoChargeState = 7;
		super.RechargeTimer.StartTime = -1;
		super.RechargeTimer.TimeLeft = 10;
		Check("stop: held", !super.StopPreclickAnim(true) && TimerIs(super.RechargeTimer, -1, 10)
			&& super.CameoChargeState == 7);
		type.PreClick = true;
		Check("stop: held, two-click weapon", super.StopPreclickAnim(true) && TimerIs(super.RechargeTimer, 100, 300)
			&& super.CameoChargeState == -1 && super.IsSuspended);
		type.PreClick = false;
		super.IsSuspended = false;
		// Ready, or not there.
		super.IsReady = true;
		super.CameoChargeState = 7;
		super.RechargeTimer.StartTime = 60;
		super.RechargeTimer.TimeLeft = 10;
		Check("stop: ready", !super.StopPreclickAnim(true) && TimerIs(super.RechargeTimer, 60, 10)
			&& super.CameoChargeState == 7 && super.IsReady);
		super.IsReady = false;
		super.IsPresent = false;
		// The animation goes in every case.
		anim.RemainingIterations = 4;
		super.Animation = &anim;
		watchers.AddItem(self);
		Check("stop: not present", !super.StopPreclickAnim(true) && TimerIs(super.RechargeTimer, 60, 10)
			&& super.CameoChargeState == 7);
		Check("stop: the animation is dropped all the same", anim.RemainingIterations == 0
			&& super.Animation == nullptr && watchers.Count == before);
		super.AnimationGotInvalid = true;
		watchers.AddItem(self);
		super.IsPresent = true;
		Check("stop: a dead animation's listing goes", super.StopPreclickAnim(true) && watchers.Count == before
			&& !super.AnimationGotInvalid);

		// 0x6CE020.
		super.UniqueID = 0x1234;
		super.IsPresent = true;
		super.IsOneTime = false;
		super.IsReady = true;
		super.CameoChargeState = 7;
		super.ChargeDrainState = 2;
		super.CanHold = true;
		super.AnimationGotInvalid = false;
		unsigned plain;
		{
			CRCEngine own;
			super.ComputeCRC(own);
			CRCEngine model;
			super.AbstractClass::ComputeCRC(model);
			model(true);
			model(false);
			model(true);
			model(7);
			model(2);
			model(true);
			model(false);
			plain = own();
			Check("crc: without an animation", plain == model());
		}
		// What is not in it.
		{
			super.IsSuspended = !super.IsSuspended;
			super.ReadyFrame += 5;
			super.CustomChargeTime = 44;
			super.RechargeTimer.TimeLeft += 3;
			CRCEngine own;
			super.ComputeCRC(own);
			Check("crc: the timer, the hold and the custom time are not in it", own() == plain);
			super.IsSuspended = false;
			super.CustomChargeTime = -1;
		}
		{
			super.IsPresent = false;
			super.IsOneTime = true;
			super.IsReady = false;
			super.CameoChargeState = -1;
			super.ChargeDrainState = 0;
			super.CanHold = false;
			super.AnimationGotInvalid = true;
			CRCEngine own;
			super.ComputeCRC(own);
			CRCEngine model;
			super.AbstractClass::ComputeCRC(model);
			model(false);
			model(true);
			model(false);
			model(-1);
			model(0);
			model(false);
			model(true);
			Check("crc: the other values", own() == model() && own() != plain);
		}
		// With an animation: its loops left, the byte as an int (200, not
		// -56), and its id.
		{
			anim.UniqueID = 0x77;
			anim.RemainingIterations = 200;
			super.Animation = &anim;
			CRCEngine own;
			super.ComputeCRC(own);
			CRCEngine model;
			super.AbstractClass::ComputeCRC(model);
			model(false);
			model(true);
			model(false);
			model(-1);
			model(0);
			model(false);
			model(true);
			model(200);
			model(0x77);
			Check("crc: with an animation", own() == model());
			super.Animation = nullptr;
		}
		super.AnimationGotInvalid = false;
		Check("super: the animation list is as it was", watchers.Count == before);
	}
	Unsorted::CurrentFrame = savedFrame;
}

void TestParasiteDestructor()
{
	alignas(ParasiteClass) static unsigned char raw[4][sizeof(ParasiteClass)];
	DynamicVectorClass<AbstractClass *> & watchers = PointerExpiredNotification::NotifyInvalidAnim.Array;
	DynamicVectorClass<ParasiteClass *> & all = ParasiteClass::Array;
	FakeFoot drone(AbstractType::Unit);
	FakeAnim grapple;
	int const before = all.Count;
	int const listed = watchers.Count;

	ParasiteClass * const first = new (raw[0]) ParasiteClass(&drone);
	ParasiteClass * const second = new (raw[1]) ParasiteClass(&drone);
	ParasiteClass * const third = new (raw[2]) ParasiteClass(&drone);
	ParasiteClass * const fourth = new (raw[3]) ParasiteClass(&drone);
	// The list's view of the two, taken while they live.
	AbstractClass * const firstBase = first;
	AbstractClass * const thirdBase = third;
	Check("parasite: four listed", all.Count == before + 4 && all.Items[before] == first
		&& all.Items[before + 3] == fourth);

	// A grapple animation is destroyed; a parasite whose animation has not
	// died is not taken off the animation list.
	first->GrappleAnim = &grapple;
	first->GrappleState = 2;
	first->GrappleAnimFrame = 7;
	first->GrappleAnimDelay = 3;
	watchers.AddItem(first);
	first->~ParasiteClass();
	Check("parasite: the grapple animation is destroyed", grapple.UnInits == 1);
	Check("parasite: leaves the list of parasites", all.Count == before + 3 && all.Items[before] == second
		&& all.Items[before + 1] == third && all.Items[before + 2] == fourth);
	Check("parasite: stays on the animation list without the flag", watchers.Count == listed + 1);
	watchers.RemoveItem(watchers.FindItemIndex(firstBase));

	// One whose animation had died leaves the animation list too.
	third->GrappleAnimGotInvalid = true;
	watchers.AddItem(third);
	third->~ParasiteClass();
	Check("parasite: a dead animation's listing goes", watchers.Count == listed
		&& watchers.FindItemIndex(thirdBase) == -1);
	Check("parasite: from the middle of the list", all.Count == before + 2 && all.Items[before] == second
		&& all.Items[before + 1] == fourth);
	Check("parasite: no animation, nothing destroyed", grapple.UnInits == 1);

	// Flagged but not listed, and not in the list of parasites either:
	// nothing else is removed.
	all.RemoveItem(all.FindItemIndex(second));
	second->GrappleAnimGotInvalid = true;
	second->~ParasiteClass();
	Check("parasite: one that is in neither list", all.Count == before + 1 && all.Items[before] == fourth
		&& watchers.Count == listed);

	fourth->~ParasiteClass();
	Check("parasite: the last one", all.Count == before && watchers.Count == listed);

	// The slot is the deleting destructor.
	ParasiteClass * const heap = new ParasiteClass(&drone);
	AbstractClass * const base = heap;
	Check("parasite: a new one is listed", all.Count == before + 1 && all.Items[before] == heap);
	delete base;
	Check("parasite: deleted through the base", all.Count == before);
}

} // namespace

int main()
{
	int const savedDestroyed = DestroyedObjects.Count;

	TestIndex();
	TestToolTips();
	TestSuper();
	TestParasiteDestructor();

	DestroyedObjects.Count = savedDestroyed;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}

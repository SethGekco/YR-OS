// The online lists' exit routines (wave 26, w26b12): GlobalList's
// destructor, which the CRT's atexit list runs for fifteen of the online
// code's global lists, and the six online dictionaries' (markers only:
// the inline ~Dictionary) (the marker sits on each static's definition). A
// list made in storage, filled by Insert, then destroyed: each Wstring
// element destroyed (~Wstring, its text freed), Count 0, the block freed,
// Items and Capacity left as they were; no element destructor for the
// record and int lists (their types are trivially destructible: the
// executable's routines have no loop). Expected values by hand from the
// disassembly.
// VERIFIES 0x77B920
// VERIFIES 0x77B960
// VERIFIES 0x77B9A0
// VERIFIES 0x77B9E0
// VERIFIES 0x77BA20
// VERIFIES 0x77C370
// VERIFIES 0x77C5A0
// VERIFIES 0x77C600
// VERIFIES 0x77C660
// VERIFIES 0x77C6C0
// VERIFIES 0x77C720
// VERIFIES 0x77C780
// VERIFIES 0x77C7E0
// VERIFIES 0x77C840
// VERIFIES 0x77C8A0
// VERIFIES 0x77BAE0
// VERIFIES 0x77BCB0
// VERIFIES 0x77BE80
// VERIFIES 0x77C050
// VERIFIES 0x77C220
// VERIFIES 0x77C450
#include "runtime/dictionary.h"
#include "runtime/wstring.h"
#include "wol/dictionaries.h"
#include "wol/flowinit.h"
#include "session/wol.h"
#include "wol/lists.h"
#include "wol/lobbyscreen.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <type_traits>

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The nine globals' types: not trivially destructible (their exit
// routines are the destructor).
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Servers)>, "0x77B920");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::LobbyChannels)>, "0x77B960");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Channels)>, "0x77B9A0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Users)>, "0x77B9E0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::ChannelListRequests)>, "0x77BA20");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::TeamQueries)>, "0x77C370");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::LocaleQueries)>, "0x77C5A0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB73BD8)>, "0x77C600");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB736F8)>, "0x77C660");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB76B00)>, "0x77C6C0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB76510)>, "0x77C720");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB73AE8)>, "0x77C780");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB77820)>, "0x77C7E0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB73708)>, "0x77C840");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::BattlesB76188)>, "0x77C8A0");
// The six dictionaries' exit routines are ~Dictionary in line (its own
// tests pin its body; tests/w26d01_unstage.h).
static_assert(!std::is_trivially_destructible_v<decltype(WOL::TournamentLadders)>, "0x77BAE0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::QuickLadders)>, "0x77BCB0");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Ladders)>, "0x77BE80");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Highscores)>, "0x77C050");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Teams)>, "0x77C220");
static_assert(!std::is_trivially_destructible_v<decltype(WOL::Locales)>, "0x77C450");
// The 23-byte routines free the block without a loop: their elements
// have nothing to destroy.
static_assert(std::is_trivially_destructible_v<WOL::TServer>, "TServer");
static_assert(std::is_trivially_destructible_v<WOL::TChannel>, "TChannel");
static_assert(std::is_trivially_destructible_v<WOL::TUser>, "TUser");
static_assert(std::is_same_v<decltype(WOL::Servers), WOL::GlobalList<WOL::TServer>>, "Servers");
static_assert(std::is_same_v<decltype(WOL::Users), WOL::GlobalList<WOL::TUser>>, "Users");
static_assert(std::is_same_v<decltype(WOL::ChannelListRequests), WOL::GlobalList<int>>, "ChannelListRequests");
static_assert(std::is_same_v<decltype(WOL::LobbyChannels), WOL::GlobalList<WOL::TChannel>>, "LobbyChannels");
static_assert(std::is_same_v<decltype(WOL::Channels), WOL::GlobalList<WOL::TChannel>>, "Channels");
static_assert(std::is_same_v<decltype(WOL::BattlesB736F8), WOL::GlobalList<Wstring>>, "BattlesB736F8");

// A list of T made in storage, `count` elements inserted, destroyed.
template<class T, class Make>
void TestList(char const * name, int count, Make make, bool wstrings)
{
	using List = WOL::GlobalList<T>;
	alignas(List) unsigned char storage[sizeof(List)];
	List * const list = new (storage) List;
	void * texts[4] = {};
	for (int i = 0; i < count; ++i) {
		T const item = make(i);
		list->Insert(item, list->Count);
	}
	if constexpr (std::is_same_v<T, Wstring>) {
		for (int i = 0; i < count && i < 4; ++i) {
			texts[i] = list->Items[i].PeekBuffer();
		}
	}
	void * const items = list->Items;
	int const capacity = list->Capacity;
	bool const filled = list->Count == count && (count == 0 || items != nullptr);
	FreedCount = 0;
	Watching = true;
	list->~List();
	Watching = false;
	char what[128];
	std::snprintf(what, sizeof(what), "%s: filled, then the block freed", name);
	Check(what, filled && (items == nullptr || WasFreed(items)));
	std::snprintf(what, sizeof(what), "%s: Count 0, Items and Capacity kept", name);
	Check(what, list->Count == 0 && list->Items == items && list->Capacity == capacity);
	if (wstrings) {
		bool all = true;
		for (int i = 0; i < count && i < 4; ++i) {
			all = all && texts[i] != nullptr && WasFreed(texts[i]);
		}
		std::snprintf(what, sizeof(what), "%s: each text freed", name);
		Check(what, all && FreedCount == count + (items != nullptr ? 1 : 0));
	} else {
		std::snprintf(what, sizeof(what), "%s: only the block freed", name);
		Check(what, FreedCount == (items != nullptr ? 1 : 0));
	}
}

} // namespace

int main()
{
	TestList<int>("ints", 3, [](int i) { return i + 7; }, false);
	TestList<WOL::TServer>("servers", 2, [](int) { return WOL::TServer{}; }, false);
	TestList<WOL::TChannel>("channels", 1, [](int) { return WOL::TChannel{}; }, false);
	TestList<WOL::TUser>("users", 2, [](int) { return WOL::TUser{}; }, false);
	TestList<Wstring>("names", 3, [](int i) {
		char text[8];
		std::snprintf(text, sizeof(text), "n%d", i);
		return Wstring(text);
	}, true);
	// Empty: nothing destroyed, the null block "freed" (delete of null).
	TestList<Wstring>("empty", 0, [](int) { return Wstring(""); }, true);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}

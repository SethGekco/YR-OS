// The runner of tools/oracle/match: loaded by host.c after the executable
// is mapped and started; runs every registered case (or those the filters
// name) and prints one line per case, then every difference found.
#include "match.h"

#include <algorithm>
#include <cfenv>
#include <cmath>
#include <cstdarg>
#include <cstdlib>
#include <limits>
#include <vector>

#include "runtime/fpu.h"

namespace Match {

namespace {

struct Entry
{
	unsigned Address;
	CaseFunction Function;
	char const * Name;
	int Runs;
};

std::vector<Entry> & Registry()
{
	static std::vector<Entry> entries;
	return entries;
}

Host const * TheHost = nullptr;
std::function<void()> const * Pending = nullptr;

void __cdecl Trampoline()
{
	(*Pending)();
}

struct FloatState
{
	unsigned short X87;
	unsigned Sse;
};

FloatState Save_Float()
{
	FloatState state;
	__asm__ volatile("fnstcw %0" : "=m"(state.X87));
	__asm__ volatile("stmxcsr %0" : "=m"(state.Sse));
	return state;
}

void Restore_Float(FloatState const & state)
{
	__asm__ volatile("fnclex\n fldcw %0" : : "m"(state.X87));
	unsigned sse = state.Sse;
	__asm__ volatile("ldmxcsr %0" : : "m"(sse));
}

// One guarded call; true when it returned.
bool Guarded(std::function<void()> const & call)
{
	Pending = &call;
	bool const faulted = TheHost->CallGuarded(reinterpret_cast<void *>(&Trampoline)) != 0;
	Pending = nullptr;
	return !faulted;
}

} // namespace

std::uint64_t Generator::Next()
{
	std::uint64_t z = (State += 0x9E3779B97F4A7C15ull);
	z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
	z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
	return z ^ (z >> 31);
}

int Generator::Range(int low, int high)
{
	std::uint64_t const span = static_cast<std::uint64_t>(static_cast<std::int64_t>(high) - low) + 1;
	return static_cast<int>(low + static_cast<std::int64_t>(Next() % span));
}

double Generator::Uniform(double low, double high)
{
	return low + (high - low) * (static_cast<double>(Next() >> 11) / 9007199254740992.0);
}

int Generator::AnyInt()
{
	static int const edges[] = {0, 1, -1, 2, -2, 3, 7, 8, 15, 16, 31, 32, 127, 128, 255, 256, -128, -255, -256,
		0x7FFF, 0x8000, 0xFFFF, 0x10000, -0x7FFF, -0x8000, -0x10000, 0x7FFFFFFF, -0x7FFFFFFF - 1, 0x7FFFFFFE,
		-0x7FFFFFFF, 1000, -1000, 1 << 20, 1 << 30};
	switch (Range(0, 3)) {
	case 0: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 1: return Range(-300, 300);
	case 2: return Range(-100000, 100000);
	default: return static_cast<int>(Bits());
	}
}

short Generator::AnyShort()
{
	static short const edges[] = {0, 1, -1, 2, -2, 127, 128, 255, 256, -128, -256, 0x3FFF, 0x4000, 0x7FFF, -0x7FFF,
		-0x8000, 0x2000, -0x2000};
	switch (Range(0, 2)) {
	case 0: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 1: return static_cast<short>(Range(-300, 300));
	default: return static_cast<short>(Bits());
	}
}

double Generator::AnyDouble()
{
	double const inf = std::numeric_limits<double>::infinity();
	static double const edges[] = {0.0, -0.0, 1.0, -1.0, 0.5, -0.5, 2.0, -2.0, 3.141592653589793, -3.141592653589793,
		6.283185307179586, 1.5707963267948966, -1.5707963267948966, 0.1, 1e-300, -1e-300, 1e300, -1e300, 4.9e-324,
		2.2250738585072014e-308, 1.7976931348623157e308, 65536.0, 256.0, 1e9, -1e9, 0.999999999, 1.000000001};
	switch (Range(0, 9)) {
	case 0:
	case 1: return edges[Next() % (sizeof edges / sizeof edges[0])];
	case 2: {
		int const k = Range(0, 2);
		return k == 0 ? inf : k == 1 ? -inf : std::numeric_limits<double>::quiet_NaN();
	}
	case 3:
	case 4:
	case 5: return Uniform(-10.0, 10.0);
	case 6:
	case 7: return Uniform(-1e6, 1e6);
	case 8: return static_cast<double>(Range(-100000, 100000));
	default: {
		std::uint64_t bits = Next();
		double value;
		std::memcpy(&value, &bits, 8);
		return value;
	}
	}
}

float Generator::AnyFloat()
{
	if (Range(0, 9) == 9) {
		unsigned bits = Bits();
		float value;
		std::memcpy(&value, &bits, 4);
		return value;
	}
	return static_cast<float>(AnyDouble());
}

void Generator::Fill(void * bytes, std::size_t count)
{
	unsigned char * p = static_cast<unsigned char *>(bytes);
	for (std::size_t i = 0; i < count; ++i)
		p[i] = static_cast<unsigned char>(Next() >> 56);
}

void Context::Note(char const * format, ...)
{
	char text[1024];
	va_list list;
	va_start(list, format);
	std::vsnprintf(text, sizeof text, format, list);
	va_end(list);
	if (!Inputs.empty())
		Inputs += "; ";
	Inputs += text;
}

bool Context::Theirs(std::function<void()> const & call)
{
	FloatState const ours = Save_Float();
	unsigned short const game = 0x0E7F; // WinMain's, and _ftol's from _cinit on
	__asm__ volatile("fninit\n fldcw %0" : : "m"(game));
	// What the case does with the answer inside the call (a float store)
	// rounds as the game's caller would: toward zero.
	unsigned const chop = 0x7F80;
	__asm__ volatile("ldmxcsr %0" : : "m"(chop));
	bool const returned = Guarded(call);
	Restore_Float(ours);
	if (!returned)
		Skipped = true;
	return returned;
}

bool Context::Ours(std::function<void()> const & call)
{
	FloatState const saved = Save_Float();
	bool const returned = Guarded(call);
	unsigned long const code = *TheHost->FaultCode, eip = *TheHost->FaultEip;
	Restore_Float(saved);
	if (!returned) {
		char text[64];
		std::snprintf(text, sizeof text, "fault 0x%lx at 0x%lx", code, eip);
		Differ("the call", "returns", text);
	}
	return returned;
}

void Context::Expect_Bytes(char const * what, void const * theirs, void const * ours, std::size_t count)
{
	if (std::memcmp(theirs, ours, count) == 0)
		return;
	unsigned char const * a = static_cast<unsigned char const *>(theirs);
	unsigned char const * b = static_cast<unsigned char const *>(ours);
	std::size_t first = 0;
	while (a[first] == b[first])
		++first;
	std::size_t const from = first & ~std::size_t{15};
	std::size_t const length = std::min<std::size_t>(32, count - from);
	char label[160];
	std::snprintf(label, sizeof label, "%s (first at +0x%zx, bytes from +0x%zx)", what, first, from);
	Differ(label, Hex(a + from, length), Hex(b + from, length));
}

void Context::Expect_String(char const * what, char const * theirs, char const * ours)
{
	if (std::strcmp(theirs, ours) != 0)
		Differ(what, std::string("\"") + theirs + "\"", std::string("\"") + ours + "\"");
}

void Context::Differ(char const * what, std::string const & theirs, std::string const & ours)
{
	if (Differences++ < 3) {
		First += "    run " + std::to_string(Run) + ": " + what + ": the executable " + theirs + ", the conversion "
			+ ours + "\n      inputs: " + (Inputs.empty() ? "(none)" : Inputs) + "\n";
	}
}

std::string Context::Hex(void const * bytes, std::size_t count)
{
	std::string text;
	char two[4];
	for (std::size_t i = 0; i < count; ++i) {
		std::snprintf(two, sizeof two, "%02x", static_cast<unsigned char const *>(bytes)[i]);
		if (i && i % 4 == 0)
			text += ' ';
		text += two;
	}
	return text;
}

Registration::Registration(unsigned address, CaseFunction function, char const * name, int runs)
{
	Registry().push_back(Entry{address, function, name, runs});
}

} // namespace Match

extern "C" __declspec(dllexport) int __cdecl Match_Main(Match::Host const * host, int argc, char ** argv)
{
	using namespace Match;
	TheHost = host;
	std::vector<char const *> filters;
	int runs = 0;
	std::uint64_t seed = 1;
	bool nearest = false, list = false;
	for (int i = 0; i < argc; ++i) {
		std::string const a = argv[i];
		if (a == "--runs" && i + 1 < argc)
			runs = std::atoi(argv[++i]);
		else if (a == "--seed" && i + 1 < argc)
			seed = std::strtoull(argv[++i], nullptr, 0);
		else if (a == "--nearest")
			nearest = true;
		else if (a == "--list")
			list = true;
		else
			filters.push_back(argv[i]);
	}
	if (!nearest)
		FPU::Set_Chop_Mode();

	std::vector<Entry> cases = Registry();
	std::stable_sort(cases.begin(), cases.end(), [](Entry const & a, Entry const & b) { return a.Address < b.Address; });
	int ran = 0, differ = 0, skippedAll = 0;
	std::string report;
	for (Entry const & e : cases) {
		if (!filters.empty()) {
			bool wanted = false;
			for (char const * f : filters)
				wanted = wanted || std::strstr(e.Name, f) || std::strtoul(f, nullptr, 16) == e.Address;
			if (!wanted)
				continue;
		}
		if (list) {
			std::printf("0x%06X  %s\n", e.Address, e.Name);
			continue;
		}
		Context c(seed * 0x9E3779B97F4A7C15ull ^ e.Address);
		int const n = runs > 0 ? runs : e.Runs;
		int skipped = 0;
		for (int r = 0; r < n; ++r) {
			c.Run = r;
			c.Inputs.clear();
			c.Skipped = false;
			e.Function(c);
			skipped += c.Skipped;
		}
		++ran;
		std::printf("0x%06X  %-48s %6d runs  %s", e.Address, e.Name, n,
			c.Differences ? "DIFFER" : skipped == n ? "ALL SKIPPED" : "match");
		if (c.Differences)
			std::printf(" (%d runs)", c.Differences);
		if (skipped)
			std::printf("  [%d skipped: the executable faulted]", skipped);
		std::printf("\n");
		std::fflush(stdout);
		if (c.Differences) {
			++differ;
			char head[160];
			std::snprintf(head, sizeof head, "0x%06X %s\n", e.Address, e.Name);
			report += head + c.First;
		}
		if (skipped == n)
			++skippedAll;
	}
	if (list)
		return 0;
	std::printf("\n%d cases: %d match, %d differ, %d never ran (the executable faulted every time); "
		"the conversion in %s; %d of the executable's start-up initializers faulted\n",
		ran, ran - differ - skippedAll, differ, skippedAll, nearest ? "round to nearest" : "chop mode",
		host->StartupFaults);
	if (!report.empty())
		std::printf("\nDifferences:\n%s", report.c_str());
	return differ ? 1 : 0;
}

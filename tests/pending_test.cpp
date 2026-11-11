// The seam device of src/runtime/pending.h (not a game function): install,
// call, return value, remove, the scope guard, and - in a child process -
// that a call without a handler, or with a handler of another signature,
// prints the address and aborts.
#include "runtime/pending.h"

#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>

#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Thing
{
	int Value = 0;
	// A seam the way a class writes one: `this` and the reference travel
	// as pointers.
	int Scaled(int const & factor) { return Pending::Call<int>(0x111110, this, &factor); }
	void Touch() { Pending::Call<void>(0x111120, this); }
};

int PlainHandler(int a, int b)
{
	return a * 10 + b;
}

// Runs `body` in a child whose stderr is a pipe; answers the signal that
// ended the child (0 for a normal exit) and what it wrote.
template<typename F>
int RunChild(F body, std::string & output)
{
	int ends[2];
	if (pipe(ends) != 0) {
		return -1;
	}
	std::fflush(stdout);
	pid_t const child = fork();
	if (child < 0) {
		return -1;
	}
	if (child == 0) {
		close(ends[0]);
		dup2(ends[1], 2);
		close(ends[1]);
		// The abort is wanted: no core file, no handler.
		prctl(PR_SET_DUMPABLE, 0);
		std::signal(SIGABRT, SIG_DFL);
		body();
		_exit(0);
	}
	close(ends[1]);
	char buffer[256];
	ssize_t got;
	while ((got = read(ends[0], buffer, sizeof buffer)) > 0) {
		output.append(buffer, static_cast<std::size_t>(got));
	}
	close(ends[0]);
	int status = 0;
	waitpid(child, &status, 0);
	return WIFSIGNALED(status) ? WTERMSIG(status) : 0;
}

} // namespace

int main()
{
	// Nothing installed at first.
	Check("empty: not installed", !Pending::Installed(0x111100));

	// Install, call, return value.
	Pending::Install(0x111100, [](int a, int b) { return a + b; });
	Check("lambda: installed", Pending::Installed(0x111100));
	Check("lambda: result", Pending::Call<int>(0x111100, 3, 4) == 7);
	Check("lambda: other address not installed", !Pending::Installed(0x111101));

	// A later install replaces the handler; a function pointer works too.
	Pending::Install(0x111100, &PlainHandler);
	Check("function pointer: result", Pending::Call<int>(0x111100, 3, 4) == 34);
	Pending::Install(0x111100, PlainHandler);
	Check("function: result", Pending::Call<int>(0x111100, 5, 6) == 56);

	// A capturing callable and a std::function.
	int calls = 0;
	std::function<int(int, int)> counted = [&calls](int a, int b) {
		++calls;
		return a - b;
	};
	Pending::Install(0x111100, counted);
	Check("std::function: result", Pending::Call<int>(0x111100, 9, 4) == 5);
	Check("std::function: called once", calls == 1);

	// Remove.
	Pending::Remove(0x111100);
	Check("removed: not installed", !Pending::Installed(0x111100));
	Pending::Remove(0x111100); // twice does nothing
	Check("removed twice: not installed", !Pending::Installed(0x111100));

	// Pointers and references travel as pointers; void results.
	{
		Thing thing;
		thing.Value = 6;
		Thing * seen = nullptr;
		Pending::Install(0x111110, [&seen](Thing * self, int const * factor) {
			seen = self;
			return self->Value * *factor;
		});
		Pending::Install(0x111120, [](Thing * self) { self->Value = -1; });
		int const seven = 7;
		Check("member seam: result", thing.Scaled(seven) == 42);
		Check("member seam: this", seen == &thing);
		thing.Touch();
		Check("void seam: ran", thing.Value == -1);
		Pending::Remove(0x111110);
		Pending::Remove(0x111120);
	}

	// A pointer result, and two addresses side by side.
	{
		static int cell = 5;
		Pending::Install(0x111130, [](int index) -> int * { return index == 2 ? &cell : nullptr; });
		Pending::Install(0x111131, [](int index) -> int * { return index == 3 ? &cell : nullptr; });
		Check("pointer result: hit", Pending::Call<int *>(0x111130, 2) == &cell);
		Check("pointer result: miss", Pending::Call<int *>(0x111130, 3) == nullptr);
		Check("second address: hit", Pending::Call<int *>(0x111131, 3) == &cell);
		Pending::Remove(0x111130);
		Check("first removed, second stays", !Pending::Installed(0x111130) && Pending::Installed(0x111131));
		Pending::Remove(0x111131);
	}

	// The scope guard.
	{
		{
			Pending::Handler guard(0x111140, [](int a) { return a * 2; });
			Check("guard: installed", Pending::Installed(0x111140));
			Check("guard: result", Pending::Call<int>(0x111140, 21) == 42);
		}
		Check("guard: removed at scope end", !Pending::Installed(0x111140));
	}

	// A handler may remove itself while it runs.
	{
		Pending::Install(0x111150, [](int a) {
			Pending::Remove(0x111150);
			return a + 1;
		});
		Check("self-removing: result", Pending::Call<int>(0x111150, 1) == 2);
		Check("self-removing: gone", !Pending::Installed(0x111150));
	}

	// No handler: the message names the address and the process aborts.
	{
		std::string output;
		int const signal = RunChild([] { Pending::Call<int>(0x489280, 1, 2); }, output);
		Check("unhandled: aborts", signal == SIGABRT);
		Check("unhandled: message", output.find("unconverted function 0x489280 called") != std::string::npos);
	}
	// A void seam without a handler aborts as well.
	{
		std::string output;
		int const signal = RunChild([] { Thing thing; thing.Touch(); }, output);
		Check("unhandled void: aborts", signal == SIGABRT);
		Check("unhandled void: message", output.find("unconverted function 0x111120 called") != std::string::npos);
	}
	// A handler of another signature: aborts, naming the address.
	{
		std::string output;
		int const signal = RunChild([] {
			Pending::Install(0x6DD8B0, [](long a) { return static_cast<int>(a); });
			Pending::Call<int>(0x6DD8B0, 1);
		}, output);
		Check("mismatch: aborts", signal == SIGABRT);
		Check("mismatch: message", output.find("0x6DD8B0") != std::string::npos);
		Check("mismatch: parent untouched", !Pending::Installed(0x6DD8B0));
	}
	// The same address with the right signature does not abort.
	{
		std::string output;
		int const signal = RunChild([] {
			Pending::Install(0x6DD8B0, [](int a) { return a; });
			if (Pending::Call<int>(0x6DD8B0, 1) != 1) {
				_exit(3);
			}
		}, output);
		Check("matching: no abort", signal == 0);
		Check("matching: silent", output.empty());
	}

	if (failures == 0) {
		std::printf("pending_test: ok\n");
	}
	return failures == 0 ? 0 : 1;
}

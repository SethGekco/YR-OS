// Library Performance's picture effects (performanceeffects.cpp): Effects=
// read (names, strengths, built-ins found in any case, names of files,
// what is left out and why), compilers' line numbers mapped to the body,
// and the shaders' text: every one starts with
// the prelude, the vertex shader passes the place on. With --write DIR the
// test also writes every shader there (effect-<name>.frag, pass.vert, and
// prelude.glsl for the examples in docs/shaders) for a GLSL compiler: tests/glsl_check.cmake runs
// glslangValidator on them where it is installed.

#include "library/performanceeffects.h"
#include "library/performanceworld.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

namespace P = Library::Performance;

bool Write(std::string const & path, std::string const & text)
{
	std::FILE * file = std::fopen(path.c_str(), "wb");
	if (file == nullptr) {
		return false;
	}
	bool const ok = std::fwrite(text.data(), 1, text.size(), file) == text.size();
	return std::fclose(file) == 0 && ok;
}

void Reading()
{
	std::vector<std::string> problems;
	std::vector<P::Effect_Request> effects = P::Parse_Effects(" sharpen , Bloom:80,FXAA:0 ,Mine-1_a:150, Vignette:-5", &problems);
	Check("five effects", effects.size() == 5);
	Check("no problems", problems.empty());
	if (effects.size() == 5) {
		Check("a built-in in any case, its own spelling", effects[0].Name == "Sharpen" && effects[0].BuiltIn);
		Check("50 when not given", effects[0].Strength == 50);
		Check("a built-in's body", effects[0].Body == P::Built_In_Effect("Sharpen"));
		Check("a strength", effects[1].Name == "Bloom" && effects[1].Strength == 80);
		Check("0 kept", effects[2].Name == "FXAA" && effects[2].Strength == 0);
		Check("a file's name", effects[3].Name == "Mine-1_a" && !effects[3].BuiltIn && effects[3].Body.empty());
		Check("past 100 held to 100", effects[3].Strength == 100);
		Check("below 0 held to 0", effects[4].Strength == 0);
	}

	problems.clear();
	effects = P::Parse_Effects("Sharpen:lots, ../evil, , Contrast:", &problems);
	Check("a bad strength keeps the effect at 50", effects.size() == 2 && effects[0].Strength == 50);
	Check("an empty strength keeps it at 50", effects.size() == 2 && effects[1].Name == "Contrast" && effects[1].Strength == 50);
	Check("three problems (two strengths, one name)", problems.size() == 3);
	bool named = false;
	for (std::string const & line : problems) {
		named = named || line.find("../evil") != std::string::npos;
	}
	Check("the bad name said", named);

	problems.clear();
	effects = P::Parse_Effects("A,B,C,D,E,F,G,H,I,J", &problems);
	Check("at most eight", static_cast<int>(effects.size()) == P::MaxEffects);
	Check("the rest said", problems.size() == 2);
	Check("nothing for nothing", P::Parse_Effects("", nullptr).empty() && P::Parse_Effects(nullptr, nullptr).empty());
}

void Sources()
{
	std::vector<char const *> const names = P::Built_In_Effects();
	Check("seven built-ins", names.size() == 7);
	for (char const * name : names) {
		std::string const source = P::Fragment_Source(P::Built_In_Effect(name));
		Check("the prelude first", source.rfind(P::Effect_Prelude(), 0) == 0);
		Check("a main", source.find("void main()") != std::string::npos);
		Check("sets the colour", source.find("gl_FragColor") != std::string::npos);
	}
	Check("version 110", std::strncmp(P::Effect_Prelude(), "#version 110\n", 13) == 0);
	Check("the vertex shader passes the place", std::strstr(P::Vertex_Source(), "Coord = gl_MultiTexCoord0.xy") != nullptr);
	Check("unknown: none", P::Built_In_Effect("Mine") == nullptr && P::Built_In_Effect(nullptr) == nullptr);
#ifdef _WIN32
	Check("a file in Shaders", P::Effect_File("Mine") == "Shaders\\Mine.glsl");
#else
	Check("a file in Shaders", P::Effect_File("Mine") == "Shaders/Mine.glsl");
#endif
}

void Line_Numbers()
{
	int prelude = 0;
	for (char const * at = P::Effect_Prelude(); *at != '\0'; ++at) {
		prelude += *at == '\n' ? 1 : 0;
	}
	std::string const at19 = std::to_string(prelude + 4);
	// Mesa: string 0, the lines through the prelude.
	Check("Mesa's places", P::Body_Line_Numbers("0:" + at19 + "(35): error: `x' undeclared\n0:" + at19
		+ "(17): error: operands\n") == "1:4(35): error: `x' undeclared\n1:4(17): error: operands\n");
	// NVIDIA's form, and AMD's and Intel's after "ERROR: ".
	Check("NVIDIA's", P::Body_Line_Numbers("0(" + at19 + ") : error C1008: undefined variable \"x\"")
		== "1(4) : error C1008: undefined variable \"x\"");
	Check("ERROR: before", P::Body_Line_Numbers("ERROR: 0:" + at19 + ": 'x' : undeclared identifier\n")
		== "ERROR: 1:4: 'x' : undeclared identifier\n");
	// Already the body's (string 1), within the prelude, or no place: as is.
	Check("string 1 as is", P::Body_Line_Numbers("1:4(35): error: x") == "1:4(35): error: x");
	Check("a prelude line as is", P::Body_Line_Numbers("0:3(1): warning: y") == "0:3(1): warning: y");
	Check("no place as is", P::Body_Line_Numbers("ERROR: 2 compilation errors.\n") == "ERROR: 2 compilation errors.\n");
}

bool Write_All(std::string const & folder)
{
	bool ok = Write(folder + "/pass.vert", P::Vertex_Source());
	ok = Write(folder + "/prelude.glsl", P::Effect_Prelude()) && ok;
	for (char const * name : P::Built_In_Effects()) {
		ok = Write(folder + "/effect-" + name + ".frag", P::Fragment_Source(P::Built_In_Effect(name))) && ok;
	}
	// The world effects' pass (performanceworld.h), after the same prelude.
	ok = Write(folder + "/world.frag", P::Fragment_Source(P::World_Shader())) && ok;
	return ok;
}

} // namespace

int main(int argc, char ** argv)
{
	Reading();
	Line_Numbers();
	Sources();
	if (argc == 3 && std::strcmp(argv[1], "--write") == 0) {
		Check("the shaders written", Write_All(argv[2]));
	}
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("performanceeffects_test passed\n");
	return 0;
}

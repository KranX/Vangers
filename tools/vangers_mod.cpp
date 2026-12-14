#include "script/mod_tool.h"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char **argv) {
	std::vector<std::string> args;
	args.reserve(argc > 0 ? static_cast<std::size_t>(argc - 1) : 0);
	for (int index = 1; index < argc; ++index) {
		args.emplace_back(argv[index]);
	}
	return vangers::script::RunModTool(args, std::cout, std::cerr);
}

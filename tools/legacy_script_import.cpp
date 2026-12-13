#include "core/legacy_import.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char **argv) {
	if (argc < 2 || argc > 3) {
		std::cerr << "usage: legacy_script_import <input.inc> [output.lua]\n";
		return 2;
	}
	std::ifstream input(argv[1], std::ios::binary);
	if (!input) {
		std::cerr << "cannot open " << argv[1] << '\n';
		return 1;
	}
	std::ostringstream buffer;
	buffer << input.rdbuf();
	std::string output;
	std::string error;
	if (!vangers::core::ImportLegacyDefines(buffer.str(), &output, &error)) {
		std::cerr << error << '\n';
		return 1;
	}
	if (argc == 3) {
		std::ofstream file(argv[2], std::ios::binary);
		if (!file) {
			std::cerr << "cannot write " << argv[2] << '\n';
			return 1;
		}
		file << output;
		return file ? 0 : 1;
	}
	std::cout << output;
	return 0;
}

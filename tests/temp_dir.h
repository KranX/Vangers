#pragma once

#include <chrono>
#include <filesystem>
#include <stdexcept>
#include <string>

struct TempDir {
	std::filesystem::path path;

	TempDir() {
		const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
		const auto root = std::filesystem::temp_directory_path();
		// Parallel tests can start on the same tick. Only retry existing names.
		for (int i = 0; i < 100; ++i) {
			path = root / ("vangers-test-" + std::to_string(tick) + "-" + std::to_string(i));
			if (std::filesystem::create_directory(path))
				return;
		}
		throw std::runtime_error("Cannot create a private test directory");
	}
	TempDir(const TempDir &) = delete;
	TempDir &operator=(const TempDir &) = delete;
	~TempDir() {
		std::error_code ignored;
		std::filesystem::remove_all(path, ignored);
	}
};

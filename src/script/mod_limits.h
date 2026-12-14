#ifndef VANGERS_SCRIPT_MOD_LIMITS_H
#define VANGERS_SCRIPT_MOD_LIMITS_H

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace vangers::script {

// Package limits from appendix B.1.
inline constexpr std::size_t kMaxEnabledMods = 128;
inline constexpr std::size_t kMaxModFiles = 1024;
inline constexpr std::uintmax_t kMaxModFileBytes = 16ull * 1024ull * 1024ull;
inline constexpr std::uintmax_t kMaxModTotalBytes = 64ull * 1024ull * 1024ull;
inline constexpr std::size_t kMaxModRelativePathBytes = 240;

// Runtime limits from appendix B.3. Limits that belong to the mod_runtime
// behavior host and script engine share these constants.
inline constexpr std::size_t kMaxRuntimeCreateQueue = 32;
inline constexpr std::size_t kMaxRuntimeUpdateQueue = 32;
inline constexpr std::size_t kMaxRuntimeDeleteQueue = 32;
inline constexpr std::size_t kMaxRuntimeObjectEventsPerTick = 256;
inline constexpr std::size_t kMaxRuntimeFindResults = 1024;
inline constexpr std::size_t kMaxRuntimeObjectsPerMod = 1024;
inline constexpr std::size_t kMaxRuntimeTimersPerMod = 128;
inline constexpr std::size_t kMaxRuntimeSubscriptionsPerMod = 256;
inline constexpr std::size_t kMaxRuntimeRngStreamsPerMod = 64;
inline constexpr std::size_t kMaxRuntimeSaveKeys = 1024;
inline constexpr std::size_t kMaxRuntimeLogBytes = 1024;

// Execution budgets from appendix B.4 (VM instructions per call).
inline constexpr std::uint64_t kModChunkInstructionBudget = 2'000'000;
inline constexpr std::uint64_t kModInitInstructionBudget = 2'000'000;
inline constexpr std::uint64_t kModStartInstructionBudget = 2'000'000;
inline constexpr std::uint64_t kModObjectCallbackInstructionBudget = 200'000;
inline constexpr std::uint64_t kModeTickInstructionBudget = 1'000'000;
inline constexpr std::uint64_t kModeLifecycleInstructionBudget = 500'000;
inline constexpr std::uint64_t kModPublicFunctionInstructionBudget = 1'000'000;

// Returns true for symbolic links, junctions and other reparse points.
bool IsSymlinkOrReparse(const std::filesystem::path &path, std::error_code *error = nullptr);

// Validates a package-relative path (ASCII, no `..`, no backslashes, no drive
// letter/colon, at most 240 bytes). Returns an error message on failure.
bool ValidateModPackageRelativePath(std::string_view relative, std::string *error);

// Validates the file tree of one mod package against appendix B.1. Structural
// failures return false with a `limit_exceeded` or `unsafe_path` message.
bool ValidateModPackageTree(const std::filesystem::path &mod_root, std::string *error);

} // namespace vangers::script

#endif // VANGERS_SCRIPT_MOD_LIMITS_H

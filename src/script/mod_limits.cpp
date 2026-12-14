#include "mod_limits.h"

#include <algorithm>
#include <system_error>

#ifdef _WIN32
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#endif

namespace vangers::script {
namespace {

bool Fail(std::string message, std::string *error) {
	if (error != nullptr) {
		*error = std::move(message);
	}
	return false;
}

bool IsAsciiPathCharacter(unsigned char character) {
	return character >= 0x20 && character <= 0x7e;
}

} // namespace

bool IsSymlinkOrReparse(const std::filesystem::path &path, std::error_code *error) {
	std::error_code status_error;
	const std::filesystem::file_status status =
		std::filesystem::symlink_status(path, status_error);
	if (status_error) {
		// A broken symlink still reports is_symlink when status() succeeded;
		// otherwise expose the caller's error and treat it as invalid.
		if (error != nullptr) {
			*error = status_error;
		}
		return false;
	}
	if (std::filesystem::is_symlink(status)) {
		return true;
	}
#ifdef _WIN32
	const DWORD attributes = GetFileAttributesW(path.c_str());
	if (attributes != INVALID_FILE_ATTRIBUTES &&
		(attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
		return true;
	}
#endif
	return false;
}

bool ValidateModPackageRelativePath(std::string_view relative, std::string *error) {
	if (relative.empty()) {
		return Fail("limit_exceeded: relative path is empty", error);
	}
	if (relative.size() > kMaxModRelativePathBytes) {
		return Fail(
			"limit_exceeded: relative path is longer than " +
				std::to_string(kMaxModRelativePathBytes) + " bytes: " +
				std::string(relative.substr(0, 64)),
			error
		);
	}
	if (relative.front() == '/' || (relative.size() >= 2 && relative[1] == ':')) {
		return Fail(
			"unsafe_path: relative path must not be absolute: " + std::string(relative),
			error
		);
	}
	std::size_t start = 0;
	while (start <= relative.size()) {
		const std::size_t end = relative.find('/', start);
		const std::size_t length =
			end == std::string_view::npos ? relative.size() - start : end - start;
		const std::string_view part = relative.substr(start, length);
		if (part.empty() || part == "." || part == "..") {
			return Fail(
				"unsafe_path: relative path contains an unsafe segment: " +
					std::string(relative),
				error
			);
		}
		for (const unsigned char character : part) {
			if (character == '\\' || character == ':' || character == '\0' ||
				!IsAsciiPathCharacter(character)) {
				return Fail(
					"unsafe_path: relative path must be ASCII without '\\', ':' or NUL: " +
						std::string(relative),
					error
				);
			}
		}
		if (end == std::string_view::npos) {
			break;
		}
		start = end + 1;
	}
	return true;
}

bool ValidateModPackageTree(const std::filesystem::path &mod_root, std::string *error) {
	if (error != nullptr) {
		error->clear();
	}
	std::error_code ec;
	if (!std::filesystem::is_directory(mod_root, ec)) {
		if (ec) {
			return Fail(
				"cannot inspect mod directory " + mod_root.generic_string() + ": " +
					ec.message(),
				error
			);
		}
		return Fail("mod directory does not exist: " + mod_root.generic_string(), error);
	}
	if (IsSymlinkOrReparse(mod_root, &ec)) {
		if (ec) {
			return Fail(
				"cannot inspect mod directory " + mod_root.generic_string() + ": " +
					ec.message(),
				error
			);
		}
		return Fail(
			"unsafe_path: symbolic links, junctions and reparse points are not allowed: " +
				mod_root.generic_string(),
			error
		);
	}

	std::size_t file_count = 0;
	std::uintmax_t total_bytes = 0;
	const std::filesystem::recursive_directory_iterator end;
	for (std::filesystem::recursive_directory_iterator iterator(
			 mod_root,
			 std::filesystem::directory_options::none,
			 ec
		 );
		 iterator != end;
		 iterator.increment(ec)) {
		if (ec) {
			return Fail(
				"cannot scan mod directory " + mod_root.generic_string() + ": " +
					ec.message(),
				error
			);
		}
		const std::filesystem::path entry_path = iterator->path();
		std::error_code status_error;
		const bool link = IsSymlinkOrReparse(entry_path, &status_error);
		if (status_error) {
			return Fail(
				"cannot inspect " + entry_path.generic_string() + ": " +
					status_error.message(),
				error
			);
		}
		if (link) {
			return Fail(
				"unsafe_path: symbolic links, junctions and reparse points are not allowed: " +
					entry_path.generic_string(),
				error
			);
		}

		const std::filesystem::path relative_path =
			entry_path.lexically_relative(mod_root);
		const std::string relative = relative_path.generic_string();
		if (!ValidateModPackageRelativePath(relative, error)) {
			return false;
		}

		std::error_code type_error;
		const bool is_regular = iterator->is_regular_file(type_error);
		if (type_error) {
			return Fail(
				"cannot inspect " + entry_path.generic_string() + ": " +
					type_error.message(),
				error
			);
		}
		if (!is_regular) {
			continue;
		}

		if (file_count >= kMaxModFiles) {
			return Fail(
				"limit_exceeded: mod contains more than " +
					std::to_string(kMaxModFiles) + " files",
				error
			);
		}
		++file_count;
		const std::uintmax_t size = iterator->file_size(ec);
		if (ec) {
			return Fail(
				"cannot inspect " + entry_path.generic_string() + ": " + ec.message(),
				error
			);
		}
		if (size > kMaxModFileBytes) {
			return Fail(
				"limit_exceeded: file exceeds 16 MiB: " + relative,
				error
			);
		}
		if (size > kMaxModTotalBytes - total_bytes) {
			return Fail(
				"limit_exceeded: mod exceeds 64 MiB: " + relative,
				error
			);
		}
		total_bytes += size;
	}
	if (ec) {
		return Fail(
			"cannot scan mod directory " + mod_root.generic_string() + ": " + ec.message(),
			error
		);
	}
	return true;
}

} // namespace vangers::script

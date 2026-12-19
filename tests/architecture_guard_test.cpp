#include <toml.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;

int failures = 0;

void Check(bool condition, const std::string &name, const std::string &detail = {}) {
	if (condition) {
		return;
	}
	++failures;
	std::cerr << "FAIL: " << name;
	if (!detail.empty()) {
		std::cerr << " (" << detail << ")";
	}
	std::cerr << '\n';
}

std::string FormatErrors(const std::vector<toml::error_info> &errors) {
	std::string message;
	for (const toml::error_info &error : errors) {
		message += toml::format_error(error);
	}
	return message;
}

std::optional<long long> FindInteger(const toml::ordered_table &table, const std::string &key) {
	const auto found = table.find(key);
	if (found == table.end() || !found->second.is_integer()) {
		return std::nullopt;
	}
	return found->second.as_integer(std::nothrow);
}

std::optional<std::string> ReadFile(const fs::path &path) {
	std::ifstream stream(path, std::ios::binary);
	if (!stream) {
		return std::nullopt;
	}
	return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

std::vector<std::string> SplitLines(const std::string &source) {
	std::vector<std::string> lines;
	std::size_t start = 0;
	while (start <= source.size()) {
		const std::size_t end = source.find('\n', start);
		if (end == std::string::npos) {
			lines.push_back(source.substr(start));
			break;
		}
		std::string line = source.substr(start, end - start);
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		lines.push_back(std::move(line));
		start = end + 1;
	}
	return lines;
}

std::string Trim(std::string_view value) {
	std::size_t begin = 0;
	while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin]))) {
		++begin;
	}
	std::size_t end = value.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) {
		--end;
	}
	return std::string(value.substr(begin, end - begin));
}

bool StartsWith(const std::string &value, std::string_view prefix) {
	return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

std::string DefaultComponent(const fs::path &src_root) {
	return src_root.filename().string();
}

// Returns the first path component under src/ ("units", "ui", ...), or
// "src-root" for files directly in src/. Returns an empty string for paths
// outside src/.
std::string ComponentFor(const fs::path &path, const fs::path &src_root) {
	const fs::path rel = path.lexically_normal().lexically_relative(src_root.lexically_normal());
	if (rel.empty()) {
		return {};
	}
	auto it = rel.begin();
	if (it == rel.end() || *it == "..") {
		return {};
	}
	const std::string first = it->string();
	++it;
	if (it == rel.end()) {
		return "src-root";
	}
	return first;
}

std::vector<fs::path> ListSourceFiles(const fs::path &src_root) {
	std::vector<fs::path> files;
	std::error_code ec;
	for (auto it = fs::recursive_directory_iterator(src_root, ec); !ec && it != fs::recursive_directory_iterator();
		 it.increment(ec)) {
		if (!it->is_regular_file(ec)) {
			continue;
		}
		const std::string ext = it->path().extension().string();
		if (ext == ".cpp" || ext == ".h" || ext == ".hpp" || ext == ".cc") {
			files.push_back(it->path().lexically_normal());
		}
	}
	std::sort(files.begin(), files.end());
	return files;
}

std::optional<fs::path> ResolveInclude(
	const fs::path &file,
	const std::string &include,
	const fs::path &src_root,
	const fs::path &project_root
) {
	const fs::path include_path(include);
	if (include_path.is_absolute()) {
		std::error_code ec;
		if (!fs::is_regular_file(include_path, ec)) {
			return std::nullopt;
		}
		return include_path.lexically_normal();
	}

	const fs::path candidates[] = {
		(file.parent_path() / include_path).lexically_normal(),
		(src_root / include_path).lexically_normal(),
		(project_root / "lib" / "xtool" / include_path).lexically_normal(),
		(project_root / "lib" / "xgraph" / include_path).lexically_normal(),
		(project_root / "lib" / "xsound" / include_path).lexically_normal(),
	};
	std::error_code ec;
	for (const fs::path &candidate : candidates) {
		if (!fs::is_regular_file(candidate, ec)) {
			continue;
		}
		const fs::path normalized = fs::weakly_canonical(candidate, ec);
		const fs::path result = ec ? candidate : normalized;
		const fs::path rel = result.lexically_relative(src_root.lexically_normal());
		if (!rel.empty() && *rel.begin() != "..") {
			return result;
		}
		// The first existing candidate lives in a library directory. It is not
		// a project src include, so do not keep probing other roots.
		return std::nullopt;
	}
	return std::nullopt;
}

struct IncludeOccurrence {
	fs::path file;
	int line = 0;
	std::string source;
	std::string target;
	std::string edge;
};

std::vector<IncludeOccurrence> ScanIncludes(const fs::path &src_root, const fs::path &project_root) {
	static const std::regex include_re(R"(^\s*#\s*include\s*["<]([^">]+)[">])");
	std::vector<IncludeOccurrence> includes;
	for (const fs::path &file : ListSourceFiles(src_root)) {
		const std::string source_component = ComponentFor(file, src_root);
		if (source_component.empty()) {
			continue;
		}
		const auto content = ReadFile(file);
		if (!content.has_value()) {
			continue;
		}
		const std::vector<std::string> lines = SplitLines(*content);
		for (std::size_t index = 0; index < lines.size(); ++index) {
			std::smatch match;
			if (!std::regex_search(lines[index], match, include_re)) {
				continue;
			}
			const auto resolved = ResolveInclude(file, match[1].str(), src_root, project_root);
			if (!resolved.has_value()) {
				continue;
			}
			const std::string target_component = ComponentFor(*resolved, src_root);
			if (target_component.empty() || target_component == source_component ||
				target_component == "core") {
				continue;
			}
			includes.push_back({
				file,
				static_cast<int>(index) + 1,
				source_component,
				target_component,
				source_component + "->" + target_component,
			});
		}
	}
	return includes;
}

struct ExternOccurrence {
	fs::path file;
	int line = 0;
	std::string component;
	std::string text;
};

std::vector<ExternOccurrence> ScanExterns(const fs::path &src_root) {
	static const std::regex extern_decl_re(R"(^\s*extern\s+)");
	static const std::regex extern_linkage_re(R"(^\s*extern\s+"(?:C|C\+\+)\s*")");
	std::vector<ExternOccurrence> externs;
	for (const fs::path &file : ListSourceFiles(src_root)) {
		const std::string component = ComponentFor(file, src_root);
		if (component.empty()) {
			continue;
		}
		const auto content = ReadFile(file);
		if (!content.has_value()) {
			continue;
		}
		const std::vector<std::string> lines = SplitLines(*content);
		for (std::size_t index = 0; index < lines.size(); ++index) {
			if (!std::regex_search(lines[index], extern_decl_re) ||
				std::regex_search(lines[index], extern_linkage_re)) {
				continue;
			}
			externs.push_back(
				{file, static_cast<int>(index) + 1, component, Trim(lines[index])}
			);
		}
	}
	return externs;
}

struct GlobalOccurrence {
	fs::path file;
	int line = 0;
	std::string component;
	std::string text;
};

// Replaces comments and string/char literals with spaces while preserving line
// breaks, so the top-level statement scanner does not see braces or semicolons
// inside them.
std::string StripCommentsAndStrings(const std::string &source) {
	enum class State { Normal, LineComment, BlockComment, String, Char };
	State state = State::Normal;
	std::string result;
	result.reserve(source.size());
	for (std::size_t i = 0; i < source.size(); ++i) {
		const char c = source[i];
		const char next = i + 1 < source.size() ? source[i + 1] : '\0';
		switch (state) {
		case State::Normal:
			if (c == '/' && next == '/') {
				state = State::LineComment;
				result.push_back(' ');
				result.push_back(' ');
				++i;
			} else if (c == '/' && next == '*') {
				state = State::BlockComment;
				result.push_back(' ');
				result.push_back(' ');
				++i;
			} else if (c == '"') {
				state = State::String;
				result.push_back(' ');
			} else if (c == '\'') {
				state = State::Char;
				result.push_back(' ');
			} else {
				result.push_back(c);
			}
			break;
		case State::LineComment:
			if (c == '\n') {
				state = State::Normal;
				result.push_back('\n');
			} else {
				result.push_back(' ');
			}
			break;
		case State::BlockComment:
			if (c == '*' && next == '/') {
				state = State::Normal;
				result.push_back(' ');
				result.push_back(' ');
				++i;
			} else {
				result.push_back(c == '\n' ? '\n' : ' ');
			}
			break;
		case State::String:
		case State::Char:
			if (c == '\\' && i + 1 < source.size()) {
				result.push_back(' ');
				if (source[i + 1] == '\n') {
					result.push_back('\n');
				} else {
					result.push_back(' ');
				}
				++i;
			} else if ((state == State::String && c == '"') ||
					   (state == State::Char && c == '\'')) {
				state = State::Normal;
				result.push_back(' ');
			} else {
				result.push_back(c == '\n' ? '\n' : ' ');
			}
			break;
		}
	}
	return result;
}

bool LooksLikeGlobalDefinition(const std::string &statement) {
	const std::string trimmed = Trim(statement);
	if (trimmed.empty()) {
		return false;
	}
	if (StartsWith(trimmed, "#") || StartsWith(trimmed, "//") || StartsWith(trimmed, "/*")) {
		return false;
	}
	static const char *const excluded_prefixes[] = {
		"namespace ", "using ", "typedef ", "template", "class ", "struct ", "union ",
		"enum ", "extern ", "static ", "constexpr ", "consteval ", "inline ", "friend ",
		"virtual ", "explicit ", "public:", "private:", "protected:", "return ", "operator ",
	};
	for (const char *prefix : excluded_prefixes) {
		if (StartsWith(trimmed, prefix)) {
			return false;
		}
	}
	if (StartsWith(trimmed, "const ") && trimmed.find('*') == std::string::npos &&
		trimmed.find('&') == std::string::npos) {
		return false;
	}
	if (trimmed.find('(') != std::string::npos) {
		const std::size_t paren = trimmed.find('(');
		const std::size_t equal = trimmed.find('=');
		if (equal == std::string::npos || paren < equal) {
			return false;
		}
	}
	if (trimmed.find(')') != std::string::npos && trimmed.find('(') == std::string::npos) {
		return false;
	}
	bool has_identifier = false;
	for (char c : trimmed) {
		if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
			has_identifier = true;
			break;
		}
	}
	if (!has_identifier) {
		return false;
	}
	// A declaration needs at least a type token and a name/initializer token.
	bool has_space = false;
	for (char c : trimmed) {
		if (std::isspace(static_cast<unsigned char>(c))) {
			has_space = true;
			break;
		}
	}
	return has_space || trimmed.find('=') != std::string::npos || trimmed.find('*') != std::string::npos;
}

std::vector<GlobalOccurrence> ScanGlobals(const fs::path &src_root) {
	std::vector<GlobalOccurrence> globals;
	for (const fs::path &file : ListSourceFiles(src_root)) {
		const std::string component = ComponentFor(file, src_root);
		if (component.empty()) {
			continue;
		}
		const auto content = ReadFile(file);
		if (!content.has_value()) {
			continue;
		}
		const std::string stripped = StripCommentsAndStrings(*content);
		const std::vector<std::string> lines = SplitLines(stripped);
		int brace_depth = 0;
		int statement_line = 0;
		std::string statement;
		bool skipping_block = false;
		int skipped_depth = 0;

		auto finalize = [&](int line) {
			const std::string trimmed = Trim(statement);
			if (!trimmed.empty() && LooksLikeGlobalDefinition(trimmed)) {
				globals.push_back({file, line, component, trimmed});
			}
			statement.clear();
			statement_line = 0;
		};

		for (std::size_t line_index = 0; line_index < lines.size(); ++line_index) {
			const std::string &line = lines[line_index];
			const int current_line = static_cast<int>(line_index) + 1;
			const std::string trimmed_line = Trim(line);
			if (StartsWith(trimmed_line, "#")) {
				continue;
			}
			for (char c : line) {
				if (skipping_block) {
					if (c == '{') {
						++skipped_depth;
					} else if (c == '}') {
						--skipped_depth;
						if (skipped_depth == 0) {
							skipping_block = false;
						}
					}
					continue;
				}
				if (brace_depth > 0) {
					if (c == '{') {
						++brace_depth;
					} else if (c == '}') {
						--brace_depth;
					}
					if (statement_line == 0) {
						statement_line = current_line;
					}
					statement.push_back(c);
					continue;
				}
				if (c == '{') {
					const bool initializer = statement.find('=') != std::string::npos;
					if (initializer) {
						++brace_depth;
						if (statement_line == 0) {
							statement_line = current_line;
						}
						statement.push_back(c);
					} else {
						statement.clear();
						statement_line = 0;
						skipping_block = true;
						skipped_depth = 1;
					}
					continue;
				}
				if (c == '}') {
					// Closing a skipped top-level block or an initializer.
					statement.clear();
					statement_line = 0;
					continue;
				}
				if (c == ';') {
					finalize(statement_line != 0 ? statement_line : current_line);
					continue;
				}
				if (statement_line == 0 && !std::isspace(static_cast<unsigned char>(c))) {
					statement_line = current_line;
				}
				statement.push_back(c);
			}
			if (statement_line != 0 && !skipping_block) {
				statement.push_back(' ');
			} else if (statement_line != 0) {
				statement.push_back(' ');
			}
		}
	}

	return globals;
}

std::map<std::string, long long> CountIncludes(
	const std::vector<IncludeOccurrence> &includes
) {
	std::map<std::string, long long> counts;
	for (const IncludeOccurrence &occurrence : includes) {
		// src/legacy is the designated temporary adapter layer: legacy files
		// may include its facades and adapters may include legacy headers.
		// Clean targets are still checked against it by clean-targets.
		if (occurrence.source == "legacy" || occurrence.target == "legacy") {
			continue;
		}
		++counts[occurrence.edge];
	}
	return counts;
}

std::map<std::string, long long> CountExterns(const std::vector<ExternOccurrence> &externs) {
	std::map<std::string, long long> counts;
	for (const ExternOccurrence &occurrence : externs) {
		++counts[occurrence.component];
	}
	return counts;
}

std::map<std::string, long long> CountGlobals(const std::vector<GlobalOccurrence> &globals) {
	std::map<std::string, long long> counts;
	for (const GlobalOccurrence &occurrence : globals) {
		++counts[occurrence.component];
	}
	return counts;
}

struct Budget {
	std::map<std::string, long long> includes;
	std::map<std::string, long long> externs;
	std::map<std::string, long long> globals;
};

std::optional<toml::ordered_value> LoadBudgetValue(const fs::path &path) {
	if (!fs::is_regular_file(path)) {
		Check(false, "architecture budget exists", path.string());
		return std::nullopt;
	}
	auto parsed = toml::try_parse<toml::ordered_type_config>(path);
	if (parsed.is_err()) {
		Check(false, "parse architecture budget", FormatErrors(parsed.unwrap_err()));
		return std::nullopt;
	}
	return parsed.unwrap();
}

std::map<std::string, long long> ReadBudgetTable(
	const toml::ordered_table &root,
	const char *name,
	bool *present
) {
	std::map<std::string, long long> values;
	const auto found = root.find(name);
	if (found == root.end()) {
		if (present != nullptr) {
			*present = false;
		}
		return values;
	}
	if (present != nullptr) {
		*present = true;
	}
	if (!found->second.is_table()) {
		Check(false, std::string("architecture budget ") + name + " must be a table");
		return values;
	}
	const auto &table = found->second.as_table(std::nothrow);
	for (const auto &entry : table) {
		if (!entry.second.is_integer()) {
			Check(
				false,
				std::string("architecture budget ") + name + " entries must be integers",
				entry.first
			);
			continue;
		}
		const long long value = entry.second.as_integer(std::nothrow);
		if (value < 0) {
			Check(false, std::string("architecture budget ") + name + " must be non-negative", entry.first);
			continue;
		}
		values[entry.first] = value;
	}
	return values;
}

std::optional<Budget> LoadBudget(const fs::path &path) {
	const auto value = LoadBudgetValue(path);
	if (!value.has_value() || !value->is_table()) {
		return std::nullopt;
	}
	const auto &root = value->as_table(std::nothrow);
	const auto version = FindInteger(root, "version");
	Check(version.has_value() && *version == 1, "architecture budget version must be 1");
	Budget budget;
	budget.includes = ReadBudgetTable(root, "include_budgets", nullptr);
	budget.externs = ReadBudgetTable(root, "extern_budgets", nullptr);
	budget.globals = ReadBudgetTable(root, "global_budgets", nullptr);
	return budget;
}

std::string FirstOccurrences(
	const std::vector<std::string> &occurrences,
	std::size_t limit = 8
) {
	std::string result;
	for (std::size_t i = 0; i < occurrences.size() && i < limit; ++i) {
		if (!result.empty()) {
			result += "; ";
		}
		result += occurrences[i];
	}
	if (occurrences.size() > limit) {
		result += "; ... (" + std::to_string(occurrences.size()) + " total)";
	}
	return result;
}

void CheckBudget(
	const char *label,
	const std::map<std::string, long long> &actual,
	const std::map<std::string, long long> &budget,
	const std::map<std::string, std::vector<std::string>> &occurrences
) {
	for (const auto &[key, count] : actual) {
		const auto found = budget.find(key);
		const long long allowed = found == budget.end() ? 0 : found->second;
		if (count > allowed) {
			const auto occ = occurrences.find(key);
			Check(
				false,
				std::string(label) + " budget exceeded: " + key,
				std::to_string(count) + " > " + std::to_string(allowed) +
					(occ == occurrences.end() || occ->second.empty()
						 ? std::string()
						 : " [" + FirstOccurrences(occ->second) + "]")
			);
		} else if (count < allowed) {
			std::cout << "note: " << label << " budget " << key << " can be lowered to " << count
					  << " (currently " << allowed << ")\n";
		}
	}
	for (const auto &[key, allowed] : budget) {
		if (actual.find(key) != actual.end()) {
			continue;
		}
		if (allowed > 0) {
			std::cout << "note: " << label << " budget " << key << " can be lowered to 0 (currently "
					  << allowed << ")\n";
		} else if (allowed < 0) {
			Check(false, std::string(label) + " budget must be non-negative: " + key);
		}
	}
}

void PrintReport(
	const std::map<std::string, long long> &includes,
	const std::map<std::string, long long> &externs,
	const std::map<std::string, long long> &globals
) {
	std::cout << "[include_budgets]\n";
	for (const auto &[key, count] : includes) {
		std::cout << "\"" << key << "\" = " << count << "\n";
	}
	std::cout << "[extern_budgets]\n";
	for (const auto &[key, count] : externs) {
		std::cout << "\"" << key << "\" = " << count << "\n";
	}
	std::cout << "[global_budgets]\n";
	for (const auto &[key, count] : globals) {
		std::cout << "\"" << key << "\" = " << count << "\n";
	}
}

void RunIncludes(const fs::path &src_root, const fs::path &project_root, const fs::path &budget_path) {
	const auto includes = ScanIncludes(src_root, project_root);
	const auto counts = CountIncludes(includes);
	const auto budget = LoadBudget(budget_path);
	if (!budget.has_value()) {
		return;
	}
	std::map<std::string, std::vector<std::string>> occurrences;
	for (const IncludeOccurrence &occurrence : includes) {
		if (occurrence.source == "legacy" || occurrence.target == "legacy") {
			continue;
		}
		occurrences[occurrence.edge].push_back(
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line) +
			" -> " + occurrence.target
		);
	}
	CheckBudget("include", counts, budget->includes, occurrences);
	long long total = 0;
	for (const auto &[key, count] : counts) {
		(void)key;
		total += count;
	}
	std::cout << "architecture includes: " << total << " cross-component includes, " << counts.size()
			  << " edges\n";
}

void RunExterns(const fs::path &src_root, const fs::path &budget_path) {
	const auto externs = ScanExterns(src_root);
	const auto counts = CountExterns(externs);
	const auto budget = LoadBudget(budget_path);
	if (!budget.has_value()) {
		return;
	}
	std::map<std::string, std::vector<std::string>> occurrences;
	for (const ExternOccurrence &occurrence : externs) {
		occurrences[occurrence.component].push_back(
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line)
		);
	}
	CheckBudget("extern", counts, budget->externs, occurrences);
	long long total = 0;
	for (const auto &[key, count] : counts) {
		(void)key;
		total += count;
	}
	std::cout << "architecture externs: " << total << " declarations\n";
}

void RunGlobals(const fs::path &src_root, const fs::path &budget_path) {
	const auto globals = ScanGlobals(src_root);
	const auto counts = CountGlobals(globals);
	const auto budget = LoadBudget(budget_path);
	if (!budget.has_value()) {
		return;
	}
	std::map<std::string, std::vector<std::string>> occurrences;
	for (const GlobalOccurrence &occurrence : globals) {
		occurrences[occurrence.component].push_back(
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line) + " `" +
			occurrence.text.substr(0, 60) + "`"
		);
	}
	CheckBudget("global", counts, budget->globals, occurrences);
	long long total = 0;
	for (const auto &[key, count] : counts) {
		(void)key;
		total += count;
	}
	std::cout << "architecture globals: " << total << " heuristic top-level definitions\n";
}

void RunCleanTargets(const fs::path &src_root, const fs::path &project_root) {
	static const std::map<std::string, std::set<std::string>> allowed = {
		{"core", {"core"}},
		{"script", {"script", "core"}},
		{"settings", {"settings"}},
	};
	const auto includes = ScanIncludes(src_root, project_root);
	std::size_t violations = 0;
	for (const IncludeOccurrence &occurrence : includes) {
		const auto found = allowed.find(occurrence.source);
		if (found == allowed.end()) {
			continue;
		}
		if (found->second.find(occurrence.target) != found->second.end()) {
			continue;
		}
		++violations;
		Check(
			false,
			"clean target include violation",
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line) + " " +
				occurrence.edge
		);
	}
	for (const ExternOccurrence &occurrence : ScanExterns(src_root)) {
		if (allowed.find(occurrence.component) == allowed.end()) {
			continue;
		}
		++violations;
		Check(
			false,
			"clean target extern declaration",
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line) + " `" +
				occurrence.text + "`"
		);
	}
	for (const GlobalOccurrence &occurrence : ScanGlobals(src_root)) {
		if (allowed.find(occurrence.component) == allowed.end()) {
			continue;
		}
		++violations;
		Check(
			false,
			"clean target global definition",
			occurrence.file.filename().string() + ":" + std::to_string(occurrence.line) + " `" +
				occurrence.text.substr(0, 80) + "`"
		);
	}
	std::cout << "architecture clean targets: " << violations
			  << " forbidden declarations/includes in core/script/settings\n";
}

} // namespace

int main(int argc, char **argv) {
	const fs::path src_root = fs::path(TEST_SRC_DIR).lexically_normal();
	const fs::path scripts_dir = fs::path(TEST_SCRIPTS_DIR).lexically_normal();
	const fs::path project_root = src_root.parent_path();
	const fs::path budget_path = scripts_dir / "architecture" / "legacy_budget.toml";
	const std::string mode = argc > 1 ? argv[1] : "includes";

	Check(fs::is_directory(src_root), "src directory exists", src_root.string());
	Check(fs::is_directory(scripts_dir), "scripts directory exists", scripts_dir.string());

	if (mode == "includes") {
		RunIncludes(src_root, project_root, budget_path);
	} else if (mode == "externs") {
		RunExterns(src_root, budget_path);
	} else if (mode == "globals") {
		RunGlobals(src_root, budget_path);
	} else if (mode == "clean-targets") {
		RunCleanTargets(src_root, project_root);
	} else if (mode == "report") {
		const auto includes = CountIncludes(ScanIncludes(src_root, project_root));
		const auto externs = CountExterns(ScanExterns(src_root));
		const auto globals = CountGlobals(ScanGlobals(src_root));
		PrintReport(includes, externs, globals);
	} else if (mode == "all") {
		RunIncludes(src_root, project_root, budget_path);
		RunExterns(src_root, budget_path);
		RunGlobals(src_root, budget_path);
		RunCleanTargets(src_root, project_root);
	} else {
		std::cerr << "unknown mode: " << mode << '\n';
		return 2;
	}

	return failures == 0 ? 0 : 1;
}

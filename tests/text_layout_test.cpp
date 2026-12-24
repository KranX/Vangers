#include "settings/text_encoding.h"
#include "test_check.h"
#include "text/layout.h"
#include "text/utf8.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

using test::check;

using namespace vangers::text;
int main() {
	std::string scalars;
	for (char32_t cp : {U'\0', U'A', U'Ё', U'語', U'😀'}) {
		append_utf8(scalars, cp);
		check(last_scalar(scalars) == cp, "Scalar append/read mismatch");
	}
	check(scalars == std::string("\0AЁ語😀", 11), "UTF-8 encoded bytes changed");
	for (char32_t cp : {U'😀', U'語', U'Ё', U'A', U'\0'}) {
		check(last_scalar(scalars) == cp, "Last scalar boundary changed");
		pop_back(scalars);
	}
	check(scalars.empty() && last_scalar(scalars) == 0, "Empty UTF-8 suffix");
	check(compose_pairs("e\u0301 か\u3099 A\u0308") == "é が Ä", "Canonical font pairs");
	check(
		compose_pairs("Е\u0308 C\u0327\u0301 は\u309a") == "Ё Ḉ ぱ",
		"Composed glyph must remain available for the next mark"
	);
	check(
		combining_mark(0x0301) && combining_mark(0x093e) && combining_mark(0x20dd) &&
			!combining_mark(U'Ё') && !combining_mark(U'か'),
		"Wrapping needs non-spacing, spacing and enclosing marks only"
	);
	check(compose_pairs("\u1100\u1161") == "가", "Non-mark canonical pair was dropped");
	check(compose_pairs("РУССКИЙ English") == "РУССКИЙ English", "Unchanged stock text");
	const auto measure = [](std::string_view s) { return int(text_length(s)); };
	check(
		layout_lines("日本語の文章。次です。", 6, measure) == Lines({"日本語の文", "章。次です。"}),
		"Japanese punctuation stranded at line start"
	);
	check(
		layout_lines("日本「文字」", 3, measure) == Lines({"日本", "「文", "字」"}),
		"Japanese opening/closing brackets were stranded"
	);
	check(
		layout_lines(
			"日！！e\u0301", 2, measure, LineMode::Preserve, true, BreakPolicy::Emergency
		) == Lines({"日！", "！", "e\u0301"}),
		"Emergency kinsoku split lost a character or detached a combining mark"
	);
	bool strict_rejected = false;
	try {
		(void)layout_lines("日！！", 2, measure);
	} catch (const std::runtime_error &) {
		strict_rejected = true;
	}
	check(strict_rejected, "Emergency wrapping changed the default strict policy");
	for (bool keep_spaces : {false, true}) {
		check(
			layout_lines("日本「 文字」", 3, measure, LineMode::Preserve, keep_spaces) ==
				Lines({"日本", "「 文", "字」"}),
			"A space stranded an opening bracket at the line end"
		);
		check(
			layout_lines("日本 。次", 3, measure, LineMode::Preserve, keep_spaces) ==
				Lines({"日", "本 。", "次"}),
			"A space stranded closing punctuation at the line start"
		);
	}
	check(
		layout_lines("「HelloWorld」", 3, measure) == Lines({"「He", "llo", "Wor", "ld」"}),
		"A Latin word inside Japanese brackets failed instead of wrapping"
	);
	check(
		layout_lines("xe\u0301z", 2, measure) == Lines({"x", "e\u0301", "z"}),
		"Combining sequence split across lines"
	);
	const auto accent_width = [](std::string_view text) {
		const auto composed = compose_pairs(text);
		return int(text_length(composed) + std::count(composed.begin(), composed.end(), 'e'));
	};
	check(
		layout_lines("e\u0301x", 1, accent_width) == Lines({"e\u0301", "x"}),
		"Bare starter width hid a fitting completed accent"
	);
	check(
		layout_lines("日本ｶﾞ文字", 3, measure) == Lines({"日本", "ｶﾞ文", "字"}),
		"Half-width dakuten detached from kana"
	);
	check(
		layout_lines("日本語\n文章", 20, measure, LineMode::Paragraphs) == Lines({"日本語文章"}),
		"Japanese paragraph folding inserted an ASCII word space"
	);
	check(
		layout_lines("one two three", 7, measure) == Lines({"one two", "three"}),
		"Measured word wrapping"
	);
	check(layout_lines("a\r\n\nb", 20, measure) == Lines({"a", "", "b"}), "Authored hard breaks");
	check(
		layout_lines("one\ntwo\n\nthree", 20, measure, LineMode::Paragraphs) ==
			Lines({"one two", "", "three"}),
		"Paragraph folding"
	);
	check(
		layout_lines("one\xe2\x80\xa8two", 20, measure, LineMode::Paragraphs) ==
			Lines({"one", "two"}),
		"Forced line separator"
	);
	check(
		layout_lines("one\xc2\xa0two", 5, measure).front() == "one\xc2\xa0t",
		"NBSP is not discarded as ASCII space"
	);
	const auto pages = paginate(layout_lines("first\fsecond\nthird", 20, measure), 1);
	check(
		pages == Pages({{"first"}, {"second"}, {"third"}}), "Height pagination and hard page break"
	);
	check(
		paginate(layout_lines("one\f\r\ntwo", 20, measure), 5) == Pages({{"one"}, {"two"}}),
		"Page marker line created an empty row"
	);
	const Lines paragraphs{"a", "b", "", "c", "d", "\f", "", "e"};
	check(
		paginate(paragraphs, 2, true) == Pages({{"a", "b"}, {"c", "d"}, {"", "e"}}),
		"History should skip the separator only at an automatic page break"
	);
	check(
		paginate(paragraphs, 2) == Pages({{"a", "b"}, {"", "c"}, {"d"}, {"", "e"}}),
		"Other panels must preserve blank rows"
	);
	for (const auto &text : {std::string(),
			 std::string("  hello world again"),
			 std::string("Ёж 日本 😀 longwordwithoutspaces")})
		for (int width : {1, 2, 5, 20}) {
			std::string restored;
			for (const auto &line : layout_lines(text, width, measure, LineMode::Preserve, true)) {
				check(vangers::settings::is_valid_utf8(line), "Split UTF-8");
				check(measure(line) <= width, "Line exceeds width");
				restored += line;
			}
			check(restored == text, "Legacy spaces or characters lost");
		}
	check(
		layout_lines("hello world again", 11, measure, LineMode::Preserve, true) ==
			Lines({"hello world", " again"}),
		"Dialogue leading-space convention"
	);
	check(
		layout_lines("one\n\n\ntwo", 20, measure, LineMode::Paragraphs) ==
			Lines({"one", "", "", "two"}),
		"Intentional paragraph gaps"
	);
	check(
		layout_lines("$\x1e\x1f", 3, measure) == Lines({"$\x1e\x1f"}),
		"Game icon/control glyphs lost"
	);

	std::size_t maximum_query = 0;
	const auto bounded = [&](std::string_view s) {
		maximum_query = std::max(maximum_query, s.size());
		return int(s.size());
	};
	auto long_lines = layout_lines(std::string(20000, 'A'), 80, bounded);
	check(long_lines.size() == 250 && maximum_query <= 128, "Unbounded paragraph metric queries");
	check(paginate({}, 3).size() == 1, "Empty text has a page");
	for (int invalid : {0, -1}) {
		bool rejected = false;
		try {
			paginate({"x"}, invalid);
		} catch (const std::invalid_argument &) {
			rejected = true;
		}
		check(rejected, "Invalid height accepted");
	}
	std::cout
		<< "Measured lines, paragraphs, page breaks, Unicode and metric query budget passed\n";
}

// Domain: books
#include "books/reading_records.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <span>
#include <utility>

#include <portus/text.hpp>

#include "books/names.hpp"
#include "js/lower_case.hpp"
#include "js/utf8.hpp"

namespace memoria::server::books {

namespace {

using Row = std::vector<std::string>;

constexpr std::u32string_view kAuthorSeparators = U",、;；";

std::string trimmed(std::string_view text) {
	return std::string(portus::ecma_trim(text));
}

//列の名前は、書き出したサービスや言葉で変わる。同じ名前の列が無ければ、名前を含む列を使う
constexpr std::string_view kTitleNames[] = { "title", "product name", "productname", "タイトル", "書籍名", "商品名", "本のタイトル" };
constexpr std::string_view kAuthorNames[] = { "author", "authors", "creator", "著者", "作者" };
constexpr std::string_view kIsbnNames[] = { "isbn", "isbn13", "isbn-13" };
constexpr std::string_view kAsinNames[] = { "asin", "product id", "productid", "商品コード" };
constexpr std::string_view kReadOnNames[] = { "read date", "date read", "end date", "completion date", "finished date", "読了日", "読了", "読み終わった日" };

//小文字にし、「_」「-」と空白の続きを空白 1 つにする
std::string header_name(std::string_view cell) {
	const std::string text = js::to_lower_case(portus::ecma_trim(cell));
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const std::size_t skipped = text[at] == '_' || text[at] == '-' ? 1 : js::whitespace_at(text, at);
		if (skipped == 0) {
			out += text[at++];
			continue;
		}
		if (!out.ends_with(' ')) out += ' ';
		at += skipped;
	}
	return out;
}

std::optional<std::size_t> find_column(const Row& names, std::span<const std::string_view> aliases) {
	const auto first = [&](const auto& matches) -> std::optional<std::size_t> {
		for (const std::string_view alias : aliases) {
			const auto found = std::ranges::find_if(names, [&](const std::string& name) { return matches(name, alias); });
			if (found != names.end()) return static_cast<std::size_t>(found - names.begin());
		}
		return std::nullopt;
	};
	const std::optional<std::size_t> same = first([](const std::string& name, std::string_view alias) { return name == alias; });
	return same ? same : first([](const std::string& name, std::string_view alias) { return name.find(alias) != std::string::npos; });
}

std::vector<ReadingRecord> read_table(std::string_view text) {
	const std::vector<Row> rows = read_csv(text);
	if (rows.size() < 2) return {};
	Row names;
	for (const std::string& cell : rows.front()) names.push_back(header_name(cell));
	const std::optional<std::size_t> title_column = find_column(names, kTitleNames);
	if (!title_column) return {};
	const std::optional<std::size_t> author_column = find_column(names, kAuthorNames);
	const std::optional<std::size_t> isbn_column = find_column(names, kIsbnNames);
	const std::optional<std::size_t> asin_column = find_column(names, kAsinNames);
	const std::optional<std::size_t> read_on_column = find_column(names, kReadOnNames);
	std::vector<ReadingRecord> records;
	for (const Row& row : std::span(rows).subspan(1)) {
		const auto cell = [&](const std::optional<std::size_t>& column) { return column && *column < row.size() ? trimmed(row[*column]) : ""; };
		ReadingRecord record;
		record.title = cell(title_column);
		if (record.title.empty()) continue;
		record.authors = clean_authors(split_any(cell(author_column), kAuthorSeparators));
		record.isbn13 = normalize_isbn13(cell(isbn_column));
		if (std::string asin = cell(asin_column); !asin.empty()) record.asin = std::move(asin);
		record.read_on = normalize_date(cell(read_on_column));
		records.push_back(std::move(record));
	}
	return records;
}

//正規表現の ^ と $ (m 付き) が行の境目とみなす文字のバイト数。違えば 0
std::size_t line_end_at(std::string_view text, std::size_t at) {
	if (text[at] == '\n' || text[at] == '\r') return 1;
	const std::string_view rest = text.substr(at, 3);
	return rest == "\u2028" || rest == "\u2029" ? 3 : 0;
}

//"==========" だけの行で区切る
std::vector<std::string_view> split_blocks(std::string_view text) {
	std::vector<std::string_view> blocks;
	std::size_t block = 0;
	std::size_t line = 0;
	for (std::size_t at = 0; at <= text.size();) {
		const std::size_t skipped = at < text.size() ? line_end_at(text, at) : 1;
		if (skipped == 0) {
			++at;
			continue;
		}
		const std::string_view inside = text.substr(line, at - line);
		if (!inside.empty() && inside.find_first_not_of('=') == std::string_view::npos) {
			blocks.push_back(text.substr(block, line - block));
			block = at;
		}
		at += skipped;
		line = at;
	}
	blocks.push_back(text.substr(block));
	return blocks;
}

//空でない行の、初めの 2 つまで
std::vector<std::string> first_lines(std::string_view block) {
	constexpr std::size_t kNeeded = 2;
	std::vector<std::string> lines;
	for (std::size_t at = 0; at <= block.size() && lines.size() < kNeeded;) {
		const std::size_t end = std::min(block.find('\n', at), block.size());
		if (std::string line = trimmed(block.substr(at, end - at)); !line.empty()) lines.push_back(std::move(line));
		at = end + 1;
	}
	return lines;
}

struct Heading {
	std::string title;
	std::vector<std::string> authors;
};

//「題名 (著者)」。括弧で終わらなければ、全部が題名
Heading read_heading(const std::string& line) {
	constexpr std::string_view kOpen[] = { "(", "（" };
	constexpr std::string_view kClose[] = { ")", "）" };
	const auto closing = std::ranges::find_if(kClose, [&](std::string_view mark) { return line.ends_with(mark); });
	if (closing == std::end(kClose)) return { line, {} };
	const std::string_view inside = std::string_view(line).substr(0, line.size() - closing->size());
	std::size_t open = std::string_view::npos;
	std::size_t open_size = 0;
	for (std::size_t at = 0; at < inside.size(); at += js::char_at(inside, at).bytes) {
		const std::string_view rest = inside.substr(at);
		if (const auto mark = std::ranges::find_if(kOpen, [&](std::string_view one) { return rest.starts_with(one); }); mark != std::end(kOpen)) {
			open = at;
			open_size = mark->size();
		} else if (std::ranges::any_of(kClose, [&](std::string_view one) { return rest.starts_with(one); })) {
			open = std::string_view::npos;		//いちばん後ろの括弧の中に、別の括弧は入らない
		}
	}
	if (open == std::string_view::npos) return { line, {} };
	const std::string title = trimmed(inside.substr(0, open));
	for (std::size_t at = 0; at < title.size(); ++at) {
		if (line_end_at(title, at) != 0) return { line, {} };
	}
	return { title, clean_authors(split_any(inside.substr(open + open_size), kAuthorSeparators)) };
}

//同じ本の印や書き込みは 1 件にまとめる。2 行目の日時は書き込んだときのもので、読み終えた日ではない
std::vector<ReadingRecord> read_clippings(const std::vector<std::string_view>& blocks) {
	std::vector<ReadingRecord> records;
	std::map<std::string, std::size_t> places;
	for (const std::string_view block : blocks) {
		const std::vector<std::string> lines = first_lines(block);
		if (lines.size() < 2) continue;
		Heading heading = read_heading(lines.front());
		if (heading.title.empty()) continue;
		const auto [found, is_new] = places.try_emplace(heading.title, records.size());
		if (is_new) records.push_back({ std::move(heading.title), std::move(heading.authors), {}, {}, {} });
		else if (records[found->second].authors.empty()) records[found->second].authors = std::move(heading.authors);
	}
	return records;
}

}

std::vector<Row> read_csv(std::string_view text) {
	constexpr std::string_view kMark = "\uFEFF";
	if (text.starts_with(kMark)) text.remove_prefix(kMark.size());
	std::vector<Row> rows;
	Row row;
	std::string cell;
	bool is_quoted = false;
	const auto end_row = [&] {
		row.push_back(std::exchange(cell, {}));
		if (std::ranges::any_of(row, [](const std::string& one) { return !portus::ecma_trim(one).empty(); })) rows.push_back(std::move(row));
		row.clear();
	};
	for (std::size_t at = 0; at < text.size(); ++at) {
		const char c = text[at];
		if (is_quoted) {
			if (c != '"') cell += c;
			else if (at + 1 < text.size() && text[at + 1] == '"') cell += text[++at];
			else is_quoted = false;
		} else if (c == '"') {
			is_quoted = true;
		} else if (c == ',') {
			row.push_back(std::exchange(cell, {}));
		} else if (c == '\n') {
			end_row();
		} else if (c != '\r') {
			cell += c;
		}
	}
	if (!cell.empty() || !row.empty()) end_row();
	return rows;
}

std::vector<ReadingRecord> read_records(std::string_view text, RecordFormat format) {
	if (format == RecordFormat::csv) return read_table(text);
	const std::vector<std::string_view> blocks = split_blocks(text);
	return format == RecordFormat::clippings || blocks.size() > 1 ? read_clippings(blocks) : read_table(text);
}

}

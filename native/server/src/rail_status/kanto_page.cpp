// Domain: feed-ingestion
#include "rail_status/kanto_page.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>

#include <portus/text.hpp>

#include "html/document.hpp"
#include "js/utf8.hpp"

namespace memoria::server::rail_status {

namespace {

using html::Document;
using NodeId = Document::NodeId;

constexpr std::size_t kMinCompanies = 10;
constexpr std::size_t kMinLines = 100;

std::size_t digits_at(std::string_view text, std::size_t at) {
	std::size_t count = 0;
	while (at + count < text.size() && text[at + count] >= '0' && text[at + count] <= '9') ++count;
	return count;
}

//at から「9月24日 13時24分更新」が続いていれば、その長さ
std::optional<std::size_t> update_note_length(std::string_view text, std::size_t at) {
	std::size_t end = at;
	for (const std::string_view unit : { "月", "日", "時", "分更新" }) {
		const std::size_t digits = digits_at(text, end);
		if (digits < 1 || digits > 2 || !text.substr(end + digits).starts_with(unit)) return std::nullopt;
		end += digits + unit.size();
		if (unit != "日") continue;
		while (const std::size_t space = end < text.size() ? js::whitespace_at(text, end) : 0) end += space;
	}
	return end - at;
}

std::string find_update_note(std::string_view text) {
	for (std::size_t at = 0; at < text.size(); ++at) {
		if (const std::optional<std::size_t> length = update_note_length(text, at)) return std::string(text.substr(at, *length));
	}
	return {};
}

//^/diainfo/\d+/\d+$
bool is_line_path(std::string_view path) {
	constexpr std::string_view kPrefix = "/diainfo/";
	if (!path.starts_with(kPrefix)) return false;
	path.remove_prefix(kPrefix.size());
	const std::size_t line = digits_at(path, 0);
	if (line == 0 || line >= path.size() || path[line] != '/') return false;
	const std::size_t section = digits_at(path, line + 1);
	return section > 0 && line + 1 + section == path.size();
}

class PageReader {
public:
	explicit PageReader(std::string_view html) : page_(Document::parse(html)) {}

	KantoPage read() {
		if (!text_of(find_named(Document::kRoot, "h1")).contains("関東")) throw std::runtime_error("unexpected_page");
		const NodeId label = page_.find_element([&](NodeId id) { return page_.has_class(id, "labelLarge") && page_.is_inside(id, [&](NodeId outer) { return has_id(outer, "main"); }); });
		out_.updated_at = find_update_note(text_of(label));
		const NodeId area = page_.find_element([&](NodeId id) { return has_id(id, "mdAreaMajorLine"); });
		if (area == Document::kNone || out_.updated_at.empty()) throw std::runtime_error("missing_page_structure");

		//事業者の見出しと、その路線の表が、交互に並ぶ
		for (const NodeId block : page_.find_all_in(area, [&](NodeId id) { return page_.parent_of(id) == area; })) read_block(block);
		if (awaits_table_ || companies_ < kMinCompanies || out_.lines.size() < kMinLines) throw std::runtime_error("incomplete_region");
		return std::move(out_);
	}

private:
	void read_block(NodeId block) {
		if (const NodeId heading = find_named(block, "h3"); heading != Document::kNone) {
			if (awaits_table_) throw std::runtime_error("missing_company_table");
			company_ = text_of(heading);
			awaits_table_ = true;
		}
		const NodeId table = find_named(block, "table");
		if (table == Document::kNone) return;
		if (company_.empty() || !awaits_table_) throw std::runtime_error("unexpected_company_table");
		std::size_t rows = 0;
		for (const NodeId row : all_named(table, "tr")) {
			const std::vector<NodeId> cells = all_named(row, "td");
			if (cells.empty()) continue;		//見出しの行
			++rows;
			keep(read_line(cells));
		}
		if (rows == 0) throw std::runtime_error("empty_company_table");
		awaits_table_ = false;
		++companies_;
	}

	[[nodiscard]] Line read_line(const std::vector<NodeId>& cells) const {
		const NodeId link = find_named(cells[0], "a");
		std::string path = link == Document::kNone ? "" : page_.attribute(link, "href").value_or("");
		if (cells.size() != 3 || !is_line_path(path)) throw std::runtime_error("invalid_line_row");
		Line line{ std::move(path), text_of(link), company_, text_of(cells[1]), text_of(cells[2]) };
		if (line.name.empty() || line.status.empty() || line.detail.empty()) throw std::runtime_error("incomplete_line_row");
		return line;
	}

	void keep(Line line) {
		const auto [known, is_new] = places_.try_emplace(line.id, out_.lines.size());
		if (is_new) out_.lines.push_back(std::move(line));
		else if (out_.lines[known->second] != line) throw std::runtime_error("conflicting_duplicate_line");
	}

	[[nodiscard]] bool has_id(NodeId id, std::string_view value) const { return page_.attribute(id, "id") == value; }
	[[nodiscard]] NodeId find_named(NodeId scope, std::string_view name) const {
		return page_.find_in(scope, [&](NodeId id) { return page_.is_named(id, name); });
	}
	[[nodiscard]] std::vector<NodeId> all_named(NodeId scope, std::string_view name) const {
		return page_.find_all_in(scope, [&](NodeId id) { return page_.is_named(id, name); });
	}
	[[nodiscard]] std::string text_of(NodeId id) const {
		return id == Document::kNone ? "" : std::string(portus::ecma_trim(page_.text(id)));
	}

	const Document page_;
	KantoPage out_;
	std::unordered_map<std::string, std::size_t> places_;		//路線の番号 → out_.lines での位置
	std::string company_;
	bool awaits_table_ = false;
	std::size_t companies_ = 0;
};

}

portus::Json to_json(const Line& line) {
	return portus::Json::object({
		{ "id", line.id }, { "name", line.name }, { "company", line.company }, { "status", line.status }, { "detail", line.detail },
		{ "url", kSourceSite + line.id }, { "disrupted", line.is_disrupted() },
	});
}

KantoPage parse_kanto_page(std::string_view html) {
	return PageReader(html).read();
}

}

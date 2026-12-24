// Domain: llm-observatory
#include "llm_usage/log_lines.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <vector>

#include <lapilli/lines.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "js/date_parse.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr std::size_t kChunkBytes = 1024 * 1024;
constexpr std::size_t kMaxLineBytes = 64 * 1024 * 1024;		//画像を貼った会話の行も入る大きさ。使用量の行は数 KB
constexpr std::size_t kMaxJsonDepth = 256;

void visit_line(const std::string& line, const std::function<void(const Json&)>& visit) {
	portus::JsonParseLimits limits;
	limits.max_depth = kMaxJsonDepth;
	Json row;
	try {
		row = Json::parse(line, limits);
	} catch (const portus::JsonError&) {
		return;		//会話の途中では、最後の行が書きかけのことがある
	}
	if (row.is_object()) visit(row);
}

}

void for_each_row(const std::string& path, const runtime::StopFlag& stop, const std::function<void(const Json&)>& visit) {
	std::ifstream in(shared::path_from_utf8(path), std::ios::binary);
	if (!in) throw std::runtime_error("cannot open the log file");
	lapilli::lines::LineSplitter lines({ .max_line = kMaxLineBytes, .overflow = lapilli::lines::Overflow::discard });
	std::vector<char> chunk(kChunkBytes);
	while (in) {
		if (runtime::is_stopped(stop)) throw runtime::Stopped{};
		in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
		for (const lapilli::lines::Line& line : lines.push({ chunk.data(), static_cast<std::size_t>(in.gcount()) })) visit_line(line.text, visit);
	}
	if (in.bad()) throw std::runtime_error("cannot read the log file");
	for (const lapilli::lines::Line& line : lines.finish()) visit_line(line.text, visit);
}

std::optional<std::string> text_of(const Json& value) {
	const std::string_view text = portus::ecma_trim(value.as_string());
	return text.empty() ? std::nullopt : std::optional<std::string>(text);
}

double count_of(const Json& value) {
	const double number = value.as_number();
	return std::isfinite(number) ? std::max(0.0, std::floor(number)) : 0;
}

std::optional<WrittenTime> time_of(const Json& value) {
	std::optional<std::string> text = text_of(value);
	const std::optional<std::int64_t> ms = text ? js::parse_date(*text) : std::nullopt;
	return ms ? std::optional(WrittenTime{ std::move(*text), *ms }) : std::nullopt;
}

std::string file_id(const std::string& path) {
	return shared::utf8_from_path(shared::path_from_utf8(path).stem());
}

}

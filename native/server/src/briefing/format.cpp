// Domain: daily-briefing
#include <algorithm>
#include <cstddef>
#include <string_view>

#include <portus/text.hpp>

#include "briefing/clock_text.hpp"
#include "briefing/compose.hpp"
#include "js/local_time.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr std::size_t kMaxPartUnits = 1900;		//Discord の 1 通は 2000 字まで

std::string joined(const std::vector<std::string>& lines) {
	std::string out;
	for (const std::string& line : lines) out += (&line == &lines.front() ? "" : "\n") + line;
	return out;
}

std::string with_headings(const Briefing& briefing, const char* before, const char* after) {
	std::string out;
	for (const Section& section : briefing.sections) out += "\n\n" + (before + section.heading) + after + "\n" + joined(section.lines);
	return briefing.sections.empty() ? "\n\n" : out;
}

}

std::string two_digits(int number) {
	return (number < 10 ? "0" : "") + std::to_string(number);
}

std::string clock_text(std::int64_t epoch_ms) {
	const js::LocalTime time = js::local_time(epoch_ms);
	return two_digits(time.hour) + ":" + two_digits(time.minute);
}

Json to_json(const std::vector<Section>& sections) {
	Json out = Json::array();
	for (const Section& section : sections) {
		Json lines = Json::array();
		for (const std::string& line : section.lines) lines.push_back(line);
		out.push_back(Json::object({ { "key", section.key }, { "heading", section.heading }, { "lines", std::move(lines) } }));
	}
	return out;
}

std::vector<std::string> discord_parts(const Briefing& briefing) {
	const std::string text = "🗒️ **ブリーフィング**（" + clock_text(briefing.made_at) + "）" + with_headings(briefing, "**", "**");
	if (portus::utf16_length(text) <= kMaxPartUnits) return { text };
	std::vector<std::string> parts;
	std::string part;
	for (std::size_t start = 0; start <= text.size();) {
		const std::size_t end = std::min(text.find('\n', start), text.size());
		const std::string_view line = std::string_view(text).substr(start, end - start);
		if (!part.empty() && portus::utf16_length(part) + portus::utf16_length(line) + 1 > kMaxPartUnits) {
			parts.push_back(std::move(part));
			part.clear();
		}
		if (!part.empty()) part += '\n';
		part += line;
		start = end + 1;
	}
	if (!part.empty()) parts.push_back(std::move(part));
	return parts;
}

std::string hora_text(const Briefing& briefing) {
	return "ブリーフィング（" + clock_text(briefing.made_at) + "）" + with_headings(briefing, "【", "】");
}

}

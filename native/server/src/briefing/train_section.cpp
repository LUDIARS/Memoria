// Domain: daily-briefing
#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string_view>

#include "briefing/sections.hpp"
#include "js/utf8.hpp"
#include "net/known_service.hpp"

namespace memoria::server::briefing {

using portus::Json;

namespace {

constexpr const char* kKey = "train";
constexpr const char* kHeading = "🚆 運行情報";

//「JR 山手線」と「山手線」を当てるため、空白を除いて比べる
std::string without_spaces(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		if (const std::size_t space = js::whitespace_at(text, at); space > 0) at += space;
		else out += text[at++];
	}
	return out;
}

//決まりの形でなければ失敗にする。平常どおりと書いてしまわないため
Json fetch_delays(const OpenData& outside) {
	const portus::FetchResponse response = net::call_service({
		.url = net::service_base(outside.env, "MEMORIA_TRAIN_DELAY_BASE", "https://tetsudo.rti-giken.jp") + "/free/delay.json",
		.headers = { { "User-Agent", "Memoria-briefing/1.0 (+https://github.com/LUDIARS)" } }, .body = {},
	}, outside.stop);
	if (!response.ok()) throw std::runtime_error("train delay: " + std::to_string(response.status) + " " + portus::status_text(response.status));
	Json delays = net::service_json(response);
	const auto has_name = [](const Json& entry) { return entry.at("name").is_string(); };
	if (!delays.is_array() || !std::ranges::all_of(delays.items(), has_name)) throw std::runtime_error("train delay: unexpected payload");
	return delays;
}

std::string joined(const std::vector<std::string>& names) {
	std::string out;
	for (const std::string& name : names) out += (out.empty() ? "" : "・") + name;
	return out;
}

}

Section train_section(const std::vector<std::string>& names, const OpenData& outside) {
	if (names.empty()) return { kKey, kHeading, { "（対象路線が未設定です — 設定で briefing.train.lines に路線名を登録してください）" } };
	try {
		std::vector<std::string> lines;
		const Json delays = fetch_delays(outside);
		for (const Json& entry : delays.items()) {
			const std::string line = without_spaces(entry.at("name").as_string());
			const bool is_wanted = std::ranges::any_of(names, [&](const std::string& name) {
				const std::string wanted = without_spaces(name);
				return line.contains(wanted) || wanted.contains(line);
			});
			const std::string& company = entry.at("company").as_string();
			if (is_wanted) lines.push_back("⚠️ " + (company.empty() ? "" : company + " ") + entry.at("name").as_string() + "：遅延あり");
		}
		if (lines.empty()) lines.push_back("✅ 対象路線（" + joined(names) + "）に遅延情報はありません");
		return { kKey, kHeading, std::move(lines) };
	} catch (const std::exception& error) {
		return { kKey, kHeading, { std::string("⚠️ 取得失敗（") + error.what() + "）" }, true };
	}
}

}

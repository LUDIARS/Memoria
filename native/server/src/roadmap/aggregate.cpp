// Domain: daily-briefing
#include "roadmap/aggregate.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/util.hpp>

#include "js/local_time.hpp"

namespace memoria::server::roadmap {

using portus::Json;

namespace {

constexpr std::size_t kMaxFileBytes = 8 * 1024 * 1024;
constexpr double kCoreImportance = 3;

Json read_json_file(const std::filesystem::path& path) {
	const auto text = shared::read_file(path, kMaxFileBytes);
	if (!text) throw std::runtime_error("cannot read " + shared::utf8_from_path(path.filename()));
	return Json::parse(*text);
}

double number_or_nan(const Json& value) {
	return value.as_number(std::numeric_limits<double>::quiet_NaN());
}

//重みを付けた平均の達成度。達成度の無いリポは数えない
Json weighted_maturity(const Json& members) {
	double weight = 0;
	double total = 0;
	for (const Json& member : members.items()) {
		if (!member.at("completion").is_number()) continue;
		const double importance = number_or_nan(member.at("importance"));
		weight += importance;
		total += member.at("completion").as_number() * importance;
	}
	if (weight == 0 || std::isnan(weight)) return Json();
	return Json(std::floor(total / weight + 0.5));	//Math.round
}

std::size_t count_core(const Json& members) {
	return static_cast<std::size_t>(std::count_if(members.items().begin(), members.items().end(),
		[](const Json& member) { return member.at("importance") == Json(kCoreImportance); }));
}

//Foedus の連結レビューの結果。任意のもので、壊れていてもほかには響かせない
Json read_contract(const std::filesystem::path& path) {
	if (!std::filesystem::exists(path)) return Json();
	Json raw;
	try {
		raw = read_json_file(path);
	} catch (const std::exception&) {
		return Json();
	}
	Json out = Json::object();
	for (const char* key : { "grade", "summary", "global", "generated" }) {
		if (const Json* value = raw.find(key)) out.set(key, *value);
	}
	return out;
}

struct Line {
	std::size_t core_count = 0;
	std::string code;
	Json view;
};

Line read_line(const std::filesystem::path& repo_dir, const std::string& selected_month, std::set<std::string>& months_seen) {
	const std::filesystem::path data = repo_dir / "data";
	const Json services = read_json_file(data / "services.json");
	const Json plan = read_json_file(data / "roadmap.json");
	const Json& members = services.at("members");
	if (!members.is_array()) throw std::runtime_error("services.json に members の並びが無い");
	const Json months = plan.at("months").is_array() ? plan.at("months") : Json::array();

	Json current;
	for (const Json& month : months.items()) {
		const std::string& name = month.at("month").as_string();
		if (is_month(name)) months_seen.insert(name);
		if (current.is_null() && name == selected_month) current = month;
	}
	const Json::Array& goals = current.at("goals").items();
	const auto done = std::count_if(goals.begin(), goals.end(), [](const Json& goal) { return goal.at("done").as_bool(); });

	Line line;
	line.core_count = count_core(members);
	line.code = services.at("line").at("code").as_string();
	line.view = Json::object({
		{ "repo", shared::utf8_from_path(repo_dir.filename()) },
		{ "line", services.at("line") },
		{ "members", members },
		{ "months", months },
		{ "memberCount", members.items().size() },
		{ "coreCount", line.core_count },
		{ "refMaturity", weighted_maturity(members) },
		{ "currentMonth", current },
		{ "goalDone", done },
		{ "goalTotal", goals.size() },
		{ "contract", read_contract(data / "contract.json") },
	});
	return line;
}

std::vector<std::filesystem::path> roadmap_dirs(const std::filesystem::path& root) {
	std::vector<std::filesystem::path> out;
	for (const auto& entry : std::filesystem::directory_iterator(root)) {
		std::error_code error;
		if (portus::starts_with(shared::utf8_from_path(entry.path().filename()), "roadmap-") && entry.is_directory(error)) out.push_back(entry.path());
	}
	std::sort(out.begin(), out.end());
	return out;
}

//String.prototype.localeCompare のうち、略称 (英数字) に要る分: 大文字小文字を分けずに比べ、同じなら小文字が先
bool code_less(const std::string& a, const std::string& b) {
	const std::string lower_a = portus::to_lower(a);
	const std::string lower_b = portus::to_lower(b);
	return lower_a != lower_b ? lower_a < lower_b : a > b;
}

}

bool is_month(std::string_view text) {
	constexpr std::string_view kShape = "dddd-dd";
	if (text.size() != kShape.size()) return false;
	for (std::size_t i = 0; i < text.size(); ++i) {
		if (kShape[i] == '-' ? text[i] != '-' : (text[i] < '0' || text[i] > '9')) return false;
	}
	return true;
}

Json aggregate(const std::filesystem::path& root, const std::optional<std::string>& month, std::int64_t now_ms) {
	const std::string root_text = shared::utf8_from_path(root);
	if (!std::filesystem::exists(root)) throw std::runtime_error("LUDIARS_ROOT が存在しません: " + root_text + " (env LUDIARS_ROOT で上書き可)");
	const std::string calendar_month = js::local_date(now_ms).substr(0, 7);
	const std::string selected = month.value_or(calendar_month);

	std::vector<Line> lines;
	Json errors = Json::array();
	std::set<std::string> months_seen;
	const auto fail = [&](const std::filesystem::path& dir, const std::string& message) {
		errors.push_back(Json::object({ { "repo", shared::utf8_from_path(dir.filename()) }, { "message", message } }));
	};
	for (const std::filesystem::path& dir : roadmap_dirs(root)) {
		if (!std::filesystem::exists(dir / "data" / "services.json") || !std::filesystem::exists(dir / "data" / "roadmap.json")) {
			fail(dir, "data/services.json または data/roadmap.json が無い");
			continue;
		}
		try {
			lines.push_back(read_line(dir, selected, months_seen));
		} catch (const std::exception& error) {
			fail(dir, error.what());
		}
	}
	std::stable_sort(lines.begin(), lines.end(), [](const Line& a, const Line& b) {
		return a.core_count != b.core_count ? a.core_count > b.core_count : code_less(a.code, b.code);
	});

	Json line_views = Json::array();
	for (Line& line : lines) line_views.push_back(std::move(line.view));
	Json months = Json::array();
	for (auto it = months_seen.rbegin(); it != months_seen.rend(); ++it) months.push_back(*it);
	return Json::object({
		{ "generated", portus::iso_time(now_ms).substr(0, 10) },
		{ "root", root_text },
		{ "month", selected },
		{ "calendarMonth", calendar_month },
		{ "availableMonths", std::move(months) },
		{ "count", lines.size() },
		{ "lines", std::move(line_views) },
		{ "errors", std::move(errors) },
	});
}

}

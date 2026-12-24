// Domain: activity-tracking
#include "steam/local_library.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "steam/vdf.hpp"

namespace memoria::server::steam {

using portus::Json;
namespace fs = std::filesystem;

namespace {

constexpr std::size_t kMaxConfigBytes = 64 * 1024 * 1024;
constexpr std::size_t kMaxManifestBytes = 1024 * 1024;
constexpr std::string_view kManifestPrefix = "appmanifest_";
constexpr std::string_view kManifestSuffix = ".acf";

bool has_path(const fs::path& path) {
	std::error_code error;
	return fs::exists(path, error);
}

bool is_digits(std::string_view text) {
	return !text.empty() && std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; });
}

//名前の順。読めなければ nullopt
std::optional<std::vector<std::string>> names_in(const fs::path& dir) {
	std::error_code error;
	std::vector<std::string> names;
	for (fs::directory_iterator it(dir, error), end; !error && it != end; it.increment(error)) names.push_back(shared::utf8_from_path(it->path().filename()));
	if (error) return std::nullopt;
	std::ranges::sort(names);
	return names;
}

//壊れたファイルは無いものとして扱う
Json read_vdf(const fs::path& file, std::size_t max_bytes) {
	const std::optional<std::string> text = shared::read_file(file, max_bytes);
	if (!text) return {};
	try {
		return parse_vdf(portus::utf8_decode_lossy(*text));
	} catch (const std::exception&) {
		return {};
	}
}

struct Playtime {
	double total_min = 0;
	double two_weeks_min = 0;
	double last_played = 0;		//UNIX の秒
};
//同じ時刻に遊んだものの並びが Node 版と揃うように、先のアカウントのものから、番号の小さい順に並べておく
struct Playtimes {
	std::vector<std::pair<double, Playtime>> list;
	std::map<double, std::size_t> positions;		//番号 → list の位置
};

double number_in(const Json& app, std::string_view key) {
	const double value = js::to_number(at_any_case(app, key));
	return std::isfinite(value) ? value : 0;
}

void merge_account(Playtimes& all, const Json& config) {
	const Json* apps = &config;
	for (const char* key : { "UserLocalConfigStore", "Software", "Valve", "Steam", "apps" }) apps = &at_any_case(*apps, key);
	std::map<double, Playtime> found;
	for (const auto& [id, app] : apps->members()) {
		const std::optional<double> appid = portus::js_number(id);
		if (!appid || !std::isfinite(*appid) || !app.is_object()) continue;
		found[*appid] = { number_in(app, "Playtime"), number_in(app, "Playtime2wks"), number_in(app, "LastPlayed") };
	}
	for (const auto& [appid, time] : found) {
		if (time.total_min == 0 && time.two_weeks_min == 0 && time.last_played == 0) continue;
		const auto [position, is_new] = all.positions.try_emplace(appid, all.list.size());
		if (is_new) all.list.emplace_back(appid, Playtime{});
		Playtime& merged = all.list[position->second].second;
		merged.total_min = std::max(merged.total_min, time.total_min);
		merged.two_weeks_min = std::max(merged.two_weeks_min, time.two_weeks_min);
		merged.last_played = std::max(merged.last_played, time.last_played);
	}
}

//入っているゲームの名前
std::map<double, std::string> installed_names(const fs::path& steam_dir) {
	std::map<double, std::string> names;
	const fs::path dir = steam_dir / "steamapps";
	for (const std::string& file : names_in(dir).value_or(std::vector<std::string>{})) {
		const std::string lower = portus::to_lower(file);
		if (!lower.starts_with(kManifestPrefix) || !lower.ends_with(kManifestSuffix) || lower.size() < kManifestPrefix.size() + kManifestSuffix.size()) continue;
		const std::string id = lower.substr(kManifestPrefix.size(), lower.size() - kManifestPrefix.size() - kManifestSuffix.size());
		if (!is_digits(id)) continue;
		const Json manifest = read_vdf(dir / shared::path_from_utf8(file), kMaxManifestBytes);
		const Json& name = at_any_case(at_any_case(manifest, "AppState"), "name");
		if (name.is_string()) names[portus::js_number(id).value_or(0)] = name.as_string();
	}
	return names;
}

Json positive_or_null(double value) {
	return value != 0 ? Json(value) : Json();
}

}

std::optional<fs::path> find_steam_dir(const EnvLookup& env) {
	const auto dir = [&env](const char* name) { return shared::path_from_utf8(env(name).value_or("")); };
	std::vector<fs::path> candidates = { dir("MEMORIA_STEAM_DIR") };
	const auto add_under = [&](const fs::path& parent, const fs::path& child) {
		if (!parent.empty()) candidates.push_back(parent / child);
	};
#ifdef _WIN32
	add_under(dir("ProgramFiles(x86)"), "Steam");
	add_under(dir("ProgramFiles"), "Steam");
	candidates.emplace_back("C:\\Program Files (x86)\\Steam");
#elif defined(__APPLE__)
	add_under(dir("HOME"), "Library/Application Support/Steam");
#else
	add_under(dir("HOME"), ".steam/steam");
	add_under(dir("HOME"), ".local/share/Steam");
#endif
	const auto found = std::ranges::find_if(candidates, [](const fs::path& path) { return !path.empty() && has_path(path); });
	return found == candidates.end() ? std::nullopt : std::optional(*found);
}

PlayedGames played_on_this_machine(const std::optional<fs::path>& steam_dir) {
	if (!steam_dir) return { {}, "Steam directory not found" };
	const fs::path userdata = *steam_dir / "userdata";
	if (!has_path(userdata)) return { {}, "userdata directory not found" };
	std::optional<std::vector<std::string>> accounts = names_in(userdata);
	if (!accounts) return { {}, "cannot list userdata" };
	std::erase_if(*accounts, [](const std::string& name) { return !is_digits(name); });
	if (accounts->empty()) return { {}, "no Steam accounts found" };

	Playtimes playtimes;
	for (const std::string& account : *accounts) merge_account(playtimes, read_vdf(userdata / account / "config" / "localconfig.vdf", kMaxConfigBytes));
	std::erase_if(playtimes.list, [](const auto& entry) { return entry.second.total_min == 0 && entry.second.last_played == 0; });
	std::ranges::stable_sort(playtimes.list, std::greater<>(), [](const auto& entry) { return entry.second.last_played; });

	const std::map<double, std::string> names = installed_names(*steam_dir);
	PlayedGames played;
	for (const auto& [appid, time] : playtimes.list) {
		const auto name = names.find(appid);
		played.games.push_back({
			.appid = appid, .name = name == names.end() ? "appid:" + js::to_string(appid) : name->second,
			.playtime_2weeks_min = positive_or_null(time.two_weeks_min), .playtime_forever_min = positive_or_null(time.total_min), .img_icon_url = {},
		});
	}
	return played;
}

}

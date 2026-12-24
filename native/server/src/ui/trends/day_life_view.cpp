// Domain: web-frontend
#include "ui/trends/day_life_view.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "js/coerce.hpp"
#include "ui/address.hpp"
#include "ui/bar_charts.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/trends/trend_card.hpp"

namespace memoria::server::ui::trend_screen {

using portus::Json;

namespace {

constexpr double kMinutesPerHour = 60;
constexpr std::size_t kMostPlaces = 6;		//名前を出す場所の数。残りは「不明・その他」にまとめる

//小数第 1 位までに切り上げた時間
std::string hours_text(double minutes_spent) {
	return fixed(std::ceil(minutes_spent / kMinutesPerHour * 10) / 10, 1) + "時間";
}

double weight_kg(const Visit& visit) {
	constexpr double kDefaultWeightKg = 60;
	const double weight = js::to_number(visit.get("/api/llm/config").at("config").at("user_profile").at("weight_kg"));
	return std::isfinite(weight) && weight != 0 ? weight : kDefaultWeightKg;
}

Html calories_card(const Json& days, double weight) {
	constexpr double kWalkingMets = 3.5;
	std::vector<std::string> labels;
	Line line{ .name = "消費", .values = {} };
	double total = 0;
	double walked = 0;
	double distance = 0;
	for (const Json& day : days.items()) {
		const double spent = day.at("walking_minutes").as_number();
		const double burned = std::round(kWalkingMets * weight * spent / kMinutesPerHour);
		labels.push_back(month_and_day(day));
		line.values.emplace_back(burned);
		total += burned;
		walked += spent;
		distance += day.at("walking_distance_km").as_number();
	}
	const std::vector<Line> lines = { std::move(line) };
	return card("歩いて使ったカロリー", "3.5 MET × 体重 " + plain(Json(weight)) + "kg × 歩いた時間。体重は設定のプロフィールの値です (無ければ 60kg)。",
		html(R"(<p>期間の合計 <strong>{} kcal</strong> <span class="muted">({} / {} km)</span></p>{})", grouped(total), minutes(walked), fixed(distance, 1), line_chart(labels, lines, " kcal")));
}

//いた時間の長い場所から kMostPlaces 個
std::vector<std::string> top_places(const Json& days) {
	std::vector<std::pair<std::string, double>> totals;
	for (const Json& day : days.items()) {
		for (const Json& place : day.at("away_places").items()) {
			const std::string& name = place.at("name").as_string();
			const auto found = std::ranges::find(totals, name, &std::pair<std::string, double>::first);
			if (found == totals.end()) totals.emplace_back(name, place.at("minutes").as_number());
			else found->second += place.at("minutes").as_number();
		}
	}
	std::ranges::stable_sort(totals, std::ranges::greater{}, &std::pair<std::string, double>::second);
	if (totals.size() > kMostPlaces) totals.resize(kMostPlaces);
	std::vector<std::string> names;
	for (const auto& [name, spent] : totals) names.push_back(name);
	return names;
}

Html away_card(const Json& days) {
	const std::vector<std::string> places = top_places(days);
	std::vector<std::string> names = { "移動" };
	for (const std::string& place : places) names.push_back(place.empty() ? "(名前なし)" : place);
	names.emplace_back("不明・その他");
	std::vector<Stack> stacks;
	for (const Json& day : days.items()) {
		std::vector<double> values(names.size(), 0);
		values.front() = day.at("away_moving_minutes").as_number();
		values.back() = day.at("away_unknown_minutes").as_number();
		for (const Json& place : day.at("away_places").items()) {
			const auto found = std::ranges::find(places, place.at("name").as_string());
			const std::size_t at = found == places.end() ? values.size() - 1 : static_cast<std::size_t>(found - places.begin()) + 1;
			values[at] += place.at("minutes").as_number();
		}
		double total = 0;
		std::vector<std::string> hints;
		for (std::size_t at = 0; at < values.size(); ++at) {
			total += values[at];
			hints.push_back(names[at] + ": " + minutes(values[at]));
		}
		stacks.push_back({ .label = month_and_day(day), .values = std::move(values), .hints = std::move(hints), .text = total > 0 ? minutes(total) : std::string(kNothing) });
	}
	return card("自宅の外にいた時間", "GPS から見た、移動・登録した場所・それ以外の停止の時間。場所はデータベースの「作業場所」で登録できます。", html(R"(<div class="tall">{}</div>)", stacked_bars(names, stacks)));
}

}

Html work_hours_card(const Visit& visit, const std::string& days) {
	constexpr std::size_t kWeek = 7;
	std::vector<Bar> bars;
	const Json items = trend_items(visit, "work-hours", days);
	for (const Json& day : items.items()) {
		if (!day.at("minutes").is_number()) continue;		//日記の無い日
		const double spent = day.at("minutes").as_number();
		bars.push_back({ .label = month_and_day(day), .value = spent, .text = hours_text(spent) });
	}
	constexpr std::string_view kTitle = "1 日の作業時間 (推定)";
	constexpr std::string_view kNote = "日記を作るときに、見たページの流れから AI が推定した時間。日記の無い日は出ません。";
	if (bars.empty()) return card(kTitle, kNote, empty_note("作業時間が記録された日記がまだありません"));
	double recent = 0;
	const std::size_t counted = std::min(kWeek, bars.size());
	for (std::size_t back = 1; back <= counted; ++back) recent += bars[bars.size() - back].value;
	return card(kTitle, kNote, html(R"(<p>直近 {} 日の合計 <strong>{}</strong></p><div class="tall">{}</div>)", counted, hours_text(recent), bar_list(bars)));
}

Html walking_cards(const Visit& visit, const std::string& days) {
	const Json items = trend_items(visit, "gps-walking", days);
	const bool has_any = std::ranges::any_of(items.items(), [](const Json& day) { return day.at("distance_km").as_number() > 0 || day.at("away_minutes").as_number() > 0; });
	if (!has_any) return card("歩きと外出", "", empty_note("GPS 軌跡が記録されていません"));
	Html out = calories_card(items, weight_kg(visit));
	out += away_card(items);
	return out;
}

Html commits_card(const Visit& visit, const std::string& days) {
	const Json found = visit.get(address("/api/trends/github", { { "days", days } }));
	if (!js::truthy(found.at("enabled"))) return html(R"(<div id="trend-commits" hidden></div>)");
	Html body;
	const std::string& error = found.at("error").as_string();
	if (!error.empty()) {
		body = html(R"(<p class="failure">取得失敗: {}</p>)", error);
	} else {
		std::vector<std::string> labels;
		Line line{ .name = "コミット", .values = {} };
		for (const Json& day : found.at("series").items()) {
			labels.push_back(month_and_day(day));
			line.values.emplace_back(day.at("count").as_number());
		}
		std::vector<Bar> repos;
		for (const Json& repo : found.at("repos").items()) repos.push_back({ .label = repo.at("repo").as_string(), .value = repo.at("count").as_number(), .text = grouped(repo.at("count").as_number()) });
		const std::vector<Line> lines = { std::move(line) };
		body = html(R"(<p>期間内 <strong>{}</strong> コミット / {} リポジトリ</p>{}{})", grouped(found.at("total").as_number()), repos.size(), line_chart(labels, lines, " 件"), bar_list(repos));
	}
	return html(R"(<div id="trend-commits">{}</div>)", card("GitHub のコミット", "", body));
}

}

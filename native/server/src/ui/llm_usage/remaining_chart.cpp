// Domain: web-frontend
#include "ui/llm_usage/remaining_chart.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "ui/format.hpp"
#include "ui/llm_usage/usage_text.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

constexpr double kWidth = 640;
constexpr double kHeight = 200;
constexpr double kLeft = 44;
constexpr double kRight = 16;
constexpr double kTop = 12;
constexpr double kBottom = 36;		//目盛りの文字 2 行
constexpr double kFull = 100;
constexpr std::int64_t kSecondsPerWeek = 7 * 86'400;

double left_of(const Json& used) {
	return std::clamp(kFull - used.as_number(), 0.0, kFull);
}

std::string place(double at) {
	return fixed(at, 1);
}

class Scale {
public:
	explicit Scale(const ChartRange& range) : range_(range) {}

	[[nodiscard]] double x(double at) const {
		const double length = static_cast<double>(std::max<std::int64_t>(1, range_.to - range_.from));
		return kLeft + (at - static_cast<double>(range_.from)) / length * (kWidth - kLeft - kRight);
	}
	[[nodiscard]] static double y(double left) { return kTop + (kFull - left) / kFull * (kHeight - kTop - kBottom); }

private:
	ChartRange range_;
};

Html grid(const ChartRange& range, const Scale& scale) {
	Html out;
	for (const double level : { 0.0, 50.0, 100.0 }) {
		out += html(R"(<line class="{}" x1="{}" x2="{}" y1="{}" y2="{}"></line><text x="{}" y="{}" text-anchor="end">{}%</text>)", level > 0 ? "grid" : "axis", place(kLeft), place(kWidth - kRight),
			place(Scale::y(level)), place(Scale::y(level)), place(kLeft - 6), place(Scale::y(level) + 4), plain(level));
	}
	const int parts = range.to - range.from == kSecondsPerWeek ? 7 : 6;
	for (int part = 0; part <= parts; ++part) {
		const std::int64_t at = range.from + (range.to - range.from) * part / parts;
		const std::string x = place(scale.x(static_cast<double>(at)));
		out += html(R"(<line class="grid" x1="{}" x2="{}" y1="{}" y2="{}"></line><text x="{}" y="{}" text-anchor="middle">{}</text><text x="{}" y="{}" text-anchor="middle">{}</text>)",
			x, x, place(kTop), place(kHeight - kBottom), x, place(kHeight - kBottom + 15), jst_day(at), x, place(kHeight - kBottom + 29), jst_clock(at));
	}
	return out;
}

//記録が抜けている所では線を切る。前と同じ所に重なる点は飛ばす (3 ヶ月で数万点になる)
std::string line_path(const std::vector<Json>& points, const char* used_key, const Scale& scale) {
	constexpr double kSamePlace = 0.5;
	std::string path;
	bool is_connected = false;
	double last_x = 0;
	double last_y = 0;
	for (const Json& point : points) {
		const Json& used = point.at(used_key);
		if (!used.is_number()) {
			is_connected = false;
			continue;
		}
		const double x = scale.x(point.at("ts").as_number());
		const double y = Scale::y(left_of(used));
		if (is_connected && std::abs(x - last_x) < kSamePlace && std::abs(y - last_y) < kSamePlace) continue;
		path += (is_connected ? "L" : "M") + place(x) + "," + place(y) + " ";
		is_connected = true;
		last_x = x;
		last_y = y;
	}
	return path;
}

//点の上に乗せると、時刻と残りが出る。多いときは線だけにする
Html dots(const std::vector<Json>& points, const char* used_key, const Scale& scale) {
	constexpr std::size_t kMostDots = 120;
	if (points.size() > kMostDots) return {};
	Html out;
	for (const Json& point : points) {
		const Json& used = point.at(used_key);
		if (!used.is_number()) continue;
		const auto at = static_cast<std::int64_t>(point.at("ts").as_number());
		out += html(R"(<circle class="dot" cx="{}" cy="{}" r="2.5"><title>{} {}: 残り {}%</title></circle>)", place(scale.x(static_cast<double>(at))), place(Scale::y(left_of(used))), jst_day(at), jst_clock(at), fixed(left_of(used), 1));
	}
	return out;
}

Html latest_text(const std::vector<Json>& points, const char* used_key, const char* reset_key) {
	if (points.empty()) return html(R"(<span class="muted">この期間の記録はありません</span>)");
	const Json& latest = points.back();
	const Json& used = latest.at(used_key);
	const Json& reset = latest.at(reset_key);
	const auto seen_at = static_cast<std::int64_t>(latest.at("ts").as_number());
	const auto reset_at = static_cast<std::int64_t>(reset.as_number());
	return html(R"(<b>{}</b> <span class="muted">{} {} の時点{}</span>)", used.is_number() ? "残り " + fixed(left_of(used), 1) + "%" : std::string("分かりません"), jst_day(seen_at), jst_clock(seen_at),
		used.is_number() && reset.is_number() ? " · " + jst_day(reset_at) + " " + jst_clock(reset_at) + " に戻る" : std::string());
}

}

Html remaining_chart(const std::vector<Json>& points, std::string_view label, const char* used_key, const char* reset_key, const ChartRange& range) {
	const Scale scale(range);
	return html(R"(<div class="remaining"><p>{} {}</p><figure class="chart-box"><svg class="chart" viewbox="0 0 {} {}" role="img" aria-label="{}の残りの推移">{}<path class="line" d="{}"></path>{}</svg></figure></div>)",
		label, latest_text(points, used_key, reset_key), plain(kWidth), plain(kHeight), label, grid(range, scale), line_path(points, used_key, scale), dots(points, used_key, scale));
}

}

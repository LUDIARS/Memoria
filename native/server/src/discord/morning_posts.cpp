// Domain: discord-integration
#include "discord/morning_posts.hpp"

#include <cmath>
#include <exception>
#include <optional>
#include <string_view>
#include <vector>

#include <portus/text.hpp>

#include "discord/settings.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr Clock kDefaultClock{ 8, 0 };
constexpr int kNoon = 12;
constexpr std::size_t kMaxDiaryUnits = 1800;

//1 通に収まるよう、行の境目で分ける
std::vector<std::string> parts_of(const std::string& text) {
	if (portus::utf16_length(text) <= kMaxPostUnits) return { text };
	std::vector<std::string> parts;
	std::string part;
	std::size_t units = 0;
	std::size_t start = 0;
	for (;;) {
		const std::size_t end = text.find('\n', start);
		const std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
		const std::size_t line_units = portus::utf16_length(line);
		if (units + line_units + 1 > kMaxPostUnits) {
			if (!part.empty()) parts.push_back(part);
			part.clear();
			units = 0;
		}
		if (!part.empty()) {
			part += '\n';
			++units;
		}
		part += line;
		units += line_units;
		if (end == std::string::npos) break;
		start = end + 1;
	}
	if (!part.empty()) parts.push_back(part);
	return parts;
}

//時刻が来ていて今日の分がまだなら、先に今日の印を付けて true。作るのに時間が掛かっても、2 度始めないため
bool claim(db::SharedDatabase& database, const char* key, Clock clock, std::int64_t now_ms) {
	const js::LocalTime now = js::local_time(now_ms);
	if (Clock{ now.hour, now.minute } != clock) return false;
	const std::string today = js::local_date(now_ms);
	return database.with([&](db::Database& db) {
		if (settings::load(db).text(key) == today) return false;
		settings::save(db, { { key, today } });
		return true;
	});
}

//"HH:MM"。無ければ、古い版の「時」だけの設定
Clock news_clock(const settings::Values& values) {
	constexpr int kLastHour = 23;
	if (const std::optional<Clock> clock = read_clock(values.text("features.discord.news_time"))) return *clock;
	const double hour = values.number("features.discord.news_hour", std::nan(""));
	return hour >= 0 && hour <= kLastHour ? Clock{ static_cast<int>(hour), 0 } : kDefaultClock;
}

std::string first_text(const Json& diary) {
	for (const char* name : { "highlights", "summary", "work_content" }) {
		if (const std::string_view text = portus::ecma_trim(diary.at(name).as_string()); !text.empty()) return std::string(text);
	}
	return "";
}

std::string shortened(const std::string& text) {
	if (portus::utf16_length(text) <= kMaxDiaryUnits) return text;
	constexpr std::string_view kMore = "...";
	return std::string(portus::ecma_trim(js::slice_units(text, kMaxDiaryUnits - kMore.size()))).append(kMore);
}

}

PostedNews post_news(const Desk& desk, const FindDigest& find_digest) {
	if (!settings_from(desk.database.with(settings::load)).posts_news) return { false, "news disabled" };
	try {
		const Json digest = find_digest();
		const std::string& content = digest.at("content").as_string();
		if (content.empty()) return {};
		post(desk, "news", "📰 **今日のダイジェスト**（" + digest.at("date").as_string() + "）");
		for (const std::string& part : parts_of(content)) post(desk, "news", part);
		return { true, "" };
	} catch (const std::exception& error) {
		desk.log.warn(std::string("[discord news] digest failed: ") + error.what());
		return {};
	}
}

void post_news_at(const Desk& desk, const FindDigest& find_digest, std::int64_t now_ms) {
	const settings::Values values = desk.database.with(settings::load);
	if (!settings_from(values).posts_news || !claim(desk.database, "features.discord.news_last_sent", news_clock(values), now_ms)) return;
	const bool is_posted = post_news(desk, find_digest).is_ok;
	desk.log.info(std::string("[discord news] posted: digest=") + (is_posted ? "true" : "false"));
}

void post_recommendations_at(const Desk& desk, const RecommendationMaker& maker, chains::Ledger& ledger, std::int64_t now_ms) {
	const settings::Values values = desk.database.with(settings::load);
	const Clock clock = read_clock(values.text("features.discord.recommend_time")).value_or(kDefaultClock);
	if (!settings_from(values).handles_recommendations || !claim(desk.database, "features.discord.recommend_last_sent", clock, now_ms)) return;
	const PostedRecommendations posted = post_recommendations(desk, maker, ledger);
	desk.log.info("[discord recommend] morning post: count=" + std::to_string(posted.count));
}

void post_diary_at(const Desk& desk, const FindDiary& find_diary, std::int64_t now_ms) {
	constexpr const char* kLastSentKey = "features.discord.diary_summary_last_sent";
	constexpr double kDefaultHour = 7;
	constexpr double kDefaultMinute = 30;
	const settings::Values values = desk.database.with(settings::load);
	const Settings settings = settings_from(values);
	if (!settings.is_enabled || !settings.announces) return;
	const auto number_or = [&](const char* key, double otherwise) {
		const double written = values.number(key, std::nan(""));
		return std::isfinite(written) ? written : otherwise;
	};
	const double hour = number_or("features.discord.diary_summary_hour", kDefaultHour);
	const double minute = number_or("features.discord.diary_summary_minute", kDefaultMinute);
	const js::LocalTime now = js::local_time(now_ms);
	const std::string today = js::local_date(now_ms);
	if (values.text(kLastSentKey) == today || now.hour < hour || (now.hour == hour && now.minute < minute) || now.hour >= kNoon) return;

	const std::string yesterday = js::local_date_shifted(now_ms, -1);
	const Json diary = find_diary(yesterday);
	const std::string text = diary.at("status").as_string() == "done" ? first_text(diary) : "";
	if (text.empty()) return;
	(void)announce(desk, "**昨日の日記サマリー** (" + yesterday + ")\n" + shortened(text));
	desk.database.with([&](db::Database& db) { settings::save(db, { { kLastSentKey, today } }); });
	desk.log.info("[discord diary] posted summary for " + yesterday);
}

}

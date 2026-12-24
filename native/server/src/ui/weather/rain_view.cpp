// Domain: web-frontend
#include "ui/weather/rain_view.hpp"

#include <cmath>
#include <string>
#include <string_view>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/weather/screens.hpp"
#include "ui/weather/weather_text.hpp"

namespace memoria::server::ui::weather_screen {

using portus::Json;

namespace {

std::string percent(double ratio) {
	return fixed(std::round(ratio * 100), 0) + "%";
}

std::string verdict_text(const Json& entry) {
	if (!entry.at("willRain").as_bool()) return "☀️ 雨なし";
	const std::string& onset = entry.at("onsetHour").as_string();
	return "☔ " + (onset.empty() ? "日中に雨" : hour_text(onset) + " ごろから雨");
}

std::string votes_text(const Json& entry) {
	const Json& votes = entry.at("votesAtOnset");
	if (votes.is_null()) return "";
	const Json& chance = entry.at("popAtOnset");
	return " (" + plain(votes.at("total")) + " 個の予報のうち " + plain(votes.at("rain")) + " 個が雨" + (chance.is_null() ? "" : "、降水確率 " + plain(chance) + "%") + ")";
}

Html judged_by(const Json& entry) {
	if (entry.at("source").as_string() != "rule") return badge("AI の判断");
	return entry.at("status").as_string() == "pending_review" ? badge("ルールの判断 (確かめ待ち)", "busy") : badge("ルールの判断");
}

Html place_row(const Json& entry) {
	const double failed = entry.at("sourcesFailed").as_number();
	const std::string sources = plain(entry.at("sourcesUsed")) + " サイト" + (failed > 0 ? " (失敗 " + plain(entry.at("sourcesFailed")) + ")" : "");
	return html(R"(<li><b>{} {}</b> — {}{}<div class="muted">{} {} — {}</div></li>)", entry.at("kind").as_string() == "home" ? "🏠" : "📍", entry.at("place").as_string(),
		verdict_text(entry), votes_text(entry), judged_by(entry), sources, entry.at("rationale").as_string());
}

Html places(const Json& briefing) {
	if (briefing.is_null()) return html(R"(<p class="muted">自宅と、その曜日によく行く場所の雨を、いくつもの予報サイトで確かめます。</p>)");
	Html rows;
	for (const Json& entry : briefing.at("entries").items()) rows += place_row(entry);
	if (rows.empty()) return empty_note("確かめる場所がありません。「作業場所」に自宅 (🏠) を登録してください。");
	return html(R"(<ul class="rows">{}</ul>)", rows);
}

Html hour_row(const Json& hour, double threshold) {
	const double agreement = hour.at("agreement").as_number();
	const bool is_rain = agreement >= threshold;
	const Json& chance = hour.at("avgPop");
	const Json& amount = hour.at("maxPrecipMm");
	return html(R"(<tr class="{}"><td>{}</td><td>{} {} / {}</td><td>{}</td><td>{}</td><td>{} mm</td></tr>)", is_rain ? "rainy" : "", hour_text(hour.at("hour").as_string()), is_rain ? "☔" : "·",
		plain(hour.at("votesRain")), plain(hour.at("votesTotal")), percent(agreement), chance.is_null() ? std::string(kNothing) : plain(chance) + "%", amount.is_null() ? "0" : fixed(amount.as_number(), 1));
}

Html source_badges(const Json& sources) {
	Html out;
	for (const Json& source : sources.items()) out += badge(source.at("id").as_string(), source.at("ok").as_bool() ? "good" : "bad");
	return out;
}

Html ensemble_table(const Json& ensemble) {
	if (ensemble.is_null()) return html(R"(<p class="muted">全部の予報サイトの、時間ごとの雨を並べて、記録に残します。</p>)");
	const double threshold = ensemble.at("agreement_threshold").as_number();
	Html rows;
	for (const Json& hour : ensemble.at("hours").items()) rows += hour_row(hour, threshold);
	const Html table = rows.empty() ? empty_note("今日のこれからの予報はありません") : html(R"(<div class="weather-table"><table><thead><tr><th>時刻</th><th>雨の予報 / 全部</th><th>一致</th><th>降水確率</th><th>降水量</th></tr></thead><tbody>{}</tbody></table></div>)", rows);
	return html(R"(<p class="labels">{}</p><p class="muted">{} 以上が雨と言えば、雨とみなします (記録 #{})</p>{})", source_badges(ensemble.at("sources")), percent(threshold), plain(ensemble.at("snapshot_id")), table);
}

Html decision_row(const Json& decision) {
	const std::string action = std::string(kPath) + "/decisions/" + plain(decision.at("id"));
	const auto verdict = [&](std::string_view label, std::string_view value) {
		return action_button({ .action = action, .label = label, .style = "ghost small", .fields = { { "verdict", value } }, .part = "weather-review" });
	};
	return html(R"(<li class="decision"><span class="decision-text"><span class="muted">[{}]</span> {}</span>{}{}</li>)", decision.at("domain").as_string(), decision.at("rationale").as_string(), verdict("OK", "ok"), verdict("NG", "ng"));
}

}

Html rain_part(const Json& briefing) {
	const Html label = briefing.is_null() ? Html() : briefing.at("anyRain").as_bool() ? badge("雨の予報あり", "busy") : badge("雨なし", "good");
	return html(R"(<section id="weather-rain" class="panel"><div class="toolbar"><h2>🌦 今日の雨の確かめ</h2>{}<span class="grow"></span>
<form class="inline" method="post" action="{}" data-part="weather-rain weather-review"><button class="ghost" data-while="確かめています…">確かめる</button></form></div>{}</section>)", label, Link(std::string(kPath) + "/rain"), places(briefing));
}

Html review_part(const Json& decisions) {
	Html rows;
	for (const Json& decision : decisions.items()) rows += decision_row(decision);
	if (rows.empty()) return html(R"(<div id="weather-review"></div>)");
	return html(R"(<section id="weather-review" class="panel"><h2>判断の確かめ</h2><p class="muted">AI とルールの、雨などの判断です。合っているかを押すとルールが育ち、やがて AI を使わずに判断します。</p><ul class="rows">{}</ul></section>)", rows);
}

Html ensemble_part(const Json& ensemble) {
	return html(R"(<section id="weather-ensemble" class="panel"><div class="toolbar"><h2>📊 予報の突き合わせ</h2><span class="grow"></span>
<form class="inline" method="post" action="{}" data-part="weather-ensemble"><button class="ghost" data-while="取っています…">取る</button></form></div>{}</section>)", Link(std::string(kPath) + "/ensemble"), ensemble_table(ensemble));
}

}

// Domain: web-frontend
#include "ui/transit/ride_views.hpp"

#include <cmath>
#include <cstddef>
#include <string_view>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::transit_screen {

using portus::Json;

namespace {

constexpr std::size_t kNewest = 50;		//日付を決めないとき、API が返す数

Html top_bar(const RidePlace& place) {
	const Html release = place.date.empty() ? Html() : html(R"(<a class="button ghost" href="{}">全部の日</a>)", Link(kRides));
	return html(R"(<div class="toolbar"><form class="inline" method="get" action="{}" data-auto data-part="screen"><input type="date" name="date" value="{}" aria-label="日付で絞り込む"></form>{}<span class="grow"></span>
<form class="inline" method="post" action="{}"><button class="ghost" data-while="🛰 探しています…">🛰 GPS から探す</button></form><a class="button" href="{}" data-part="detail">+ 手で追加</a></div>
<p class="muted">速さが 25 km/h より速い移動が 3 分より長く続き、そのあと止まると、乗車とみなして自動で記録します (1 時間ごと)。</p>)",
		Link(kRides), place.date, release, Link(std::string(kRides) + "/detect"), Link(RidePlace{ place.date, true }.address()));
}

std::string when_text(const Json& ride) {
	const Json& departure = ride.at("departure_at");
	const Json& arrival = ride.at("arrival_at");
	if (departure.as_string().empty() && arrival.as_string().empty()) return "記録: " + date_time(ride.at("recorded_at"));
	return date_time(departure) + " 〜 " + date_time(arrival);
}

std::string amount_text(const Json& value, std::string_view unit) {
	return value.is_null() ? "" : " / " + plain(value) + " " + std::string(unit);
}

Html auto_badge(const Json& ride) {
	if (!ride.at("detected_from_gps").as_bool()) return {};
	const Json& speed = ride.at("max_speed_kmh");
	return badge("🛰 自動" + (speed.is_null() ? std::string() : " (最高 " + fixed(std::round(speed.as_number()), 0) + " km/h)"));
}

Html segments(const Json& ride) {
	Html out;
	for (const Json& part : ride.at("segments").items()) {
		out += html(R"(<li>{} → {} <span class="muted">{}</span></li>)", part.at("from_station").as_string(), part.at("to_station").as_string(), part.at("line").as_string());
	}
	return out.empty() ? out : html(R"(<ol class="ride-segments">{}</ol>)", out);
}

Html ride_row(const Json& ride) {
	const std::string id = plain(ride.at("id"));
	const std::string& notes = ride.at("notes").as_string();
	return html(R"(<li id="ride-{}"><div class="toolbar"><b>{} → {}</b><span class="muted">{} {}</span>{}<span class="grow"></span>{}</div><div class="muted">{}{}{}</div>{}{}</li>)",
		id, plain(ride.at("from_station")), plain(ride.at("to_station")), ride.at("line_name").as_string(), ride.at("train_type").as_string(), auto_badge(ride),
		action_button({ .action = std::string(kRides) + "/" + id + "/delete", .label = "削除", .style = "danger small", .question = "この乗車の記録を削除しますか？", .part = "ride-" + id }),
		when_text(ride), amount_text(ride.at("duration_min"), "分"), amount_text(ride.at("fare_yen"), "円"), segments(ride), notes.empty() ? Html() : html(R"(<p class="ride-note">{}</p>)", notes));
}

}

std::string RidePlace::address() const {
	return ui::address(kRides, { { "date", date }, { "open", is_adding ? "new" : "" } });
}

Html ride_list(const Json& rides, const RidePlace& place) {
	Html rows;
	for (const Json& ride : rides.items()) rows += ride_row(ride);
	const bool is_cut = place.date.empty() && rides.items().size() >= kNewest;
	const Html nothing = !rows.empty() ? Html() : empty_note(place.date.empty() ? "まだ乗車の記録がありません。" : "この日の乗車の記録はありません。");
	return html(R"({}{}<ul class="rows">{}</ul>{})", top_bar(place), nothing, rows, is_cut ? html(R"(<p class="muted">新しい {} 件です。古いものは、日付を選ぶと見られます。</p>)", kNewest) : Html());
}

Html ride_form(const RidePlace& place) {
	return detail_panel("乗車を記録", RidePlace{ place.date, false }.address(), html(R"(<form class="foundation-form" method="post" action="{}">
<label class="field">出発の駅<input type="text" name="from_station" list="stations-from" data-stations autocomplete="off" required></label><datalist id="stations-from"></datalist>
<label class="field">到着の駅<input type="text" name="to_station" list="stations-to" data-stations autocomplete="off" required></label><datalist id="stations-to"></datalist>
<label class="field">路線<input type="text" name="line_name" placeholder="例: JR 山手線"></label><label class="field">種別<input type="text" name="train_type" placeholder="例: 各停"></label>
<label class="field">出発の時刻<input type="datetime-local" name="departure_at"></label><label class="field">到着の時刻<input type="datetime-local" name="arrival_at"></label>
<label class="field">運賃 (円)<input type="number" name="fare_yen" min="0" step="1"></label><label class="field">かかった時間 (分)<input type="number" name="duration_min" min="0" step="1"></label>
<label class="field">メモ<textarea name="notes" rows="3"></textarea></label><div class="actions"><button data-while="保存中…">記録する</button></div></form>)", Link(std::string(kRides) + "/add")));
}

}

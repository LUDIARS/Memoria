// Domain: web-frontend
#include "ui/packets/traffic_view.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::packet_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 50;
constexpr std::array kPeriods = std::to_array<Choice>({ { "", "記録の全部" }, { "5", "直近 5 分" }, { "30", "直近 30 分" }, { "60", "直近 1 時間" }, { "360", "直近 6 時間" }, { "1440", "直近 24 時間" } });
constexpr std::array kKinds = std::to_array<Choice>({ { "", "すべての相手" }, { "new", "まだ登録していない相手" }, { "unnamed", "サービスの分からない相手" } });

bool contains(const Json& text, const std::string& lower_search) {
	return portus::to_lower(text.as_string()).contains(lower_search);
}

bool has_words(const Json& endpoint, const std::string& lower_search) {
	if (lower_search.empty() || contains(endpoint.at("key"), lower_search) || contains(endpoint.at("friendly_name"), lower_search)) return true;
	return std::ranges::any_of(endpoint.at("processes").items(), [&](const Json& process) { return contains(process.at("name"), lower_search); })
		|| std::ranges::any_of(endpoint.at("remotes").items(), [&](const Json& remote) { return contains(remote.at("remote_ip"), lower_search); });
}

bool is_wanted(const Json& endpoint, const PacketPlace& place) {
	if (place.only.empty()) return true;
	if (endpoint.at("is_localhost").as_bool()) return false;
	return place.only == "new" ? !endpoint.at("registered").as_bool() : endpoint.at("friendly_name").is_null();
}

Html adapter_options(const Json& adapters, const PacketPlace& place) {
	const Json& chosen = chosen_adapter(adapters, place);
	Html out;
	for (const Json& adapter : adapters.items()) {
		const Json& counts = adapter.at("packet_counts");
		const std::string& name = adapter.at("adapter").as_string();
		out += html(R"(<option value="{}" {}>{} (出 {}・入 {})</option>)", plain(adapter.at("adapter_index")), selected(&adapter == &chosen), name.empty() ? adapter.at("alias").as_string() : name,
			grouped(counts.at("outbound").as_number()), grouped(counts.at("inbound").as_number()));
	}
	return out;
}

std::string process_names(const Json& endpoint) {
	std::string out;
	for (const Json& process : endpoint.at("processes").items()) out += (out.empty() ? "" : "・") + process.at("name").as_string();
	return out;
}

Html labels(const Json& endpoint) {
	Html out = endpoint.at("registered").as_bool() ? badge("✓ 登録済み", "good") : Html();
	if (endpoint.at("is_localhost").as_bool()) out += badge("この PC と回線の中");
	else if (endpoint.at("friendly_name").is_null()) out += badge("サービス不明", "busy");
	return out;
}

Html row(const Json& endpoint, const PacketPlace& place, double most) {
	const std::string& key = endpoint.at("key").as_string();
	const std::string& friendly = endpoint.at("friendly_name").as_string();
	const std::string processes = process_names(endpoint);
	const double count = endpoint.at("total_count").as_number();
	return html(R"(<li class="{}"><a href="{}" data-part="detail"><b>{}</b> {}</a><span class="labels">{}</span><span class="muted">{}</span>
<progress value="{}" max="{}" aria-label="パケットの数"></progress><span class="number">{}</span></li>)",
		key == place.opened ? "packet-row active" : "packet-row", Link(place.with_opened(key).address()), friendly.empty() ? key : friendly, friendly.empty() ? Html() : html(R"(<code>{}</code>)", key), labels(endpoint),
		processes.empty() ? "番地 " + plain(endpoint.at("unique_ips")) + " 個" : processes, plain(endpoint.at("total_count")), std::max(most, 1.0), grouped(count));
}

Html counts_line(const Json& adapter) {
	const Json& counts = adapter.at("packet_counts");
	std::string addresses;
	for (const Json& address : adapter.at("local_ips").items()) addresses += (addresses.empty() ? "" : ", ") + address.as_string();
	return html(R"(<p class="muted">この PC の番地: {} / 出ていった {}・入ってきた {}・自分あて {}・ほかの機器どうし {} パケット</p>)", addresses.empty() ? std::string(kNothing) : addresses,
		grouped(counts.at("outbound").as_number()), grouped(counts.at("inbound").as_number()), grouped(counts.at("self_loop").as_number()), grouped(counts.at("off_adapter").as_number()));
}

}

const Json& chosen_adapter(const Json& adapters, const PacketPlace& place) {
	static const Json kNone;
	const std::vector<Json>& items = adapters.items();
	const auto found = std::ranges::find_if(items, [&](const Json& adapter) { return plain(adapter.at("adapter_index")) == place.adapter; });
	if (found != items.end()) return *found;
	return items.empty() ? kNone : items.front();
}

const Json& endpoints_of(const Json& adapter, const PacketPlace& place) {
	return adapter.at(place.view == "in" ? "inbound" : "outbound");
}

Html traffic_filters(const Json& adapters, const PacketPlace& place) {
	Html kept = place.view == "out" ? Html() : hidden_field("view", place.view);
	if (!place.live.empty()) kept += hidden_field("live", place.live);
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="packets">{}<select name="adapter" aria-label="差し込み口">{}</select><select name="minutes" aria-label="期間">{}</select>
<select name="only" aria-label="相手">{}</select><input type="search" name="q" value="{}" placeholder="名前・番地・プロセスで絞る" aria-label="絞り込み"></form>)",
		Link(kPath), kept, adapter_options(adapters, place), choices(kPeriods, place.minutes), choices(kKinds, place.only), place.search);
}

Html traffic_list(const Json& adapter, const PacketPlace& place, std::size_t offset) {
	const std::string search = portus::to_lower(portus::ecma_trim(place.search));
	Json shown = Json::array();
	double most = 0;
	for (const Json& endpoint : endpoints_of(adapter, place).items()) {
		if (!has_words(endpoint, search) || !is_wanted(endpoint, place)) continue;
		most = std::max(most, endpoint.at("total_count").as_number());
		shown.push_back(endpoint);
	}
	const Slice slice = slice_of(shown, offset, kPageSize);
	Html rows;
	for (const Json& endpoint : slice.items) rows += row(endpoint, place, most);
	const Html nothing = shown.items().empty() ? empty_note(endpoints_of(adapter, place).items().empty() ? "この期間の記録はありません。" : "当てはまる相手はありません。") : Html();
	return html(R"({}{}<ul id="packet-rows" class="packet-rows">{}</ul>{})", counts_line(adapter), nothing, rows,
		more_bar({ .list = "packet-rows", .next = with_query(place.address(), "offset", std::to_string(slice.end)), .shown = slice.end, .total = slice.total }));
}

}

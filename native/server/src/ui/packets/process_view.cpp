// Domain: web-frontend
#include "ui/packets/process_view.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/packets/answer_views.hpp"
#include "ui/packets/flow_table.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::packet_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 50;
constexpr std::size_t kMaxAskedFlows = 8;		//API が依頼文に入れるのも 8 件まで
constexpr std::size_t kMaxFlows = 50;			//API から貰うのも 50 件まで
constexpr std::array kPeriods = std::to_array<Choice>({ { "5", "直近 5 分" }, { "15", "直近 15 分" }, { "30", "直近 30 分" }, { "60", "直近 1 時間" } });

double sum_of(const Json& flows) {
	double sum = 0;
	for (const Json& flow : flows.items()) sum += flow.at("count").as_number();
	return sum;
}

Json first(const Json& items, std::size_t limit) {
	Json out = Json::array();
	for (const Json& item : slice_of(items, 0, limit).items) out.push_back(item);
	return out;
}

bool has_words(const Json& process, const std::string& lower_search) {
	const auto contains = [&](const Json& text) { return portus::to_lower(text.as_string()).contains(lower_search); };
	return contains(process.at("process")) || std::ranges::any_of(process.at("paths").items(), contains)
		|| std::ranges::any_of(process.at("outbound").items(), [&](const Json& flow) { return contains(flow.at("remote_ip")); });
}

Html row(const Json& process, const PacketPlace& place, double most) {
	const std::string& name = process.at("process").as_string();
	const auto& paths = process.at("paths").items();
	return html(R"(<li class="{}"><a href="{}" data-part="detail"><b>{}</b></a><span class="labels">{}</span><span class="muted">{}</span><progress value="{}" max="{}" aria-label="接続の数"></progress><span class="number">{}</span></li>)",
		name == place.opened ? "packet-row active" : "packet-row", Link(place.with_opened(name).address()), name,
		badge("出 " + grouped(sum_of(process.at("outbound"))) + "・入 " + grouped(sum_of(process.at("inbound")))), paths.empty() ? "場所は分かりません" : paths.front().as_string(),
		plain(process.at("total_count")), std::max(most, 1.0), grouped(process.at("total_count").as_number()));
}

Html path_list(const Json& paths) {
	Html out;
	for (const Json& path : paths.items()) out += html(R"(<dd><code>{}</code></dd>)", path.as_string());
	return out.empty() ? html(R"(<dd>取れませんでした (システムのサービスかもしれません)</dd>)") : out;
}

std::string joined_ids(const Json& ids) {
	std::string out;
	for (const Json& id : ids.items()) out += (out.empty() ? "" : ", ") + plain(id);
	return out.empty() ? std::string(kNothing) : out;
}

}

std::string process_minutes(const PacketPlace& place) {
	const bool is_known = std::ranges::any_of(kPeriods, [&](const Choice& period) { return period.value == place.minutes; });
	return is_known ? place.minutes : std::string(kPeriods.front().value);
}

Html process_filters(const PacketPlace& place) {
	Html kept = hidden_field("view", place.view);
	if (!place.live.empty()) kept += hidden_field("live", place.live);
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="packets">{}<select name="minutes" aria-label="期間">{}</select><input type="search" name="q" value="{}" placeholder="プロセス・場所・番地で絞る" aria-label="絞り込み"></form>)",
		Link(kPath), kept, choices(kPeriods, process_minutes(place)), place.search);
}

Html process_list(const Json& report, const PacketPlace& place, std::size_t offset) {
	const std::string search = portus::to_lower(portus::ecma_trim(place.search));
	Json shown = Json::array();
	double most = 0;
	for (const Json& process : report.at("processes").items()) {
		if (!search.empty() && !has_words(process, search)) continue;
		most = std::max(most, process.at("total_count").as_number());
		shown.push_back(process);
	}
	const Slice slice = slice_of(shown, offset, kPageSize);
	Html rows;
	for (const Json& process : slice.items) rows += row(process, place, most);
	const std::string& reason = report.at("reason").as_string();
	const Html note = reason.empty() ? Html() : html(R"(<p class="muted">⚠ {}</p>)", reason);
	const Html nothing = shown.items().empty() ? empty_note(search.empty() ? "この期間の接続はありません。" : "当てはまるプロセスはありません。") : Html();
	return html(R"({}{}<ul id="packet-rows" class="packet-rows">{}</ul>{})", note, nothing, rows,
		more_bar({ .list = "packet-rows", .next = with_query(place.address(), "offset", std::to_string(slice.end)), .shown = slice.end, .total = slice.total }));
}

Html process_detail(const Json& report, const PacketPlace& place) {
	const std::vector<Json>& items = report.at("processes").items();
	const auto found = std::ranges::find_if(items, [&](const Json& process) { return process.at("process").as_string() == place.opened; });
	if (place.opened.empty() || found == items.end()) return {};
	//POST /api/packet-monitor/identify-process の本文
	const Json question = Json::object({
		{ "process", place.opened }, { "pids", found->at("pids") }, { "paths", found->at("paths") }, { "outbound", first(found->at("outbound"), kMaxAskedFlows) }, { "inbound", first(found->at("inbound"), kMaxAskedFlows) },
	});
	return detail_panel(place.opened, place.with_opened("").address(), html(R"(<dl class="facts"><dt>PID</dt><dd>{}</dd><dt>場所</dt>{}</dl>
<h3>🤖 AI の見立て</h3><form class="actions" method="post" action="{}" data-part="packet-answer">{}<button class="ghost" data-while="考えています…">何のアプリか聞く</button></form>{}<h3>出ていく通信</h3>{}<h3>入ってくる通信</h3>{})",
		joined_ids(found->at("pids")), path_list(found->at("paths")), Link(std::string(kPath) + "/identify-process"), hidden_field("question", question.dump()), no_answer(),
		flow_table({ .id = "packet-flows-out", .flows = found->at("outbound"), .address = place.address(), .page_size = kMaxFlows }), flow_table({ .id = "packet-flows-in", .flows = found->at("inbound"), .address = place.address(), .page_size = kMaxFlows })));
}

}

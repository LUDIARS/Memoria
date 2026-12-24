// Domain: web-frontend
#include "ui/packets/endpoint_view.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "ui/format.hpp"
#include "ui/packets/answer_views.hpp"
#include "ui/packets/flow_table.hpp"
#include "ui/packets/traffic_view.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::packet_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxAskedFlows = 20;		//API が依頼文に入れるのも 20 件まで
constexpr std::size_t kMaxTargets = 20;

//AI に見立てを頼むときに渡すもの (POST /api/packet-monitor/identify-with-ai の本文)
Json question_of(const Json& endpoint) {
	Json flows = Json::array();
	for (const Json& remote : endpoint.at("remotes").items()) {
		if (flows.items().size() == kMaxAskedFlows) break;
		flows.push_back(Json::object({ { "proto", remote.at("proto") }, { "remote_ip", remote.at("remote_ip") }, { "remote_port", remote.at("remote_port") }, { "count", remote.at("count") } }));
	}
	Json processes = Json::array();
	for (const Json& process : endpoint.at("processes").items()) processes.push_back(process.at("name"));
	const std::string& hint = endpoint.at("hint").as_string();
	const std::string& name = endpoint.at("key").as_string();
	const bool has_reverse_name = hint.empty() && endpoint.at("is_domain").as_bool();
	return Json::object({ { "target", name }, { "remotes", std::move(flows) }, { "hint", hint }, { "ptr", has_reverse_name ? name : "" }, { "processes", std::move(processes) } });
}

Html registration(const Json& endpoint) {
	const std::string& key = endpoint.at("key").as_string();
	if (endpoint.at("registered").as_bool()) {
		return html(R"(<div class="toolbar">{} <a href="/ui/database/endpoints">登録の一覧</a>{}</div>)", badge("✓ 登録済み", "good"),
			action_button({ .action = std::string(kPath) + "/unregister", .label = "登録を外す", .style = "danger small", .question = "「" + key + "」の登録を外しますか？", .fields = { { "key", key } }, .part = "packets detail" }));
	}
	return html(R"(<form class="toolbar" method="post" action="{}" data-part="packets detail">{}<input type="text" name="note" placeholder="何の通信かのメモ" aria-label="メモ"><button class="ghost">＋ 知っている相手として登録</button></form>)",
		Link(std::string(kPath) + "/register"), hidden_field("key", key));
}

//中身を見る相手の候補: 名前と、番地を多い順に
std::vector<std::string> targets_of(const Json& endpoint) {
	std::vector<std::string> targets;
	if (!endpoint.at("hint").as_string().empty()) targets.push_back(endpoint.at("hint").as_string());
	for (const Json& remote : endpoint.at("remotes").items()) {
		const std::string& address = remote.at("remote_ip").as_string();
		if (targets.size() < kMaxTargets && !address.empty() && std::ranges::find(targets, address) == targets.end()) targets.push_back(address);
	}
	return targets;
}

Html inspection(const Json& endpoint, const Json& adapter) {
	Html options;
	for (const std::string& target : targets_of(endpoint)) options += html(R"(<option>{}</option>)", target);
	return html(R"(<h3>🔬 中身を見る</h3><p class="muted">tshark (Wireshark) を数秒だけ動かして、いま流れているパケットを取ります。見たものは残しません。</p>
<form class="toolbar" method="post" action="{}" data-part="packet-inside">{}<select name="target" aria-label="相手">{}</select>
<label class="short"><input type="number" name="max_seconds" value="5" min="1" max="15"> 秒</label><label class="short"><input type="number" name="max_packets" value="30" min="1" max="200"> 個まで</label><button class="ghost" data-while="取っています…">見る</button></form>{})",
		Link(std::string(kPath) + "/inspect"), hidden_field("adapter_index", plain(adapter.at("adapter_index"))), options, no_inspection());
}

}

Html endpoint_detail(const Json& adapter, const PacketPlace& place, std::size_t flow_offset) {
	if (place.opened.empty()) return {};
	const std::vector<Json>& items = endpoints_of(adapter, place).items();
	const auto found = std::ranges::find_if(items, [&](const Json& endpoint) { return endpoint.at("key").as_string() == place.opened; });
	if (found == items.end()) return {};
	const std::string& friendly = found->at("friendly_name").as_string();
	const Html facts = html(R"(<dl class="facts"><dt>サービス</dt><dd>{}</dd><dt>パケット</dt><dd>{}</dd><dt>番地</dt><dd>{} 個</dd></dl>)",
		friendly.empty() ? "分かりません" : friendly, grouped(found->at("total_count").as_number()), plain(found->at("unique_ips")));
	const Html question = html(R"(<h3>🤖 AI の見立て</h3><form class="actions" method="post" action="{}" data-part="packet-answer">{}<button class="ghost" data-while="考えています…">何の相手か聞く</button></form>{})",
		Link(std::string(kPath) + "/identify"), hidden_field("question", question_of(*found).dump()), no_answer());
	return detail_panel(place.opened, place.with_opened("").address(), html(R"({}{}{}{}<h3>つないだ番地</h3>{})", facts, registration(*found), question, inspection(*found, adapter),
		flow_table({ .id = "packet-flows", .flows = found->at("remotes"), .address = place.address(), .offset = flow_offset, .names_processes = true })));
}

}

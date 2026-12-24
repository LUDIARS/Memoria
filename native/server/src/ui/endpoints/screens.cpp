// Domain: web-frontend
#include "ui/endpoints/screens.hpp"

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/database/endpoints";
constexpr const char* kRegisteredApi = "/api/packet-monitor/registered";

constexpr std::array kMatchTypes = std::to_array<Choice>({ { "host_suffix", "ホスト名の終わり" }, { "host_exact", "ホスト名の全体" }, { "ptr_suffix", "逆引きの終わり" }, { "ip_cidr", "IP の範囲" } });

std::string_view match_label(std::string_view type) {
	for (const Choice& known : kMatchTypes) {
		if (known.value == type) return known.label;
	}
	return type;
}

Html conditions(const std::vector<const Json*>& rules) {
	Html out;
	for (const Json* rule : rules) {
		const Json& match = rule->at("match");
		out += html(R"(<li><span class="muted">{}</span> <code>{}</code></li>)", match_label(match.at("type").as_string()), match.at("value").as_string());
	}
	return out;
}

//同じサービスの条件を 1 つにまとめ、初めて出た順に並べる
Html service_rows(const Json& known) {
	std::vector<std::string> names;
	std::map<std::string, std::vector<const Json*>> rules;
	for (const Json& rule : known.items()) {
		std::vector<const Json*>& same = rules[rule.at("name").as_string()];
		if (same.empty()) names.push_back(rule.at("name").as_string());
		same.push_back(&rule);
	}
	Html out;
	for (const std::string& name : names) out += html(R"(<tr><th>{}</th><td><ul class="conditions">{}</ul></td></tr>)", name, conditions(rules.at(name)));
	return out;
}

Html known_part(const Json& known) {
	return html(R"(<details class="panel"><summary>📕 はじめから入っている辞書 ({} 件)</summary>
<p class="muted">通信の相手を見分けるための一覧です。当てはまる相手には、サービスの名前が付きます。ここでは変えられません。</p>
<table class="endpoints"><thead><tr><th>サービス</th><th>見分け方</th></tr></thead><tbody>{}</tbody></table></details>)", known.items().size(), service_rows(known));
}

Html registered_row(const Json& entry) {
	const std::string& key = entry.at("key").as_string();
	return html(R"(<li class="endpoint"><div><code>{}</code> <span class="muted">{}</span></div><span class="muted">{}</span>{}</li>)", key, entry.at("note").as_string(), date_time(entry.at("added_at")),
		action_button({ .action = std::string(kPath) + "/remove", .label = "削除", .style = "danger small", .question = "「" + key + "」の登録を削除しますか？", .fields = { { "key", key } } }));
}

Reply show(Visit& visit) {
	const Json registered = visit.get(kRegisteredApi).at("items");
	const Json known = visit.get("/api/packet-monitor/well-known").at("items");
	Html rows;
	for (const Json& entry : registered.items()) rows += registered_row(entry);
	const Html nothing = !rows.empty() ? Html() : empty_note("まだ登録した宛先はありません。「ユーザーアプリ」の通信の記録で「＋ 登録」を押すと、ここに並びます。");
	return visit.show({
		.tab = "database", .sub = "endpoints",
		.body = html(R"(<section class="panel"><h2>✓ 自分で登録した宛先</h2>{}<ul class="rows">{}</ul></section>{})", nothing, rows, known_part(known)),
		.styles = { "endpoints.css" },
	});
}

Reply remove(Visit& visit) {
	const std::string key = visit.form().text("key");
	visit.send("DELETE", std::string(kRegisteredApi) + "/" + path_part(key));
	return visit.go(kPath, "「" + key + "」を削除しました");
}

}

void add_endpoint_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/remove", remove);
}

}

// Domain: web-frontend
#include "ui/packets/screens.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/packets/answer_views.hpp"
#include "ui/packets/endpoint_view.hpp"
#include "ui/packets/packet_place.hpp"
#include "ui/packets/process_view.hpp"
#include "ui/packets/traffic_view.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using namespace packet_screen;
using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kApi = "/api/packet-monitor";

Html help() {
	return html(R"(<h3>🛡 通信の記録</h3><h4>この画面で何ができるか</h4><p>この PC が、どこと・どのプロセスで通信しているかを見られます。</p>
<ul><li><b>出ていく通信・入ってくる通信</b>: PacketMonitor が書いた記録を、相手ごとにまとめたものです。多い順に 200 件まで出ます。</li><li><b>プロセスごと</b>: いまの接続と、Sysmon の記録から数えます (Windows だけ)。</li>
<li>知っている相手は「登録」しておくと、「まだ登録していない相手」だけを見て、見慣れないものを探せます。</li></ul>
<h4>記録を始めるには</h4><p><a href="/ui/settings/setup?open=packetmon">パケット監視の起動方法</a> を見てください。Memoria は記録を読むだけで、取り始めたり止めたりはしません。</p>)");
}

Html view_link(const PacketPlace& place, const char* view, const char* label) {
	return html(R"(<a class="{}" href="{}">{}</a>)", place.view == view ? "button" : "button ghost", Link(place.with_view(view).address()), label);
}

Html view_bar(const PacketPlace& place) {
	const bool is_live = !place.live.empty();
	return html(R"(<div class="toolbar">{}{}{}<span class="grow"></span><a class="{}" href="{}">{}</a><a class="button ghost" href="/ui/database/endpoints">✓ 登録した宛先</a></div>)",
		view_link(place, "out", "出ていく通信"), view_link(place, "in", "入ってくる通信"), view_link(place, "apps", "プロセスごと"),
		is_live ? "button" : "button ghost", Link(place.with_live(!is_live).address()), is_live ? "● 見続けています (止める)" : "見続ける");
}

//見続けるときは、一覧だけを取り直す
Html list_part(const PacketPlace& place, const Json& generated_at, const Html& list) {
	return html(R"(<section id="packets" class="panel" data-refresh="{}">{}<p class="muted">{} に数えました</p></section>)", place.live.empty() ? "" : "10", list, date_time(generated_at));
}

Reply show_page(const Visit& visit, Html body, Html detail = {}) {
	return visit.show({ .tab = "userapps", .sub = "packets", .body = std::move(body), .detail = std::move(detail), .styles = { "packets.css" }, .help = help() });
}

Reply show_processes(const Visit& visit, const PacketPlace& place) {
	const Json report = visit.get(address(std::string(kApi) + "/processes", { { "since_minutes", process_minutes(place) }, { "top_n", "200" }, { "per_proc_top", "50" } }));
	Html body = view_bar(place);
	body += process_filters(place);
	body += list_part(place, report.at("generated_at"), process_list(report, place, offset_of(visit.query("offset"))));
	return show_page(visit, std::move(body), process_detail(report, place));
}

Reply show_traffic(const Visit& visit, const PacketPlace& place) {
	const Json summary = visit.get(address(std::string(kApi) + "/summary", { { "top_n", "200" }, { "since_minutes", place.minutes } }));
	Html body = view_bar(place);
	if (!summary.at("available").as_bool() || summary.at("adapters").items().empty()) {
		body += html(R"(<section id="packets" class="panel">{}<p class="empty">{}<br><a href="/ui/settings/setup?open=packetmon">パケット監視の起動方法</a></p></section>)", empty_note("まだ通信の記録がありません。"), summary.at("reason").as_string());
		return show_page(visit, std::move(body));
	}
	const Json& adapter = chosen_adapter(summary.at("adapters"), place);
	body += traffic_filters(summary.at("adapters"), place);
	body += list_part(place, summary.at("generated_at"), traffic_list(adapter, place, offset_of(visit.query("offset"))));
	return show_page(visit, std::move(body), endpoint_detail(adapter, place, offset_of(visit.query("flows"))));
}

Reply show(Visit& visit) {
	const PacketPlace place = PacketPlace::of(visit);
	return place.shows_processes() ? show_processes(visit, place) : show_traffic(visit, place);
}

Reply register_endpoint(Visit& visit) {
	const std::string key = visit.form().text("key");
	visit.send("POST", std::string(kApi) + "/registered", Json::object({ { "key", key }, { "note", visit.form().trimmed("note") } }));
	return visit.back(kPath, "「" + key + "」を登録しました");
}

Reply unregister_endpoint(Visit& visit) {
	const std::string key = visit.form().text("key");
	visit.send("DELETE", std::string(kApi) + "/registered/" + path_part(path_part(key)));		//API は、経路の名前をもう一度戻してから使う (Node 版と同じ)
	return visit.back(kPath, "「" + key + "」の登録を外しました");
}

//画面が隠し欄に入れておいた、API へ渡す本文
Json question_of(Visit& visit) {
	try {
		return Json::parse(visit.form().text("question"));
	} catch (const portus::JsonError&) {
		throw std::invalid_argument("聞くことが読めません。画面を開き直してください");
	}
}

Reply identify_endpoint(Visit& visit) {
	const Json question = question_of(visit);
	return show_page(visit, endpoint_answer(question.at("target").as_string(), visit.send("POST", std::string(kApi) + "/identify-with-ai", question)));
}

Reply identify_process(Visit& visit) {
	return show_page(visit, process_answer(visit.send("POST", std::string(kApi) + "/identify-process", question_of(visit))));
}

Reply inspect(Visit& visit) {
	const Form& form = visit.form();
	Json body = Json::object({ { "target", form.trimmed("target") } });
	for (const char* name : { "adapter_index", "max_packets", "max_seconds" }) {
		if (const auto value = form.number(name)) body.set(name, *value);
	}
	return show_page(visit, inspection_result(visit.send("POST", std::string(kApi) + "/inspect", body)));
}

}

void add_packet_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/register", register_endpoint);
	screens.act(path + "/unregister", unregister_endpoint);
	screens.act(path + "/identify", identify_endpoint);
	screens.act(path + "/identify-process", identify_process);
	screens.act(path + "/inspect", inspect);
}

}

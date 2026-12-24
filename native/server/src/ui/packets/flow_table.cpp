// Domain: web-frontend
#include "ui/packets/flow_table.hpp"

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::packet_screen {

using portus::Json;

namespace {

std::string joined(const Json& names) {
	std::string out;
	for (const Json& name : names.items()) out += (out.empty() ? "" : ", ") + name.as_string();
	return out;
}

//どこから分かったか
std::string sources_text(const Json& sources) {
	std::string out;
	for (const Json& source : sources.items()) out += (out.empty() ? "" : "・") + std::string(source.as_string() == "sysmon" ? "Sysmon" : "いまの接続");
	return out;
}

}

Html flow_table(const FlowTable& table) {
	if (table.flows.items().empty()) return html(R"(<p class="muted">記録はありません。</p>)");
	const Slice slice = slice_of(table.flows, table.offset, table.page_size);
	Html rows;
	for (const Json& flow : slice.items) {
		rows += html(R"(<tr><td>{}</td><td><code>{}</code></td><td>{}</td><td class="number">{}</td><td>{}</td></tr>)", plain(flow.at("proto")), plain(flow.at("remote_ip")), plain(flow.at("remote_port")),
			grouped(flow.at("count").as_number()), table.names_processes ? joined(flow.at("processes")) : sources_text(flow.at("source")));
	}
	return html(R"(<div class="wide-table"><table class="flows"><thead><tr><th>種類</th><th>番地</th><th>ポート</th><th>数</th><th>{}</th></tr></thead><tbody id="{}">{}</tbody></table></div>{})",
		table.names_processes ? "プロセス" : "出どころ", table.id, rows,
		more_bar({ .list = table.id, .next = with_query(table.address, "flows", std::to_string(slice.end)), .shown = slice.end, .total = slice.total }));
}

}

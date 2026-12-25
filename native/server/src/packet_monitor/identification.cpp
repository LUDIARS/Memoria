// Domain: network-monitor
#include "packet_monitor/identification.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <string_view>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm/fenced_reply.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

constexpr std::size_t kMaxRawUnits = 1000;

std::string text_of(const Json& value) {
	return value.is_null() ? "" : js::to_string(value);
}

//"  - TCP 1.2.3.4:443 (count: 5)" を、先頭の limit 件まで
std::string flow_lines(const Json& flows, std::size_t limit) {
	std::string lines;
	for (std::size_t i = 0; i < std::min(flows.items().size(), limit); ++i) {
		const Json& flow = flows.items()[i];
		const double count = js::to_number(flow.find("count"));
		lines += (lines.empty() ? "" : "\n") + std::string("  - ") + text_of(flow.at("proto")) + " " + text_of(flow.at("remote_ip")) + ":" + text_of(flow.at("remote_port"))
			+ " (count: " + js::to_string(Json(count == count ? count : 0)) + ")";		//数でなければ 0
	}
	return lines.empty() ? "(なし)" : lines;
}

//形の合うものだけを、先頭の limit 件まで繋ぐ
std::string joined(const Json& values, bool (Json::*is_wanted)() const, std::size_t limit, std::string_view before, std::string_view between) {
	std::string out;
	std::size_t count = 0;
	for (const Json& value : values.items()) {
		if (count == limit) break;
		if (!std::invoke(is_wanted, value)) continue;
		if (count++ > 0) out += between;
		out += before;
		out += js::to_string(value);
	}
	return out;
}

std::string trimmed_text(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

//返事の中の、最初の { から最後の } まで。読めなければ空のオブジェクト
Json object_in_reply(const std::string& reply) {
	const std::string_view text = llm::inside_fence(reply);
	const std::size_t first = text.find('{');
	const std::size_t last = text.rfind('}');
	if (first == std::string_view::npos || last == std::string_view::npos || last < first) return Json::object();
	try {
		return Json::parse(text.substr(first, last - first + 1));
	} catch (const portus::JsonError&) {
		return Json::object();
	}
}

double confidence_of(const Json& answer) {
	return answer.at("confidence").is_number() ? std::clamp(answer.at("confidence").as_number(), 0.0, 1.0) : 0;
}

std::string shortened(const std::string& reply) {
	return portus::utf16_length(reply) > kMaxRawUnits ? js::slice_units(reply, kMaxRawUnits) + "…" : reply;
}

}

bool has_answer(const std::string& reply) {
	return !object_in_reply(reply).members().empty();
}

std::string endpoint_prompt(const std::string& target, const Json& body) {
	constexpr std::size_t kMaxRemotes = 20;
	constexpr std::size_t kMaxProcesses = 10;
	const std::string hint = trimmed_text(body.at("hint"));
	const std::string reverse_name = trimmed_text(body.at("ptr"));
	const std::string processes = joined(body.at("processes"), &Json::is_string, kMaxProcesses, "", ", ");
	const bool has_processes = std::ranges::any_of(body.at("processes").items(), &Json::is_string);
	return R"text(あなたは ネットワーク エンドポイント を観測情報から識別する専門家です。
以下の観測情報から、 この接続先がどのサービスやアプリケーションのものかを推定してください。

観測した宛先キー: )text" + target + "\n観測した remote 一覧:\n" + flow_lines(body.at("remotes"), kMaxRemotes)
		+ "\nTLS SNI / HTTP host / DNS query: " + (hint.empty() ? "(取れず)" : hint)
		+ "\n逆引き PTR: " + (reverse_name.empty() ? "(取れず)" : reverse_name)
		+ "\n接続を出していたプロセス: " + (has_processes ? processes : "(不明)") + R"text(

返答は **JSON のみ** で、 以下のキーを持ってください:
  name (短いサービス名 — 例: "Anthropic Claude API", "Cloudflare Tunnel POP", "Google Public DNS")
  confidence (0.0 〜 1.0)
  reasoning (1〜2 文の根拠)

確信が持てない (confidence < 0.3) 時は name="Unknown" を返してください。
余分な ``` fence は不要。 JSON だけ。)text";
}

Json read_endpoint_reply(const std::string& reply) {
	const Json answer = object_in_reply(reply);
	const std::string name = trimmed_text(answer.at("name"));
	if (name.empty()) {
		return Json::object({
			{ "name", "Unknown" }, { "confidence", 0 }, { "reasoning", "(LLM 応答を JSON として解釈できませんでした)" }, { "raw", js::slice_units(reply, kMaxRawUnits) },
		});
	}
	return Json::object({ { "name", name }, { "confidence", confidence_of(answer) }, { "reasoning", trimmed_text(answer.at("reasoning")) }, { "raw", shortened(reply) } });
}

std::string process_prompt(const std::string& process, const Json& body) {
	constexpr std::size_t kMaxPids = 10;
	constexpr std::size_t kMaxPaths = 5;
	constexpr std::size_t kMaxFlows = 8;
	const std::string pids = joined(body.at("pids"), &Json::is_number, kMaxPids, "", ", ");
	const std::string paths = joined(body.at("paths"), &Json::is_string, kMaxPaths, "  - ", "\n");
	return R"text(あなたは Windows プロセス と そこから観測される通信パターンから「これは何の exe か」 を判定する専門家です。
以下のプロセス情報から、 そのプロセスがどんなアプリ / サービスなのか推定してください。

プロセス名: )text" + process + "\n観測 PID: " + (pids.empty() ? "(なし)" : pids)
		+ "\n観測した exe パス:" + (paths.empty() ? " (取得失敗 = SYSTEM 権限 / サービスの可能性)" : "\n" + paths)
		+ "\n\nOUTBOUND 通信 (上位):\n" + flow_lines(body.at("outbound"), kMaxFlows)
		+ "\n\nINBOUND 通信 (上位):\n" + flow_lines(body.at("inbound"), kMaxFlows) + R"text(

返答は **JSON のみ** で、 以下のキーを持ってください:
  vendor (例: "Microsoft", "Anthropic", "Apple", "Tailscale Inc.", "Acronis")
  product (例: "Windows Service Host", "Claude Desktop", "Bonjour", "Tailscale daemon")
  category (system / browser / messaging / vpn / antivirus / dev-tool / sync / ai / gaming / other のいずれか)
  description (1〜2 文の説明)
  expected_behavior (典型的なネットワーク挙動 1 文。 例: 「自社 update サーバへ定期 HTTPS で接続」)
  confidence (0.0 〜 1.0)

確信が持てない (confidence < 0.3) 時は product="Unknown" を返してください。
余分な ``` fence は不要。 JSON だけ。)text";
}

Json read_process_reply(const std::string& reply) {
	const Json answer = object_in_reply(reply);
	const auto text_or = [&](const char* key, const char* fallback) {
		std::string text = trimmed_text(answer.at(key));
		return text.empty() ? std::string(fallback) : text;
	};
	return Json::object({
		{ "vendor", text_or("vendor", "") }, { "product", text_or("product", "Unknown") }, { "category", text_or("category", "other") },
		{ "description", text_or("description", "") }, { "expected_behavior", text_or("expected_behavior", "") },
		{ "confidence", confidence_of(answer) }, { "raw", shortened(reply) },
	});
}

}

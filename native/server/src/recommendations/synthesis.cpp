// Domain: daily-briefing
#include "recommendations/synthesis.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/web_url.hpp"

namespace memoria::server::recommendations {

using portus::Json;

namespace {

constexpr std::size_t kMaxFindingUnits = 5000;

std::string findings_on(Axis axis, const std::vector<Finding>& findings) {
	std::string out;
	int number = 0;
	for (const Finding& finding : findings) {
		if (finding.kind->axis != axis) continue;
		number += 1;
		out += (out.empty() ? "" : "\n\n") + ("### アナリスト " + std::to_string(number) + ": ") + std::string(finding.kind->label) + "\n"
			+ (finding.error && !finding.error->empty() ? "(エラー: " + *finding.error + ")" : js::slice_units(finding.output, kMaxFindingUnits));
	}
	return out.empty() ? "(出力なし)" : out;
}

std::string refused_topics(const Json& not_useful) {
	std::string out;
	for (const Json& item : not_useful.items()) {
		const std::string& url = item.at("url").as_string();
		out += (out.empty() ? "" : "\n") + ("- " + item.at("title").as_string()) + (url.empty() ? "" : "\n  URL: " + url) + "\n  判断基準: " + item.at("reason").as_string();
	}
	return out.empty() ? "(なし)" : out;
}

std::string kind_lines() {
	std::string out;
	for (const AnalystKind& kind : analyst_kinds()) out += "  - " + std::string(kind.name) + "\n";
	return out;
}

std::optional<Json> parsed(std::string_view text) {
	try {
		return Json::parse(text);
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

//最初の ``` から次の ``` まで。無ければ nullopt
std::optional<std::string_view> fenced_part(std::string_view text) {
	constexpr std::string_view kFence = "```";
	constexpr std::string_view kLanguage = "json";
	const std::size_t open = text.find(kFence);
	if (open == std::string_view::npos) return std::nullopt;
	const std::string_view rest = text.substr(open + kFence.size());
	const std::size_t close = rest.find(kFence);
	if (close == std::string_view::npos) return std::nullopt;
	std::string_view inside = rest.substr(0, close);
	if (inside.starts_with(kLanguage)) inside.remove_prefix(kLanguage.size());
	return portus::ecma_trim(inside);
}

//囲みの中、[ から ] まで、全体の順に、読めた最初のもの
Json read_loose_json(std::string_view reply) {
	if (const std::optional<std::string_view> fenced = fenced_part(reply)) {
		if (std::optional<Json> value = parsed(*fenced)) return std::move(*value);
	}
	const std::size_t first = reply.find('[');
	const std::size_t last = reply.rfind(']');
	if (first != std::string_view::npos && last != std::string_view::npos && last > first) {
		if (std::optional<Json> value = parsed(reply.substr(first, last - first + 1))) return std::move(*value);
	}
	return parsed(reply).value_or(Json());
}

bool is_word_char(char c) {
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

//正規表現の \b502\b
bool has_status_502(std::string_view text) {
	constexpr std::string_view kStatus = "502";
	for (std::size_t at = text.find(kStatus); at != std::string_view::npos; at = text.find(kStatus, at + 1)) {
		const std::size_t end = at + kStatus.size();
		if ((at == 0 || !is_word_char(text[at - 1])) && (end == text.size() || !is_word_char(text[end]))) return true;
	}
	return false;
}

struct Recommendation {
	std::string url;
	std::string title;
	std::string why;
	std::string expected_value;
	Json agent_kinds = Json::array();
	std::string_view axis;
};

bool is_excluded(const Recommendation& item, const Json& not_useful) {
	const std::string text = portus::to_lower(item.url + " " + item.title + " " + item.why + " " + item.expected_value);
	if (text.find("cloudflare") != std::string::npos && (has_status_502(text) || text.find("bad gateway") != std::string::npos)) return true;
	return std::ranges::any_of(not_useful.items(), [&](const Json& refused) { return refused.at("url") == Json(item.url); });
}

//根拠にしたアナリストのうち、知っている名前だけ
Json known_kinds(const Json& names) {
	Json out = Json::array();
	for (const Json& name : names.items()) {
		if (name.is_string() && find_analyst_kind(name.as_string())) out.push_back(name);
	}
	return out;
}

//書いていないか知らない名前なら、根拠にしたアナリストから決める
std::string_view axis_of(const Json& written, const Json& kinds) {
	for (const Axis axis : { Axis::stagnation, Axis::news_antenna }) {
		if (written == Json(name_of(axis))) return name_of(axis);
	}
	const bool from_news = std::ranges::any_of(kinds.items(), [](const Json& name) { return find_analyst_kind(name.as_string())->axis == Axis::news_antenna; });
	return name_of(from_news ? Axis::news_antenna : Axis::stagnation);
}

std::optional<Recommendation> read_item(const Json& written) {
	Recommendation item;
	item.url = portus::ecma_trim(written.at("url").as_string());
	if (!net::has_web_scheme(item.url)) return std::nullopt;
	item.title = written.at("title").is_string() ? js::trimmed(written.at("title")) : item.url;
	item.why = portus::ecma_trim(written.at("why").as_string());
	item.expected_value = portus::ecma_trim(written.at("expected_value").as_string());
	item.agent_kinds = known_kinds(written.at("agent_kinds"));
	item.axis = axis_of(written.at("axis"), item.agent_kinds);
	return item;
}

}

std::string synthesis_prompt(const std::vector<Finding>& findings, const Json& not_useful) {
	return "あなたは " + std::to_string(analyst_kinds().size()) + " 名のアナリストの調査結果を **2 軸** で統合する上位 AI です。\n"
		"\n"
		"## 軸A: 停滞分析 → 打開情報 (ユーザ自身の活動から)\n" + findings_on(Axis::stagnation, findings) + "\n"
		"\n"
		"## 軸B: ニュースアンテナ → 不足補間 (外界の新出情報から)\n" + findings_on(Axis::news_antenna, findings) + R"text(

## 指示
これらを統合し、 ユーザに渡すおすすめリソース URL を **合計 10 件程度** 選定してください。
**両方の軸をバランス良く** 含めること (どちらかに偏らせない。 目安: 各軸 4〜6 件)。
- 軸A (stagnation): ユーザが停滞しているテーマを「いま読むと打開につながる」 リソース。
- 軸B (news_antenna): ユーザがまだ追えていない重要トピックを補間するリソース。
  軸B はアナリストが挙げた記事の **実 URL** を優先的に使う (実在性が高いため)。
web 上で確実に到達できる安定した URL を優先 (公式ドキュメント / 主要 OSS リポ /
著名 blog / 一次ニュース記事 等)。

## 再提案してはいけないもの
)text" + refused_topics(not_useful) + R"text(
上記の URL、現象、判断基準に該当する提案は出力しないこと。
同じ問題を別の表現に言い換えた提案や、判断基準に反する対処案も出力しないこと。

出力フォーマット (JSON のみ):
```json
[
  {
    "url": "https://...",
    "title": "短い見出し",
    "axis": "stagnation",
    "why": "なぜおすすめか、 どの分析を根拠としたかを 2-3 行で",
    "expected_value": "これを見ると何が打開 / 補間できるか",
    "agent_kinds": ["git_commits","news"]
  }
]
```
axis は "stagnation" (停滞打開) か "news_antenna" (不足補間) のいずれか。
agent_kinds は以下のいずれか (複数可):
)text" + kind_lines() + R"text(
JSON 以外は出力しないでください。)text";
}

Json read_recommendations(const std::string& reply, const Json& not_useful) {
	Json out = Json::array();
	const Json written = read_loose_json(reply);
	for (const Json& one : written.items()) {
		const std::optional<Recommendation> item = read_item(one);
		if (!item || is_excluded(*item, not_useful)) continue;
		out.push_back(Json::object({
			{ "url", item->url }, { "title", item->title }, { "why", item->why }, { "expected_value", item->expected_value }, { "agent_kinds", item->agent_kinds }, { "axis", item->axis },
		}));
	}
	return out;
}

}

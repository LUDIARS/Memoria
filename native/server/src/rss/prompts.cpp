// Domain: feed-ingestion
#include "rss/prompts.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/utf8.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr std::size_t kMaxMaterialUnits = 6000;
constexpr std::size_t kMinPageUnits = 200;		//これ以下しか取れないページは、本文が読めなかったものとする
constexpr std::size_t kMaxSummaryUnits = 600;
constexpr std::size_t kMaxLabelUnits = 80;
constexpr std::size_t kMaxReasonUnits = 200;
constexpr std::string_view kFence = "```";

std::string trimmed(std::string_view text) {
	return std::string(portus::ecma_trim(text));
}

//"<nav" から "</nav>" までのような、本文ではない部分を空白にする。先に始まったものから順に除く
std::string without_furniture(std::string_view html) {
	constexpr std::array<std::string_view, 6> kNames = { "script", "style", "nav", "header", "footer", "aside" };
	std::array<bool, kNames.size()> may_close{ true, true, true, true, true, true };		//閉じないものを、見つけるたびに終わりまで探し直さない
	const std::string lower = portus::to_lower(html);
	std::string out;
	std::size_t at = 0;
	for (std::size_t start = lower.find('<'); start != std::string::npos;) {
		std::size_t end = std::string::npos;
		for (std::size_t i = 0; i < kNames.size(); ++i) {
			if (!may_close[i] || lower.compare(start + 1, kNames[i].size(), kNames[i]) != 0) continue;
			const std::string close = "</" + std::string(kNames[i]) + ">";
			end = lower.find(close, start + 1 + kNames[i].size());
			may_close[i] = end != std::string::npos;
			if (may_close[i]) end += close.size();
		}
		if (end != std::string::npos) {
			out.append(html.substr(at, start - at)) += ' ';
			at = end;
		}
		start = lower.find('<', end == std::string::npos ? start + 1 : end);
	}
	return out.append(html.substr(at));
}

//<body> の中の、読める文字だけ
std::string page_text(std::string_view html) {
	const std::string lower = portus::to_lower(html);
	std::size_t start = 0;
	if (const std::size_t body = lower.find("<body"); body != std::string::npos) {
		const std::size_t body_end = lower.find('>', body);
		if (body_end != std::string::npos) start = body_end + 1;
	}
	const std::size_t end = std::min(lower.find("</body>", start), lower.size());
	std::string text = without_tags(without_furniture(html.substr(start, end - start)));
	text = replace_all(replace_all(text, "&nbsp;", " "), "&amp;", "&");
	return js::collapse_whitespace(replace_all(replace_all(text, "&lt;", "<"), "&gt;", ">"));
}

//返事の全体を囲む ``` を外す。始めの行をどこまで除くかは first_line_end が決める (除かないなら 0)
std::string without_fence(std::string_view reply, std::size_t (*first_line_end)(std::string_view text)) {
	std::string_view text = portus::ecma_trim(reply);
	if (text.starts_with(kFence)) text.remove_prefix(first_line_end(text));
	if (text.ends_with(kFence)) text.remove_suffix(kFence.size());
	return trimmed(text);
}

std::size_t any_first_line(std::string_view text) {
	const std::size_t line_end = text.find('\n', kFence.size());
	return line_end == std::string_view::npos ? 0 : line_end + 1;
}

//``` か ```markdown だけの行。続く空の行も除く
std::size_t markdown_first_line(std::string_view text) {
	constexpr std::string_view kLanguage = "markdown";
	std::size_t at = kFence.size();
	if (text.substr(at).starts_with(kLanguage)) at += kLanguage.size();
	std::size_t line_end = 0;
	while (const std::size_t space = js::whitespace_at(text, at)) {
		at += space;
		if (text[at - 1] == '\n') line_end = at;
	}
	return line_end;
}

}

std::string score_prompt(const Json& article, const std::vector<Interest>& interests) {
	std::string themes;
	for (std::size_t i = 0; i < interests.size(); ++i) {
		themes += (i == 0 ? "" : "\n") + std::to_string(i + 1) + ". 「" + interests[i].label + "」 — " + interests[i].prompt;
	}
	const std::string& summary = article.at("summary").as_string();
	return "あなたはユーザ専用のニュースキュレーターです。\n"
		"以下の「興味テーマ」に対して、 記事がどれだけ合致するかを 0.0〜1.0 で採点してください。\n"
		"\n"
		"# ユーザの興味テーマ\n" + themes + "\n"
		"\n"
		"# 採点する記事\n"
		"タイトル: " + article.at("title").as_string() + "\n"
		"要約: " + (summary.empty() ? "(なし)" : summary) + "\n"
		"\n"
		"# 出力形式\n"
		"次の JSON だけを返してください (前後に説明文を付けない):\n"
		"{\"score\": 0.0, \"matched\": \"最も合致したテーマのlabel または null\", \"reason\": \"なぜそのスコアか日本語1文\"}\n"
		"- score: いずれのテーマにも合致しなければ 0.0 に近く、 強く合致すれば 1.0 に近く。\n"
		"- reason は 60 字以内。";
}

std::optional<Judgement> read_judgement(std::string_view reply) {
	const std::size_t first = reply.find('{');
	const std::size_t last = reply.rfind('}');
	if (first == std::string_view::npos || last == std::string_view::npos || last < first) return std::nullopt;
	try {
		const Json answer = Json::parse(reply.substr(first, last - first + 1));
		const double score = js::to_number(answer.find("score"));
		if (!std::isfinite(score)) return std::nullopt;
		Judgement judgement{ .score = std::clamp(score, 0.0, 1.0), .matched = std::nullopt, .reason = slice_units(portus::ecma_trim(answer.at("reason").as_string()), kMaxReasonUnits) };
		if (const std::string matched = trimmed(answer.at("matched").as_string()); !matched.empty()) judgement.matched = slice_units(matched, kMaxLabelUnits);
		return judgement;
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

std::string summary_prompt(const Json& article, std::string_view page_html) {
	const std::string& title = article.at("title").as_string();
	const std::string& feed_summary = article.at("summary").as_string();
	std::string material = slice_units(page_text(page_html), kMaxMaterialUnits);
	if (slice_units(material, kMinPageUnits) == material) {
		material = title + (title.empty() || feed_summary.empty() ? "" : "\n") + feed_summary;
	}
	return "次の記事を日本語で 2〜3 文に要約してください。\n"
		"事実ベースで簡潔に。 前置き (「この記事は」 等) や感想は不要。 要約本文のみを出力。\n"
		"\n"
		"タイトル: " + title + "\n"
		"本文:\n" + slice_units(material, kMaxMaterialUnits);
}

std::string read_summary(std::string_view reply) {
	return slice_units(without_fence(reply, any_first_line), kMaxSummaryUnits);
}

std::string digest_prompt(const Json& articles, const std::vector<Interest>& interests) {
	std::string list;
	for (std::size_t i = 0; i < articles.items().size(); ++i) {
		const Json& article = articles.items()[i];
		const std::string& feed = article.at("feed_title").as_string();
		const std::string& own_summary = article.at("ai_summary").as_string();
		std::string entry = std::to_string(i + 1) + ". " + article.at("title").as_string();
		if (!feed.empty()) entry += " (" + feed + ")";
		if (const Json& score = article.at("ai_score"); score.is_number()) {
			entry += " [一致度 " + js::to_string(Json(std::floor(score.as_number() * 100 + 0.5))) + "]";
		}
		entry += "\n   " + (own_summary.empty() ? article.at("summary").as_string() : own_summary);
		list += (i == 0 ? "" : "\n") + trimmed(entry);
	}
	std::string interest_line = "読者の興味設定: なし (一般的な注目度で選定)";
	for (std::size_t i = 0; i < interests.size(); ++i) interest_line = (i == 0 ? "読者の興味: " : interest_line + " / ") + interests[i].label;
	return "あなたは読者専用のニュースキュレーターです。\n"
		"以下は直近で集まった記事です。 これを元に、 日本語の「今日のダイジェスト」を Markdown で作成してください。\n"
		"\n" + interest_line + "\n"
		"\n"
		"# 構成\n"
		"## 今日の注目ポイント\n"
		"(全体を 2〜3 文で俯瞰。 読者の興味に響くトピックを優先)\n"
		"## ピックアップ\n"
		"(特に読むべき記事を 3〜5 件、 各 1 行で「- **見出し** — なぜ注目か」 形式)\n"
		"## その他のトピック\n"
		"(残りを 1 行ずつ簡潔に)\n"
		"\n"
		"事実ベースで簡潔に。 記事に無い情報は足さない。 Markdown のみを出力。\n"
		"\n"
		"# 記事一覧\n" + list;
}

std::string read_digest(std::string_view reply) {
	return without_fence(reply, markdown_first_line);
}

}

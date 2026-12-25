// Domain: release-watch
#include "release_watch/summary.hpp"

#include <string_view>

#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::release_watch {

namespace {

constexpr std::size_t kMaxSummaryUnits = 1'500;
constexpr const char* kNoBody = "（公式の変更点本文が取得できなかったため要約なし。 リンク先を参照）";

std::string prompt_for(const Source& source, const Release& release, std::string_view body) {
	return "「" + source.name + "」のバージョン " + release.version + " の更新履歴を日本語で簡潔にまとめてください。\n"
		"出力は Markdown の箇条書き 3〜6 行のみ。 各行は 60 文字以内、 重要な新機能・破壊的変更・修正を優先し、 些末な内部変更は省く。\n"
		"前置き・見出し・原文引用・英語のままの列挙は不要。 本文が空や意味不明なら「変更点の記載なし」と 1 行だけ返す。\n"
		"\n--- 原文 ---\n" + std::string(body);
}

//囲みの印 (```markdown と、その後ろの改行) を外す
std::string without_fences(std::string_view reply) {
	constexpr std::string_view kFence = "```";
	std::string out;
	for (std::size_t at = 0; at < reply.size();) {
		if (!reply.substr(at).starts_with(kFence)) {
			out += reply[at++];
			continue;
		}
		at += kFence.size();
		while (at < reply.size() && ((reply[at] >= 'a' && reply[at] <= 'z') || (reply[at] >= 'A' && reply[at] <= 'Z'))) ++at;
		if (at < reply.size() && reply[at] == '\n') ++at;
	}
	return out;
}

}

std::string summarize(llm::Runner& llm, const Source& source, const Release& release, const runtime::StopFlag& stop) {
	const std::string_view body = portus::ecma_trim(release.body);
	if (body.empty()) return kNoBody;
	const std::string reply = without_fences(llm.run({ .task = llm::Task::release_summarize, .prompt = prompt_for(source, release, body), .tools = {}, .stop = stop }));
	const std::string text(portus::ecma_trim(reply));
	if (text.empty()) return kNoBody;
	return portus::utf16_length(text) > kMaxSummaryUnits ? js::slice_units(text, kMaxSummaryUnits) + "…" : text;
}

}

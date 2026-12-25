// Domain: web-frontend
#include "ui/ai/release_view.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "ui/address.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/markdown.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

std::string_view kind_name(std::string_view kind) {
	const auto found = std::ranges::find(kReleaseKinds, kind, &Choice::value);
	return found == kReleaseKinds.end() ? kind : found->label;
}

Html entry_view(const Json& entry, bool is_latest) {
	const std::string date = entry.at("publishedAt").as_string().empty() ? "" : date_only(entry.at("publishedAt"));
	return html(R"(<li><div><strong>{}</strong> {} <span class="muted">{}</span></div>{}</li>)", outside_link(entry.at("url").as_string(), entry.at("version").as_string()),
		is_latest ? badge("最新", "good") : Html(), date, markdown(entry.at("summaryJa").as_string()));
}

Html source_card(const Json& source) {
	const std::string& id = source.at("sourceId").as_string();
	const std::string& error = source.at("error").as_string();
	Html entries;
	for (const Json& entry : source.at("entries").items()) entries += entry_view(entry, entries.empty());
	const Html refresh = html(R"(<form class="inline" method="post" action="{}" data-part="releases">{}<button class="ghost small" data-while="巡回中…">このサイトだけ更新</button></form>)", Link(std::string(kReleasePath) + "/refresh"), hidden_field("source", id));
	return html(R"(<article class="card release"><h3>{}</h3><p class="muted">{} · 取得 {}</p>{}{}<div class="foot">{}</div></article>)",
		outside_link(source.at("url").as_string(), source.at("sourceName").as_string()), kind_name(source.at("sourceKind").as_string()), date_time(source.at("fetchedAt")),
		error.empty() ? Html() : html(R"(<p class="failure">⚠ {}</p>)", error), entries.empty() ? html(R"(<p class="muted">まだ取得していません</p>)") : html(R"(<ol class="release-entries">{}</ol>)", entries), refresh);
}

Html digest_view(const Json& digest) {
	if (digest.is_null() || digest.at("sources").items().empty()) return empty_note("まだ巡回していません。「今すぐ巡回」を押すか、毎日の巡回の時刻を待ってください。");
	Html cards;
	for (const Json& source : digest.at("sources").items()) cards += source_card(source);
	const std::string& date = digest.at("date").as_string();
	return html(R"(<p class="muted">{} · {}</p><div class="cards wide">{}</div>)", date.empty() ? "サイトごとの更新だけ (全体の巡回はまだ)" : calendar_day(date) + " の巡回結果", date_time(digest.at("generatedAt")), cards);
}

}

Html release_digest(const Visit& visit, const Json& answer) {
	const bool is_busy = answer.at("busy").as_bool();
	const Following crawl = follow(visit, is_busy, "release-refresh", "", "5");
	const Html status = is_busy ? html(R"(<span class="muted pulse">巡回中…</span>)")
		: html(R"(<form class="inline" method="post" action="{}" data-part="releases"><button data-while="巡回中… 数分かかることがあります">今すぐ巡回</button></form>)", Link(std::string(kReleasePath) + "/refresh"));
	return html(R"(<div id="releases" data-refresh="{}" data-chain="{}"><div class="toolbar"><h2>🔄 更新クローラー</h2><span class="grow"></span>{}<a class="button ghost" href="{}">⚙ 監視するサイト</a></div>
<p class="muted">Codex・Claude Code・Unity・Unreal Engine・Git などの公式の更新履歴を毎日見に行き、新しい版を日本語でまとめます。</p>{}</div>)",
		crawl.seconds, crawl.chains, status, Link(std::string(kReleasePath) + "/settings"), digest_view(answer.at("digest")));
}

}

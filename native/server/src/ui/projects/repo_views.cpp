// Domain: web-frontend
#include "ui/projects/repo_views.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

#include <portus/util.hpp>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"
#include "ui/projects/repo_text.hpp"

namespace memoria::server::ui::project_screen {

using portus::Json;

namespace {

std::string slug_of(const Json& repo) {
	return repo.at("owner").as_string() + "/" + repo.at("name").as_string();
}

Html count_link(const Json& repo, std::string_view page, std::string_view label, const Json& count) {
	return outside_link(repo.at("html_url").as_string() + std::string(page), std::string(label) + " " + (count.is_null() ? std::string(kNothing) : plain(count)));
}

Html counts(const Json& repo) {
	return html(R"(<p class="repo-counts">{}{}</p>)", count_link(repo, "/pulls", "🔃 PR", repo.at("open_pr_count")), count_link(repo, "/issues", "⭕ Issue", repo.at("open_issue_count")));
}

Html last_commit(const Json& repo, std::int64_t now) {
	const std::string& branch = repo.at("default_branch").as_string();
	const std::string& message = repo.at("last_commit_message").as_string();
	const std::string branch_url = repo.at("html_url").as_string() + "/commits/" + path_part(branch.empty() ? "main" : branch);
	const std::string& commit_url = repo.at("last_commit_url").as_string();
	return html(R"(<p class="repo-commit"><code>{}</code> {} <span class="muted">{}</span></p>)", branch.empty() ? "main" : branch,
		message.empty() ? html(R"(<span class="muted">コミットの情報なし</span>)") : outside_link(commit_url.empty() ? branch_url : commit_url, message), ago(repo.at("last_commit_at"), now));
}

Html failure_line(const Json& repo) {
	const std::string& error = repo.at("fetch_error").as_string();
	return error.empty() ? Html() : html(R"(<p class="failure">⚠ {}</p>)", error);
}

Html refresh_button(const std::string& id, std::string_view part) {
	return action_button({ .action = std::string(kPath) + "/" + id + "/refresh", .label = "↻ 更新", .style = "ghost small", .part = part });
}

Html card(const Json& repo, std::int64_t now) {
	const std::string id = plain(repo.at("id"));
	const std::string part = "repo-" + id;
	return html(R"(<article id="{}" class="card"><h3><a class="cover" href="{}" data-part="detail">{}</a> {}</h3>{}{}{}<div class="foot"><span>取得: {}</span>{}</div></article>)",
		part, Link(opened_address(id)), slug_of(repo), ci_badge(repo, now), counts(repo), last_commit(repo, now), failure_line(repo), ago(repo.at("fetched_at"), now), refresh_button(id, part));
}

Html item_row(const Json& item, std::int64_t now) {
	const std::string title = "#" + plain(item.at("number")) + " " + item.at("title").as_string();
	const std::string& author = item.at("author").as_string();
	return html(R"(<li>{} {}<div class="muted">{} · {}</div></li>)", item.at("kind").as_string() == "pr" ? "🔃" : "⭕", outside_link(item.at("html_url").as_string(), title), author, ago(item.at("updated_at"), now));
}

Html item_list(const Json& repo, const Json& items) {
	const std::int64_t now = portus::now_ms();
	Html rows;
	for (const Json& item : items.items()) rows += item_row(item, now);
	if (rows.empty()) return html(R"(<p class="muted">開いている PR と Issue はありません</p>)");
	const double total = repo.at("open_pr_count").as_number() + repo.at("open_issue_count").as_number();
	const auto shown = static_cast<double>(items.items().size());
	const Html rest = total <= shown ? Html() : html(R"(<p class="muted">新しい {} 件です。残りは GitHub で見られます。</p>)", items.items().size());
	return html(R"(<ul class="repo-rows">{}</ul>{})", rows, rest);
}

Html token_hint() {
	return html(R"(<p class="muted">GitHub のトークンが未設定です。公開のリポは見られますが、非公開のリポを見るときと、更新を続けて押すときは、日記の設定で GitHub のトークンを入れてください (公開だけなら <code>public_repo</code>、非公開も見るなら <code>repo</code>)。</p>)");
}

}

std::string opened_address(const std::string& id) {
	return address(kPath, { { "open", id } });
}

Html list_view(const Json& listed) {
	const std::int64_t now = portus::now_ms();
	Html cards;
	for (const Json& repo : listed.at("items").items()) cards += card(repo, now);
	return html(R"(<div class="toolbar"><form class="toolbar repo-new" method="post" action="{}"><input type="text" name="url" placeholder="https://github.com/… か owner/name" aria-label="追加するリポ" required><button data-while="取得中…">+ 追加</button></form>
<span class="grow"></span><form class="inline" method="post" action="{}"><button class="ghost" data-while="更新中…">↻ 全部を更新</button></form></div>{}{}<div class="cards">{}</div>)",
		Link(std::string(kPath) + "/add"), Link(std::string(kPath) + "/refresh"), listed.at("token_set").as_bool() ? Html() : token_hint(),
		cards.empty() ? empty_note("まだリポがありません。GitHub の URL か owner/name を入れて追加してください。") : Html(), cards);
}

Html detail_view(const Json& repo, const Json& items, const Html& commits) {
	const std::string id = plain(repo.at("id"));
	const std::string& url = repo.at("html_url").as_string();
	const Html erase = action_button({ .action = std::string(kPath) + "/" + id + "/delete", .label = "一覧から外す", .style = "danger small", .question = "「" + slug_of(repo) + "」を一覧から外しますか？" });
	return detail_panel(slug_of(repo), kPath, html(R"(<p>{} {}</p>{}{}<h3>開いている PR と Issue</h3>{}{}<div class="actions">{}{}</div>)",
		outside_link(url, "GitHub で開く ↗"), ci_badge(repo, portus::now_ms()), counts(repo), failure_line(repo), item_list(repo, items), commits, refresh_button(id, "repo-" + id + " detail"), erase));
}

Html commits_waiting(const std::string& id) {
	return html(R"(<section id="repo-commits" data-load="{}"><h3>📝 直近の作業</h3><p class="pulse muted">読み込み中…</p></section>)", std::string(kPath) + "/" + id + "/commits");
}

Html commits_view(const Json& answer) {
	constexpr std::size_t kShaUnits = 7;
	const std::int64_t now = portus::now_ms();
	const std::string& error = answer.at("error").as_string();
	Html rows;
	for (const Json& commit : answer.at("items").items()) {
		rows += html(R"(<li><code>{}</code> {}<div class="muted">{} · {}</div></li>)", js::slice_units(commit.at("sha").as_string(), kShaUnits),
			outside_link(commit.at("html_url").as_string(), commit.at("message").as_string()), commit.at("author").as_string(), ago(commit.at("when"), now));
	}
	const Html nothing = !rows.empty() ? Html() : error.empty() ? html(R"(<p class="muted">直近のコミットはありません</p>)") : html(R"(<p class="failure">⚠ {}</p>)", error);
	return html(R"(<section id="repo-commits"><h3>📝 直近の作業</h3>{}<ul class="repo-rows">{}</ul></section>)", nothing, rows);
}

}

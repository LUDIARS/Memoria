// Domain: web-frontend
#include "ui/worklog/prompt_views.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>
#include <portus/text.hpp>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui::worklog_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr std::size_t kPageSize = 100;
constexpr std::size_t kMaxCommits = 500;
constexpr std::size_t kShortHash = 7;
constexpr std::size_t kHeadUnits = 200;			//長い文は、頭だけを出してたたむ
constexpr std::size_t kMaxTitleUnits = 120;

Json events_on(const Visit& visit, const std::string& date, std::string_view kind, std::size_t limit, std::size_t offset) {
	return visit.get(address("/api/activity/events", { { "date", date }, { "kind", kind }, { "limit", std::to_string(limit) }, { "offset", std::to_string(offset) } }));
}

//頭だけを出し、押すと全部が見える
Html folded(const std::string& text) {
	const std::string head = js::slice_units(text, kHeadUnits);
	if (head.size() == text.size()) return html(R"(<p class="log-text">{}</p>)", text);
	return html(R"(<details class="log-long"><summary>{}…</summary><p class="log-text">{}</p></details>)", head, text);
}

Html commit_row(const Json& commit) {
	const Json& about = commit.at("metadata");
	const std::string& branch = about.at("branch").as_string();
	return html(R"(<li><span class="time">{}</span> <code>{}</code> {} <span class="muted">{}</span>{}</li>)", clock(commit.at("occurred_at")), js::slice_units(commit.at("ref_id").as_string(), kShortHash),
		branch.empty() ? Html() : badge(branch), about.at("author").as_string(), folded(commit.at("content").as_string()));
}

using RepoCommits = std::pair<std::string, std::vector<Json>>;

//リポごとに分ける。コミットの多い順
std::vector<RepoCommits> by_repo(const Json& commits) {
	std::vector<RepoCommits> repos;
	for (const Json& commit : commits.items()) {
		const std::string& source = commit.at("source").as_string();
		const std::string name = source.empty() ? "(不明)" : source;
		const auto found = std::ranges::find(repos, name, &RepoCommits::first);
		if (found == repos.end()) repos.push_back({ name, { commit } });
		else found->second.push_back(commit);
	}
	std::ranges::stable_sort(repos, std::ranges::greater{}, [](const RepoCommits& repo) { return repo.second.size(); });
	return repos;
}

struct PromptKind {
	std::string_view sub;
	std::string_view kind;
	std::string_view label;
	std::string_view nothing;
};

Html prompt_row(const Json& prompt) {
	const Json& about = prompt.at("metadata");
	const std::string& source = prompt.at("source").as_string();
	const std::string& branch = about.at("branch").as_string();
	const std::string content(portus::ecma_trim(prompt.at("content").as_string()));
	return html(R"(<li><span class="time">{}</span> {} <span class="muted">{}</span> {}{}</li>)", clock(prompt.at("occurred_at")), source.empty() ? Html() : badge(source),
		about.at("cwd").as_string(), branch.empty() ? Html() : badge(branch), content.empty() ? Html() : folded(content));
}

struct Prompts {
	std::size_t total = 0;
	Html list;
};

Prompts prompts_on(const Visit& visit, const PromptKind& kind, const std::string& date) {
	const std::size_t offset = offset_of(visit.query("offset"));
	const Json page = events_on(visit, date, kind.kind, kPageSize, offset);
	const auto total = static_cast<std::size_t>(page.at("total").as_number());
	if (total == 0) return { 0, empty_note(kind.nothing) };
	Html rows;
	for (const Json& prompt : page.at("items").items()) rows += prompt_row(prompt);
	const std::size_t shown = offset + page.at("items").items().size();
	const std::string next = address(path_of(kind.sub), { { "date", date }, { "offset", std::to_string(shown) } });
	return { total, html(R"(<ul id="log-prompts" class="rows">{}</ul>{})", rows, more_bar({ .list = "log-prompts", .next = next, .shown = shown, .total = total })) };
}

Reply show_prompts(const Visit& visit, const PromptKind& kind) {
	const std::string date = asked_date(visit);
	Prompts prompts = prompts_on(visit, kind, date);
	return show_day(visit, { kind.sub, date, std::string(kind.label) + " の指示 " + std::to_string(prompts.total) + " 件", std::move(prompts.list) });
}

//控えの metadata は、文字の JSON で入っている
Json about_research(const Json& message) {
	try {
		return Json::parse(message.at("metadata_json").as_string());
	} catch (const portus::JsonError&) {
		return {};
	}
}

Html research_row(const Json& message) {
	const Json about = about_research(message);
	const std::string& title = about.at("title").as_string();
	const std::string& url = about.at("url").as_string();
	return html(R"(<li><span class="time">{}</span> <b>{}</b>{}{}</li>)", clock(message.at("received_at")), title.empty() ? "(題なし)" : title,
		url.empty() ? Html() : html(R"(<div class="url">{}</div>)", outside_link(url, url)), folded(message.at("content").as_string()));
}

//受け取った時刻 (UTC) の、この PC の時間帯での日付
std::string received_day(const Json& message) {
	constexpr std::size_t kDateLength = 10;
	return input_time(message.at("received_at")).substr(0, kDateLength);
}

Html research_part(const Visit& visit, const std::string& date) {
	Html rows;
	const Json kept = visit.get("/api/external-chat/messages?source=gemini-web&limit=200");
	for (const Json& message : kept.at("items").items()) {
		if (received_day(message) == date) rows += research_row(message);
	}
	const Html list = rows.empty() ? empty_note("この日の調べものの控えはありません。") : html(R"(<ul class="rows">{}</ul>)", rows);
	return html(R"(<section class="panel log-part"><h3>🔍 Gemini の Web 版で調べたこと</h3>
<details><summary>答えを貼って残す</summary><form class="foundation-form" method="post" action="/ui/worklog/gemini/research">
<label class="field">題<input type="text" name="title" placeholder="例: ○○の比較"></label><label class="field">URL (任意)<input type="url" name="url" placeholder="https://gemini.google.com/…"></label>
<label class="field">答え<textarea name="content" rows="6" required placeholder="Gemini の答えを貼り付け"></textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form></details>{}</section>)",
		list);
}

}

Reply show_commits(Visit& visit) {
	const std::string date = asked_date(visit);
	const Json page = events_on(visit, date, "git_commit", kMaxCommits, 0);
	const auto total = static_cast<std::size_t>(page.at("total").as_number());
	Html body;
	std::string counts;
	for (const auto& [name, commits] : by_repo(page.at("items"))) {
		Html rows;
		for (const Json& commit : commits) rows += commit_row(commit);
		body += html(R"(<details class="panel log-repo" open><summary><b>{}</b> <span class="muted">{} コミット</span></summary><ul class="rows">{}</ul></details>)", name, commits.size(), rows);
		counts += " / " + name + " " + std::to_string(commits.size());
	}
	if (total == 0) body = empty_note("この日の git commit はありません。");
	if (total > kMaxCommits) body += html(R"(<p class="muted">新しい {} 件だけを出しています。</p>)", kMaxCommits);
	return show_day(visit, { "github", date, std::to_string(total) + " コミット" + counts, std::move(body) });
}

Reply show_claude(Visit& visit) {
	return show_prompts(visit, { "claude", "claude_code_prompt", "Claude Code", "この日の Claude Code への指示はありません。" });
}

Reply show_codex(Visit& visit) {
	return show_prompts(visit, { "codex", "codex_prompt", "Codex", "この日の Codex への指示はありません。(Codex の hook を設定していなければ記録されません)" });
}

Reply show_gemini(Visit& visit) {
	const std::string date = asked_date(visit);
	const Prompts prompts = prompts_on(visit, { "gemini", "gemini_prompt", "Gemini", "この日の Gemini への指示はありません。(Gemini の hook を設定していなければ記録されません)" }, date);
	return show_day(visit, { "gemini", date, "Gemini の指示 " + std::to_string(prompts.total) + " 件", html(R"({}{})", research_part(visit, date), prompts.list) });
}

Reply keep_research(Visit& visit) {
	const Form& form = visit.form();
	const std::string title = form.trimmed("title");
	const std::string url = form.trimmed("url");
	const std::string content = form.trimmed("content");
	if (content.empty()) throw std::invalid_argument("答えを貼り付けてください");
	visit.send("POST", "/api/external-chat/messages", Json::object({
		{ "source", "gemini-web" }, { "role", "assistant" }, { "content", content }, { "metadata", Json::object({ { "title", title }, { "url", url }, { "kind", "research" } }) },
	}));
	const Json event = Json::object({
		{ "kind", "gemini_prompt" }, { "source", "gemini-web" }, { "content", title.empty() ? js::slice_units(content, kMaxTitleUnits) : title },
		{ "metadata", Json::object({ { "via", "manual-research-log" }, { "url", url } }) },
	});
	(void)visit.call("POST", "/api/activity/event", event);		//その日の活動にも残す。控えは残せたので、ここが断られても失敗にしない
	return visit.back(path_of("gemini"), "保存しました");
}

}

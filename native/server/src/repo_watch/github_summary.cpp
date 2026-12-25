// Domain: concordia-integration
#include "repo_watch/github_summary.hpp"

#include <algorithm>
#include <chrono>
#include <optional>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/side_by_side.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::repo_watch {

using portus::Json;

namespace {

constexpr std::chrono::seconds kReplyTimeout{ 30 };
constexpr std::chrono::seconds kCommitsTimeout{ 9 };		//画面は 10 秒で諦めるので、それより先に答える
constexpr std::size_t kMaxShownBody = 200;

struct Answer {
	Json data;
	std::optional<std::string> error;
	bool is_refused = false;			//返事はあったが、断られた
	bool is_rate_limited = false;
};

//403 は、そのリポだけが読めないときにも返るので、見出しも見る
bool is_rate_limit(const portus::FetchResponse& response) {
	if (response.status == 429) return true;
	return response.status == 403 && (response.headers.combined("x-ratelimit-remaining") == "0" || response.headers.combined("retry-after"));
}

Answer ask(const github::ApiClient& client, const std::string& path, std::chrono::seconds timeout = kReplyTimeout) {
	try {
		const portus::FetchResponse response = github::get(client, path, std::chrono::steady_clock::now() + timeout);
		const std::string body = portus::utf8_decode_lossy(response.body);
		if (!response.ok()) return { {}, "GitHub API " + std::to_string(response.status) + ": " + js::slice_units(body, kMaxShownBody), true, is_rate_limit(response) };
		return { .data = Json::parse(body), .error = std::nullopt };
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		return { .data = {}, .error = error.what() };
	}
}

//a ?? b
const Json& either(const Json& a, const Json& b) {
	return a.is_null() ? b : a;
}

std::string first_line(const Json& commit) {
	const std::string& message = commit.at("commit").at("message").as_string();
	return message.substr(0, message.find('\n'));
}

const Json& commit_time(const Json& commit) {
	return either(commit.at("commit").at("committer").at("date"), commit.at("commit").at("author").at("date"));
}

Json commit_url(const Json& commit, const std::string& slug) {
	const Json& url = commit.at("html_url");
	const Json& sha = commit.at("sha");
	if (!url.is_null() || !js::truthy(sha)) return url;
	return "https://github.com/" + slug + "/commit/" + js::to_string(sha);
}

Json item_of(const char* kind, const Json& found) {
	return Json::object({
		{ "kind", kind }, { "number", found.at("number") }, { "title", found.at("title") }, { "html_url", found.at("html_url") },
		{ "state", either(found.at("state"), "open") }, { "author", found.at("user").at("login") }, { "updated_at", found.at("updated_at") },
	});
}

bool can_show(const Json& found) {
	return found.at("number").is_number() && js::truthy(found.at("title")) && js::truthy(found.at("html_url"));
}

//聞いたもの 1 つ。取れなければ error だけ
struct Piece {
	Json columns = Json::object();
	Json items = Json::array();
	std::optional<std::string> error;
	bool is_rate_limited = false;
};
using ReadPiece = void (*)(const Json& data, const std::string& slug, Piece& piece);

void read_repo(const Json& repo, const std::string& /*slug*/, Piece& piece) {
	piece.columns.set("default_branch", repo.at("default_branch"));
}

void read_last_commit(const Json& commits, const std::string& slug, Piece& piece) {
	const Json last = commits.items().empty() ? Json() : commits.items().front();
	const std::string message = first_line(last);
	piece.columns.set("last_commit_sha", last.at("sha"));
	piece.columns.set("last_commit_message", message.empty() ? Json() : Json(message));
	piece.columns.set("last_commit_url", commit_url(last, slug));
	piece.columns.set("last_commit_at", commit_time(last));
}

void read_pulls(const Json& pulls, const std::string& /*slug*/, Piece& piece) {
	piece.columns.set("open_pr_count", pulls.is_array() ? Json(pulls.items().size()) : Json());
	for (const Json& pull : pulls.items()) {
		if (can_show(pull)) piece.items.push_back(item_of("pr", pull));
	}
}

//Issues API は PR も返すので除く
void read_issues(const Json& issues, const std::string& /*slug*/, Piece& piece) {
	for (const Json& issue : issues.items()) {
		if (!js::truthy(issue.at("pull_request")) && can_show(issue)) piece.items.push_back(item_of("issue", issue));
	}
	piece.columns.set("open_issue_count", issues.is_array() ? Json(piece.items.items().size()) : Json());
}

void read_ci(const Json& runs, const std::string& /*slug*/, Piece& piece) {
	const Json::Array& list = runs.at("workflow_runs").items();
	const Json run = list.empty() ? Json() : list.front();
	piece.columns.set("ci_status", run.at("status"));
	piece.columns.set("ci_conclusion", run.at("conclusion"));
	piece.columns.set("ci_url", run.at("html_url"));
	piece.columns.set("ci_workflow_name", run.at("name"));
	piece.columns.set("ci_run_at", run.at("updated_at"));
}

constexpr const char* kRepoUnit = "repo";

struct Question {
	const char* unit;
	const char* label;		//fetch_error の中の名前
	const char* kind;		//items に入れる種類。無ければ空
	std::string path;		//空なら聞かずに、無いものとして読む (既定の枝が無い)
	ReadPiece read;
};

void sort_items(Json& items) {
	std::vector<Json> sorted = items.items();
	std::ranges::stable_sort(sorted, [](const Json& a, const Json& b) {
		const std::string& time_a = a.at("updated_at").as_string();
		const std::string& time_b = b.at("updated_at").as_string();
		return time_a == time_b ? a.at("kind").as_string() < b.at("kind").as_string() : time_a > time_b;
	});
	items = Json(std::move(sorted));
}

class SummaryBuilder {
public:
	SummaryBuilder(const github::ApiClient& client, const std::string& slug, chains::Step& step) : client_(client), slug_(slug), step_(step) {}

	Summary build() {
		Json repo;
		const Piece found = ask_in_unit({ .unit = kRepoUnit, .label = "", .kind = "", .path = "/repos/" + slug_, .read = read_repo }, &repo);
		if (found.error) {
			summary_.is_rate_limited = found.is_rate_limited;
			summary_.columns.set("fetch_error", *found.error);
			return std::move(summary_);
		}
		summary_.is_found = true;
		summary_.columns = found.columns;
		const std::vector<Question> questions = questions_about(repo.at("default_branch"));
		std::vector<Piece> pieces(questions.size());
		chains::side_by_side(questions.size(), questions.size(), [&](std::size_t i) {
			if (questions[i].path.empty()) questions[i].read(Json(), slug_, pieces[i]);
			else pieces[i] = ask_in_unit(questions[i]);
		});
		std::string errors;
		for (std::size_t i = 0; i < questions.size(); ++i) add(questions[i], pieces[i], errors);
		//Issue の数が取れなければ、PR 込みの合計から引き算で出す
		if (const Json& total = repo.at("open_issues_count"); !summary_.columns.find("open_issue_count") && total.is_number()) {
			const Json& pulls = summary_.columns.at("open_pr_count");
			summary_.columns.set("open_issue_count", pulls.is_null() ? total : Json(std::max(0.0, total.as_number() - pulls.as_number())));
		}
		sort_items(summary_.items);
		summary_.columns.set("fetch_error", errors.empty() ? Json() : Json(errors));
		return std::move(summary_);
	}

private:
	[[nodiscard]] std::vector<Question> questions_about(const Json& branch) const {
		const std::string base = "/repos/" + slug_;
		const std::string name = js::truthy(branch) ? portus::percent_encode_component(js::to_string(branch)) : "";
		constexpr const char* kOpen = "?state=open&per_page=50&sort=updated&direction=desc";
		return {
			{ "commit", "commits", "", name.empty() ? "" : base + "/commits?sha=" + name + "&per_page=1", read_last_commit },
			{ "pulls", "pulls", "pr", base + "/pulls" + kOpen, read_pulls },
			{ "issues", "issues", "issue", base + "/issues" + kOpen, read_issues },
			{ "ci", "ci", "", name.empty() ? "" : base + "/actions/runs?branch=" + name + "&per_page=1", read_ci },
		};
	}

	//単位 1 つで聞く。断られれば、その単位は失敗になる
	Piece ask_in_unit(const Question& question, Json* data = nullptr) const {
		Piece piece;
		const chains::Part part{ .name = question.unit, .is_required = false, .failure = "github-unreadable", .after = question.unit == kRepoUnit ? "" : kRepoUnit, .effect = portus::UnitEffect::none };
		piece.error = step_.attempt(part, [&](chains::Step& unit) {
			const Answer answer = ask(client_, question.path);
			piece.is_rate_limited = answer.is_rate_limited;
			if (answer.error) throw chains::Failure(answer.is_refused ? "github-refused" : "github-unreachable", !answer.is_refused || answer.is_rate_limited, *answer.error);
			question.read(answer.data, slug_, piece);
			if (data) *data = answer.data;
			Json shown = piece.columns;
			if (*question.kind) shown.set("items", piece.items);
			unit.result(std::move(shown));
		});
		return piece;
	}

	void add(const Question& question, const Piece& piece, std::string& errors) {
		summary_.is_rate_limited = summary_.is_rate_limited || piece.is_rate_limited;
		if (piece.error) {
			errors += std::string(errors.empty() ? "" : " / ") + question.label + ": " + *piece.error;
			return;
		}
		for (const auto& [column, value] : piece.columns.members()) summary_.columns.set(column, value);
		if (!*question.kind) return;
		summary_.kinds.emplace_back(question.kind);
		for (const Json& item : piece.items.items()) summary_.items.push_back(item);
	}

	const github::ApiClient& client_;
	const std::string& slug_;
	chains::Step& step_;
	Summary summary_;
};

}

Summary fetch_summary(github::ApiClient client, const std::string& slug, chains::Step& step) {
	client.stop = step.stop();
	return SummaryBuilder(client, slug, step).build();
}

Json fetch_recent_commits(const github::ApiClient& client, const std::string& slug, const std::string& branch, double limit) {
	const std::string branch_query = branch.empty() ? "" : "sha=" + portus::percent_encode_component(branch) + "&";
	Answer answer = ask(client, "/repos/" + slug + "/commits?" + branch_query + "per_page=" + js::to_string(limit), kCommitsTimeout);
	if (!answer.error && !answer.data.is_array()) answer.error = "GitHub: the list of commits is not an array";
	Json items = Json::array();
	for (const Json& commit : answer.data.items()) {
		const Json& sha = commit.at("sha");
		const Json url = commit_url(commit, slug);
		if (!js::truthy(sha) || !js::truthy(url)) continue;
		items.push_back(Json::object({
			{ "sha", sha }, { "message", first_line(commit) }, { "html_url", url },
			{ "author", either(commit.at("author").at("login"), commit.at("commit").at("author").at("name")) }, { "when", commit_time(commit) },
		}));
	}
	return Json::object({ { "items", std::move(items) }, { "error", answer.error ? Json(*answer.error) : Json() } });
}

}

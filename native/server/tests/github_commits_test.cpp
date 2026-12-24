// Domain: github-access
#include "github/user_commits.hpp"

#include <stdexcept>

#include "canned_server.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

std::string reply(const std::string& status, const std::string& headers, const std::string& body) {
	return "HTTP/1.1 " + status + "\r\n" + headers + "content-length: " + std::to_string(body.size()) + "\r\nconnection: close\r\n\r\n" + body;
}

github::CommitQuery query_for(const testing_support::CannedServer& server) {
	return {
		.api_base = "http://127.0.0.1:" + std::to_string(server.port()), .token = "dummy", .user = "me & you", .repos = { "o/r" },
		.since = "2026-01-01T00:00:00.000Z", .until = "2026-01-02T00:00:00.000Z", .stop = nullptr,
	};
}

constexpr const char* kOneCommit = R"([{"sha":"0123456789","html_url":"u","commit":{"message":"件名\n本文","author":{"name":"人","date":"2026-01-01T10:00:00Z"}}}])";

}

TEST(github_same_host_redirect, "GitHub: 同じ相手の中の転送には従う") {
	testing_support::CannedServer server({ reply("301 Moved", "location: /repositories/1/commits?x=1\r\n", ""), reply("200 OK", "", kOneCommit) });
	const std::vector<github::Commit> commits = github::user_commits(query_for(server));
	CHECK_EQ(commits.size(), std::size_t{ 1 });
	CHECK_STR(commits.at(0).repo + "|" + commits.at(0).sha + "|" + commits.at(0).message + "|" + commits.at(0).created_at, "o/r|0123456|件名|2026-01-01T10:00:00Z");
	const std::vector<std::string> requests = server.requests();
	CHECK(requests.at(0).starts_with("GET /repos/o/r/commits?author=me%20%26%20you&since=2026-01-01T00%3A00%3A00.000Z&until=2026-01-02T00%3A00%3A00.000Z&per_page=100 "));
	CHECK(requests.at(1).starts_with("GET /repositories/1/commits?x=1 "));
}

TEST(github_other_host_redirect, "GitHub: ほかの相手への転送には従わず、鍵を渡さない") {
	testing_support::CannedServer other({ reply("200 OK", "", kOneCommit) });
	testing_support::CannedServer server({ reply("302 Found", "location: http://127.0.0.1:" + std::to_string(other.port()) + "/x\r\n", "") });
	CHECK(github::user_commits(query_for(server)).empty());
	CHECK(other.requests().empty());
}

TEST(github_bad_answers, "GitHub: 読めないリポは飛ばし、一覧でない返事は失敗にする") {
	testing_support::CannedServer missing({ reply("404 Not Found", "", "{}") });
	CHECK(github::user_commits(query_for(missing)).empty());
	testing_support::CannedServer broken({ reply("200 OK", "", "{}") });
	CHECK_THROWS(github::user_commits(query_for(broken)));
}

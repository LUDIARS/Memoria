// Domain: ai-hub
#include "agents/concordia_client.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <stdexcept>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/lower_case.hpp"
#include "net/known_service.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::agents {

using portus::Json;

namespace {

constexpr const char* kDefaultUrl = "http://127.0.0.1:17330";
constexpr const char* kUrlVariable = "MEMORIA_CONCORDIA_URL";
constexpr int kTimeoutMs = 5000;
constexpr std::chrono::seconds kSessionPatience{ 30 };
constexpr std::chrono::seconds kSessionInterval{ 1 };
constexpr std::size_t kMaxTokenBytes = 4096;
constexpr int kOk = 200;
constexpr int kFirstRedirect = 300;

//一覧を絞り込むときの名前は、起こすときの名前と違う
std::string listed_name(const std::string& provider) {
	if (provider == "claude") return "claude-code";
	return provider == "codex" ? "codex-cli" : "gemini-cli";
}

bool is_ok(const portus::FetchResponse& response) {
	return response.status >= kOk && response.status < kFirstRedirect;
}

std::string reason_of(const Json& answer) {
	return answer.at("error").is_null() ? answer.dump() : answer.at("error").as_string();
}

}

std::string comparable_path(std::string_view path) {
	std::string out(path);
	std::ranges::replace(out, '\\', '/');
	while (!out.empty() && out.back() == '/') out.pop_back();
	return js::to_lower_case(out);
}

ConcordiaClient::ConcordiaClient(const EnvLookup& env, runtime::StopFlag stop) : base_url_(net::service_base(env, kUrlVariable, kDefaultUrl)), stop_(std::move(stop)) {}

portus::FetchResponse ConcordiaClient::call(const std::string& method, const std::string& path, const std::optional<Json>& body, const std::string& token) const {
	net::ServiceCall request{ .url = base_url_ + path, .headers = {}, .body = body, .timeout_ms = kTimeoutMs };
	if (!token.empty()) request.headers.emplace_back("Authorization", "Bearer " + token);
	try {
		return net::call_service(request, stop_);
	} catch (const std::exception& error) {
		throw std::runtime_error("concordia " + method + " " + path + ": " + error.what());
	}
}

std::string ConcordiaClient::read_token() const {
	const Json info = net::service_json(call("GET", "/v1/spawn/info"));
	if (!info.at("token_path").is_string()) throw std::runtime_error("spawn/info: malformed response (no token_path)");
	const std::string& path = info.at("token_path").as_string();
	std::ifstream in(shared::path_from_utf8(path), std::ios::binary);
	std::string token(kMaxTokenBytes, '\0');
	in.read(token.data(), static_cast<std::streamsize>(token.size()));
	if (in.gcount() == 0 && !in.eof()) throw std::runtime_error("spawn token unreadable: " + path);
	token.resize(static_cast<std::size_t>(in.gcount()));
	token = std::string(portus::ecma_trim(token));
	if (token.empty()) throw std::runtime_error("spawn token file is empty: " + path);
	return token;
}

SpawnedSession ConcordiaClient::spawn(const std::string& provider, const std::string& cwd, const std::string& title) const {
	//Concordia は起こし直すたびに鍵を替えるので、毎回読む
	const std::string token = read_token();
	const portus::FetchResponse response = call("POST", "/v1/spawn", Json::object({ { "provider", provider }, { "mode", "tab" }, { "cwd", cwd }, { "title", title } }), token);
	const Json answer = net::service_json(response);
	if (!is_ok(response) || !answer.at("ok").as_bool()) throw std::runtime_error("spawn failed (" + std::to_string(response.status) + "): " + reason_of(answer));
	if (!answer.at("id").is_string()) throw std::runtime_error("spawn response missing id");
	return { answer.at("id").as_string(), answer.at("pid").is_number() ? answer.at("pid") : Json() };
}

std::optional<std::string> ConcordiaClient::find_session(const std::string& provider, const std::string& cwd, std::int64_t since) const {
	const Json answer = net::service_json(call("GET", "/v1/sessions?status=active&provider=" + listed_name(provider)));
	const std::string wanted = comparable_path(cwd);
	for (const Json& session : answer.at("sessions").items()) {
		const bool is_new = session.at("started_at").is_number() && session.at("started_at").as_number() >= static_cast<double>(since);
		if (is_new && comparable_path(session.at("repo_path").as_string()) == wanted) return session.at("id").as_string();
	}
	return std::nullopt;
}

std::optional<std::string> ConcordiaClient::wait_for_session(const std::string& provider, const std::string& cwd, std::int64_t since) const {
	const auto deadline = std::chrono::steady_clock::now() + kSessionPatience;
	do {
		try {
			if (std::optional<std::string> id = find_session(provider, cwd, since)) return id;
		} catch (const std::exception&) {
			//起こしている間は答えられないことがある。時間いっぱいまで聞き直す
		}
		runtime::wait_for(kSessionInterval, stop_);
	} while (std::chrono::steady_clock::now() < deadline);
	return std::nullopt;
}

void ConcordiaClient::inject(const std::string& session_id, const std::string& text) const {
	const portus::FetchResponse response = call("POST", "/v1/sessions/" + portus::percent_encode_component(session_id) + "/inject",
		Json::object({ { "text", text }, { "source", "memoria-task" } }));
	Json answer = Json::object();
	try {
		answer = net::service_json(response);
	} catch (const portus::JsonError&) {
		//形の違う返事は、下で失敗にする
	}
	if (!is_ok(response) || !answer.at("ok").as_bool()) throw std::runtime_error("inject failed (" + std::to_string(response.status) + "): " + reason_of(answer));
}

}

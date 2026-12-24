// Domain: ai-hub
#pragma once
//Concordia に頼んで、端末のタブで対話の作業を始めてもらう (server/concordia-spawn-client.ts)。同じ PC の Concordia だけが相手
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/net.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::agents {

struct SpawnedSession {
	std::string id;
	portus::Json pid;		//数か null
};

//失敗はすべて std::exception、停止は runtime::Stopped
class ConcordiaClient {
public:
	//置き場所は MEMORIA_CONCORDIA_URL。無ければ http://127.0.0.1:17330
	ConcordiaClient(const EnvLookup& env, runtime::StopFlag stop);

	[[nodiscard]] const std::string& base_url() const { return base_url_; }

	//provider は "claude"・"codex"・"gemini"
	[[nodiscard]] SpawnedSession spawn(const std::string& provider, const std::string& cwd, const std::string& title) const;
	//起こした作業が Concordia に名乗り出るのを待つ。30 秒で見つからなければ nullopt。since は、これより前に始まったものを除く時刻 (秒)
	[[nodiscard]] std::optional<std::string> wait_for_session(const std::string& provider, const std::string& cwd, std::int64_t since) const;
	void inject(const std::string& session_id, const std::string& text) const;

private:
	[[nodiscard]] std::string read_token() const;
	[[nodiscard]] std::optional<std::string> find_session(const std::string& provider, const std::string& cwd, std::int64_t since) const;
	[[nodiscard]] portus::FetchResponse call(const std::string& method, const std::string& path, const std::optional<portus::Json>& body = std::nullopt, const std::string& token = "") const;

	std::string base_url_;
	runtime::StopFlag stop_;
};

//区切り・終わりの / ・大文字と小文字の違いを除いた、比べるためのパス
[[nodiscard]] std::string comparable_path(std::string_view path);

}

// Domain: discord-integration
#pragma once
//Discord の REST (v10)。送りすぎの制限を守り、相手の一時的な失敗はやり直す
#include <chrono>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>
#include <portus/log.hpp>
#include <portus/net.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::discord {

//2xx でない応答。文に番地 (interaction の token が入る) は入れない
class RestError : public std::runtime_error {
public:
	RestError(int status, int code);
	[[nodiscard]] int status() const { return status_; }

private:
	int status_;
};

struct Call {
	std::string method;
	std::string path;					//"/channels/1/messages"
	//制限を分ける名前。番地のうち、サーバー・チャンネルの番号だけを残したもの ("POST /channels/1/messages")
	std::string bucket;
	std::optional<portus::Json> body = std::nullopt;
	bool is_signed = true;				//Bot の token を付けるか。interaction への返事は、番地の中の token で通る
};

struct RestDeps {
	std::string base;					//"https://discord.com/api/v10"
	std::string token;
	runtime::StopFlag stop;
	portus::Logger log;
};

//Thread-safety: thread-safe。返事が来るまで戻らない
class Rest {
public:
	explicit Rest(RestDeps deps) : deps_(std::move(deps)) {}

	//応答の本文 (無ければ null)。断られたら RestError、つながらなければ std::exception、停止は runtime::Stopped
	portus::Json call(const Call& call);

private:
	using Clock = std::chrono::steady_clock;

	//送ってよくなるまで待つ
	void wait_for_turn(const std::string& bucket);
	void remember_limits(const std::string& bucket, const portus::FetchResponse& response);
	[[nodiscard]] portus::FetchResponse send_once(const Call& call) const;

	const RestDeps deps_;
	std::mutex mutex_;
	std::map<std::string, Clock::time_point> blocked_until_;		//制限に当たった (か、使い切った) 名前だけ
	Clock::time_point all_blocked_until_{};
	bool is_token_refused_ = false;		//401 のあとも送り続けると、Discord にこの PC ごと断られる
};

}

// Domain: task-management
#pragma once
//Actio のタスクの API への 1 往復 (server/tasks/client.ts)。タスクの中身は Actio だけが持つので、届かなくても手元の古い表には戻らない
#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::tasks {

//Actio が答えないか、答えが使えない。what() は記録に残す文、reason() は頼んだ相手に見せる短い理由 (番地も鍵も入れない)
class ActioFailure : public std::runtime_error {
public:
	ActioFailure(const std::string& what, std::string reason) : std::runtime_error(what), reason_(std::move(reason)) {}
	[[nodiscard]] const std::string& reason() const { return reason_; }

private:
	std::string reason_;
};

inline constexpr const char* kUnreadable = "Actio の答えが読めません";

//2xx 以外の応答
class ActioError : public ActioFailure {
public:
	explicit ActioError(int status) : ActioFailure("Actio task API returned HTTP " + std::to_string(status), "Actio が " + std::to_string(status) + " を返しました"), status_(status) {}
	[[nodiscard]] int status() const { return status_; }

private:
	int status_;
};

using WaitUntil = std::chrono::steady_clock::time_point;

class ActioClient {
public:
	//置き場所は ACTIO_URL、鍵は ACTIO_API_TOKEN (無ければ付けない)
	//deadline は、呼ぶ側が全部の往復に使える時間の終わり。無ければ、往復ごとの上限 (15 秒) だけ
	ActioClient(EnvLookup env, runtime::StopFlag stop, std::optional<WaitUntil> deadline = std::nullopt)
		: env_(std::move(env)), stop_(std::move(stop)), deadline_(deadline) {}

	//path は "/" から。返事が来るまで戻らないので、DB の鍵を持ったまま呼ばない。
	//設定が無い・届かない・JSON でないは ActioFailure、停止は runtime::Stopped。文に鍵は入らない
	[[nodiscard]] portus::Json request(const std::string& path, const std::string& method = "GET", const std::optional<portus::Json>& body = std::nullopt) const;

	//待てる時間の終わりだけを変えたもの
	[[nodiscard]] ActioClient until(WaitUntil deadline) const { return { env_, stop_, deadline }; }

private:
	EnvLookup env_;
	runtime::StopFlag stop_;
	std::optional<WaitUntil> deadline_;
};

}

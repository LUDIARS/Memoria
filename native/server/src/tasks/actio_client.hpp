// Domain: task-management
#pragma once
//Actio のタスクの API への 1 往復 (server/tasks/client.ts)。タスクの中身は Actio だけが持つので、届かなくても手元の古い表には戻らない
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::tasks {

//2xx 以外の応答
class ActioError : public std::runtime_error {
public:
	explicit ActioError(int status) : std::runtime_error("Actio task API returned HTTP " + std::to_string(status)), status_(status) {}
	[[nodiscard]] int status() const { return status_; }

private:
	int status_;
};

class ActioClient {
public:
	//置き場所は ACTIO_URL、鍵は ACTIO_API_TOKEN (無ければ付けない)
	ActioClient(EnvLookup env, runtime::StopFlag stop) : env_(std::move(env)), stop_(std::move(stop)) {}

	//path は "/" から。返事が来るまで戻らないので、DB の鍵を持ったまま呼ばない。
	//設定が無い・届かない・JSON でないは std::exception、停止は runtime::Stopped。文に鍵は入らない
	[[nodiscard]] portus::Json request(const std::string& path, const std::string& method = "GET", const std::optional<portus::Json>& body = std::nullopt) const;

private:
	EnvLookup env_;
	runtime::StopFlag stop_;
};

}

// Domain: http-api
#pragma once
//地図の鍵を gcloud から引き当てる。利用者が gcloud に入っている PC で、鍵を写す手間を省くためのもの
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::settings {

struct CommandResult {
	int code = -1;			//起動できない・途中で止めたときも -1
	std::string out;
	std::string err;
};
using GcloudCommand = std::function<CommandResult(const std::vector<std::string>& args)>;

struct FoundMapsKey {
	portus::Json reply;					//画面への応答。見つからなければ ok: false と理由 (reason)
	std::optional<std::string> key;		//見つかった鍵。保存は呼ぶ側
};

//地図の API に限った鍵 → 制限の無い鍵 → 最初の鍵、の順に選ぶ
[[nodiscard]] FoundMapsKey find_maps_key(const GcloudCommand& gcloud);

//PATH の gcloud を動かす。停止は runtime::Stopped
[[nodiscard]] CommandResult run_gcloud(const std::vector<std::string>& args, const runtime::StopFlag& stop);

}

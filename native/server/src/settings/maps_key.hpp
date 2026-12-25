// Domain: http-api
#pragma once
//地図の鍵を gcloud から引き当てる。利用者が gcloud に入っている PC で、鍵を写す手間を省くためのもの
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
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

//見つからなかった。problem() の種類は、found().reply の reason の '_' を '-' にしたもの
class MapsKeyMissing : public chains::Failure {
public:
	explicit MapsKeyMissing(FoundMapsKey found);

	[[nodiscard]] const FoundMapsKey& found() const { return found_; }

private:
	FoundMapsKey found_;
};

//地図の API に限った鍵 → 制限の無い鍵 → 最初の鍵、の順に選び、keep に渡す。step の下に、gcloud に聞く段ごとの単位を足す (鍵の値は入れない)。
//見つからなければ MapsKeyMissing
[[nodiscard]] FoundMapsKey find_maps_key(const GcloudCommand& gcloud, const std::function<void(const std::string& key)>& keep, chains::Step& step);

//PATH の gcloud を動かす。停止は runtime::Stopped
[[nodiscard]] CommandResult run_gcloud(const std::vector<std::string>& args, const runtime::StopFlag& stop);

}

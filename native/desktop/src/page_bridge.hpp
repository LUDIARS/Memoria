// Domain: plugin-framework
#pragma once
//画面の JS から呼ぶ window.memoria。名前と返り値は Electron 版 (desktop/src/preload.ts) と同じ
//  画面 → 窓: {"id":1,"call":"setAutoLaunch","enabled":true}
//  窓 → 画面: {"id":1,"value":true} か {"id":1,"error":"…"}。value が無ければ undefined
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "page_address.hpp"
#include "wifi/report.hpp"

namespace memoria::desktop {

enum class BridgeCall { get_auto_launch, set_auto_launch, get_server_port, hide, quit, get_current_wifi };

struct BridgeRequest {
	std::int64_t id = 0;
	BridgeCall call = BridgeCall::get_server_port;
	bool enabled = false;		//set_auto_launch だけが使う
};

//大きさか形が違えば nullopt
[[nodiscard]] std::optional<BridgeRequest> read_bridge_request(std::string_view json);

//画面を読み込む前に差し込む JS。自分の本体の、一番外の画面でだけ window.memoria を作る (中の枠と、ほかの出所には作らない)
[[nodiscard]] std::string bridge_script(const OwnAddress& own);

//窓の側でする仕事。失敗は std::exception で知らせると、画面の側の Promise が失敗になる
struct BridgeActions {
	using WifiFound = std::function<void(const std::optional<server::wifi::Wifi>&)>;

	std::function<bool()> auto_launch;
	std::function<void(bool)> set_auto_launch;
	std::function<int()> server_port;
	std::function<void()> hide;
	std::function<void()> quit;
	std::function<void(WifiFound)> find_wifi;		//数秒かかるので、答えは後から
};

//1 つの依頼をして、返事を reply へ渡す。後から渡すこともある
void answer_bridge_request(const BridgeRequest& request, const BridgeActions& actions, const std::function<void(std::string)>& reply);

//getCurrentWifiInfo の値
[[nodiscard]] portus::Json wifi_info(const std::optional<server::wifi::Wifi>& wifi);

}

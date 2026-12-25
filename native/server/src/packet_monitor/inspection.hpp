// Domain: network-monitor
#pragma once
//tshark を少しの間だけ動かして、1 つの宛先とのやりとりの中身を見る
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::packet_monitor {

struct InspectionRequest {
	std::string target;
	double adapter_index = 1;
	double max_packets = 0;
	double max_seconds = 0;
};

//IPv4・IPv6 の番地か、ホスト名の形か。tshark の式に混ぜるので、ほかの文字は 1 つも通さない
[[nodiscard]] bool is_inspectable(const std::string& target);

//MEMORIA_TSHARK_BIN → Wireshark の決まった置き場 → PATH から探す名前
[[nodiscard]] std::string find_tshark(const EnvLookup& env);

struct Inspection {
	portus::Json item;				//画面の形。何も取れなかったときも "error" に理由が入る
	const char* failure = "";		//tshark を動かせなかったか、失敗で終わったときの種類。無ければ空
};
//tshark が出したものを、終わるまで待って返す。request.target は is_inspectable なこと。本体が終わるときは runtime::Stopped
[[nodiscard]] Inspection inspect(const std::string& tshark, const InspectionRequest& request, const runtime::StopFlag& stop);

//見た中身の控え。通信の中身なので、ファイルには残さず、次のまとめで捨てる
//Thread-safety: thread-safe
class InspectionCache {
public:
	[[nodiscard]] std::optional<portus::Json> find(const InspectionRequest& request) const;
	void keep(const InspectionRequest& request, const portus::Json& result);
	void clear();

private:
	[[nodiscard]] static std::string key_of(const InspectionRequest& request);

	mutable std::mutex mutex_;
	std::map<std::string, portus::Json> kept_;
};

}

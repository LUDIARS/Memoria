// Domain: network-monitor
#pragma once
//接続先の名前と番地から、分かりやすいサービス名を引く内蔵の辞書 (server/lib/packet-known-endpoints.ts)
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::packet_monitor {

struct Endpoint {
	std::string hint;						//通信から取れた名前 (TLS の SNI・HTTP の Host・DNS の問い合わせ)
	std::string reverse_name;				//逆引きで取れた名前
	std::vector<std::string> addresses;
};

//名前で当たるものを先に、無ければ番地で当たるものを探す。どちらも表の上から
[[nodiscard]] std::optional<std::string> known_service(const Endpoint& endpoint);

//GET /api/packet-monitor/well-known の items
[[nodiscard]] portus::Json known_service_list();

}

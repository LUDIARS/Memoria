// Domain: http-api
#pragma once
//この端末自身の名前とアドレス
#include <string>
#include <vector>

namespace memoria::server::http {

struct MachineNames {
	std::string hostname;					//小文字。末尾の点は除く
	std::vector<std::string> addresses;		//動いている全インターフェースの IPv4 / IPv6 (scope は付けない。loopback も含む)
};

//要求のたびに調べ直す (Node 版と同じ。VPN などでアドレスが変わるため)
[[nodiscard]] MachineNames current_machine_names();

}

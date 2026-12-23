#pragma once
//「同じ端末から、その端末自身の名前で開いた画面」だけを通す判定 (server/lib/local-request.ts)。
//LAN のほかの端末と、名前を付け替えて入ってくるページ (DNS rebinding・CSRF) は通さない
#include <optional>
#include <string>

#include <portus/http.hpp>

#include "http/machine_names.hpp"

namespace memoria::server::http {

//判定に使う要求の中身
struct RequestOrigin {
	std::string remote_address;
	std::string host;								//Host ヘッダ
	std::optional<std::string> origin;				//Origin ヘッダ
	std::optional<std::string> forwarded_proto;		//X-Forwarded-Proto ヘッダ
};

[[nodiscard]] RequestOrigin request_origin(const portus::RequestContext& ctx);

//この端末から、この端末の名前 (loopback・ホスト名・自分のアドレス・公開用の名前) で来た、同じ出所の要求か
[[nodiscard]] bool is_same_machine(const RequestOrigin& request, const MachineNames& machine);
[[nodiscard]] bool is_same_machine(const portus::RequestContext& ctx);

//loopback から loopback の名前で来た、同じ出所の要求か (中継を通ったものは含めない)
[[nodiscard]] bool is_direct_loopback(const RequestOrigin& request);

}

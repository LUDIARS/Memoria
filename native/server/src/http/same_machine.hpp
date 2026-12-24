// Domain: http-api
#pragma once
//「同じ端末から、その端末自身の名前で開いた画面」だけを通す判定 (server/lib/local-request.ts)。
//LAN のほかの端末と、名前を付け替えて入ってくるページ (DNS rebinding・CSRF) は通さない。
//全部の経路に掛かる、もう 1 段ゆるい条件 (is_known_source) もここに置く。C++ 版で絞った条件
#include <optional>
#include <string>
#include <string_view>

#include <portus/http.hpp>

#include "http/machine_names.hpp"

namespace memoria::server::http {

//判定に使う要求の中身
struct RequestOrigin {
	std::string remote_address;
	std::string host;								//Host ヘッダ
	std::optional<std::string> origin;				//Origin ヘッダ
	std::optional<std::string> forwarded_proto;		//X-Forwarded-Proto ヘッダ
	std::string fetch_site = {};					//Sec-Fetch-Site・Sec-Fetch-Mode。ブラウザだけが付け、ページからは変えられない
	std::string fetch_mode = {};
};

[[nodiscard]] RequestOrigin request_origin(const portus::Headers& headers, std::string_view remote_address);
[[nodiscard]] RequestOrigin request_origin(const portus::RequestContext& ctx);

//この端末から、この端末の名前 (loopback・ホスト名・自分のアドレス・公開用の名前) で来た、同じ出所の要求か
[[nodiscard]] bool is_same_machine(const RequestOrigin& request, const MachineNames& machine);
[[nodiscard]] bool is_same_machine(const portus::RequestContext& ctx);

//loopback から loopback の名前で来た、同じ出所の要求か (中継を通ったものは含めない)
[[nodiscard]] bool is_direct_loopback(const RequestOrigin& request);

//この端末か、同じ Tailscale の端末から、この端末の名前 (*.ts.net も) で来た要求か。よそのページが起こした要求は、画面を開くほかは通さない。
//この端末のブラウザに入れた拡張機能は、直接の loopback のときだけ通す
//アドレスだけの判定: この端末か、同じ Tailscale の端末か (HTTP のほかの受け口用)
[[nodiscard]] bool is_known_address(std::string_view remote_address, const MachineNames& machine);
[[nodiscard]] bool is_known_source(const RequestOrigin& request, const MachineNames& machine);

//拡張機能からの直接の要求なら、その出所。応答を読めるようにする相手 (CORS) はこれだけ
[[nodiscard]] std::optional<std::string> extension_origin(const RequestOrigin& request);

}

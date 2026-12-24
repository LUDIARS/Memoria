// Domain: network-monitor
#pragma once
//外の道具 (PacketMonitor) がネットワークの差し込み口ごとに書き足している raw.tsv を読んで数える
#include <cstdint>
#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <string_view>

#include "trends/tally.hpp"

namespace memoria::server::packet_monitor {

using Counts = trends::Tally<std::int64_t>;

//数えたもの。名前 (鍵) は、下の Flow に読み直せる
struct Traffic {
	Counts outbound;			//"通信の種類|番地:ポート|名前"
	Counts outbound_hints;		//相手に渡した名前 (TLS の SNI・HTTP の Host・DNS の問い合わせ)
	Counts inbound;				//"通信の種類|番地:ポート"
	std::int64_t outbound_total = 0;
	std::int64_t inbound_total = 0;
	std::int64_t self_loop = 0;
	std::int64_t off_adapter = 0;
};

//path の終わりの 32 MiB だけを読む。since_epoch (秒) より前の行は数えない (0 以下なら全部)。
//開けなければ std::runtime_error
[[nodiscard]] Traffic read_traffic(const std::filesystem::path& path, const std::set<std::string, std::less<>>& local_addresses, double since_epoch);

struct Flow {
	std::string protocol;
	std::string address;
	std::string port;
	std::string hint;
};

//Traffic の鍵を分ける。番地は最初の ":" まで。IPv6 の番地は途中で切れるが、画面と登録の鍵が Node 版と変わらないよう、そのままにする
[[nodiscard]] Flow parse_flow(std::string_view key);

}

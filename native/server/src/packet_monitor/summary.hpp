// Domain: network-monitor
#pragma once
//PacketMonitor の記録の置き場から、差し込み口ごとのまとめを作る
#include <cstddef>
#include <filesystem>
#include <optional>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "config.hpp"
#include "packet_monitor/process_traffic.hpp"
#include "packet_monitor/registered_endpoints.hpp"
#include "packet_monitor/reverse_names.hpp"

namespace memoria::server::packet_monitor {

//MEMORIA_PACKETMON_LOG_ROOT → 決まった置き場 → 利用者のフォルダの下。どれも無ければ nullopt
[[nodiscard]] std::optional<std::filesystem::path> find_log_root(const EnvLookup& env);

struct SummaryOptions {
	double since_epoch = 0;			//この秒より前は数えない。0 なら全部
	std::size_t limit = 20;			//宛先は多い順に何件まで
	bool resolves_names = true;		//番地の名前を引く
};

struct SummarySources {
	const ProcessesByRemote& processes;
	const RegisteredEndpoints& registered;
	ReverseNames& names;
};

//差し込み口ごとのまとめ。通信の多い順。step の下に差し込み口ごとの単位を足して、at_once 個ずつ読む。読めないものは飛ばす
[[nodiscard]] portus::Json summarize_adapters(const std::filesystem::path& log_root, const SummaryOptions& options, const SummarySources& sources, std::size_t at_once, chains::Step& step);

}

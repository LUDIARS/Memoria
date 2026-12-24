// Domain: network-monitor
#pragma once
//どのプロセスがどこへ繋いでいるか (server/lib/packet-process-attribution.ts)。
//いまのソケットの一覧と、Sysmon が残した「繋いだ」記録 (Event 3) を、プロセスの名前ごとにまとめる
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <portus/json.hpp>

#include "trends/tally.hpp"

namespace memoria::server::packet_monitor {

struct Connection {
	std::string protocol;		//"TCP"・"UDP"
	double pid = 0;
	std::string process;		//"chrome.exe"。分からなければ空
	std::string path;			//実行ファイルの場所。取れなければ空
	double local_port = 0;
	std::string remote_address;
	double remote_port = 0;
	std::string initiated;		//Sysmon だけ。"true" なら自分から繋いだもの、"false" なら受けたもの
};

struct ConnectionSnapshot {
	std::vector<Connection> sockets;
	std::vector<Connection> events;				//Sysmon の記録
	bool has_sysmon = false;
	std::string sysmon_error;
};

//直近 since_minutes 分の記録と、いまのソケット
using ConnectionReader = std::function<ConnectionSnapshot(double since_minutes)>;

//Windows から読む。ほかの OS では、Node 版と同じく「PowerShell が無い」と答える
[[nodiscard]] ConnectionSnapshot read_system_connections(double since_minutes);

//"通信の種類|番地|ポート" → プロセスの名前と数
using ProcessesByRemote = std::unordered_map<std::string, trends::Tally<double>>;

struct ProcessFlow {
	std::string protocol;
	std::string address;
	double port = 0;
	double count = 0;
	std::vector<std::string> sources;
};

struct ProcessTraffic {
	std::string process;
	std::vector<double> pids;
	std::vector<std::string> paths;
	std::vector<ProcessFlow> outbound;		//多い順
	std::vector<ProcessFlow> inbound;
	double total = 0;
};

struct ProcessReport {
	std::optional<std::string> reason;		//Sysmon の記録が取れなかった理由
	bool has_sysmon = false;
	std::vector<ProcessTraffic> processes;		//多い順
	std::string generated_at;

	[[nodiscard]] ProcessesByRemote outbound_by_remote() const;
	//上から max_processes 個、それぞれの相手を max_flows 件まで
	[[nodiscard]] portus::Json view(std::size_t max_processes, std::size_t max_flows) const;
};

[[nodiscard]] ProcessReport summarize_connections(const ConnectionSnapshot& snapshot);

//画面が続けて聞いてもそのたびに読まないよう、30 秒は同じ答えを返す
//Thread-safety: thread-safe。read は鍵の中で呼ぶので、その中から report を呼ばない
class ProcessWatch {
public:
	explicit ProcessWatch(ConnectionReader read) : read_(std::move(read)) {}

	//1〜60 分に収める
	[[nodiscard]] ProcessReport report(double since_minutes);

private:
	const ConnectionReader read_;
	std::mutex mutex_;
	std::optional<ProcessReport> last_;
	double last_minutes_ = 0;
	std::int64_t last_at_ms_ = 0;
};

}

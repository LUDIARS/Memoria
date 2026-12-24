// Domain: llm-observatory
#pragma once
//CLI が残した記録のファイルを探す (server/llm-usage/native-log-reader.ts)
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "config.hpp"
#include "llm_usage/usage.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

struct LogRoot {
	std::string path;
	std::string provider;
};

//利用者のフォルダ (os.homedir())。分からなければ空
[[nodiscard]] std::string home_dir(const EnvLookup& env);

[[nodiscard]] std::vector<LogRoot> log_roots(const EnvLookup& env);

//cutoff_ms より後に書かれた *.jsonl。古い順 (同じ時刻なら道の順)。無いフォルダと、探す間に消えたファイルは飛ばす。停止は runtime::Stopped
[[nodiscard]] std::vector<LogFile> recent_logs(const std::vector<LogRoot>& roots, double cutoff_ms, const runtime::StopFlag& stop);

//いまのファイルの時刻と大きさ。ファイルでなければ nullopt
[[nodiscard]] std::optional<LogFile> look_at(const std::string& path, const std::string& provider);

//フォルダの下の全部のファイル (リンクは辿らない)。読めない所は飛ばす
void for_each_file(const std::string& root, const runtime::StopFlag& stop, const std::function<void(const std::filesystem::path&)>& visit);

}

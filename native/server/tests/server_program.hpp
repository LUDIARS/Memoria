// Domain: native-foundation
#pragma once
//テストから起こす、本物の memoria-server。外の相手には聞きに行かないうちに終わる使い方だけをする
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>

#include "runtime/live_process.hpp"

namespace memoria::server::testing_support {

class ServerProgram {
public:
	//settings は、足す環境変数
	explicit ServerProgram(const std::filesystem::path& data_dir, const std::vector<std::pair<std::string, std::string>>& settings = {}) : process_(launch(data_dir, settings)) {}

	//終わるまで待つ。should_kill が true を返したら止め、nullopt
	std::optional<int> run(const std::function<bool()>& should_kill) {
		return process_.communicate("", [this](runtime::LiveProcess::Output, std::string_view text) { output += text; }, should_kill);
	}

	std::string output;

private:
	static runtime::LaunchSpec launch(const std::filesystem::path& data_dir, const std::vector<std::pair<std::string, std::string>>& settings) {
		lapilli::process::EnvList env = lapilli::process::current_environment();
		std::erase_if(env, [](const auto& entry) { return entry.first.starts_with("MEMORIA_"); });
		env.emplace_back("MEMORIA_DATA", shared::utf8_from_path(data_dir));
		env.emplace_back("MEMORIA_PORT", "0");
		env.insert(env.end(), settings.begin(), settings.end());
		return { { MEMORIA_SERVER_PROGRAM }, data_dir, env };
	}

	runtime::LiveProcess process_;
};

}

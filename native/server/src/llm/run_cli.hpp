// Domain: ai-hub
#pragma once
//CLI (claude・codex・gemini) を 1 回だけ起こして返事を受け取る (server/shared/llm-cli.ts)
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <lapilli/process.hpp>

#include "llm/catalog.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm {

struct CliRequest {
	Provider provider = Provider::claude;
	std::string bin;
	std::vector<std::string> args;
	std::string prompt;									//標準入力へ渡す
	int timeout_ms = 0;
	lapilli::process::EnvList env;
	std::optional<std::filesystem::path> cwd;
	//標準出力と標準エラーの合計の上限。決めたときは、失敗の文に標準エラーを含めない (秘密が混ざりうる要約用)
	std::optional<std::size_t> max_output_bytes;
	runtime::StopFlag stop;
};

//標準出力をそのまま返す (codex は最後の返事だけ)。起動できない・0 以外で終わる・時間切れは std::runtime_error、停止は runtime::Stopped。
//claude と codex は、契約の利用枠で動くように API の鍵などを環境から外し、モデルの役割名を Concordia の表で直してから起こす。
//時間切れや停止では、孫のプロセスまで止める
[[nodiscard]] std::string run_cli(const CliRequest& request);

}

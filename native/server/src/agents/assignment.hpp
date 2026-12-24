// Domain: ai-hub
#pragma once
//任せる仕事 1 つ分の決めごと: どの CLI に、どのモデルで、どんな依頼文を渡すか
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <lapilli/process.hpp>
#include <portus/json.hpp>

#include "runtime/live_process.hpp"
#include "settings/store.hpp"

namespace memoria::server::agents {

//"claude_code"・"codex"・"gemini"
[[nodiscard]] bool is_agent(std::string_view name);
//設定した名前。知らない agent は Claude と同じに扱う
[[nodiscard]] std::string binary_of(std::string_view agent, const settings::Values& settings);
//何も選ばれていないときのモデル (役割の名前のこともある)
[[nodiscard]] std::string default_model(std::string_view agent);
//役割の名前 (sonnet・sol) を、いまのモデルの名前に直す。直せなければ std::runtime_error
[[nodiscard]] std::string resolve_model(std::string_view agent, const std::string& model, const lapilli::process::EnvList& env);

//聞き返さずに最後までやらせる引数
[[nodiscard]] std::vector<std::string> arguments_of(std::string_view agent, const std::string& model);
[[nodiscard]] std::string prompt_of(const portus::Json& task, const portus::Json& project);

struct LaunchRequest {
	std::string agent;
	std::string binary;
	std::vector<std::string> arguments;
	std::string project_path;
	std::string git_bash_path;			//Windows の Claude が使う bash。空なら決めない
	lapilli::process::EnvList env;		//本体の環境
};
//起こす形にする。claude と codex からは API の鍵などを外す。起こしてはいけない形なら std::runtime_error (見つからないのは runtime::LaunchError)
[[nodiscard]] runtime::LaunchSpec launch_spec(const LaunchRequest& request);

}

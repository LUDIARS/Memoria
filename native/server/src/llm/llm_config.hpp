// Domain: ai-hub
#pragma once
//どの仕事をどの LLM に頼むかの設定。app_settings の llm.* に入っている
#include <map>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "config.hpp"
#include "llm/catalog.hpp"
#include "settings/store.hpp"

namespace memoria::server::llm {

struct TaskChoice {
	std::string provider;		//設定に書かれたまま。知らない名前なら、動かすときに失敗させる
	std::string model;			//空なら既定
};

struct Config {
	std::map<Task, TaskChoice> tasks;		//全部の仕事が入っている
	std::string claude_bin;
	std::string gemini_bin;
	std::string codex_bin;
	std::string openai_api_key;
	std::string openai_model;
	std::string gamma_base_url;
	std::string gamma_api_key;				//Ollama なら空でよい
	std::string gamma_model;
	std::string git_bash_path;				//Windows の Claude CLI が使う bash
};

[[nodiscard]] Config load_config(const settings::Values& values, const EnvLookup& env);

//画面へ返す形。API の鍵は "***" に置き換え、あるかどうかだけを *_set で伝える
[[nodiscard]] portus::Json masked_view(const Config& config);

//PATCH の本文 → 設定の変更。伏せた "***" がそのまま返ってきた鍵は変えない
[[nodiscard]] settings::Patch config_patch(const portus::Json& body);

}

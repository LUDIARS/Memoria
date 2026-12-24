// Domain: llm-observatory
#pragma once
//LLM の 1 回の返事ごとの使用量 (server/llm-usage/types.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace memoria::server::llm_usage {

inline constexpr const char* kClaudeCode = "claude-code";
inline constexpr const char* kCodexCli = "codex-cli";
inline constexpr const char* kUnknown = "unknown";		//モデルや effort が書かれていない

//数は Node 版と同じく double で持つ (大きな数の足し算や掛け算の丸めを揃えるため)
struct Tokens {
	double input = 0;					//キャッシュに当たらなかった入力
	double cache_read = 0;
	double cache_write_5m = 0;
	double cache_write_1h = 0;
	double cache_write_unknown = 0;		//期限の書かれていない書き込み
	double output = 0;					//考えた分も入っている
};

struct Project {
	std::string key;
	std::string name;
	std::string source;		//"declared-project" か "repository"
};

struct Response {
	std::string provider;
	std::string response_id;		//Claude は message.id、Codex はその時点の累計から作る
	std::string session_id;
	std::optional<std::string> agent_id;		//Claude の子エージェントのとき
	std::string family_id;			//親の会話
	bool is_origin = false;			//始めに書かれたファイルから読んだか (写しではないか)
	std::string source_path;
	std::string occurred_at;
	double occurred_ms = 0;
	std::string usage_date;			//日本時間の日付
	std::string model;
	std::string effort;
	std::optional<std::string> repo_path;
	std::optional<Project> project;
	Tokens tokens;
};

struct ParsedLog {
	std::string session_id;
	std::vector<Response> responses;
};

//記録のファイルの、変わったかどうかの目印
struct LogFile {
	std::string path;
	std::string provider;
	double modified_ms = 0;
	double size_bytes = 0;
};

//同じ返事を 2 度見つけたときに 1 つにする (server/llm-usage/response-merge.ts)。
//流れてくる途中の行は累計なので、大きいほうを取る。写しより、始めに書かれたファイルの持ち主を優先する
[[nodiscard]] Response merge(const Response& existing, const Response& incoming);

}

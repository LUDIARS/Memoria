// Domain: llm-observatory
#pragma once
//どのプロジェクトの作業だったか (server/llm-usage/project-attribution.ts)。会話に書かれた宣言と、git のリポだけを見る。本文の言及からは推し量らない
#include <map>
#include <optional>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "llm_usage/usage.hpp"

namespace memoria::server::llm_usage {

//1 つの記録のファイルを、上から読む間だけ使う
class ProjectAttributor {
public:
	//利用者の発言に入っている、Concordia の宣言 ([Cc policy update]) を覚える
	void observe(const portus::Json& row);

	//宣言があればそのプロジェクト (分からなければ nullopt)、無ければ cwd のリポ
	[[nodiscard]] std::optional<Project> current(const std::optional<std::string>& cwd);

private:
	void read_policy(std::string_view policy);
	std::optional<Project> identify(const std::string& path, bool is_declared);

	bool has_declaration_ = false;
	std::optional<Project> declared_;
	std::map<std::pair<bool, std::string>, std::optional<Project>> known_;
};

}

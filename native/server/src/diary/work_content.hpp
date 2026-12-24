// Domain: memo-and-diary
#pragma once
//日記の「作業内容」: 見たページと活動の並びから、何をしていたかと、集中していた分数を LLM に書かせる
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

//集計に入っていない材料
struct WorkMaterial {
	std::string pages;				//"09:05 https://…" の並び。無ければ空
	std::string plugin_notes;
};

[[nodiscard]] WorkMaterial work_material(db::Database& db, const std::string& date);

//見たページも活動も無ければ nullopt (LLM に頼まない)
[[nodiscard]] std::optional<std::string> work_prompt(const std::string& date, const portus::Json& metrics, const WorkMaterial& material);

struct WorkContent {
	std::string content;
	std::optional<double> minutes;		//読めないか、1 日を超えていれば nullopt
};

//返事の最後の "WORK_MINUTES: 360" の行を外して、本文と分ける
[[nodiscard]] WorkContent read_work_content(const std::string& reply);

}

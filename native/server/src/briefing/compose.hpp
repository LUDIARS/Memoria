// Domain: daily-briefing
#pragma once
//材料を集めて、ブリーフィングを 1 つにまとめる (server/briefing/compose.ts・format.ts)
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "briefing/sections.hpp"
#include "briefing/settings.hpp"
#include "chains/work.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::briefing {

struct Materials {
	db::SharedDatabase& database;
	std::function<portus::Json(db::Database&, double minutes, double limit)> articles_within;		//直近 minutes 分に取り込んだ記事
	std::function<std::vector<portus::Json>(double limit)> unfinished_tasks;
	OpenData outside;
};

struct Briefing {
	std::int64_t made_at = 0;
	std::vector<Section> sections;		//入れない節は、始めから無い
};

//step の下に節ごとの単位を足し、同時に集める。取れなかった節も、理由の行を持って残る。停止は runtime::Stopped
[[nodiscard]] Briefing compose(const Materials& materials, const Settings& settings, chains::Step& step);

[[nodiscard]] portus::Json to_json(const std::vector<Section>& sections);
//Discord の Markdown。1 通の上限に収まるよう、行の境目で分ける
[[nodiscard]] std::vector<std::string> discord_parts(const Briefing& briefing);
//Hora が読む、飾りの無い文
[[nodiscard]] std::string hora_text(const Briefing& briefing);

}

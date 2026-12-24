// Domain: books
#pragma once
//外の相手や LLM を待つ、本の仕事。同じ種類のものは重ねて動かさない
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "books/lookup.hpp"
#include "books/single_flight.hpp"
#include "books/sources/access.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"

namespace memoria::server::books {

struct JobDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	Access access;
};

//どれも、もう動いていれば nullopt。戻り値は画面に返す形
class Jobs {
public:
	explicit Jobs(JobDeps deps) : deps_(std::move(deps)) {}

	[[nodiscard]] std::optional<portus::Json> enrich_missing();
	[[nodiscard]] std::optional<portus::Json> check_releases();
	[[nodiscard]] std::optional<portus::Json> refresh_suggestions();
	//新刊を探してから、薦める本を作り直す。どちらかの相手が 1 つでも失敗したら std::runtime_error
	[[nodiscard]] std::optional<portus::Json> run_weekly(std::int64_t now_ms);

	//重なってもよい仕事 (1 冊ずつの書誌探し) が使う
	[[nodiscard]] db::SharedDatabase& database() { return deps_.database; }
	[[nodiscard]] LookupDeps lookup() const { return { deps_.access, deps_.llm }; }

private:
	const JobDeps deps_;
	SingleFlight enriching_;
	SingleFlight finding_releases_;		//週 1 度の巡回も、これを使う
	SingleFlight suggesting_;
};

}

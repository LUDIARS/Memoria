// Domain: books
#pragma once
//外の相手や LLM を待つ、本の仕事。同じ種類のものは重ねて動かさない
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "books/lookup.hpp"
#include "books/single_flight.hpp"
#include "books/sources/access.hpp"
#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"

namespace memoria::server::books {

struct JobDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	Access access;
	chains::Ledger& chains;
};

//同時に進める数を数える組と、その中の対象。同じ対象の仕事は 1 つにまとまる
inline constexpr const char* kLookupLane = "book-lookup";
inline constexpr const char* kFillLane = "book-fill";					//対象は本の番号
inline constexpr const char* kBackfillLane = "book-backfill";
inline constexpr const char* kReleasesLane = "book-releases";			//週 1 度の巡回も、ここに数える
inline constexpr const char* kSuggestionsLane = "book-suggestions";
inline constexpr const char* kOnlyTarget = "all";						//1 つずつしか動かさない組の対象
inline constexpr const char* kWeeklyTarget = "weekly";

//できるまで待つものと、チェーンで頼まれて裏で動かす start_… がある。外の相手を並べて使うのは、裏で動かすときだけ
class Jobs {
public:
	explicit Jobs(JobDeps deps) : deps_(std::move(deps)) {}

	[[nodiscard]] Lookup look_up(const std::string& title, const std::string& author);
	//{ candidates, warning, match }。候補の rating は、小数のことがあるので文字列にする
	void start_lookup(const std::string& title, const std::string& author, const chains::WorkPtr& work);
	//{ result, book }。無い本なら nullopt
	[[nodiscard]] std::optional<portus::Json> enrich(double id);
	void start_enrich(double id, const chains::WorkPtr& work);

	//次の 4 つは、もう動いていれば nullopt。戻り値は画面に返す形
	[[nodiscard]] std::optional<portus::Json> enrich_missing();
	[[nodiscard]] std::optional<portus::Json> check_releases();
	[[nodiscard]] std::optional<portus::Json> refresh_suggestions();
	//新刊を探してから、薦める本を作り直す。どちらかの相手が 1 つでも失敗したら std::exception
	[[nodiscard]] std::optional<portus::Json> run_weekly(std::int64_t now_ms);
	//結果は { result }。rating と score は文字列にする
	void start_enrich_missing(const chains::WorkPtr& work);
	void start_releases(const chains::WorkPtr& work);
	void start_suggestions(const chains::WorkPtr& work);
	void start_weekly(const chains::WorkPtr& work);

	[[nodiscard]] db::SharedDatabase& database() { return deps_.database; }

private:
	using Body = std::function<portus::Json(std::size_t at_once, chains::Step& step)>;

	[[nodiscard]] LookupDeps lookup() const { return { deps_.access, deps_.llm }; }
	[[nodiscard]] Config config() const { return deps_.database.with(load_config); }
	[[nodiscard]] std::optional<portus::Json> run_alone(SingleFlight& flight, const char* lane, const char* target, const Body& body);
	void start_alone(SingleFlight& flight, std::size_t at_once, const Body& body, const chains::WorkPtr& work);

	portus::Json fill(double id, chains::Step& step) const;
	portus::Json find_releases(std::int64_t now_ms, std::size_t at_once, chains::Step& step) const;
	portus::Json suggest(std::int64_t now_ms, std::size_t at_once, chains::Step& step) const;
	portus::Json go_round(std::int64_t now_ms, std::size_t at_once, chains::Step& step);

	const JobDeps deps_;
	SingleFlight enriching_;
	SingleFlight finding_releases_;		//週 1 度の巡回も、これを使う
	SingleFlight suggesting_;
};

[[nodiscard]] portus::Json lookup_view(const Lookup& found, const std::string& title);

}

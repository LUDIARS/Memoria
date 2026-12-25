// Domain: concordia-integration
//育ち方と応答は native/parity/cases/{blackbox,weather}.mjs で Node 版と比べる。ここは、1 つのルールの一生と、打ち切りのとき
#include "blackbox/engine.hpp"

#include <stdexcept>
#include <string>

#include "memory_db.hpp"
#include "runtime/stop.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;
using testing_support::scalar_int;
using testing_support::scalar_text;

namespace {

db::SharedDatabase rules_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_blackbox_schema(db);
	return db::SharedDatabase(std::move(db));
}

blackbox::Question question(double chance) {
	return { "rain", Json(), Json::object({ { "chance", chance } }) };
}

//いつも同じ候補を出す LLM
blackbox::Judgement proposing(bool answer) {
	const Json when = Json::parse(R"({"op":"cmp","feature":"chance","cmp":">=","value":50})");
	return { .output = Json(answer), .confidence = 0.6, .rationale = "たぶん", .proposed_rule = blackbox::RuleDraft{ .description = "五割", .when = when, .output = Json(true) } };
}

blackbox::Judgement must_not_ask() {
	throw std::logic_error("a rule should have decided");
}

}

TEST(blackbox_growth, "判断ルール: 一致 3 回で使い始め、OK 3 回で卒業し、NG 3 回で撤回される") {
	db::SharedDatabase database = rules_db();
	blackbox::Engine engine(database);
	const auto state = [&] { return database.with([](db::Database& db) { return scalar_text(db, "SELECT state FROM blackbox_rules"); }); };
	for (int i = 0; i < 3; ++i) CHECK(!engine.decide(question(60), [] { return proposing(true); }).is_by_rule);
	CHECK_STR(state(), "candidate");		//出した回は自分の答えなので数えない
	(void)engine.decide(question(60), [] { return proposing(true); });
	CHECK_STR(state(), "trial");
	const blackbox::Decision tried = engine.decide(question(60), must_not_ask);
	CHECK(tried.is_by_rule && tried.needs_review);
	CHECK_STR(tried.rationale, "ルール「五割」で先に判定しました — OK/NG をお願いします (承認 0/3)");
	for (int i = 0; i < 3; ++i) CHECK(!engine.record_verdict(static_cast<double>(tried.id), true).is_conflicting);
	CHECK(engine.record_verdict(static_cast<double>(tried.id), false).is_conflicting);
	CHECK_STR(state(), "trial");		//同じ判断への OK は、何度送っても 1 度だけ数える
	for (int i = 0; i < 2; ++i) (void)engine.record_verdict(static_cast<double>(engine.decide(question(60), must_not_ask).id), true);
	const blackbox::Decision trusted = engine.decide(question(60), must_not_ask);
	CHECK(!trusted.needs_review);
	CHECK_STR(trusted.rationale, "ルール「五割」で判定 (chance >= 50)");
	for (int i = 0; i < 3; ++i) (void)engine.record_verdict(static_cast<double>(engine.decide(question(60), must_not_ask).id), false);
	CHECK_STR(state(), "retired");
	(void)engine.decide(question(60), [] { return proposing(true); });
	CHECK_STR(state(), "retired");		//撤回したものと同じ中身は、また出されても入らない
	CHECK(!engine.record_verdict(9999, true).is_found);
}

TEST(blackbox_wrong_teacher, "判断ルール: 手本にした LLM の答えが NG なら、一致を食い違いに数え直す") {
	db::SharedDatabase database = rules_db();
	blackbox::Engine engine(database);
	(void)engine.decide(question(60), [] { return proposing(true); });
	const blackbox::Decision second = engine.decide(question(60), [] { return proposing(true); });
	(void)engine.record_verdict(static_cast<double>(second.id), false);
	database.with([](db::Database& db) {
		CHECK_EQ(scalar_int(db, "SELECT shadow_agreements FROM blackbox_rules"), 0);
		CHECK_EQ(scalar_int(db, "SELECT shadow_conflicts FROM blackbox_rules"), 1);
	});
}

TEST(blackbox_stopped, "判断ルール: 返事を待つ間に打ち切られたら、何も残さない") {
	db::SharedDatabase database = rules_db();
	blackbox::Engine engine(database);
	bool was_stopped = false;
	try {
		(void)engine.decide(question(1), []() -> blackbox::Judgement { throw runtime::Stopped{}; });
	} catch (const runtime::Stopped&) {
		was_stopped = true;
	}
	CHECK(was_stopped);
	CHECK_EQ(database.with([](db::Database& db) { return scalar_int(db, "SELECT count(*) FROM blackbox_decisions"); }), 0);
}

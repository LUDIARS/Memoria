// Domain: spending-log
#include "spending_log/advice.hpp"

#include <utility>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "spending_log/advice_prompt.hpp"
#include "spending_log/analytics.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/local_llm.hpp"
#include "spending_log/relay_consent.hpp"
#include "spending_log/store.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

struct Prepared {
	AdviceSettings settings;
	Json analytics;
};

Prepared prepare(db::Database& db, const AdviceRequest& request) {
	AdviceSettings settings = read_advice_settings(db);
	if (!settings.has_consent) throw NoConsent("消費傾向の LLM 分析は未同意です (spending_advice.consent を有効にしてください)");
	//同意していても、広い範囲の付いた行だけを使う (同意を取り消した後に残った行を混ぜない)
	const Json records = list_records(db, { .date_from = request.range.from, .date_to = request.range.to, .relay_scope = kDiaryAndAdvice });
	if (records.items().empty()) throw chains::Failure("no-records", false, "対象期間に助言へ渡せる支出ログがありません");
	Json analytics = analyze(records, request.currency, request.range);
	if (analytics.at("record_count").as_number() == 0) throw chains::Failure("no-records", false, "対象期間に " + request.currency + " の支出ログがありません");
	return { std::move(settings), std::move(analytics) };
}

Json compose(db::SharedDatabase& database, const Prepared& prepared, const runtime::StopFlag& stop) {
	const auto& [settings, analytics] = prepared;
	const LocalAnswer answer = ask_local_llm({ settings.base_url, settings.model, advice_system_prompt(), advice_prompt(analytics) }, stop);
	const std::string generated_at = js::iso_string(static_cast<double>(portus::now_ms()));
	const std::int64_t id = database.with([&, &settings = settings, &analytics = analytics](db::Database& db) {
		return db::execute(db, R"sql(INSERT INTO spending_advice_reports (
      date_from, date_to, currency, provider_label, model, analytics_json, advice_markdown, record_count, generated_at
    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?))sql",
			{ analytics.at("date_from"), analytics.at("date_to"), analytics.at("currency"), answer.provider_label, settings.model, analytics.dump(), answer.text,
				analytics.at("record_count"), generated_at }).last_insert_rowid;
	});
	return Json::object({
		{ "id", id }, { "date_from", analytics.at("date_from") }, { "date_to", analytics.at("date_to") }, { "currency", analytics.at("currency") },
		{ "provider_label", answer.provider_label }, { "model", settings.model }, { "analytics", analytics }, { "advice_markdown", answer.text },
		{ "record_count", analytics.at("record_count") }, { "generated_at", generated_at },
	});
}

}

Json make_advice(db::SharedDatabase& database, const AdviceRequest& request, chains::Step& step) {
	const chains::Part analyzing{ .name = "analyze", .failure = "storage-failed" };
	const chains::Part composing{ .name = "compose", .failure = "llm-failed", .after = analyzing.name, .effect = portus::UnitEffect::committed };
	step.plan(analyzing);
	step.plan(composing);
	const Prepared prepared = step.run(analyzing, [&](chains::Step& unit) {
		Prepared made = database.with([&](db::Database& db) { return prepare(db, request); });
		unit.result(Json::object({ { "record_count", made.analytics.at("record_count") }, { "currency", made.analytics.at("currency") } }));
		return made;
	});
	return step.run(composing, [&](chains::Step& unit) { return compose(database, prepared, unit.stop()); });
}

Json list_advice(db::Database& db) {
	const Json rows = db::select_all(db, R"sql(SELECT id, date_from, date_to, currency, provider_label, model, analytics_json, advice_markdown, record_count, generated_at
      FROM spending_advice_reports ORDER BY generated_at DESC, id DESC LIMIT 20)sql");
	Json out = Json::array();
	for (const Json& row : rows.items()) {
		Json report = Json::object();
		for (const auto& [name, value] : row.members()) {
			if (name == "analytics_json") report.set("analytics", Json::parse(value.as_string()));
			else report.set(name, value);
		}
		out.push_back(std::move(report));
	}
	return out;
}

}

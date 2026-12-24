// Domain: llm-observatory
#include "llm_usage/store.hpp"

#include <algorithm>
#include <iterator>

#include <portus/json.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "llm_usage/logs.hpp"
#include "llm_usage/price.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr std::size_t kMaxErrorUnits = 500;

constexpr const char* kUpsertResponse = R"sql(
  INSERT INTO llm_usage_responses (
    provider, response_id, session_id, agent_id, family_id, is_origin, source_path,
    occurred_at, occurred_ms, usage_date, model, effort, repo_path, project_key, project_name, project_source,
    input_tokens, cache_read_tokens, cache_write_5m_tokens, cache_write_1h_tokens, cache_write_unknown_tokens, output_tokens,
    cost_usd, cost_input_usd, cost_cache_read_usd, cost_cache_write_usd, cost_output_usd, cost_basis, codex_credits, price_version, imported_at
  ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
  ON CONFLICT(provider, response_id) DO UPDATE SET
    session_id=excluded.session_id, agent_id=excluded.agent_id, family_id=excluded.family_id,
    is_origin=excluded.is_origin, source_path=excluded.source_path,
    occurred_at=excluded.occurred_at, occurred_ms=excluded.occurred_ms, usage_date=excluded.usage_date,
    model=excluded.model, effort=excluded.effort, repo_path=excluded.repo_path,
    project_key=excluded.project_key, project_name=excluded.project_name, project_source=excluded.project_source,
    input_tokens=excluded.input_tokens, cache_read_tokens=excluded.cache_read_tokens,
    cache_write_5m_tokens=excluded.cache_write_5m_tokens, cache_write_1h_tokens=excluded.cache_write_1h_tokens,
    cache_write_unknown_tokens=excluded.cache_write_unknown_tokens, output_tokens=excluded.output_tokens,
    cost_usd=excluded.cost_usd, cost_input_usd=excluded.cost_input_usd,
    cost_cache_read_usd=excluded.cost_cache_read_usd, cost_cache_write_usd=excluded.cost_cache_write_usd,
    cost_output_usd=excluded.cost_output_usd, cost_basis=excluded.cost_basis,
    codex_credits=excluded.codex_credits, price_version=excluded.price_version,
    imported_at=excluded.imported_at)sql";

template <class T>
Json or_null(const std::optional<T>& value) {
	return value ? Json(*value) : Json();
}

Response response_of(const Json& row) {
	const auto text = [&](const char* name) { return row.at(name).as_string(); };
	const auto number = [&](const char* name) { return row.at(name).as_number(); };
	Response response{
		.provider = text("provider"), .response_id = text("response_id"), .session_id = text("session_id"), .agent_id = js::string_only(row.at("agent_id")),
		.family_id = text("family_id"), .is_origin = number("is_origin") == 1, .source_path = text("source_path"),
		.occurred_at = text("occurred_at"), .occurred_ms = number("occurred_ms"), .usage_date = text("usage_date"),
		.model = text("model"), .effort = text("effort"), .repo_path = js::string_only(row.at("repo_path")), .project = std::nullopt,
		.tokens = {
			.input = number("input_tokens"), .cache_read = number("cache_read_tokens"), .cache_write_5m = number("cache_write_5m_tokens"),
			.cache_write_1h = number("cache_write_1h_tokens"), .cache_write_unknown = number("cache_write_unknown_tokens"), .output = number("output_tokens"),
		},
	};
	Project project{ text("project_key"), text("project_name"), text("project_source") };
	if (!project.key.empty() && !project.name.empty() && !project.source.empty()) response.project = std::move(project);
	return response;
}

//cost_usd から price_version まで
std::vector<Json> cost_columns(const Cost& cost) {
	const auto part = [&](double CostParts::* member) { return cost.parts ? Json((*cost.parts).*member) : Json(); };
	return { or_null(cost.usd), part(&CostParts::input), part(&CostParts::cache_read), part(&CostParts::cache_write), part(&CostParts::output),
		cost.basis, or_null(cost.codex_credits), kPriceVersion };
}

//kUpsertResponse の ? の順
std::vector<Json> response_columns(const Response& response, const std::string& imported_at) {
	const Tokens& tokens = response.tokens;
	const auto project = [&](std::string Project::* member) { return response.project ? Json((*response.project).*member) : Json(); };
	std::vector<Json> columns{
		response.provider, response.response_id, response.session_id, or_null(response.agent_id), response.family_id, response.is_origin ? 1 : 0, response.source_path,
		response.occurred_at, response.occurred_ms, response.usage_date, response.model, response.effort, or_null(response.repo_path),
		project(&Project::key), project(&Project::name), project(&Project::source),
		tokens.input, tokens.cache_read, tokens.cache_write_5m, tokens.cache_write_1h, tokens.cache_write_unknown, tokens.output,
	};
	std::ranges::move(cost_columns(estimate_cost(response.provider, response.model, tokens)), std::back_inserter(columns));
	columns.emplace_back(imported_at);
	return columns;
}

void mark_imported(db::Database& db, const LogFile& file, const std::string& session_id, const std::string& imported_at) {
	db::execute(db, R"sql(INSERT INTO llm_usage_sources (source_path, provider, session_id, modified_ms, size_bytes, imported_at, error, parser_version)
    VALUES (?, ?, ?, ?, ?, ?, NULL, ?)
    ON CONFLICT(source_path) DO UPDATE SET
      provider=excluded.provider, session_id=excluded.session_id,
      modified_ms=excluded.modified_ms, size_bytes=excluded.size_bytes,
      imported_at=excluded.imported_at, error=NULL, parser_version=excluded.parser_version)sql",
		{ file.path, file.provider, session_id, file.modified_ms, file.size_bytes, imported_at, kParserVersion });
}

}

std::size_t import_log(db::Database& db, const LogFile& file, const ParsedLog& parsed, const std::string& imported_at) {
	lapilli::sqlite::Transaction transaction(db);
	for (const Response& incoming : parsed.responses) {
		const Json known = db::select_one(db, "SELECT * FROM llm_usage_responses WHERE provider = ? AND response_id = ?", { incoming.provider, incoming.response_id });
		db::execute(db, kUpsertResponse, response_columns(known.is_null() ? incoming : merge(response_of(known), incoming), imported_at));
	}
	mark_imported(db, file, parsed.session_id, imported_at);
	transaction.commit();
	return parsed.responses.size();
}

std::size_t reprice(db::Database& db) {
	const Json stale = db::select_all(db, "SELECT * FROM llm_usage_responses WHERE price_version <> ?", { kPriceVersion });
	if (stale.items().empty()) return 0;
	lapilli::sqlite::Transaction transaction(db);
	for (const Json& row : stale.items()) {
		const Response response = response_of(row);
		std::vector<Json> values = cost_columns(estimate_cost(response.provider, response.model, response.tokens));
		values.emplace_back(response.provider);
		values.emplace_back(response.response_id);
		db::execute(db, R"sql(UPDATE llm_usage_responses SET
      cost_usd=?, cost_input_usd=?, cost_cache_read_usd=?, cost_cache_write_usd=?, cost_output_usd=?, cost_basis=?, codex_credits=?, price_version=?
    WHERE provider=? AND response_id=?)sql", values);
	}
	transaction.commit();
	return stale.items().size();
}

bool is_current(db::Database& db, const LogFile& file) {
	const Json row = db::select_one(db, "SELECT modified_ms, size_bytes, error, parser_version FROM llm_usage_sources WHERE source_path = ?", { file.path });
	return !row.is_null() && row.at("error").is_null() && row.at("parser_version").as_number() == kParserVersion
		&& row.at("modified_ms").as_number() == file.modified_ms && row.at("size_bytes").as_number() == file.size_bytes;
}

void record_failure(db::Database& db, const LogFile& file, const std::string& error, const std::string& at) {
	db::execute(db, R"sql(INSERT INTO llm_usage_sources (source_path, provider, session_id, modified_ms, size_bytes, imported_at, error, parser_version)
    VALUES (?, ?, NULL, ?, ?, ?, ?, ?)
    ON CONFLICT(source_path) DO UPDATE SET
      modified_ms=excluded.modified_ms, size_bytes=excluded.size_bytes,
      imported_at=excluded.imported_at, error=excluded.error, parser_version=excluded.parser_version)sql",
		{ file.path, file.provider, file.modified_ms, file.size_bytes, at, js::slice_units(error, kMaxErrorUnits), kParserVersion });
}

std::vector<LogFile> logs_read_by_older_parser(db::Database& db) {
	const Json rows = db::select_all(db, "SELECT source_path, provider FROM llm_usage_sources WHERE parser_version <> ?", { kParserVersion });
	std::vector<LogFile> logs;
	for (const Json& row : rows.items()) logs.push_back({ .path = row.at("source_path").as_string(), .provider = row.at("provider").as_string() });
	return logs;
}

std::optional<double> earliest_response(db::Database& db, const std::string& source_path) {
	const Json row = db::select_one(db, "SELECT MIN(occurred_ms) AS time FROM llm_usage_responses WHERE source_path = ?", { source_path });
	return row.at("time").is_null() ? std::nullopt : std::optional(row.at("time").as_number());
}

}

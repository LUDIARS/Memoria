// Domain: llm-observatory
#include <algorithm>
#include <unordered_map>
#include <utility>

#include "llm_usage/jst_calendar.hpp"
#include "llm_usage/log_lines.hpp"
#include "llm_usage/logs.hpp"
#include "llm_usage/project_attribution.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr const char* kSyntheticModel = "<synthetic>";		//Claude Code が自分で書いた行。料金は掛からない

Tokens tokens_of(const Json& usage) {
	const Json& breakdown = usage.at("cache_creation");
	const double write_5m = count_of(breakdown.at("ephemeral_5m_input_tokens"));
	const double write_1h = count_of(breakdown.at("ephemeral_1h_input_tokens"));
	const double written = std::max(count_of(usage.at("cache_creation_input_tokens")), write_5m + write_1h);
	return {
		.input = count_of(usage.at("input_tokens")), .cache_read = count_of(usage.at("cache_read_input_tokens")),
		.cache_write_5m = write_5m, .cache_write_1h = write_1h, .cache_write_unknown = written - write_5m - write_1h,
		.output = count_of(usage.at("output_tokens")),
	};
}

//上から順に読み、同じ返事の行 (流れてくる途中の累計) を 1 つにまとめる
class ClaudeLogReader {
public:
	explicit ClaudeLogReader(const std::string& path) : path_(path), file_id_(file_id(path)) {}

	void read(const Json& row);
	ParsedLog finish(double cutoff_ms) &&;

private:
	void add(Response response);

	std::string path_;
	std::string file_id_;
	std::optional<std::string> repo_path_;
	std::string effort_ = kUnknown;
	ProjectAttributor projects_;
	std::vector<Response> responses_;		//見つけた順
	std::unordered_map<std::string, std::size_t> index_;
};

void ClaudeLogReader::read(const Json& row) {
	if (std::optional<std::string> cwd = text_of(row.at("cwd"))) repo_path_ = std::move(cwd);
	projects_.observe(row);
	if (const std::optional<std::string> effort = text_of(row.at("effort"))) effort_ = *effort;
	const Json& message = row.at("message");
	const Json& usage = message.at("usage");
	if (!usage.is_object()) return;
	const std::string model = text_of(message.at("model")).value_or(kUnknown);
	const std::optional<WrittenTime> at = time_of(row.at("timestamp"));
	if (model == kSyntheticModel || !at) return;

	const std::string session_id = text_of(row.at("sessionId")).value_or(file_id_);
	std::optional<std::string> response_id = text_of(message.at("id"));
	if (!response_id) response_id = text_of(row.at("requestId"));
	if (!response_id) {
		const std::optional<std::string> uuid = text_of(row.at("uuid"));
		if (!uuid) return;
		response_id = session_id + ":" + *uuid;
	}
	const std::optional<std::string> agent_id = row.at("isSidechain").as_bool() ? text_of(row.at("agentId")) : std::nullopt;
	add({
		.provider = kClaudeCode, .response_id = *response_id, .session_id = session_id, .agent_id = agent_id, .family_id = session_id,
		.is_origin = file_id_ == (agent_id ? "agent-" + *agent_id : session_id),
		.source_path = path_, .occurred_at = at->text, .occurred_ms = static_cast<double>(at->ms), .usage_date = jst_date(at->ms),
		.model = model, .effort = text_of(row.at("perTurnEffort")).value_or(effort_), .repo_path = repo_path_,
		.project = projects_.current(repo_path_), .tokens = tokens_of(usage),
	});
}

void ClaudeLogReader::add(Response response) {
	const auto [found, is_new] = index_.try_emplace(response.response_id, responses_.size());
	if (is_new) {
		responses_.push_back(std::move(response));
		return;
	}
	Response& existing = responses_[found->second];
	response.project = existing.project;		//始めの行の時点のプロジェクトのまま
	existing = merge(existing, response);
}

ParsedLog ClaudeLogReader::finish(double cutoff_ms) && {
	//始めの行の時刻で決めるので、境目をまたいだ返事を途中からの分だけ数えることは無い
	std::erase_if(responses_, [&](const Response& response) { return !(response.occurred_ms >= cutoff_ms); });
	return { .session_id = std::move(file_id_), .responses = std::move(responses_) };
}

}

ParsedLog read_claude_log(const std::string& path, double cutoff_ms, const runtime::StopFlag& stop) {
	ClaudeLogReader reader(path);
	for_each_row(path, stop, [&](const Json& row) { reader.read(row); });
	return std::move(reader).finish(cutoff_ms);
}

ParsedLog read_log(const LogFile& file, double cutoff_ms, const runtime::StopFlag& stop) {
	return file.provider == kClaudeCode ? read_claude_log(file.path, cutoff_ms, stop) : read_codex_log(file.path, cutoff_ms, stop);
}

}

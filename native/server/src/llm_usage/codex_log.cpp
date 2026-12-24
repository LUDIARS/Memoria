// Domain: llm-observatory
#include <algorithm>
#include <utility>

#include "js/coerce.hpp"
#include "llm_usage/jst_calendar.hpp"
#include "llm_usage/log_lines.hpp"
#include "llm_usage/logs.hpp"
#include "llm_usage/project_attribution.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

//会話の始めからの合計
struct Totals {
	double input = 0;		//キャッシュに当たった分も入っている
	double cached = 0;
	double output = 0;		//考えた分も入っている
};

//合計が減っていたら、数え直しが始まったとみなす
double added(double current, double previous) {
	return current >= previous ? current - previous : current;
}

//token_count は合計なので、増えた分を 1 回の返事とみなす。番号も合計から作るので、しまわれた写しから読んでも同じ番号になる
class CodexLogReader {
public:
	CodexLogReader(const std::string& path, double cutoff_ms) : path_(path), cutoff_ms_(cutoff_ms), session_id_(file_id(path)) {}

	void read(const Json& row);
	ParsedLog finish() && { return { .session_id = std::move(session_id_), .responses = std::move(responses_) }; }

private:
	void read_turn(const Json& payload);
	void read_totals(const Json& row, const Json& written);

	std::string path_;
	double cutoff_ms_;
	std::string session_id_;
	std::optional<std::string> repo_path_;
	std::string model_ = kUnknown;
	std::string effort_ = kUnknown;
	Totals previous_;
	ProjectAttributor projects_;
	std::vector<Response> responses_;
};

void CodexLogReader::read(const Json& row) {
	projects_.observe(row);
	const std::string& type = row.at("type").as_string();
	const Json& payload = row.at("payload");
	if (type == "session_meta" && payload.is_object()) {
		if (std::optional<std::string> id = text_of(payload.at("id"))) session_id_ = std::move(*id);
		if (std::optional<std::string> cwd = text_of(payload.at("cwd"))) repo_path_ = std::move(cwd);
	} else if (type == "turn_context" && payload.is_object()) {
		read_turn(payload);
	} else if (type == "event_msg" && payload.at("type").as_string() == "token_count") {
		if (const Json& total = payload.at("info").at("total_token_usage"); total.is_object()) read_totals(row, total);
	}
}

void CodexLogReader::read_turn(const Json& payload) {
	if (std::optional<std::string> model = text_of(payload.at("model"))) model_ = std::move(*model);
	std::optional<std::string> effort = text_of(payload.at("effort"));
	if (!effort) effort = text_of(payload.at("reasoning_effort"));
	if (effort) effort_ = std::move(*effort);
	if (std::optional<std::string> cwd = text_of(payload.at("cwd"))) repo_path_ = std::move(cwd);
}

void CodexLogReader::read_totals(const Json& row, const Json& written) {
	const Totals current{ count_of(written.at("input_tokens")), count_of(written.at("cached_input_tokens")), count_of(written.at("output_tokens")) };
	const Totals more{ added(current.input, previous_.input), added(current.cached, previous_.cached), added(current.output, previous_.output) };
	previous_ = current;
	if (more.input == 0 && more.cached == 0 && more.output == 0) return;
	const std::optional<WrittenTime> at = time_of(row.at("timestamp"));
	if (!at || static_cast<double>(at->ms) < cutoff_ms_) return;
	responses_.push_back({
		.provider = kCodexCli,
		.response_id = session_id_ + ":" + js::to_string(current.input) + ":" + js::to_string(current.cached) + ":" + js::to_string(current.output),
		.session_id = session_id_, .agent_id = std::nullopt, .family_id = session_id_, .is_origin = true,
		.source_path = path_, .occurred_at = at->text, .occurred_ms = static_cast<double>(at->ms), .usage_date = jst_date(at->ms),
		.model = model_, .effort = effort_, .repo_path = repo_path_, .project = projects_.current(repo_path_),
		.tokens = { .input = std::max(more.input - more.cached, 0.0), .cache_read = more.cached, .output = more.output },
	});
}

}

ParsedLog read_codex_log(const std::string& path, double cutoff_ms, const runtime::StopFlag& stop) {
	CodexLogReader reader(path, cutoff_ms);
	for_each_row(path, stop, [&](const Json& row) { reader.read(row); });
	return std::move(reader).finish();
}

}

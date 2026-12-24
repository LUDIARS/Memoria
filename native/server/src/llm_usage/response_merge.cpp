// Domain: llm-observatory
#include <algorithm>

#include "llm_usage/usage.hpp"

namespace memoria::server::llm_usage {

namespace {

Tokens larger(const Tokens& a, const Tokens& b) {
	return {
		.input = std::max(a.input, b.input), .cache_read = std::max(a.cache_read, b.cache_read),
		.cache_write_5m = std::max(a.cache_write_5m, b.cache_write_5m), .cache_write_1h = std::max(a.cache_write_1h, b.cache_write_1h),
		.cache_write_unknown = std::max(a.cache_write_unknown, b.cache_write_unknown), .output = std::max(a.output, b.output),
	};
}

}

Response merge(const Response& existing, const Response& incoming) {
	Response merged = existing;
	merged.tokens = larger(existing.tokens, incoming.tokens);
	if (incoming.occurred_ms < existing.occurred_ms) {
		merged.occurred_ms = incoming.occurred_ms;
		merged.occurred_at = incoming.occurred_at;
		merged.usage_date = incoming.usage_date;
	}
	if (incoming.is_origin && !existing.is_origin) {
		merged.session_id = incoming.session_id;
		merged.agent_id = incoming.agent_id;
		merged.family_id = incoming.family_id;
		merged.source_path = incoming.source_path;
		if (incoming.repo_path) merged.repo_path = incoming.repo_path;
		merged.is_origin = true;
	} else if (!existing.repo_path) {
		merged.repo_path = incoming.repo_path;
	}
	if (existing.model == kUnknown) merged.model = incoming.model;
	if (existing.effort == kUnknown) merged.effort = incoming.effort;
	//読み直しで分かったプロジェクトは入れ直す。写しから読んだものでは上書きしない
	const bool is_reread = incoming.is_origin && (!existing.is_origin || incoming.source_path == existing.source_path);
	if (is_reread || (!existing.is_origin && !existing.project)) merged.project = incoming.project;
	return merged;
}

}

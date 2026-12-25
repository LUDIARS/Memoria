// Domain: llm-observatory
#include "llm_usage/inventory.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "llm_usage/log_files.hpp"
#include "net/known_service.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 5'000;

std::string base_of(std::string url) {
	while (url.ends_with('/')) url.pop_back();
	return url;
}

std::string failure(const char* source, int status = 0) {
	return std::string(source) + " unavailable" + (status > 0 ? " (HTTP " + std::to_string(status) + ")" : "");
}

//ホームの下の、このフォルダの全部のファイルのうち、数えるもの
template <class Accept>
double count_files(const InventoryDeps& deps, const runtime::StopFlag& stop, std::initializer_list<const char*> folders, Accept accept) {
	const std::string home = home_dir(deps.env);
	double count = 0;
	if (home.empty()) return count;
	for (const char* folder : folders) {
		for_each_file(home + "/" + folder, stop, [&](const std::filesystem::path& path) { count += accept(path) ? 1 : 0; });
	}
	return count;
}

bool is_in_memory_folder(const std::filesystem::path& file) {
	std::string path = portus::to_lower(shared::utf8_from_path(file));
	std::ranges::replace(path, '\\', '/');
	return path.find("/memory/") != std::string::npos || path.find("/memories/") != std::string::npos;
}

std::optional<double> genius_cards(const std::string& base_url, const runtime::StopFlag& stop, std::vector<std::string>& errors) {
	constexpr const char* kSource = "Genius stats";
	try {
		const portus::FetchResponse response = net::call_service({ .url = base_of(base_url) + "/api/clone/stats", .headers = {}, .body = std::nullopt, .timeout_ms = kTimeoutMs }, stop);
		if (!response.ok()) {
			errors.push_back(failure(kSource, response.status));
			return std::nullopt;
		}
		const Json body = net::service_json(response);
		const Json& total = js::property(body, "total");
		if (total.is_number()) return total.as_number();
		errors.push_back(failure(kSource) + " (invalid response)");
	} catch (const std::exception&) {
		errors.push_back(failure(kSource));
	}
	return std::nullopt;
}

Json runtime_view(const std::string& configured_model, Json models) {
	const bool is_available = !models.items().empty();
	return Json::array({ Json::object({ { "configuredModel", configured_model }, { "available", is_available }, { "models", std::move(models) } }) });
}

//GET {番地}/models の答えのうち、名前だけ
Json model_ids(const Json& body) {
	const Json& data = js::property(body, "data");
	if (!data.is_null() && !data.is_array()) throw std::runtime_error("data is not an array");
	Json out = Json::array();
	for (const Json& model : data.items()) {
		if (const Json& id = js::property(model, "id"); id.is_string()) out.push_back(Json::object({ { "id", id } }));
	}
	return out;
}

Json local_models(const llm::Config& config, const runtime::StopFlag& stop, std::vector<std::string>& errors) {
	constexpr const char* kSource = "Local LLM";
	portus::HeaderList headers;
	if (!config.gamma_api_key.empty()) headers.emplace_back("Authorization", "Bearer " + config.gamma_api_key);
	try {
		const portus::FetchResponse response = net::call_service({ .url = base_of(config.gamma_base_url) + "/models", .headers = headers, .body = std::nullopt, .timeout_ms = kTimeoutMs }, stop);
		if (response.ok()) return runtime_view(config.gamma_model, model_ids(net::service_json(response)));
		errors.push_back(failure(kSource, response.status));
	} catch (const std::exception&) {
		errors.push_back(failure(kSource));
	}
	return runtime_view(config.gamma_model, Json::array());
}

}

InventorySnapshot capture_inventory(const InventoryDeps& deps, chains::Step& step) {
	InventorySnapshot snapshot;
	snapshot.local_llms = Json::array();
	std::vector<std::string>& errors = snapshot.source_errors;
	step.run({ .name = "local-files", .is_required = false, .failure = "files-unreadable" }, [&](chains::Step& unit) {
		snapshot.skill_count = count_files(deps, unit.stop(), { ".codex/skills", ".codex/plugins/cache", ".claude/skills" }, [](const std::filesystem::path& path) { return path.filename() == "SKILL.md"; });
		snapshot.memory_count = count_files(deps, unit.stop(), { ".claude/projects", ".codex/memories" }, is_in_memory_folder);
		unit.result(Json::object({ { "skills", snapshot.skill_count }, { "memories", snapshot.memory_count } }));
	});
	const std::string genius_url = deps.env("GENIUS_URL").value_or("");
	if (genius_url.empty()) errors.emplace_back("GENIUS_URL is not supplied by the Excubitor topology");
	const bool has_local_llm = !deps.llm.gamma_base_url.empty();
	if (!has_local_llm) errors.emplace_back("Gamma local LLM endpoint is not configured");
	//理由は errors にある
	const auto ask = [&](const char* name, const char* failure, const char* counted, const std::function<double(const runtime::StopFlag&)>& count) {
		(void)step.attempt({ .name = name, .failure = failure }, [&](chains::Step& unit) {
			const std::size_t known = errors.size();
			const double found = count(unit.stop());
			if (errors.size() > known) throw std::runtime_error(errors.back());
			unit.result(Json::object({ { counted, std::trunc(found) } }));
		});
	};
	if (!genius_url.empty()) {
		ask("genius-cards", "genius-unavailable", "cards", [&](const runtime::StopFlag& stop) {
			snapshot.genius_card_count = genius_cards(genius_url, stop, errors);
			return snapshot.genius_card_count.value_or(0);
		});
	}
	if (has_local_llm) {
		ask("local-models", "local-llm-unavailable", "models", [&](const runtime::StopFlag& stop) {
			snapshot.local_llms = local_models(deps.llm, stop, errors);
			return static_cast<double>(snapshot.local_llms.items().front().at("models").items().size());
		});
	}
	snapshot.captured_at = js::iso_string(static_cast<double>(portus::now_ms()));
	snapshot.judgment_log_count = deps.database.with([](db::Database& db) {
		return static_cast<double>(db.prepare("SELECT COUNT(*) FROM blackbox_decisions").first([](const auto& row) { return row.column_int64(0); }).value_or(0));
	});
	return snapshot;
}

}

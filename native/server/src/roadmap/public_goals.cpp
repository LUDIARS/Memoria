// Domain: daily-briefing
#include "roadmap/public_goals.hpp"

#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

namespace memoria::server::roadmap {

using portus::Json;

namespace {

constexpr std::size_t kMaxFileBytes = 8 * 1024 * 1024;

[[noreturn]] void fail(const std::string& label, const char* expected) {
	throw std::runtime_error(label + " must be " + expected);
}

void require_object(const Json& value, const std::string& label) {
	if (!value.is_object()) fail(label, "an object");
}

void require_text(const Json& value, const std::string& label) {
	if (!value.is_string() || portus::ecma_trim(value.as_string()).empty()) fail(label, "a non-empty string");
}

void require_percentage(const Json& value, const std::string& label) {
	const double number = value.as_number(-1);
	if (!std::isfinite(number) || number < 0 || number > 100) fail(label, "a percentage between 0 and 100");
}

void require_array(const Json& value, const std::string& label) {
	if (!value.is_array()) fail(label, "an array");
}

Json read_members(const Json& roadmap, const std::string& label) {
	const Json& members = roadmap.at("members");
	require_array(members, label + ".members");
	Json out = Json::array();
	std::size_t index = 0;
	for (const Json& member : members.items()) {
		const std::string item_label = label + ".members[" + std::to_string(index++) + "]";
		require_object(member, item_label);
		require_text(member.at("repo"), item_label + ".repo");
		require_percentage(member.at("mediumTermTarget"), item_label + ".mediumTermTarget");
		out.push_back(Json::object({ { "repo", member.at("repo") }, { "mediumTermTarget", member.at("mediumTermTarget") } }));
	}
	return out;
}

Json read_source(const std::filesystem::path& file) {
	const auto text = shared::read_file(file, kMaxFileBytes);
	if (!text) throw std::runtime_error("failed to read public roadmap source: cannot read the file");
	try {
		return Json::parse(*text);
	} catch (const portus::JsonError& error) {
		throw std::runtime_error(std::string("failed to read public roadmap source: ") + error.what());
	}
}

}

Json load_public_goals(const std::filesystem::path& services_file) {
	if (!std::filesystem::exists(services_file)) throw std::runtime_error("public roadmap source is missing: " + shared::utf8_from_path(services_file));
	const Json source = read_source(services_file);
	require_object(source, "public roadmap source");
	const Json& roadmaps = source.at("roadmaps");
	require_array(roadmaps, "public roadmap source.roadmaps");
	Json goals = Json::array();
	std::size_t index = 0;
	for (const Json& roadmap : roadmaps.items()) {
		const std::string label = "roadmaps[" + std::to_string(index++) + "]";
		require_object(roadmap, label);
		if (roadmap.at("visibility") != Json("public")) continue;
		Json members = read_members(roadmap, label);
		Json goal = Json::object();
		for (const char* key : { "id", "title", "accent", "summary" }) {
			require_text(roadmap.at(key), label + "." + key);
			goal.set(key, roadmap.at(key));
		}
		goal.set("members", std::move(members));
		goals.push_back(std::move(goal));
	}
	return Json::object({ { "goals", std::move(goals) } });
}

}

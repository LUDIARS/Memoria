// Domain: discord-integration
#include "discord/task_links.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "settings/store.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr const char* kKey = "features.discord.task_links";
constexpr std::ptrdiff_t kMaxLinks = 1000;

std::string text_or_empty(const Json& value) {
	return value.is_null() ? "" : js::to_string(value);
}

//壊れたものは、無いものとする
std::vector<TaskLink> load(db::Database& db) {
	Json saved;
	try {
		saved = Json::parse(settings::load(db).text(kKey));
	} catch (const portus::JsonError&) {
		return {};
	}
	std::vector<TaskLink> links;
	for (const Json& item : saved.items()) {
		if (!item.is_object() && !item.is_array()) continue;
		const Json& created_at = item.at("createdAt");
		TaskLink link = {
			.task_id = js::to_number(item.find("taskId")), .source_channel_id = text_or_empty(item.at("sourceChannelId")), .source_message_id = text_or_empty(item.at("sourceMessageId")),
			.reply_message_id = js::truthy(item.at("replyMessageId")) ? js::to_string(item.at("replyMessageId")) : "",
			.created_at = created_at.is_null() ? js::iso_string(static_cast<double>(portus::now_ms())) : js::to_string(created_at),
		};
		if (std::isfinite(link.task_id) && link.task_id > 0 && !link.source_message_id.empty() && !link.source_channel_id.empty()) links.push_back(std::move(link));
	}
	return links;
}

void save(db::Database& db, const std::vector<TaskLink>& links) {
	Json items = Json::array();
	const auto count = std::ssize(links);
	for (auto link = links.begin() + std::max<std::ptrdiff_t>(0, count - kMaxLinks); link != links.end(); ++link) {
		items.push_back(Json::object({
			{ "taskId", link->task_id }, { "sourceChannelId", link->source_channel_id }, { "sourceMessageId", link->source_message_id },
			{ "replyMessageId", link->reply_message_id.empty() ? Json() : Json(link->reply_message_id) }, { "createdAt", link->created_at },
		}));
	}
	settings::save(db, { { kKey, items.dump() } });
}

std::optional<TaskLink> find(db::Database& db, const std::string& message_id, std::string TaskLink::* field) {
	if (message_id.empty()) return std::nullopt;
	const std::vector<TaskLink> links = load(db);
	const auto found = std::ranges::find(links, message_id, field);
	return found == links.end() ? std::nullopt : std::optional(*found);
}

}

void remember_link(db::Database& db, const TaskLink& link) {
	std::vector<TaskLink> links = load(db);
	std::erase_if(links, [&](const TaskLink& known) { return known.task_id == link.task_id || known.source_message_id == link.source_message_id; });
	links.push_back(link);
	save(db, links);
}

void forget_link(db::Database& db, double task_id) {
	std::vector<TaskLink> links = load(db);
	std::erase_if(links, [&](const TaskLink& known) { return known.task_id == task_id; });
	save(db, links);
}

std::optional<TaskLink> link_of_source(db::Database& db, const std::string& message_id) {
	return find(db, message_id, &TaskLink::source_message_id);
}

std::optional<TaskLink> link_of_reply(db::Database& db, const std::string& message_id) {
	return find(db, message_id, &TaskLink::reply_message_id);
}

}

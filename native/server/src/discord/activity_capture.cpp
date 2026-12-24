// Domain: discord-integration
#include "discord/activity_capture.hpp"

#include <exception>
#include <optional>

#include "discord/settings.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr std::size_t kMaxContentUnits = 1000;

const Json& user_id_of(const Json& data) {
	const Json& member = data.at("member").at("user").at("id");
	return member.is_string() ? member : data.at("user_id");
}

std::string place_of(const Json& data, const std::string& user_id) {
	return data.at("guild_id").as_string() + "/" + user_id;
}

//変わったとみなす項目だけ。始まった時刻などは入れない
std::string essence_of(const Json& presence) {
	Json activities = Json::array();
	for (const Json& activity : presence.at("activities").items()) {
		Json kept = Json::array();
		for (const char* name : { "name", "type", "url", "state", "details" }) kept.push_back(activity.at(name));
		for (const char* name : { "id", "name" }) kept.push_back(activity.at("emoji").at(name));
		activities.push_back(std::move(kept));
	}
	return Json::array({ presence.at("status"), presence.at("client_status"), std::move(activities) }).dump();
}

bool has_web_address(const std::string& text) {
	return text.find("http://") != std::string::npos || text.find("https://") != std::string::npos;
}

}

void ActivityCapture::apply(const std::string& event, const Json& data, std::int64_t now_ms) {
	if (event == "MESSAGE_CREATE") message(data);
	else if (event == "PRESENCE_UPDATE") presence(data, now_ms);
	else if (event == "VOICE_STATE_UPDATE") voice(data, now_ms);
	else if (event == "MESSAGE_REACTION_ADD") reaction(data);
	else if (event == "GUILD_CREATE") {
		const std::string guild = data.at("id").as_string() + "/";
		for (const Json& state : data.at("voice_states").items()) voice_channels_[guild + state.at("user_id").as_string()] = state.at("channel_id");
		for (const Json& state : data.at("presences").items()) presences_[guild + state.at("user").at("id").as_string()] = essence_of(state);
	}
}

void ActivityCapture::message(const Json& data) {
	const Settings settings = settings_from(database_.with(settings::load));
	const Json& author = data.at("author");
	if (!settings.captures_messages || author.at("bot").as_bool() || !settings.is_self(author.at("id").as_string())) return;
	const std::string& channel_id = data.at("channel_id").as_string();
	const std::optional<Channel> channel = channels_.find(channel_id);
	const std::string& content = data.at("content").as_string();
	save({ "discord_message", data.at("id").as_string(), content, Json::object({
		{ "channel_id", channel_id }, { "channel_name", channel ? Json(channel->name) : Json() },
		{ "attachments", data.at("attachments").items().size() }, { "has_url", has_web_address(content) },
	}) });
}

void ActivityCapture::presence(const Json& data, std::int64_t now_ms) {
	const std::string& user_id = data.at("user").at("id").as_string();
	std::string essence = essence_of(data);
	std::string& known = presences_[place_of(data, user_id)];
	if (known == essence) return;
	known = std::move(essence);
	const Settings settings = settings_from(database_.with(settings::load));
	if (!settings.captures_presence || !settings.is_self(user_id)) return;
	Json activities = Json::array();
	for (const Json& activity : data.at("activities").items()) {
		activities.push_back(Json::object({ { "name", activity.at("name") }, { "type", activity.at("type") }, { "state", activity.at("state") }, { "details", activity.at("details") } }));
	}
	save({ "discord_presence", user_id + ":" + std::to_string(now_ms), data.at("status").as_string(), Json::object({
		{ "status", data.at("status") }, { "client_status", data.at("client_status") }, { "activities", std::move(activities) },
	}) });
}

void ActivityCapture::voice(const Json& data, std::int64_t now_ms) {
	const std::string user_id = user_id_of(data).as_string();
	Json& known = voice_channels_[place_of(data, user_id)];
	const Json from = known;
	const Json& to = data.at("channel_id");
	known = to;
	const Settings settings = settings_from(database_.with(settings::load));
	if (!settings.captures_voice || !settings.is_self(user_id)) return;
	const std::string action = !js::truthy(from) && js::truthy(to) ? "join" : js::truthy(from) && !js::truthy(to) ? "leave" : "update";
	save({ "discord_voice", user_id + ":" + std::to_string(now_ms), action, Json::object({
		{ "action", action }, { "from_channel", from }, { "to_channel", to }, { "self_mute", data.at("self_mute") }, { "self_deaf", data.at("self_deaf") },
		{ "streaming", data.at("self_stream").as_bool() }, { "self_video", data.at("self_video") },
	}) });
}

void ActivityCapture::reaction(const Json& data) {
	const Settings settings = settings_from(database_.with(settings::load));
	const std::string user_id = user_id_of(data).as_string();
	if (!settings.captures_reactions || !settings.is_self(user_id)) return;
	const Json& emoji = data.at("emoji");
	const std::string& name = emoji.at("name").as_string();
	const std::string& message_id = data.at("message_id").as_string();
	save({ "discord_reaction", user_id + ":" + message_id + ":" + name, name, Json::object({
		{ "message_id", message_id }, { "channel_id", data.at("channel_id") }, { "emoji", emoji.at("name").is_null() ? emoji.at("id") : emoji.at("name") },
	}) });
}

//残せなくても、ほかの働きは止めない
void ActivityCapture::save(Activity activity) const {
	activity.content = js::slice_units(activity.content, kMaxContentUnits);
	try {
		database_.with([&](db::Database& db) { record_(db, activity); });
	} catch (const std::exception& error) {
		log_.warn("[discord] could not record " + activity.kind + ": " + error.what());
	}
}

}

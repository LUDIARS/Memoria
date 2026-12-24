// Domain: discord-integration
#include "discord/messenger.hpp"

#include <exception>
#include <utility>

namespace memoria::server::discord {

using portus::Json;

namespace {

constexpr int kButton = 2;
constexpr int kActionRow = 1;

Json guarded(Json message) {
	if (message.find("allowed_mentions")) return message;
	Json mentions = Json::object({ { "parse", Json::array() } });
	if (message.find("message_reference")) mentions.set("replied_user", true);
	message.set("allowed_mentions", std::move(mentions));
	return message;
}

std::string messages_of(const std::string& channel_id) {
	return "/channels/" + channel_id + "/messages";
}

}

Json text_message(const std::string& text) {
	return Json::object({ { "content", text } });
}

Json button(const std::string& id, const std::string& label, int style) {
	return Json::object({ { "type", kButton }, { "custom_id", id }, { "label", label }, { "style", style } });
}

Json button_row(Json buttons) {
	return Json::array({ Json::object({ { "type", kActionRow }, { "components", std::move(buttons) } }) });
}

std::optional<Channel> Messenger::find_channel(const std::string& id) {
	if (std::optional<Channel> known = channels_.find(id)) return known;
	try {
		const Channel channel = channel_from(rest_.call({ .method = "GET", .path = "/channels/" + id, .bucket = "GET /channels/" + id }), "");
		if (channel.id.empty()) return std::nullopt;
		channels_.add(channel);
		return channel;
	} catch (const std::exception&) {
		return std::nullopt;
	}
}

bool Messenger::is_text_channel(const std::string& id) {
	const std::optional<Channel> channel = find_channel(id);
	return channel && channel->type == kTextChannel;
}

std::string Messenger::create_channel(const std::string& guild_id, const std::string& name, int type, const std::optional<std::string>& parent_id) {
	Json body = Json::object({ { "name", name }, { "type", type } });
	if (parent_id) body.set("parent_id", *parent_id);
	const std::string path = "/guilds/" + guild_id + "/channels";
	Channel channel = channel_from(rest_.call({ .method = "POST", .path = path, .bucket = "POST " + path, .body = std::move(body) }), guild_id);
	const std::string id = channel.id;
	channels_.add(std::move(channel));
	return id;
}

void Messenger::set_commands(const std::string& application_id, const std::string& guild_id, Json commands) {
	const std::string path = "/applications/" + application_id + "/guilds/" + guild_id + "/commands";
	rest_.call({ .method = "PUT", .path = path, .bucket = "PUT " + path, .body = std::move(commands) });
}

std::string Messenger::send(const std::string& channel_id, Json message) {
	const std::string path = messages_of(channel_id);
	return rest_.call({ .method = "POST", .path = path, .bucket = "POST " + path, .body = guarded(std::move(message)) }).at("id").as_string();
}

std::string Messenger::reply_to(const std::string& channel_id, const std::string& message_id, Json message) {
	message.set("message_reference", Json::object({ { "message_id", message_id }, { "fail_if_not_exists", true } }));
	return send(channel_id, std::move(message));
}

void Messenger::edit(const std::string& channel_id, const std::string& message_id, Json message) {
	const std::string path = messages_of(channel_id);
	rest_.call({ .method = "PATCH", .path = path + "/" + message_id, .bucket = "PATCH " + path, .body = guarded(std::move(message)) });
}

void Messenger::remove(const std::string& channel_id, const std::string& message_id) {
	const std::string path = messages_of(channel_id);
	rest_.call({ .method = "DELETE", .path = path + "/" + message_id, .bucket = "DELETE " + path });
}

void Messenger::add_check_mark(const std::string& channel_id, const std::string& message_id) {
	constexpr const char* kCheckMark = "%E2%9C%85";		//✅
	const std::string path = messages_of(channel_id);
	rest_.call({ .method = "PUT", .path = path + "/" + message_id + "/reactions/" + kCheckMark + "/@me", .bucket = "PUT " + path + "/reactions" });
}

void Messenger::answer(const std::string& interaction_id, const std::string& token, int type, const std::optional<Json>& data) {
	Json body = Json::object({ { "type", type } });
	if (data) body.set("data", guarded(*data));
	rest_.call({ .method = "POST", .path = "/interactions/" + interaction_id + "/" + token + "/callback?with_response=false", .bucket = "POST /interactions", .body = std::move(body), .is_signed = false });
}

void Messenger::edit_answer(const std::string& application_id, const std::string& token, Json message) {
	rest_.call({ .method = "PATCH", .path = "/webhooks/" + application_id + "/" + token + "/messages/%40original", .bucket = "PATCH /webhooks", .body = guarded(std::move(message)), .is_signed = false });
}

}

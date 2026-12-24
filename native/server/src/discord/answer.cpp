// Domain: discord-integration
#include "discord/answer.hpp"

#include <utility>

namespace memoria::server::discord {

using portus::Json;

namespace {

enum AnswerType { kMessage = 4, kThinking = 5, kReplaceMessage = 7 };
constexpr int kOnlyForYou = 64;		//メッセージの flags

Json only_for_you(Json message) {
	message.set("flags", kOnlyForYou);
	return message;
}

}

Interaction interaction_from(const Json& data) {
	const Json& member = data.at("member").at("user").at("id");
	const Json& body = data.at("data");
	Interaction interaction = {
		.id = data.at("id").as_string(), .token = data.at("token").as_string(), .application_id = data.at("application_id").as_string(),
		.user_id = (member.is_string() ? member : data.at("user").at("id")).as_string(), .channel_id = data.at("channel_id").as_string(),
		.command = body.at("name").as_string(), .button_id = body.at("custom_id").as_string(), .options = Json::object(), .message = data.at("message"),
	};
	for (const Json& option : body.at("options").items()) interaction.options.set(option.at("name").as_string(), option.at("value"));
	return interaction;
}

void Answer::say(const std::string& text) {
	if (!is_answered_) answer(kMessage, text_message(text));
}

void Answer::say_privately(const std::string& text) {
	if (!is_answered_) answer(kMessage, only_for_you(text_message(text)));
}

void Answer::think() {
	answer(kThinking, Json::object());
}

void Answer::think_privately() {
	answer(kThinking, only_for_you(Json::object()));
}

void Answer::complete(Json message) {
	messenger_.edit_answer(interaction_.application_id, interaction_.token, std::move(message));
}

void Answer::replace_message(Json message) {
	answer(kReplaceMessage, std::move(message));
}

void Answer::answer(int type, const Json& data) {
	messenger_.answer(interaction_.id, interaction_.token, type, data);
	is_answered_ = true;
}

}

#include "discord/gateway_protocol.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace memoria::server::discord {

using portus::Json;

namespace {

enum Opcode {
	kDispatch = 0,
	kHeartbeat = 1,
	kIdentify = 2,
	kResume = 6,
	kReconnect = 7,
	kInvalidSession = 9,
	kHello = 10,
	kHeartbeatAck = 11,
};

constexpr std::int64_t kMinHeartbeatMs = 100;			//相手の書いた間隔が小さすぎても、送り続けない
constexpr std::int64_t kMaxHeartbeatMs = 10 * 60 * 1000;

#ifdef _WIN32
constexpr const char* kOs = "win32";
#else
constexpr const char* kOs = "linux";
#endif

//大きすぎる数を整数にしない
std::int64_t whole_number(const Json& value, std::int64_t otherwise) {
	constexpr double kMaxSafeInteger = 9007199254740991.0;
	const double number = value.as_number(-1);
	return number >= 0 && number <= kMaxSafeInteger ? static_cast<std::int64_t>(number) : otherwise;
}

std::string message(Opcode op, Json data) {
	return Json::object({ { "op", static_cast<int>(op) }, { "d", std::move(data) } }).dump();
}

}

void GatewayProtocol::connected() {
	is_acknowledged_ = true;
}

GatewayProtocol::Reaction GatewayProtocol::receive(std::string_view text) {
	Reaction reaction;
	Json payload;
	try {
		payload = Json::parse(text);
	} catch (const portus::JsonError&) {
		return reaction;
	}
	switch (whole_number(payload.at("op"), -1)) {
	case kDispatch:
		dispatch(payload, reaction);
		break;
	case kHeartbeat:
		reaction.replies.push_back(heartbeat());
		is_acknowledged_ = false;
		break;
	case kReconnect:
		reaction.recovery = Recovery::resume;
		break;
	case kInvalidSession:
		//true なら、同じ接続のまま続きを頼み直せる
		if (payload.at("d").as_bool() && session_) reaction.replies.push_back(resume());
		else {
			session_.reset();
			reaction.recovery = Recovery::identify;
		}
		break;
	case kHello:
		reaction.heartbeat_interval_ms = std::clamp(whole_number(payload.at("d").at("heartbeat_interval"), kMaxHeartbeatMs), kMinHeartbeatMs, kMaxHeartbeatMs);
		reaction.replies.push_back(session_ ? resume() : identify());
		break;
	case kHeartbeatAck:
		is_acknowledged_ = true;
		break;
	default:
		break;
	}
	return reaction;
}

void GatewayProtocol::dispatch(const Json& payload, Reaction& reaction) {
	const std::string& type = payload.at("t").as_string();
	const Json& data = payload.at("d");
	const std::int64_t sequence = whole_number(payload.at("s"), 0);
	if (type == "READY") session_ = Session{ data.at("session_id").as_string(), data.at("resume_gateway_url").as_string(), sequence };
	else if (session_) session_->sequence = std::max(session_->sequence, sequence);
	reaction.event = GatewayEvent{ type, data };
}

GatewayProtocol::Reaction GatewayProtocol::heartbeat_due() {
	Reaction reaction;
	if (!is_acknowledged_) {
		reaction.recovery = Recovery::resume;
		return reaction;
	}
	is_acknowledged_ = false;
	reaction.replies.push_back(heartbeat());
	return reaction;
}

Recovery GatewayProtocol::closed(int code) {
	//認証の失敗・shard の間違い・知らない版・許していない intents
	constexpr std::array kHopeless = { 4004, 4010, 4011, 4012, 4013, 4014 };
	//ふつうの終わり・identify の前後の間違い・番号の食い違い・送りすぎ
	constexpr std::array kFresh = { 1000, 4003, 4005, 4007, 4008 };
	const auto is_in = [code](const auto& codes) { return std::ranges::find(codes, code) != codes.end(); };
	if (is_in(kHopeless)) {
		session_.reset();
		return Recovery::give_up;
	}
	if (is_in(kFresh)) session_.reset();
	return session_ ? Recovery::resume : Recovery::identify;
}

std::string GatewayProtocol::heartbeat() const {
	return message(kHeartbeat, session_ ? Json(session_->sequence) : Json());
}

std::string GatewayProtocol::identify() const {
	return message(kIdentify, Json::object({
		{ "token", token_ }, { "properties", Json::object({ { "browser", "memoria" }, { "device", "memoria" }, { "os", kOs } }) },
		{ "intents", kIntents }, { "compress", false }, { "shard", Json::array({ 0, 1 }) },
	}));
}

std::string GatewayProtocol::resume() const {
	return message(kResume, Json::object({ { "token", token_ }, { "seq", session_->sequence }, { "session_id", session_->id } }));
}

}

// Domain: discord-integration
#pragma once
//Discord の Gateway (v10・JSON・圧縮なし) のやりとりの決まり。ソケットも時計も知らない
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::discord {

//受け取る出来事の種類 (Gateway Intents)
enum Intent : std::uint32_t {
	kGuilds = 1U << 0,
	kGuildMembers = 1U << 1,			//Developer Portal で許しておかないと、つなげない
	kGuildVoiceStates = 1U << 7,
	kGuildPresences = 1U << 8,			//同上
	kGuildMessages = 1U << 9,
	kGuildMessageReactions = 1U << 10,
	kDirectMessages = 1U << 12,
	kMessageContent = 1U << 15,			//同上
};
inline constexpr std::uint32_t kIntents = kGuilds | kGuildMembers | kGuildVoiceStates | kGuildPresences | kGuildMessages | kGuildMessageReactions | kDirectMessages | kMessageContent;

//つなぎ直したときに、途切れた所から続きを受け取るための控え
struct Session {
	std::string id;
	std::string resume_url;
	std::int64_t sequence = 0;
};

struct GatewayEvent {
	std::string type;		//"MESSAGE_CREATE" など
	portus::Json data;
};

enum class Recovery {
	none,			//つないだまま
	resume,			//切って、続きから
	identify,		//切って、始めから
	give_up,		//token や権限が違う。つなぎ直しても同じ
};

class GatewayProtocol {
public:
	explicit GatewayProtocol(std::string token) : token_(std::move(token)) {}

	//新しくつないだとき。前の控えはそのまま使う
	void connected();

	struct Reaction {
		std::vector<std::string> replies;						//送る文
		std::optional<std::int64_t> heartbeat_interval_ms;		//心拍を始める間隔
		std::optional<GatewayEvent> event;
		Recovery recovery = Recovery::none;
	};
	//届いた文。読めないものは無視する
	[[nodiscard]] Reaction receive(std::string_view text);
	//心拍の時刻が来た。前の心拍に返事が無ければ、相手はもういないので resume
	[[nodiscard]] Reaction heartbeat_due();
	//相手が切った (code は WebSocket の番号。つながりもしなかったときは 1006)
	[[nodiscard]] Recovery closed(int code);

	//続きから始められるときの控え
	[[nodiscard]] const std::optional<Session>& session() const { return session_; }
	void forget_session() { session_.reset(); }

private:
	[[nodiscard]] std::string heartbeat() const;
	[[nodiscard]] std::string identify() const;
	[[nodiscard]] std::string resume() const;
	void dispatch(const portus::Json& payload, Reaction& reaction);

	std::string token_;
	std::optional<Session> session_;
	bool is_acknowledged_ = true;
};

}

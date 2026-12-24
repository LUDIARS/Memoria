// Domain: discord-integration
#include "discord/gateway.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include <portus/crypto.hpp>
#include <portus/ws.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::discord {

namespace {

constexpr std::size_t kMaxMessageBytes = 32 * 1024 * 1024;		//サーバーの全部のチャンネルと人が 1 通で届く
constexpr int kDroppedConnection = 1006;
constexpr int kKeepSession = 4200;			//1000 で閉じると、続きから始められなくなる
constexpr int kNormalClosure = 1000;
constexpr int kMaxDoublings = 16;
constexpr int kMaxFailedResumes = 5;		//続きから始められないままなら、始めからにする

const char* word(Recovery recovery) {
	switch (recovery) {
	case Recovery::resume: return "resume";
	case Recovery::identify: return "reconnect";
	case Recovery::give_up: return "give up";
	case Recovery::none: break;
	}
	return "none";
}

std::chrono::milliseconds retry_delay(const GatewayPace& pace, int failures) {
	const auto grown = pace.first_retry * (1LL << std::min(failures, kMaxDoublings));
	return std::min<std::chrono::milliseconds>(grown, pace.longest_retry);
}

}

Gateway::Gateway(GatewayDeps deps) : deps_(std::move(deps)), protocol_(deps_.token) {}

Gateway::~Gateway() {
	stop();
}

void Gateway::start() {
	if (!runner_.joinable()) runner_ = std::thread([this] { run(); });
}

void Gateway::stop() {
	{
		const std::lock_guard lock(mutex_);
		is_stopping_ = true;
	}
	changed_.notify_all();
	if (runner_.joinable()) runner_.join();
}

void Gateway::run() {
	int failures = 0;
	do {
		try {
			const Ending ending = stay_connected();
			if (ending.recovery == Recovery::none) return;		//止めるとき
			if (ending.recovery == Recovery::give_up) {
				deps_.log.error("[discord] つなげません。token と、Developer Portal の Privileged Gateway Intents を確かめてください");
				return;
			}
			failures = ending.was_established ? 0 : failures + 1;
			deps_.log.warn(std::string("[discord] disconnected: ") + word(ending.recovery));
		} catch (const runtime::Stopped&) {
			return;
		} catch (const std::exception& error) {
			++failures;
			deps_.log.warn(std::string("[discord] connection failed: ") + error.what());
		}
	} while (pause(retry_delay(deps_.pace, failures)));
}

Gateway::Ending Gateway::stay_connected() {
	std::string url;
	if (protocol_.session()) url = protocol_.session()->resume_url;
	else {
		if (last_identify_) {
			const auto rest = std::chrono::ceil<std::chrono::milliseconds>(*last_identify_ + deps_.pace.between_identifies - std::chrono::steady_clock::now());
			if (rest.count() > 0 && !pause(rest)) return {};
		}
		const std::optional<std::string> found = deps_.find_url();
		if (!found) return { .recovery = Recovery::give_up };
		url = *found;
		last_identify_ = std::chrono::steady_clock::now();
	}
	if (!url.starts_with("wss://") && !(deps_.allows_plain_text && url.starts_with("ws://"))) {
		protocol_.forget_session();
		throw std::runtime_error("the gateway address is not wss://");
	}
	while (url.ends_with('/')) url.pop_back();
	url += "/?v=10&encoding=json";

	{
		const std::lock_guard lock(mutex_);
		ending_.reset();
	}
	loop_.loop().dispatch_sync([&] { open(url); });
	Ending ending;
	{
		std::unique_lock lock(mutex_);
		changed_.wait(lock, [this] { return is_stopping_ || ending_; });
		if (ending_) ending = *ending_;
		if (is_stopping_) ending.recovery = Recovery::none;
	}
	//続けるなら、続きから始められる閉じ方をする
	const int code = ending.recovery == Recovery::none || !protocol_.session() ? kNormalClosure : kKeepSession;
	loop_.loop().dispatch_sync([&] { close(code); });
	failed_resumes_ = ending.recovery == Recovery::resume && !ending.was_established ? failed_resumes_ + 1 : 0;
	if (failed_resumes_ >= kMaxFailedResumes) {
		protocol_.forget_session();
		failed_resumes_ = 0;
	}
	return ending;
}

bool Gateway::pause(std::chrono::milliseconds time) {
	std::unique_lock lock(mutex_);
	return !changed_.wait_for(lock, time, [this] { return is_stopping_; });
}

void Gateway::open(const std::string& url) {
	is_established_ = false;
	protocol_.connected();
	timers_.push_back(loop_.loop().set_timer(static_cast<int>(deps_.pace.establishing.count()), [this] {
		if (!is_established_) end(Recovery::identify);
	}));
	portus::WebSocketClientOptions options;
	options.max_payload = kMaxMessageBytes;
	try {
		socket_ = portus::connect_websocket(loop_.loop(), url, options);
	} catch (const std::invalid_argument&) {
		end(protocol_.closed(kDroppedConnection));
		return;
	}
	socket_->on_message = [this](std::string_view text, bool is_binary) {
		if (!is_binary) react(protocol_.receive(text));
	};
	socket_->on_error = [log = deps_.log](const std::string& reason) { log.warn("[discord] gateway: " + reason); };
	socket_->on_close = [this](int code, std::string_view) {
		deps_.log.info("[discord] gateway closed: code=" + std::to_string(code));
		end(protocol_.closed(code));
	};
}

void Gateway::close(int code) {
	for (const std::uint64_t timer : timers_) loop_.loop().cancel_timer(timer);
	timers_.clear();
	if (!socket_) return;
	socket_->on_message = nullptr;
	socket_->on_error = nullptr;
	socket_->on_close = nullptr;
	socket_->close(code);
	socket_.reset();
}

void Gateway::react(GatewayProtocol::Reaction reaction) {
	for (const std::string& reply : reaction.replies) socket_->send(reply);
	if (reaction.heartbeat_interval_ms) start_heartbeat(*reaction.heartbeat_interval_ms);
	if (reaction.event) {
		if (reaction.event->type == "READY" || reaction.event->type == "RESUMED") is_established_ = true;
		deps_.on_event(std::move(*reaction.event));
	}
	if (reaction.recovery != Recovery::none) end(reaction.recovery);
}

//全部の Bot が同時に打たないように、1 度目だけは間隔の中のどこかにする
void Gateway::start_heartbeat(std::int64_t interval_ms) {
	const int interval = static_cast<int>(interval_ms);
	const std::string dice = portus::random_bytes(1);
	const int first = interval * static_cast<unsigned char>(dice.at(0)) / 256;
	timers_.push_back(loop_.loop().set_timer(first, [this, interval] {
		react(protocol_.heartbeat_due());
		timers_.push_back(loop_.loop().set_timer(interval, [this] { react(protocol_.heartbeat_due()); }, true));
	}));
}

void Gateway::end(Recovery recovery) {
	{
		const std::lock_guard lock(mutex_);
		if (ending_) return;
		ending_ = Ending{ recovery, is_established_ };
	}
	changed_.notify_all();
}

}

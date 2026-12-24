// Domain: location-and-presence
#include "mqtt/broker.hpp"

#include <exception>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

#include "http/machine_names.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::mqtt {

namespace {

constexpr std::size_t kMaxPeers = 64;
constexpr std::size_t kMaxUnsentBytes = 64 * 1024;
constexpr int kWatchMs = 1000;

}

Broker::Broker(portus::EventLoop& loop, BrokerSettings settings, Receive on_message, portus::Logger log)
	: loop_(loop), settings_(std::move(settings)), on_message_(std::move(on_message)), log_(std::move(log)) {
	portus::net_init();
	listener_ = portus::listen_tcp(settings_.host, settings_.port);
	portus::set_nonblocking(listener_.fd);
	loop_.add(listener_.fd, portus::kRead, [this](unsigned) { accept(); });
	watch_ = loop_.set_timer(kWatchMs, [this] { drop_silent(); }, true);
}

Broker::~Broker() {
	loop_.cancel_timer(watch_);
	loop_.remove(listener_.fd);
	portus::close_socket(listener_.fd);
	for (auto& [id, peer] : std::exchange(peers_, {})) {
		peer.socket->set_on_close({});
		peer.socket->close();
	}
}

void Broker::accept() {
	for (;;) {
		std::string address;
		const portus::socket_t socket = portus::accept_tcp(listener_.fd, &address);
		if (socket == portus::kInvalidSocket) return;
		//HTTP の経路と同じく、この端末と Tailscale の端末からだけ受ける
		if (!http::is_known_address(address, http::current_machine_names())) {
			portus::close_socket(socket);
			log_.warn("[mqtt-broker] refused a connection from outside this machine and its tailnet");
			continue;
		}
		if (peers_.size() >= kMaxPeers) {
			portus::close_socket(socket);
			log_.warn("[mqtt-broker] refused a connection: too many clients");
			continue;
		}
		const std::uint64_t id = next_id_++;
		const auto conn = std::make_shared<portus::TcpConn>(loop_, socket, kMaxUnsentBytes);
		conn->set_on_data([this, id](const char* data, std::size_t size) { receive(id, { data, size }); });
		conn->set_on_close([this, id] { peers_.erase(id); });
		peers_.emplace(id, Peer{ conn, Session(settings_.login, on_message_, Session::Clock::now()) });
		conn->start();
	}
}

void Broker::receive(std::uint64_t id, std::string_view chunk) {
	const auto found = peers_.find(id);
	if (found == peers_.end()) return;
	const std::shared_ptr<portus::TcpConn> socket = found->second.socket;		//閉じると peers_ から消える
	Session& session = found->second.session;
	const bool was_connected = session.is_connected();
	try {
		const Session::Reaction reaction = session.receive(chunk, Session::Clock::now());
		if (!was_connected && session.is_connected()) welcome(id, session.client_id());
		if (!reaction.reply.empty()) socket->write(reaction.reply);
		if (reaction.is_over) socket->end();
	} catch (const portus::MqttProtocolError& error) {
		log_.warn(std::string("[mqtt-broker] client error: ") + error.what());
		socket->close();
	}
}

//同じ名前でつなぎ直してきたら、前のほうを切る
void Broker::welcome(std::uint64_t id, const std::string& client_id) {
	log_.info("[mqtt-broker] client connected: " + portus::json_quote(client_id));
	if (client_id.empty()) return;
	std::vector<std::shared_ptr<portus::TcpConn>> replaced;
	for (const auto& [other, peer] : peers_) {
		if (other != id && peer.session.is_connected() && peer.session.client_id() == client_id) replaced.push_back(peer.socket);
	}
	for (const auto& socket : replaced) socket->close();
}

void Broker::drop_silent() {
	const Session::Clock::time_point now = Session::Clock::now();
	std::vector<std::shared_ptr<portus::TcpConn>> silent;
	for (const auto& [id, peer] : peers_) {
		if (peer.session.is_silent(now)) silent.push_back(peer.socket);
	}
	for (const auto& socket : silent) socket->close();
}

}

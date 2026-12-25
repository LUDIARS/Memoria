// Domain: service-runtime
#include "chains/connections.hpp"

#include <algorithm>
#include <utility>

namespace memoria::server::chains {

std::uint64_t Connections::add_http(HttpAnswer answer) {
	const std::uint64_t id = next_http_;
	next_http_ += 2;
	all_.emplace(id, std::move(answer));
	return id;
}

std::size_t Connections::http_count() const {
	return static_cast<std::size_t>(std::ranges::count_if(all_, [](const auto& item) { return std::holds_alternative<HttpAnswer>(item.second); }));
}

Screen* Connections::screen(std::uint64_t id) {
	const auto found = all_.find(id);
	return found == all_.end() ? nullptr : std::get_if<Screen>(&found->second);
}

void Connections::deliver(const portus::ChainOutgoing& frame) {
	if (const Screen* to = screen(frame.to.connection)) to->socket->send(portus::chain_screen_message(frame));
	else answer(frame.to.connection, portus::chain_http_answer(frame));
}

void Connections::answer(std::uint64_t id, portus::ChainHttpAnswer answer) {
	const auto found = all_.find(id);
	if (found == all_.end()) return;
	std::get<HttpAnswer>(found->second).set_value(std::move(answer));
	all_.erase(found);
}

void Connections::release(const portus::ChainDestination& destination) {
	if (Screen* to = screen(destination.connection)) to->waiting.erase(destination.request_id);
}

}

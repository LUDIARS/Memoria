// Domain: network-monitor
#include "packet_monitor/reverse_names.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <deque>
#include <exception>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

#include <portus/socket.hpp>

#include "net/ip_address.hpp"

namespace memoria::server::packet_monitor {

namespace {

constexpr std::size_t kMaxWorkers = 32;

struct Question {
	std::string address;
	bool is_started = false;
	bool is_given_up = false;
	std::optional<std::string> name;
};

template <class Socket>
std::string ask_system(const Socket& address) {
	char name[NI_MAXHOST] = {};
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): ソケット API は sockaddr* で受け取る (§C2.5)
	const int code = getnameinfo(reinterpret_cast<const sockaddr*>(&address), static_cast<socklen_t>(sizeof address), name, static_cast<unsigned>(sizeof name), nullptr, 0, NI_NAMEREQD);
	return code == 0 ? name : "";
}

}

struct ReverseNames::State {
	explicit State(ReverseLookup lookup_) : lookup(std::move(lookup_)) {}

	const ReverseLookup lookup;
	std::mutex mutex;
	std::condition_variable answered;
	std::unordered_map<std::string, std::string> known;
	std::deque<std::shared_ptr<Question>> waiting;
	std::size_t workers = 0;

	//待っている質問が無くなるまで答え続ける
	void answer_all() {
		std::unique_lock lock(mutex);
		while (!waiting.empty()) {
			const std::shared_ptr<Question> question = std::move(waiting.front());
			waiting.pop_front();
			if (question->is_given_up) continue;
			question->is_started = true;
			lock.unlock();
			std::string name;
			try {
				name = lookup(question->address);
			} catch (const std::exception&) {
				name.clear();		//引けなかったのと同じに扱う
			}
			lock.lock();
			question->name = std::move(name);
			answered.notify_all();
		}
		--workers;
	}
};

std::string system_reverse_lookup(const std::string& address) {
	const std::optional<net::IpAddress> ip = net::parse_ip_address(address);
	if (!ip) return "";
	portus::net_init();
	if (ip->family == net::IpAddress::Family::v4) {
		sockaddr_in v4{};
		v4.sin_family = AF_INET;
		std::memcpy(&v4.sin_addr, ip->bytes.data(), sizeof v4.sin_addr);
		return ask_system(v4);
	}
	sockaddr_in6 v6{};
	v6.sin6_family = AF_INET6;
	std::memcpy(&v6.sin6_addr, ip->bytes.data(), sizeof v6.sin6_addr);
	return ask_system(v6);
}

ReverseNames::ReverseNames(ReverseLookup lookup) : state_(std::make_shared<State>(std::move(lookup))) {}

std::unordered_map<std::string, std::string> ReverseNames::names_of(const std::vector<std::string>& addresses, std::chrono::milliseconds patience, bool ignore_known) {
	State& state = *state_;
	std::unordered_map<std::string, std::string> names;
	std::vector<std::shared_ptr<Question>> asked;
	std::unique_lock lock(state.mutex);
	for (const std::string& address : addresses) {
		if (!names.try_emplace(address).second) continue;
		if (const auto known = state.known.find(address); known != state.known.end() && !ignore_known) {
			names[address] = known->second;
			continue;
		}
		asked.push_back(std::make_shared<Question>(Question{ .address = address, .is_started = false, .is_given_up = false, .name = {} }));
		state.waiting.push_back(asked.back());
		if (state.workers < kMaxWorkers) {
			std::thread([shared = state_] { shared->answer_all(); }).detach();
			++state.workers;
		}
	}
	(void)state.answered.wait_for(lock, patience, [&] { return std::ranges::all_of(asked, [](const auto& question) { return question->name.has_value(); }); });
	for (const std::shared_ptr<Question>& question : asked) {
		question->is_given_up = true;
		names[question->address] = question->name.value_or("");
		//順番が回ってこなかったものは、次に聞かれたときに引く
		if (question->is_started) state.known[question->address] = names[question->address];
	}
	return names;
}

}

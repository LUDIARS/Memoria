// Domain: network-monitor
#include "packet_monitor/capture_log.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/text.hpp>

namespace memoria::server::packet_monitor {

namespace {

constexpr std::uintmax_t kMaxReadBytes = 32 * 1024 * 1024;		//日が経つと数 GB になるので、新しい所だけを見る

//raw.tsv の列
enum Column : std::size_t { kTime, kProtocol, kSource, kDestination, kTcpSource, kTcpDestination, kUdpSource, kUdpDestination, kServerName, kHttpHost, kDnsQuery, kColumnCount };
using Fields = std::array<std::string_view, kColumnCount>;

std::string read_tail(const std::filesystem::path& path) {
	std::ifstream file(path, std::ios::binary | std::ios::ate);
	const auto size = static_cast<std::streamoff>(file.tellg());
	if (!file || size < 0) throw std::runtime_error("raw.tsv を開けません");
	const auto length = std::min(size, static_cast<std::streamoff>(kMaxReadBytes));
	file.seekg(size - length);
	std::string text(static_cast<std::size_t>(length), '\0');
	file.read(text.data(), length);
	text.resize(static_cast<std::size_t>(file.gcount()));
	return text;
}

//列が足りなければ nullopt。多い分は見ない
std::optional<Fields> split_fields(std::string_view line) {
	Fields fields;
	std::size_t at = 0;
	for (std::size_t i = 0; i < fields.size(); ++i) {
		const std::size_t tab = line.find('\t', at);
		fields[i] = line.substr(at, tab == std::string_view::npos ? tab : tab - at);
		if (tab == std::string_view::npos) return i + 1 == fields.size() ? std::optional(fields) : std::nullopt;
		at = tab + 1;
	}
	return fields;
}

bool is_before(std::string_view time, double since_epoch) {
	if (!(since_epoch > 0) || time.empty()) return false;
	const std::optional<double> seconds = portus::js_number(time);
	return seconds && std::isfinite(*seconds) && std::floor(*seconds) < since_epoch;
}

std::string_view first_filled(std::string_view first, std::string_view second, std::string_view third = {}) {
	if (!first.empty()) return first;
	return second.empty() ? third : second;
}

std::string flow_key(std::string_view protocol, std::string_view address, std::string_view port) {
	std::string key(protocol);
	key.append("|").append(address).append(":").append(port);
	return key;
}

class Counter {
public:
	Counter(const std::set<std::string, std::less<>>& local_addresses, double since_epoch) : local_(local_addresses), since_epoch_(since_epoch) {}

	void add(std::string_view line) {
		const std::optional<Fields> found = split_fields(line);
		if (!found || is_before((*found)[kTime], since_epoch_)) return;
		const Fields& field = *found;
		const bool is_from_here = is_local(field[kSource]);
		const bool is_to_here = is_local(field[kDestination]);
		if (is_from_here && is_to_here) {
			++traffic_.self_loop;
		} else if (is_from_here) {
			const std::string_view hint = first_filled(field[kServerName], field[kHttpHost], field[kDnsQuery]);
			++traffic_.outbound[flow_key(field[kProtocol], field[kDestination], first_filled(field[kTcpDestination], field[kUdpDestination])).append("|").append(hint)];
			if (!hint.empty()) ++traffic_.outbound_hints[std::string(hint)];
			++traffic_.outbound_total;
		} else if (is_to_here) {
			++traffic_.inbound[flow_key(field[kProtocol], field[kSource], first_filled(field[kTcpSource], field[kUdpSource]))];
			++traffic_.inbound_total;
		} else {
			++traffic_.off_adapter;
		}
	}

	[[nodiscard]] Traffic take() { return std::move(traffic_); }

private:
	[[nodiscard]] bool is_local(std::string_view address) const { return !address.empty() && local_.contains(address); }

	const std::set<std::string, std::less<>>& local_;
	const double since_epoch_;
	Traffic traffic_;
};

//text から sep の手前までを取り、text を sep の後ろへ進める。無ければ全部
std::string take_until(std::string_view& text, char sep) {
	const std::size_t at = text.find(sep);
	const std::string part(text.substr(0, at));
	text = at == std::string_view::npos ? std::string_view() : text.substr(at + 1);
	return part;
}

}

Traffic read_traffic(const std::filesystem::path& path, const std::set<std::string, std::less<>>& local_addresses, double since_epoch) {
	const std::string text = portus::utf8_decode_lossy(read_tail(path), false);
	Counter counter(local_addresses, since_epoch);
	//1 行目は、見出しか、途中から読んだ行なので捨てる
	for (std::size_t end = text.find('\n'); end != std::string::npos;) {
		const std::size_t start = end + 1;
		end = text.find('\n', start);
		std::string_view line = std::string_view(text).substr(start, end == std::string::npos ? end : end - start);
		if (end != std::string::npos && line.ends_with('\r')) line.remove_suffix(1);
		counter.add(line);
	}
	return counter.take();
}

Flow parse_flow(std::string_view key) {
	Flow flow;
	flow.protocol = take_until(key, '|');
	std::string place = take_until(key, '|');
	std::string_view rest = place;
	flow.address = take_until(rest, ':');
	flow.port = rest;
	flow.hint = key;
	return flow;
}

}

// Domain: network-monitor
#include "packet_monitor/endpoint_groups.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "packet_monitor/known_endpoints.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kNamePatience{ 350 };
constexpr std::size_t kShownProcesses = 5;

struct Remote {
	Flow flow;
	std::int64_t count = 0;
};

struct Group {
	std::string hint;				//以下 2 つは、最初に入ったものの値
	std::string reverse_name;
	std::vector<Remote> remotes;
	std::int64_t total = 0;
};

using Groups = trends::Tally<Group>;
using GroupEntry = Groups::Entry;

//この端末の中か、同じ回線の中だけの番地
bool is_link_local(std::string_view address) {
	return address == "127.0.0.1" || address == "::1" || address.starts_with("169.254.") || address.starts_with("fe80:");
}

//通信の種類の表示 ("TLSv1.3"・"DNS" など) を、プロセスの記録にある TCP・UDP へ直す
std::string transport_of(std::string_view protocol) {
	std::string upper(protocol);
	std::ranges::transform(upper, upper.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
	constexpr std::string_view kOverTcp[] = { "HTTP", "HTTPS", "SSH" };
	constexpr std::string_view kOverUdp[] = { "QUIC", "DNS", "DHCP", "NTP", "MDNS", "SSDP" };
	if (upper.starts_with("TLS") || std::ranges::find(kOverTcp, upper) != std::end(kOverTcp)) return "TCP";
	if (std::ranges::find(kOverUdp, upper) != std::end(kOverUdp)) return "UDP";
	return upper;
}

std::vector<Remote> read_flows(const Counts& flows) {
	std::vector<Remote> remotes;
	remotes.reserve(flows.entries().size());
	for (const auto& [key, count] : flows.entries()) remotes.push_back({ parse_flow(key), count });
	return remotes;
}

std::vector<GroupEntry> gather(std::vector<Remote> remotes, const std::unordered_map<std::string, std::string>& names, std::size_t limit) {
	Groups groups;
	for (Remote& remote : remotes) {
		const auto found = remote.flow.hint.empty() ? names.find(remote.flow.address) : names.end();
		const std::string name = found == names.end() ? "" : found->second;
		std::string key = remote.flow.hint.empty() ? name : remote.flow.hint;
		if (key.empty()) key = remote.flow.address.empty() ? "(unknown)" : remote.flow.address;
		Group& group = groups[key];
		if (group.remotes.empty()) {
			group.hint = remote.flow.hint;
			group.reverse_name = name;
		}
		group.total += remote.count;
		group.remotes.push_back(std::move(remote));
	}
	std::vector<GroupEntry> top = groups.top(limit, [](const Group& a, const Group& b) { return a.total > b.total; });
	for (auto& [key, group] : top) std::ranges::stable_sort(group.remotes, std::ranges::greater{}, &Remote::count);
	return top;
}

Json remote_view(const Remote& remote) {
	return Json::object({ { "proto", remote.flow.protocol }, { "remote_ip", remote.flow.address }, { "remote_port", remote.flow.port }, { "count", remote.count } });
}

//番地ごとの、繋いでいたプロセス。group 全体の分は totals に足す
std::vector<std::string> processes_of(const Remote& remote, const ProcessesByRemote& processes, trends::Tally<double>& totals) {
	const std::string place = "|" + remote.flow.address + "|" + remote.flow.port;
	auto found = processes.find(remote.flow.protocol + place);
	if (found == processes.end()) found = processes.find(transport_of(remote.flow.protocol) + place);
	std::vector<std::string> names;
	if (found == processes.end()) return names;
	for (const auto& [name, count] : found->second.top(std::numeric_limits<std::size_t>::max(), std::greater{})) {
		names.push_back(name);
		totals[name] += count;
	}
	return names;
}

//まとめの後ろの部分 (件数・印)。どちらの向きも同じ
void add_totals(Json& view, const std::string& key, const Group& group, Json remotes, const RegisteredEndpoints& registered) {
	std::set<std::string> addresses;
	for (const Remote& remote : group.remotes) if (!remote.flow.address.empty()) addresses.insert(remote.flow.address);
	view.set("remotes", std::move(remotes));
	view.set("total_count", group.total);
	view.set("unique_ips", addresses.size());
	view.set("registered", registered.contains(key));
	view.set("is_localhost", std::ranges::all_of(group.remotes, [](const Remote& remote) { return is_link_local(remote.flow.address); }));
}

Json service_name(const Group& group) {
	std::vector<std::string> addresses;
	for (const Remote& remote : group.remotes) addresses.push_back(remote.flow.address);
	const std::optional<std::string> name = known_service({ .hint = group.hint, .reverse_name = group.reverse_name, .addresses = std::move(addresses) });
	return name ? Json(*name) : Json();
}

Json outbound_view(const std::string& key, const Group& group, const SummarySources& sources) {
	Json remotes = Json::array();
	trends::Tally<double> totals;
	for (const Remote& remote : group.remotes) {
		Json view = remote_view(remote);
		Json names = Json::array();
		for (std::string& name : processes_of(remote, sources.processes, totals)) names.push_back(std::move(name));
		if (!names.items().empty()) view.set("processes", std::move(names));
		remotes.push_back(std::move(view));
	}
	Json out = Json::object({
		{ "key", key }, { "is_domain", !group.hint.empty() || !group.reverse_name.empty() }, { "hint", group.hint },
		{ "derived_from_ptr", !group.reverse_name.empty() }, { "friendly_name", service_name(group) },
	});
	add_totals(out, key, group, std::move(remotes), sources.registered);
	Json processes = Json::array();
	for (const auto& [name, count] : totals.top(kShownProcesses, std::greater{})) processes.push_back(Json::object({ { "name", name }, { "count", count } }));
	if (!processes.items().empty()) out.set("processes", std::move(processes));
	return out;
}

Json inbound_view(const std::string& key, const Group& group, const SummarySources& sources) {
	Json remotes = Json::array();
	for (const Remote& remote : group.remotes) remotes.push_back(remote_view(remote));
	Json out = Json::object({ { "key", key }, { "is_domain", !group.reverse_name.empty() }, { "remote_name", group.reverse_name }, { "friendly_name", service_name(group) } });
	add_totals(out, key, group, std::move(remotes), sources.registered);
	return out;
}

std::unordered_map<std::string, std::string> look_up(const std::vector<Remote>& remotes, const SummaryOptions& options, ReverseNames& names, const std::function<bool(const Flow&)>& is_wanted) {
	if (!options.resolves_names) return {};
	std::vector<std::string> addresses;
	for (const Remote& remote : remotes) if (!remote.flow.address.empty() && is_wanted(remote.flow)) addresses.push_back(remote.flow.address);
	return names.names_of(addresses, kNamePatience);
}

}

Json outbound_groups(const Counts& flows, const SummaryOptions& options, const SummarySources& sources) {
	std::vector<Remote> remotes = read_flows(flows);
	const auto names = look_up(remotes, options, sources.names, [](const Flow& flow) { return flow.hint.empty() && !is_link_local(flow.address); });
	Json out = Json::array();
	for (const auto& [key, group] : gather(std::move(remotes), names, options.limit)) out.push_back(outbound_view(key, group, sources));
	return out;
}

Json inbound_groups(const Counts& flows, const SummaryOptions& options, const SummarySources& sources) {
	std::vector<Remote> remotes = read_flows(flows);
	const auto names = look_up(remotes, options, sources.names, [](const Flow&) { return true; });
	Json out = Json::array();
	for (const auto& [key, group] : gather(std::move(remotes), names, options.limit)) out.push_back(inbound_view(key, group, sources));
	return out;
}

}

// Domain: network-monitor
#include "packet_monitor/summary.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "packet_monitor/capture_log.hpp"
#include "packet_monitor/endpoint_groups.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;
namespace fs = std::filesystem;

namespace {

constexpr const char* kUsualLogRoot = "E:\\Document\\Ars\\PacketMonitor\\logs";
constexpr std::size_t kMaxMetaBytes = 1024 * 1024;

bool is_there(const fs::path& path) {
	std::error_code error;
	return fs::exists(path, error);
}

std::vector<fs::path> adapter_dirs(const fs::path& log_root) {
	std::vector<fs::path> dirs;
	for (const fs::directory_entry& entry : fs::directory_iterator(log_root)) {
		if (entry.symlink_status().type() == fs::file_type::directory) dirs.push_back(entry.path());
	}
	std::ranges::sort(dirs, {}, [](const fs::path& path) { return shared::utf8_from_path(path); });
	return dirs;
}

//差し込み口の情報 (meta.json)。読めなければ nullopt。PowerShell が付けた BOM は除く
std::optional<Json> read_meta(const fs::path& dir) {
	const std::optional<std::string> text = shared::read_file(dir / "meta.json", kMaxMetaBytes);
	if (!text) return std::nullopt;
	try {
		Json meta = Json::parse(portus::utf8_decode_lossy(*text));
		return meta.is_null() ? std::nullopt : std::optional(std::move(meta));
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

Json hints_view(const Counts& hints, std::size_t limit) {
	Json out = Json::array();
	for (const auto& [hint, count] : hints.top(limit, std::greater{})) out.push_back(Json::object({ { "hint", hint }, { "count", count } }));
	return out;
}

struct Adapter {
	Json view;
	std::int64_t packets = 0;
};

Adapter summarize(const fs::path& dir, const Json& meta, const SummaryOptions& options, const SummarySources& sources) {
	const Json local_addresses = js::truthy(meta.at("LocalIps")) ? meta.at("LocalIps") : Json::array();
	std::set<std::string, std::less<>> local;
	for (const Json& address : local_addresses.items()) if (address.is_string()) local.insert(address.as_string());
	const fs::path raw = dir / "raw.tsv";
	const Traffic traffic = is_there(raw) ? read_traffic(raw, local, options.since_epoch) : Traffic{};

	Adapter out;
	out.view = Json::object();
	if (const Json* name = meta.find("Friendly")) out.view.set("adapter", *name);
	if (const Json* alias = meta.find("Alias")) out.view.set("alias", *alias);
	out.view.set("adapter_index", meta.at("Index").is_number() ? meta.at("Index") : Json(0));
	out.view.set("local_ips", local_addresses);
	out.view.set("packet_counts", Json::object({
		{ "outbound", traffic.outbound_total }, { "inbound", traffic.inbound_total }, { "self_loop", traffic.self_loop }, { "off_adapter", traffic.off_adapter },
	}));
	out.view.set("outbound", outbound_groups(traffic.outbound, options, sources));
	out.view.set("inbound", inbound_groups(traffic.inbound, options, sources));
	out.view.set("outbound_hints", hints_view(traffic.outbound_hints, options.limit));
	out.packets = traffic.outbound_total + traffic.inbound_total;
	return out;
}

}

std::optional<fs::path> find_log_root(const EnvLookup& env) {
	if (const std::optional<std::string> written = env("MEMORIA_PACKETMON_LOG_ROOT"); written && !written->empty() && is_there(shared::path_from_utf8(*written))) return shared::path_from_utf8(*written);
	if (is_there(kUsualLogRoot)) return fs::path(kUsualLogRoot);
#ifdef _WIN32
	const std::optional<std::string> home = env("USERPROFILE");
#else
	const std::optional<std::string> home = env("HOME");
#endif
	if (!home || home->empty()) return std::nullopt;
	const fs::path under_home = shared::path_from_utf8(*home) / "Document" / "Ars" / "PacketMonitor" / "logs";
	return is_there(under_home) ? std::optional(under_home) : std::nullopt;
}

Json summarize_adapters(const fs::path& log_root, const SummaryOptions& options, const SummarySources& sources) {
	std::vector<Adapter> adapters;
	for (const fs::path& dir : adapter_dirs(log_root)) {
		if (const std::optional<Json> meta = read_meta(dir)) adapters.push_back(summarize(dir, *meta, options, sources));
	}
	std::ranges::stable_sort(adapters, std::ranges::greater{}, &Adapter::packets);
	Json out = Json::array();
	for (Adapter& adapter : adapters) out.push_back(std::move(adapter.view));
	return out;
}

}

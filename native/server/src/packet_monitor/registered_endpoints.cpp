// Domain: network-monitor
#include "packet_monitor/registered_endpoints.hpp"

#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <lapilli/fs.hpp>
#include <memoria/shared/file_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/plain_order.hpp"
#include "js/pretty_json.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

constexpr std::size_t kMaxFileBytes = 16 * 1024 * 1024;

}

bool RegisteredEndpoints::NameOrder::operator()(const std::string& left, const std::string& right) const {
	const int order = js::compare_plain_text(left, right);
	return order != 0 ? order < 0 : left < right;
}

RegisteredEndpoints::RegisteredEndpoints(const std::filesystem::path& data_dir, portus::Logger log) : path_(data_dir / "packet-monitor-registered.json"), log_(std::move(log)) {
	std::error_code error;
	if (!std::filesystem::exists(path_, error)) return;
	const std::optional<std::string> text = shared::read_file(path_, kMaxFileBytes);
	if (!text) {
		log_.warn("[packet-monitor] registered load failed: ファイルを読めません");
		return;
	}
	try {
		const Json written = Json::parse(portus::utf8_decode_lossy(*text));
		for (const Json& entry : written.items()) {
			if (const std::string& key = entry.at("key").as_string(); !key.empty()) entries_.insert_or_assign(key, entry);
		}
	} catch (const portus::JsonError& reason) {
		log_.warn(std::string("[packet-monitor] registered load failed: ") + reason.what());
	}
}

Json RegisteredEndpoints::list() const {
	const std::lock_guard lock(mutex_);
	return list_all();
}

bool RegisteredEndpoints::contains(const std::string& key) const {
	const std::lock_guard lock(mutex_);
	return entries_.contains(key);
}

Json RegisteredEndpoints::add(const std::string& key, const std::string& note) {
	const Json entry = Json::object({ { "key", key }, { "note", note }, { "added_at", portus::iso_time(portus::now_ms()) } });
	const std::lock_guard lock(mutex_);
	entries_.insert_or_assign(key, entry);
	save();
	return entry;
}

bool RegisteredEndpoints::remove(const std::string& key) {
	const std::lock_guard lock(mutex_);
	const bool is_removed = entries_.erase(key) > 0;
	if (is_removed) save();
	return is_removed;
}

Json RegisteredEndpoints::list_all() const {
	Json items = Json::array();
	for (const auto& [key, entry] : entries_) items.push_back(entry);
	return items;
}

void RegisteredEndpoints::save() const {
	try {
		lapilli::fs::write_file_atomic(path_, js::pretty_json(list_all()), false);		//途中で落ちても、前の中身が残る
	} catch (const std::exception&) {
		log_.warn("[packet-monitor] registered save failed: ファイルに書けません");
	}
}

}

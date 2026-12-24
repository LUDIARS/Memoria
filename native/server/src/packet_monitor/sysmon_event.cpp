// Domain: network-monitor
#include "packet_monitor/sysmon_event.hpp"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <string>

#include <portus/text.hpp>

#include "html/entities.hpp"
#include "xml/loose_parser.hpp"

namespace memoria::server::packet_monitor {

namespace {

using Fields = std::map<std::string, std::string, std::less<>>;

std::optional<Fields> read_fields(std::string_view text) {
	try {
		const xml::Node document = xml::parse_loose(text);
		const xml::Node* event = document.only("Event");
		const xml::Node* data = event ? event->only("EventData") : nullptr;
		if (!data) return std::nullopt;
		Fields fields;
		for (const xml::Node& item : data->all("Data")) {
			if (const std::string* name = item.attribute("Name")) fields.insert_or_assign(*name, html::decode_entities(item.text()));
		}
		return fields;
	} catch (const std::runtime_error&) {
		return std::nullopt;
	}
}

//Sysmon は "tcp" と書く。ソケットの一覧や raw.tsv と突き合わせられるように大文字へそろえる
std::string upper(std::string text) {
	std::ranges::transform(text, text.begin(), [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
	return text;
}

}

std::optional<Connection> parse_sysmon_event(std::string_view xml) {
	const std::optional<Fields> fields = read_fields(xml);
	if (!fields) return std::nullopt;
	const auto text = [&](std::string_view name) {
		const auto found = fields->find(name);
		return found == fields->end() ? std::string() : found->second;
	};
	const auto number = [&](std::string_view name) { return portus::js_number(text(name)).value_or(0); };
	Connection event;
	event.protocol = upper(text("Protocol"));
	event.pid = number("ProcessId");
	event.path = text("Image");
	event.process = event.path.empty() ? "?" : event.path.substr(event.path.rfind('\\') + 1);		//"\" が無ければ全体
	event.local_port = number("SourcePort");
	event.remote_address = text("DestinationIp");
	event.remote_port = number("DestinationPort");
	event.initiated = text("Initiated");
	return event;
}

}

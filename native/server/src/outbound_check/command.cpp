#include "outbound_check/command.hpp"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "outbound_check/note_transfer.hpp"

namespace memoria::server::outbound_check {

using portus::Json;

namespace {

constexpr const char* kDefaultDatabase = "../data/memoria.db";		//server/ から見た場所

//--db などの後ろの値。無ければ fallback
std::string option(const std::vector<std::string>& args, const std::string& name, const std::string& fallback) {
	const auto at = std::ranges::find(args, name);
	if (at == args.end()) return fallback;
	const auto value = at + 1;
	if (value == args.end() || value->empty() || value->starts_with("--")) throw std::invalid_argument(name + " requires a value");
	return *value;
}

//JSON.stringify(value, null, 2)
void append_indented(std::string& out, const Json& value, std::size_t depth) {
	constexpr std::size_t kIndent = 2;
	const auto line = [&](std::size_t at) { out += "\n" + std::string(at * kIndent, ' '); };
	const std::size_t count = value.is_array() ? value.items().size() : value.members().size();
	if (count == 0) {
		out += value.dump();
		return;
	}
	out += value.is_array() ? '[' : '{';
	std::size_t written = 0;
	const auto next = [&] {
		if (written++ > 0) out += ',';
		line(depth + 1);
	};
	for (const Json& item : value.items()) {
		next();
		append_indented(out, item, depth + 1);
	}
	for (const auto& [key, item] : value.members()) {
		next();
		out += portus::json_quote(key) + ": ";
		append_indented(out, item, depth + 1);
	}
	line(depth);
	out += value.is_array() ? ']' : '}';
}

}

int run_command(const std::vector<std::string>& args) {
	lapilli::sqlite::OpenOptions options;
	options.read_only = true;
	db::Database database = db::Database::open(option(args, "--db", kDefaultDatabase), options);
	const AllNotesCheck checked = check_all_notes(database);
	if (checked.forbidden_term_count == 0) std::fputs("Warning: achievement_redaction_terms is empty; only built-in safety checks ran.\n", stderr);
	std::string text;
	if (std::ranges::find(args, "--json") == args.end()) {
		text = show_transfer_report(checked.report);
	} else {
		append_indented(text, checked.report, 0);
		text += "\n";
	}
	std::fputs(text.c_str(), stdout);
	return 0;
}

}

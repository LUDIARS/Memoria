// Domain: hub-ai-article-sharing
#include "outbound_check/command.hpp"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "js/pretty_json.hpp"
#include "outbound_check/note_transfer.hpp"

namespace memoria::server::outbound_check {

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
		text = js::pretty_json(checked.report) + "\n";
	}
	std::fputs(text.c_str(), stdout);
	return 0;
}

}

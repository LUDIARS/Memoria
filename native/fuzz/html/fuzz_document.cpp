// Domain: native-foundation
//よそのページの HTML
#include <algorithm>
#include <vector>

#include "../fuzz_input.hpp"
#include "html/document.hpp"
#include "html/entities.hpp"
#include "html/open_graph.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kLooked = 20;		//要素ごとに中の文字を全部読むので、入力の長さの 2 乗にしない
	const std::string html = fuzz::utf8(data, size);
	const auto never = [](html::Document::NodeId) { return false; };
	for (const auto script_text : { html::Document::ScriptText::keep, html::Document::ScriptText::drop }) {
		const html::Document document = html::Document::parse(html, script_text);
		std::vector<html::Document::NodeId> found = document.find_all([](html::Document::NodeId) { return true; });
		found.resize(std::min(found.size(), kLooked));
		for (const html::Document::NodeId element : found) {
			fuzz::require(portus::utf8_valid(document.text(element)), "中の文字が UTF-8 でない");
			(void)document.attribute(element, "href");
			(void)document.has_class(element, "title");
			(void)document.parent_of(element);
		}
		fuzz::require(portus::utf8_valid(document.structured_text(html::Document::kRoot, never)), "行に分けた文字が UTF-8 でない");
	}
	fuzz::require(portus::utf8_valid(html::decode_entities(html)), "実体参照を戻すと UTF-8 でなくなる");
	(void)html::read_open_graph(html, net::parse_web_url("https://page.test/a/").value());
	return 0;
}

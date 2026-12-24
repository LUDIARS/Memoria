// Domain: native-foundation
#include "html/document.hpp"

#include <algorithm>

#include <portus/util.hpp>

#include "html/attributes.hpp"
#include "html/entities.hpp"
#include "js/utf8.hpp"

namespace memoria::server::html {

void Document::walk(NodeId element, const std::function<Walk(NodeId)>& visit) const {
	//深く入れ子にした HTML でも止まらないように、再帰の代わりに「次に見る兄弟」を積む
	std::vector<NodeId> pending = { nodes_[element].first_child };
	while (!pending.empty()) {
		const NodeId id = pending.back();
		if (id == kNone) {
			pending.pop_back();
			continue;
		}
		pending.back() = nodes_[id].next_sibling;
		const Walk decision = visit(id);
		if (decision == Walk::stop) return;
		if (decision == Walk::enter && nodes_[id].first_child != kNone) pending.push_back(nodes_[id].first_child);
	}
}

Document::NodeId Document::find_element(const std::function<bool(NodeId)>& matches) const {
	return find_in(kRoot, matches);
}

Document::NodeId Document::find_in(NodeId scope, const std::function<bool(NodeId)>& matches) const {
	NodeId found = kNone;
	walk(scope, [&](NodeId id) {
		if (nodes_[id].is_element && matches(id)) found = id;
		return found == kNone ? Walk::enter : Walk::stop;
	});
	return found;
}

std::vector<Document::NodeId> Document::find_all_in(NodeId scope, const std::function<bool(NodeId)>& matches) const {
	std::vector<NodeId> found;
	walk(scope, [&](NodeId id) {
		if (nodes_[id].is_element && matches(id)) found.push_back(id);
		return Walk::enter;
	});
	return found;
}

bool Document::is_inside(NodeId element, const std::function<bool(NodeId)>& matches) const {
	for (NodeId id = parent_of(element); id != kNone; id = parent_of(id)) {
		if (matches(id)) return true;
	}
	return false;
}

bool Document::is_named(NodeId element, std::string_view lower_name) const {
	const std::string_view name = view(nodes_[element].name);
	return name.size() == lower_name.size() && portus::to_lower(name) == lower_name;
}

std::optional<std::string> Document::attribute(NodeId element, std::string_view lower_name) const {
	const std::optional<std::string_view> raw = raw_attribute(view(nodes_[element].content), lower_name);
	if (!raw) return std::nullopt;
	return decode_entities(*raw);
}

bool Document::has_class(NodeId element, std::string_view name) const {
	const std::string classes = js::collapse_whitespace(attribute(element, "class").value_or(""));
	for (std::size_t start = 0; start < classes.size();) {
		const std::size_t end = std::min(classes.find(' ', start), classes.size());
		if (std::string_view(classes).substr(start, end - start) == name) return true;
		start = end + 1;
	}
	return false;
}

std::string Document::text(NodeId element) const {
	return text_without(element, [](NodeId) { return false; });
}

std::string Document::text_without(NodeId element, const std::function<bool(NodeId)>& is_skipped) const {
	if (is_named(element, "br")) return "\n";
	std::string raw;
	walk(element, [&](NodeId id) {
		if (!nodes_[id].is_element) {
			raw += view(nodes_[id].content);
		} else if (is_skipped(id)) {
			return Walk::skip_children;
		} else if (is_named(id, "br")) {
			raw += '\n';
			return Walk::skip_children;
		}
		return Walk::enter;
	});
	return decode_entities(raw);
}

}

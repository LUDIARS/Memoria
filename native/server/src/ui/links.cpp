// Domain: web-frontend
#include "ui/links.hpp"

#include <string>

#include <portus/util.hpp>

namespace memoria::server::ui {

namespace {

//new URL() と同じに、間の空白は %20 にし、改行とタブは除く
std::string without_blanks(std::string_view url) {
	std::string out;
	for (const char one : url) {
		if (one == ' ') out += "%20";
		else if (one != '\n' && one != '\r' && one != '\t') out += one;
	}
	return out;
}

}

std::optional<Link> web_link(std::string_view url) {
	const std::string lower = portus::to_lower(url.substr(0, std::string_view("https://").size()));
	if (!lower.starts_with("http://") && !lower.starts_with("https://")) return std::nullopt;
	Link link{ without_blanks(url) };
	//ほかの制御文字を含むものは Link が "#" にする
	return link.str() == "#" ? std::nullopt : std::optional(std::move(link));
}

Html outside_link(std::string_view url, std::string_view label) {
	const std::optional<Link> link = web_link(url);
	if (!link) return html(R"(<span>{}</span>)", label);
	return html(R"(<a href="{}" target="_blank" rel="noopener noreferrer">{}</a>)", *link, label);
}

Html outside_image(std::string_view url, std::string_view alternative) {
	const std::optional<Link> link = web_link(url);
	if (!link) return {};
	return html(R"(<img src="{}" alt="{}" loading="lazy" decoding="async" referrerpolicy="no-referrer">)", *link, alternative);
}

}

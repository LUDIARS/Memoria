// Domain: plugin-framework
#include "page_address.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <system_error>

namespace memoria::desktop {

namespace {

constexpr int kHighestPort = 65535;
constexpr int kHttpPort = 80;
constexpr std::size_t kMaxUrlBytes = 8 * 1024;		//ブラウザを起こすコマンドの長さに収まる大きさ

//既定のブラウザへ渡すときに、コマンドの切れ目や引用符として読まれうる文字は、整った URL には出てこない
bool is_plain(std::string_view url) {
	return std::ranges::all_of(url, [](char c) {
		const auto byte = static_cast<unsigned char>(c);
		return byte > 0x20 && byte != 0x7f && c != '"' && c != '<' && c != '>' && c != '\\' && c != '`';
	});
}

bool is_web(std::string_view url) {
	return url.starts_with("http://") || url.starts_with("https://");
}

}

int port_from_text(std::string_view text) {
	int port = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
	if (error != std::errc{} || end != text.data() + text.size() || port <= 0 || port > kHighestPort) return kDefaultPort;
	return port;
}

OwnAddress::OwnAddress(int port) : port_(port), origin_("http://localhost") {
	if (port != kHttpPort) origin_ += ":" + std::to_string(port);
}

bool OwnAddress::owns(std::string_view url) const {
	if (!url.starts_with(origin_)) return false;
	//http://localhost:51800 や http://localhost:5180@example.com を通さない
	const std::string_view rest = url.substr(origin_.size());
	return rest.empty() || rest.front() == '/' || rest.front() == '?' || rest.front() == '#';
}

Destination destination_of(const OwnAddress& own, std::string_view url) {
	return own.owns(url) ? Destination::stay : new_window_destination(url);
}

Destination new_window_destination(std::string_view url) {
	return is_web(url) && url.size() <= kMaxUrlBytes && is_plain(url) ? Destination::browser : Destination::nowhere;
}

}

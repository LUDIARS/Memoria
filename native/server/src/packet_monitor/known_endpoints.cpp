// Domain: network-monitor
#include "packet_monitor/known_endpoints.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <system_error>

#include "js/lower_case.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

enum class Match {
	suffix,		//その名前か、その下の名前。"." で始まるものは、下の名前と、"." を除いた名前
	block,		//IPv4 の範囲
};

struct Rule {
	const char* name;
	Match match;
	std::string_view value;
};

constexpr Rule kRules[] = {
	//AI / API providers
	{ "Anthropic (Claude API)", Match::suffix, "anthropic.com" },
	{ "Anthropic (Claude.ai)", Match::suffix, "claude.ai" },
	{ "OpenAI", Match::suffix, "openai.com" },
	{ "OpenAI (ChatGPT)", Match::suffix, "chatgpt.com" },
	{ "Google AI (Gemini)", Match::suffix, "aistudio.google.com" },
	{ "Google AI (Gemini API)", Match::suffix, "generativelanguage.googleapis.com" },
	{ "Mistral AI", Match::suffix, "mistral.ai" },
	{ "GroqCloud", Match::suffix, "groq.com" },
	//Cloudflare
	{ "Cloudflare", Match::suffix, "cloudflare.com" },
	{ "Cloudflare (Tunnel)", Match::suffix, "cloudflarewarp.com" },
	{ "Cloudflare (Tunnel)", Match::suffix, "argotunnel.com" },
	{ "Cloudflare DNS (1.1.1.1)", Match::block, "1.1.1.1/32" },
	{ "Cloudflare DNS (1.0.0.1)", Match::block, "1.0.0.1/32" },
	{ "Cloudflare (Tunnel POP)", Match::block, "198.41.192.0/19" },
	{ "Cloudflare (anycast)", Match::block, "104.16.0.0/12" },
	{ "Cloudflare (anycast)", Match::block, "162.159.0.0/16" },
	{ "Cloudflare (anycast)", Match::block, "172.64.0.0/13" },
	//Google
	{ "Google DNS (8.8.8.8)", Match::block, "8.8.8.8/32" },
	{ "Google DNS (8.8.4.4)", Match::block, "8.8.4.4/32" },
	{ "Google", Match::suffix, "google.com" },
	{ "Google Cloud", Match::suffix, "googleusercontent.com" },
	{ "YouTube", Match::suffix, "youtube.com" },
	{ "YouTube", Match::suffix, "googlevideo.com" },
	{ "Gmail", Match::suffix, "gmail.com" },
	//Amazon / AWS
	{ "AWS EC2 (Tokyo)", Match::suffix, ".ap-northeast-1.compute.amazonaws.com" },
	{ "AWS EC2 (Oregon)", Match::suffix, ".us-west-2.compute.amazonaws.com" },
	{ "AWS EC2 (N.Virginia)", Match::suffix, ".us-east-1.compute.amazonaws.com" },
	{ "AWS EC2", Match::suffix, ".compute.amazonaws.com" },
	{ "AWS", Match::suffix, ".amazonaws.com" },
	{ "Amazon", Match::suffix, "amazon.com" },
	{ "Amazon Japan", Match::suffix, "amazon.co.jp" },
	//CDN / Hosting
	{ "Akamai CDN", Match::suffix, ".akamaitechnologies.com" },
	{ "Akamai CDN", Match::suffix, ".akamaiedge.net" },
	{ "Linode", Match::suffix, ".linodeusercontent.com" },
	{ "Fastly", Match::suffix, ".fastly.net" },
	{ "DigitalOcean", Match::suffix, ".digitalocean.com" },
	//Microsoft
	{ "Microsoft", Match::suffix, "microsoft.com" },
	{ "Microsoft (Windows Update)", Match::suffix, "windowsupdate.com" },
	{ "Microsoft Office 365", Match::suffix, "office.com" },
	{ "Microsoft Office 365", Match::suffix, "office365.com" },
	{ "Microsoft Bing", Match::suffix, "bing.com" },
	{ "OneDrive", Match::suffix, "onedrive.com" },
	//Apple
	{ "Apple", Match::suffix, "apple.com" },
	{ "iCloud", Match::suffix, "icloud.com" },
	//Dev / OSS infra
	{ "GitHub", Match::suffix, "github.com" },
	{ "GitHub", Match::suffix, "githubusercontent.com" },
	{ "npm", Match::suffix, "npmjs.org" },
	{ "npm", Match::suffix, "npmjs.com" },
	{ "PyPI", Match::suffix, "pypi.org" },
	{ "Docker Hub", Match::suffix, "docker.io" },
	{ "Datadog", Match::suffix, "datadoghq.com" },
	{ "Sentry", Match::suffix, "sentry.io" },
	{ "Open-Meteo (Weather API)", Match::suffix, "open-meteo.com" },
	{ "OwnTracks (Iv MQTT)", Match::suffix, "owntracks.org" },
	//Communication
	{ "Slack", Match::suffix, "slack.com" },
	{ "Discord", Match::suffix, "discord.com" },
	{ "Discord", Match::suffix, "discordapp.com" },
	{ "Zoom", Match::suffix, "zoom.us" },
	{ "Teams", Match::suffix, "teams.microsoft.com" },
	{ "X (Twitter)", Match::suffix, "x.com" },
	{ "X (Twitter)", Match::suffix, "twitter.com" },
	//Gaming / others
	{ "Steam", Match::suffix, "steampowered.com" },
	{ "Steam", Match::suffix, "steamcommunity.com" },
	{ "Epic Games", Match::suffix, "epicgames.com" },
	{ "Spotify", Match::suffix, "spotify.com" },
	{ "Netflix", Match::suffix, "netflix.com" },
	//ローカル LUDIARS infra (= 自宅で動かしている標準的なもの)
	{ "Tailscale (control)", Match::suffix, "tailscale.com" },
	{ "Tailscale (DERP)", Match::suffix, ".derp.tailscale.com" },
};

//"1.2.3.4"。先頭の 0 は許す (Node 版と同じ)
std::optional<std::uint32_t> ipv4_number(std::string_view text) {
	constexpr int kParts = 4;
	constexpr std::ptrdiff_t kMaxDigits = 3;
	constexpr std::uint32_t kMaxPart = 255;
	const char* at = text.data();
	const char* const end = at + text.size();
	std::uint32_t number = 0;
	for (int i = 0; i < kParts; ++i) {
		if (i > 0 && (at == end || *at++ != '.')) return std::nullopt;
		std::uint32_t part = 0;
		const auto [next, error] = std::from_chars(at, end, part);
		if (error != std::errc{} || next - at > kMaxDigits || part > kMaxPart) return std::nullopt;
		number = number << 8 | part;
		at = next;
	}
	return at == end ? std::optional(number) : std::nullopt;
}

//block は上の表の "1.2.3.0/24" の形
bool is_in_block(std::string_view address, std::string_view block) {
	constexpr int kAddressBits = 32;
	const std::size_t slash = block.find('/');
	int prefix = 0;
	std::from_chars(block.data() + slash + 1, block.data() + block.size(), prefix);
	const std::optional<std::uint32_t> number = ipv4_number(address);
	const std::optional<std::uint32_t> base = ipv4_number(block.substr(0, slash));
	return number && base && (*number ^ *base) >> (kAddressBits - prefix) == 0;
}

bool has_suffix(std::string_view host, std::string_view suffix) {
	if (host.empty()) return false;
	if (suffix.starts_with('.')) return host.ends_with(suffix) || host == suffix.substr(1);
	return host == suffix || (host.ends_with(suffix) && host[host.size() - suffix.size() - 1] == '.');
}

}

std::optional<std::string> known_service(const Endpoint& endpoint) {
	const std::string hosts[] = { js::to_lower_case(endpoint.hint), js::to_lower_case(endpoint.reverse_name) };
	for (const Rule& rule : kRules) {
		if (rule.match != Match::suffix) continue;
		for (const std::string& host : hosts) if (has_suffix(host, rule.value)) return rule.name;
	}
	for (const Rule& rule : kRules) {
		if (rule.match != Match::block) continue;
		for (const std::string& address : endpoint.addresses) if (is_in_block(address, rule.value)) return rule.name;
	}
	return std::nullopt;
}

Json known_service_list() {
	Json items = Json::array();
	for (const Rule& rule : kRules) {
		items.push_back(Json::object({
			{ "name", rule.name }, { "match", Json::object({ { "type", rule.match == Match::suffix ? "host_suffix" : "ip_cidr" }, { "value", rule.value } }) },
		}));
	}
	return items;
}

}

// Domain: github-access
#include "github/token_check.hpp"

#include <chrono>
#include <cstddef>
#include <exception>
#include <future>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "github/api_client.hpp"
#include "js/text.hpp"

namespace memoria::server::github {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kTotalTimeout{ 60'000 };
constexpr std::size_t kBodyUnits = 200;
constexpr int kUnauthorized = 401;

struct TokenFormat {
	bool is_classic = false;			//ghp_ など
	bool is_fine_grained = false;		//github_pat_
};

TokenFormat format_of(std::string_view token) {
	constexpr std::string_view kClassicKinds = "pousr";
	return {
		.is_classic = token.size() >= 4 && token.starts_with("gh") && kClassicKinds.find(token[2]) != std::string_view::npos && token[3] == '_',
		.is_fine_grained = token.starts_with("github_pat_"),
	};
}

struct Probe {
	Json view;
	std::optional<portus::FetchResponse> response;		//届かなければ nullopt

	[[nodiscard]] bool is_refused() const { return response && response->status == kUnauthorized; }
};

Probe ask(const ApiClient& client, const char* name, const std::string& path, std::chrono::steady_clock::time_point deadline) {
	Json view = Json::object({ { "name", name }, { "url", client.base + path } });
	try {
		portus::FetchResponse response = get(client, path, deadline);
		view.set("status", response.status);
		view.set("ok", response.ok());
		view.set("body", response.ok() ? "" : js::slice_units(portus::utf8_decode_lossy(response.body), kBodyUnits));
		return { std::move(view), std::move(response) };
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		view.set("error", error.what());
		return { std::move(view), std::nullopt };
	}
}

///users/<名前> は鍵が無くても読めるので、そこで 401 なら、鍵そのものが知られていない
std::string guess_reason(const Probe& self, const Probe& rate_limit, const std::optional<Probe>& public_profile, const TokenFormat& format) {
	if (public_profile && public_profile->is_refused()) {
		return "トークン自体が GitHub に存在しません (revoke 済み・期限切れ・別アカウント発行・コピー切れのいずれか)。GitHub Settings → Developer settings → Personal access tokens を開き、保存されているトークン (先頭は github_pat_) が一覧にあり active か確認してください。なければ作り直しが必要です。";
	}
	const bool rate_limit_ok = rate_limit.response && rate_limit.response->ok();
	if (rate_limit_ok && self.is_refused() && format.is_fine_grained) {
		return "トークンは生きていますが /user で拒否。fine-grained PAT は発行時に Account permissions → \"Profile (Read)\" を有効化しないと /user 系が通りません。";
	}
	if (self.is_refused() && format.is_classic) {
		return "classic PAT が拒否されました。期限切れ・revoke・スコープ不足の可能性。`repo` と `read:user` を含めて作り直してください。";
	}
	if (self.is_refused() && !format.is_fine_grained) {
		return "PAT のフォーマットが GitHub の標準形式 (`ghp_...` か `github_pat_...`) と一致しません。トークンを再確認してください。";
	}
	return "GitHub から 401 が返りました。期限切れ・revoke・権限不足のいずれかです。";
}

}

Json check_token(const std::string& api_base, const std::string& token, const std::string& user, chains::Step& step) {
	const TokenFormat format = format_of(token);
	const ApiClient client{ .base = api_base, .token = token, .user_agent = "Memoria-diary/0.1", .stop = step.stop() };
	const auto deadline = std::chrono::steady_clock::now() + kTotalTimeout;
	const auto start = [&](const char* unit_name, const char* name, std::string path) {
		return std::async(std::launch::async, [&client, &step, deadline, unit_name, name, path = std::move(path)] {
			Probe probe;
			(void)step.attempt({ .name = unit_name, .failure = "github-unavailable" }, [&](chains::Step& unit) {
				probe = ask(client, name, path, deadline);
				if (!probe.response) throw std::runtime_error(probe.view.at("error").as_string());
				unit.result(Json::object({ { "status", probe.response->status }, { "ok", probe.response->ok() } }));
			});
			return probe;
		});
	};
	std::future<Probe> asking_self = start("self", "user", "/user");
	std::future<Probe> asking_limit = start("rate-limit", "rate_limit", "/rate_limit");
	std::optional<std::future<Probe>> asking_profile;
	if (!user.empty()) asking_profile = start("public-profile", "user_public", "/users/" + portus::percent_encode_component(user));
	const Probe self = asking_self.get();
	const Probe rate_limit = asking_limit.get();
	const std::optional<Probe> public_profile = asking_profile ? std::optional(asking_profile->get()) : std::nullopt;

	Json out = Json::object({ { "ok", false } });
	if (self.response && self.response->ok()) {
		try {
			const Json profile = Json::parse(portus::utf8_decode_lossy(self.response->body));
			out.set("ok", true);
			if (const Json* login = profile.find("login")) out.set("login", *login);
			out.set("scopes", self.response->headers.combined("x-oauth-scopes").value_or(""));
		} catch (const portus::JsonError& error) {
			out.set("error", error.what());
		}
	} else {
		if (self.response) out.set("status", self.response->status);
		out.set("hint", guess_reason(self, rate_limit, public_profile, format));
	}
	out.set("token_format", Json::object({ { "classic", format.is_classic }, { "fine_grained", format.is_fine_grained }, { "length", portus::utf16_length(token) } }));
	Json probes = Json::array({ self.view, rate_limit.view });
	if (public_profile) probes.push_back(public_profile->view);
	out.set("probes", std::move(probes));
	return out;
}

}

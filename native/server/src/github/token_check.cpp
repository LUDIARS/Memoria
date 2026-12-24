// Domain: github-access
#include "github/token_check.hpp"

#include <chrono>
#include <cstddef>
#include <exception>
#include <optional>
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

class Prober {
public:
	Prober(ApiClient client) : client_(std::move(client)), deadline_(std::chrono::steady_clock::now() + kTotalTimeout) {}

	Probe ask(const char* name, const std::string& path) {
		Json view = Json::object({ { "name", name }, { "url", client_.base + path } });
		try {
			portus::FetchResponse response = get(client_, path, deadline_);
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

private:
	ApiClient client_;
	std::chrono::steady_clock::time_point deadline_;
};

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

Json check_token(const std::string& api_base, const std::string& token, const std::string& user, runtime::StopFlag stop) {
	const TokenFormat format = format_of(token);
	Prober prober({ .base = api_base, .token = token, .user_agent = "Memoria-diary/0.1", .stop = std::move(stop) });
	const Probe self = prober.ask("user", "/user");
	const Probe rate_limit = prober.ask("rate_limit", "/rate_limit");
	std::optional<Probe> public_profile;
	if (!user.empty()) public_profile = prober.ask("user_public", "/users/" + portus::percent_encode_component(user));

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

// Domain: hub-ai-article-sharing
#include "outbound_check/sensitive_content.hpp"

#include <algorithm>
#include <initializer_list>
#include <optional>
#include <string>

#include "outbound_check/environment_mentions.hpp"
#include "outbound_check/local_paths.hpp"
#include "outbound_check/secret_strings.hpp"

namespace memoria::server::outbound_check {

namespace {

struct Rule {
	std::string_view name;
	std::optional<std::size_t> (*find)(const ScanText& text);
};

constexpr Rule kRules[] = {
	{ rules::kPrivateKey, find_private_key },
	{ rules::kAccessToken, find_access_token },
	{ rules::kEmailAddress, find_email_address },
	{ rules::kLocalUserPath, find_user_path },
	{ rules::kLocalWorkspacePath, find_workspace_path },
	{ rules::kAbsoluteLocalPath, find_absolute_path },
	{ rules::kEnvironmentConfiguration, find_environment_access },
	{ rules::kEnvironmentConfiguration, find_environment_name },
	{ rules::kLocalRuntimeEndpoint, find_local_endpoint },
	{ rules::kPersonalEnvironment, find_personal_environment },
};

}

std::vector<Finding> find_sensitive_content(const Fields& fields) {
	std::vector<Finding> findings;
	for (const auto& [field, value] : fields) {
		const ScanText text(value);
		std::optional<std::size_t> user_path;
		std::optional<std::size_t> workspace_path;
		for (const Rule& rule : kRules) {
			const std::optional<std::size_t> found = rule.find(text);
			if (!found) continue;
			if (rule.name == rules::kLocalUserPath) user_path = found;
			if (rule.name == rules::kLocalWorkspacePath) workspace_path = found;
			//同じ場所を、より詳しい規則がもう見つけている
			if (rule.name == rules::kAbsoluteLocalPath && (found == user_path || found == workspace_path)) continue;
			findings.push_back({ std::string(field), rule.name, text.units_before(*found) });
		}
	}
	return findings;
}

}

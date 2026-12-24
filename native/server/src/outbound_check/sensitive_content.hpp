// Domain: hub-ai-article-sharing
#pragma once
//公開先へ写すべきでない、秘密の鍵とこの PC の中の場所を探す (server/shared/sensitive-content.ts)
#include <string_view>
#include <vector>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

namespace rules {

inline constexpr std::string_view kPrivateKey = "private-key";
inline constexpr std::string_view kAccessToken = "access-token";
inline constexpr std::string_view kEmailAddress = "email-address";
inline constexpr std::string_view kLocalUserPath = "local-user-path";
inline constexpr std::string_view kLocalWorkspacePath = "local-workspace-path";
inline constexpr std::string_view kAbsoluteLocalPath = "absolute-local-path";
inline constexpr std::string_view kEnvironmentConfiguration = "environment-configuration";
inline constexpr std::string_view kLocalRuntimeEndpoint = "local-runtime-endpoint";
inline constexpr std::string_view kPersonalEnvironment = "personal-environment-context";

}

//欄ごとに、規則 1 つにつき最初の 1 か所
[[nodiscard]] std::vector<Finding> find_sensitive_content(const Fields& fields);

}

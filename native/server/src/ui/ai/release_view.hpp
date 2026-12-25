// Domain: web-frontend
#pragma once
//更新クローラー: 監視しているサイトごとの、新しい版の日本語のまとめ
#include <array>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/parts.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::ai_screen {

inline constexpr const char* kReleasePath = "/ui/ai/releases";

inline constexpr std::array kReleaseKinds = std::to_array<Choice>({
	{ "github_releases", "GitHub Releases" }, { "github_tags", "GitHub タグ + リリースノート" }, { "rss", "RSS / Atom" }, { "html", "公式ページ (AI 抽出)" },
});

//answer は /api/release-watch/digest の応答
[[nodiscard]] Html release_digest(const Visit& visit, const portus::Json& answer);

}

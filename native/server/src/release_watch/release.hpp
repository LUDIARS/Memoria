// Domain: release-watch
#pragma once
//更新を見張る相手と、そこで見つけた版
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::release_watch {

inline constexpr std::size_t kMaxVersionsPerSource = 10;
inline constexpr std::size_t kMaxBodyUnits = 12'000;

struct Source {
	std::string id;
	std::string name;
	std::string kind;								//"github_releases" "github_tags" "rss" "html"
	std::string url;
	std::optional<std::string> notes_url;			//タグごとの説明の場所 ({tag} と {version} を置き換える)
	std::optional<std::string> include_pattern;		//版の名前がこの正規表現に当たるものだけ
};

struct Release {
	std::string version;
	std::string url;
	std::optional<std::string> published_at;
	std::string body;
};

struct GithubRepo {
	std::string owner;
	std::string name;
};

//"https://github.com/<owner>/<repo>"。違う形なら nullopt
[[nodiscard]] std::optional<GithubRepo> parse_github_repo(std::string_view url);

}

// Domain: release-watch
#pragma once
//相手から版の一覧を取る。新しい順に limit 個まで。失敗は std::exception、停止は runtime::Stopped
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config.hpp"
#include "js/regexp.hpp"
#include "llm/runner.hpp"
#include "net/public_fetch.hpp"
#include "release_watch/release.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::release_watch {

struct FetchDeps {
	EnvLookup env;
	llm::Runner& llm;
	runtime::StopFlag stop;
	net::PublicNetwork network{};		//テストだけが変える
};

[[nodiscard]] std::vector<Release> fetch_github_releases(const FetchDeps& deps, const Source& source, std::size_t limit);
[[nodiscard]] std::vector<Release> fetch_github_tags(const FetchDeps& deps, const Source& source, std::size_t limit);
[[nodiscard]] std::vector<Release> fetch_feed_releases(const FetchDeps& deps, const Source& source, std::size_t limit);
//RSS も API も無いページ。本文を LLM に渡して抜き出させる
[[nodiscard]] std::vector<Release> fetch_page_releases(const FetchDeps& deps, const Source& source, std::size_t limit);

struct FeedRelease {
	Release release;
	std::string notes_link;		//説明を書いた別のページ。無ければ空
};
//RSS 2.0 か Atom。順番はフィードのまま
[[nodiscard]] std::vector<FeedRelease> read_feed(const Source& source, std::string_view xml);

//source が選ぶ版か
class VersionFilter {
public:
	explicit VersionFilter(const Source& source);
	[[nodiscard]] bool accepts(std::string_view version) const;

private:
	std::optional<js::RegExp> pattern_;
};

}

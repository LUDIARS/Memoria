// Domain: browsing-history
#pragma once
//ブックマークし忘れていそうなページを選ぶ: 同じサイトや同じ場所のページを、もう保存しているほど上に出す
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::browsing {

//visits は recent_unsaved の行。点の高い順に、ホスト名と点を付けて返す
[[nodiscard]] portus::Json rank_suggestions(const portus::Json& visits, const std::vector<std::string>& bookmarked_urls);

}

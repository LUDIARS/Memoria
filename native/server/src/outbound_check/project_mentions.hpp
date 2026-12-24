// Domain: hub-ai-article-sharing
#pragma once
//案件 (リポジトリ) の名前と、案件から作った記事を見つける (server/ai-hub/project-confidentiality.ts)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

namespace rules {

inline constexpr std::string_view kProjectMention = "restricted-project-mention";
inline constexpr std::string_view kProjectSource = "restricted-project-source";
inline constexpr std::string_view kUnreadableSource = "invalid-project-source-metadata";

}

//リポジトリの場所 (URL やパス) の最後の名前。無ければ空
[[nodiscard]] std::string project_name_of(std::string_view repository);

class ProjectNames {
public:
	//記事の出所 (source_refs 列の JSON) に出てくるリポジトリの名前を集める。読めないものは飛ばす
	void collect(const std::string& source_refs);
	//文に最初に見つかった場所。先に集めた名前から順に見る。前後に文字や数字が続くものは、別の語とみなす
	[[nodiscard]] std::optional<std::size_t> find_in(const ScanText& text) const;

private:
	std::vector<std::string> names_;
	std::vector<std::u32string> folded_;		//大小をそろえたもの。並びは names_ と同じ
};

//source_refs が nullopt なら、出所は見ない
[[nodiscard]] std::vector<Finding> find_project_material(const Fields& fields, const std::optional<std::string>& source_refs, const ProjectNames& names);

}

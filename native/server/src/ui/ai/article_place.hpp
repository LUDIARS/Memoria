// Domain: web-frontend
#pragma once
//AI 記事の見ている場所 (日付とタグの絞り込み、開いている記事)。番地のクエリと行き来する
#include <cstddef>
#include <string>
#include <vector>

#include "ui/visit.hpp"

namespace memoria::server::ui::ai_screen {

inline constexpr const char* kArticlePath = "/ui/ai/articles";

struct ArticlePlace {
	std::string from;						//対象日。無ければ空
	std::string to;
	std::vector<std::string> tags;			//"言語:C++"
	std::string opened;						//開いている記事の番号
	std::string tag_search;					//タグを探す言葉
	std::size_t offset = 0;

	[[nodiscard]] static ArticlePlace read(const Visit& visit);

	[[nodiscard]] bool is_filtered() const { return !from.empty() || !to.empty() || !tags.empty(); }
	[[nodiscard]] bool has_tag(const std::string& tag) const;

	[[nodiscard]] std::string address() const;
	[[nodiscard]] std::string api_address() const;
	//絞り込みを変えたら、始めから見せる
	[[nodiscard]] ArticlePlace with_tag(const std::string& tag) const;
	[[nodiscard]] ArticlePlace without_tag(const std::string& tag) const;
	[[nodiscard]] ArticlePlace with_opened(std::string id) const;
	[[nodiscard]] ArticlePlace with_offset(std::size_t next) const;
};

}

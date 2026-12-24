// Domain: hub-ai-article-sharing
#pragma once
//共有してはいけない語 (案件や顧客の名前) が入っていないかを見る (server/shared/redaction.ts)
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

struct TermFinding {
	std::string field;
	std::string term;			//登録されたままの語
	std::size_t index = 0;		//そろえたあとの文の中の場所。元の文の場所とは合わない
};

//全角と半角・大文字と小文字・ハイフンと下線と空白の有無をそろえる
[[nodiscard]] std::string normalize_for_scan(std::string_view text);

[[nodiscard]] std::vector<TermFinding> find_forbidden_terms(const Fields& fields, const std::vector<std::string>& terms);

}

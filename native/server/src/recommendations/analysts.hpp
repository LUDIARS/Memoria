// Domain: daily-briefing
#pragma once
//おすすめを作る前に、材料を分野ごとに読む 8 人の「アナリスト」 (server/recommendations-ai.ts)
//  前の 6 人は利用者の 1 週間の活動から行き詰まりを、後の 2 人はニュースから利用者がまだ追えていないものを探す
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "db/schema/schema.hpp"

namespace memoria::server::recommendations {

enum class Axis {
	stagnation,		//行き詰まりを開くもの
	news_antenna,	//世の中の新しいことのうち、足りていないもの
};
[[nodiscard]] std::string_view name_of(Axis axis);

struct AnalystKind {
	std::string_view name;
	std::string_view label;
	Axis axis;
};
[[nodiscard]] std::span<const AnalystKind> analyst_kinds();
[[nodiscard]] const AnalystKind* find_analyst_kind(std::string_view name);

struct Assignment {
	const AnalystKind* kind;
	std::string input_summary;		//"12 domains" のような、材料の量
	std::string prompt;
};
//DB から材料を集めて、analyst_kinds の順に依頼文を作る
[[nodiscard]] std::vector<Assignment> assignments(db::Database& db);

struct Finding {
	const AnalystKind* kind;
	std::string input_summary;
	std::string output;
	std::optional<std::string> error;		//失敗した人。ほかの人の結果だけで続ける
};

}

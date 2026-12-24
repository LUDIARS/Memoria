// Domain: furusato-gifts
#include "furusato/suggestion_prompt.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>

#include "js/coerce.hpp"
#include "js/grouped_number.hpp"

namespace memoria::server::furusato {

using portus::Json;

namespace {

constexpr std::size_t kMaxListed = 40;

std::string yen(double value) {
	return js::grouped_number(value) + "円";
}

std::string text_or(const Json& value, const char* fallback) {
	return value.is_null() ? fallback : value.as_string();
}

std::string lines(const Json& rows, const char* when_empty, const std::function<std::string(const Json&)>& describe) {
	std::string out;
	for (std::size_t i = 0; i < std::min(rows.items().size(), kMaxListed); ++i) out += (i > 0 ? "\n- " : "- ") + describe(rows.items()[i]);
	return out.empty() ? when_empty : out;
}

std::string describe_gift(const Json& gift) {
	return gift.at("municipality").as_string() + " 「" + gift.at("product_name").as_string() + "」 (" + text_or(gift.at("category"), "分類なし") + ") " + yen(gift.at("amount_yen").as_number());
}

std::string describe_bookmark(const Json& bookmark) {
	const Json& amount = bookmark.at("amount_yen");
	return text_or(bookmark.at("municipality"), "自治体不明") + " 「" + bookmark.at("product_name").as_string() + "」 (" + text_or(bookmark.at("category"), "分類なし") + ")"
		+ (js::truthy(amount) ? " 寄付額目安 " + yen(amount.as_number()) : "");
}

}

std::string suggestion_prompt(const SuggestionMaterial& material) {
	return R"text(あなたはふるさと納税の返礼品選びをサポートするアドバイザーだ。
以下のデータをもとに、 今年まだ寄付していない残り枠を有効活用するための返礼品を具体的に提案せよ。
過去の返礼品と偏らないジャンルを優先し、 ウォッチ中の候補があればそこから優先的に触れる。
実行可能で具体的な提案を Markdown の箇条書きで書け (前後の説明・コードフェンス不要)。

## 対象年: )text" + js::to_string(Json(material.year))
		+ "\n## 控除上限額 (概算): " + yen(material.limit_yen)
		+ "\n## 今年の寄付済み合計: " + yen(material.donated_yen)
		+ "\n## 残り枠 (概算): " + yen(std::max(material.limit_yen - material.donated_yen, 0.0))
		+ "\n\n## 今年の返礼品履歴\n" + lines(material.gifts, "(この年の返礼品履歴なし)", describe_gift)
		+ "\n\n## ウォッチ中 (気になる) ブックマーク\n" + lines(material.bookmarks, "(ウォッチ中のブックマークなし)", describe_bookmark)
		+ R"text(

## 出力
- 提案する返礼品カテゴリ/自治体の傾向 (2〜4件)
- ウォッチ中ブックマークのうち優先度が高いもの (あれば)
- 残り枠の使い切り方についての一言)text";
}

}

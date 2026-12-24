// Domain: books
#pragma once
//書誌の表記をそろえる (server/books/bib.ts)。同じ本が Google Books・openBD・NDL・楽天から少しずつ違う表記で来るので、
//持っているかと重なりは、すべて title_key で見る
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::books {

//比べるための題名。巻数は残し (1 巻と 2 巻は別の本)、版の注記・記号・空白・大文字小文字だけを落とす
[[nodiscard]] std::string title_key(std::string_view title);

//ハイフンなどを除いた 13 桁。10 桁は 13 桁へ直す。直せなければ nullopt
[[nodiscard]] std::optional<std::string> normalize_isbn13(std::string_view raw);

//"2026/9/3"・"20260903"・"2026年9月3日" などを、分かる所まで "2026-09-03" の形にする
[[nodiscard]] std::optional<std::string> normalize_date(std::string_view raw);
//normalize_date を通した日付の、欠けた月と日を 1 で埋めたもの
[[nodiscard]] std::string day_floor(std::string date);

//「著者名／著」「かわぐち, かいじ, 1948-」のような表記から、人の名前だけを重ならずに取り出す
[[nodiscard]] std::vector<std::string> clean_authors(const std::vector<std::string>& raw);

//「よくわかる指標 3」 → 「よくわかる指標」。巻数の付かない題名は nullopt
[[nodiscard]] std::optional<std::string> guess_series(std::string_view title);

//separators のどれかで区切る。空の部分も残す (split(/[…]/))
[[nodiscard]] std::vector<std::string> split_any(std::string_view text, std::u32string_view separators);

}

// Domain: feed-ingestion
#pragma once
//フィードと記事のページの文字を整える (server/rss/parse.ts と summarize.ts の小さな関数)
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::rss {

[[nodiscard]] std::string replace_all(std::string_view text, std::string_view from, std::string_view to);

//text.slice(0, units) を DB や通信へ出したもの。4 バイトの文字の途中に当たれば、残る片割れは U+FFFD になる。
//(guid が Node 版の書いた行と食い違うと同じ記事が 2 行になるので、js::slice_units のように落とさない)
[[nodiscard]] std::string slice_units(std::string_view text, std::size_t units);

//番号の参照 (&#12354; &#x3042;) と、&amp; &lt; &gt; &quot; &#39; &apos; を、この順に戻す (&amp;lt; は < まで戻る)。
//Unicode に無い番号は std::runtime_error
[[nodiscard]] std::string decode_entities(std::string_view text);

//open (小文字。"<script" など) から close までを、中身ごと除く。英字の大小は見ない
[[nodiscard]] std::string without_blocks(std::string_view html, std::string_view open, std::string_view close);
//<...> を空白 1 つにする
[[nodiscard]] std::string without_tags(std::string_view html);

//HTML から、読める文字だけを 1 行にして取り出す
[[nodiscard]] std::string strip_html(std::string_view html);

//max 文字を超えたら切って「…」を付ける
[[nodiscard]] std::string clip(const std::string& text, std::size_t max);

//最初に画像の見つかる <img> の src
[[nodiscard]] std::optional<std::string> first_image(std::string_view html);

}

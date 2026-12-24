// Domain: books
#include "books/suggest_prompt.hpp"

#include <algorithm>

#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"
#include "llm/fenced_reply.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr std::size_t kMaxListed = 40;

std::string joined(const std::vector<std::string>& texts, const char* separator) {
	std::string out;
	for (const std::string& text : texts) out += (out.empty() ? "" : separator) + text;
	return out;
}

std::string profile_line(const Book& book) {
	constexpr std::size_t kMaxReviewUnits = 80;
	std::string line = "- " + book.title + " / " + (book.authors.empty() ? "著者不明" : joined(book.authors, ", "));
	line += " (" + (book.rating ? "★" + js::to_string(*book.rating) : "未評価") + ")";
	if (!book.tags.empty()) line += " [" + joined(book.tags, "/") + "]";
	if (book.review && !book.review->empty()) line += " — " + js::slice_units(js::single_spaced(*book.review), kMaxReviewUnits);
	return line;
}

std::vector<std::string> lines_of(const std::vector<Book>& books, std::string (*line)(const Book&)) {
	std::vector<std::string> lines;
	for (std::size_t i = 0; i < std::min(kMaxListed, books.size()); ++i) lines.push_back(line(books[i]));
	return lines;
}

}

std::string suggest_prompt(const std::vector<Book>& favorites, const std::vector<Book>& read, int count) {
	const std::string liked = joined(lines_of(favorites, profile_line), "\n");
	const std::string known = joined(lines_of(read, [](const Book& book) { return "- " + book.title; }), "\n");
	return "あなたは読書傾向から本を薦める司書です。 次の 「良かった本」 の傾向を読み取り、\n"
		"まだ読んでいない本を " + std::to_string(count) + " 冊提案してください。\n"
		"\n"
		"## 良かった本\n"
		+ (liked.empty() ? "(まだ登録がありません。 一般に評価の高い本を挙げてください)" : liked) + "\n"
		"\n"
		"## すでに読んだ本 (提案しないでください)\n"
		+ (known.empty() ? "(なし)" : known) + "\n"
		"\n"
		"## 制約\n"
		"- 実在する本だけを挙げてください。 タイトルと著者は正確に書いてください。\n"
		"- 上の一覧に出ている本と同じ本、 同じシリーズの既読巻は挙げないでください。\n"
		"- 傾向をなぞるだけでなく、 2〜3 冊は隣接ジャンルへの橋渡しを入れてください。\n"
		"- reason は日本語 60 字以内で 「良かった本のどこと繋がるか」 を書いてください。\n"
		"\n"
		"## 出力\n"
		"JSON 配列のみ。 前置き・コードフェンスの外の文章は不要です。\n"
		"[{\"title\": \"...\", \"author\": \"...\", \"reason\": \"...\"}]";
}

std::vector<Proposal> read_proposals(const std::string& reply) {
	constexpr std::size_t kMaxReasonUnits = 200;
	std::vector<Proposal> proposals;
	const Json written = llm::array_in_reply(reply);
	for (const Json& one : written.items()) {
		const auto text = [&](const char* key) { return std::string(portus::ecma_trim(one.at(key).as_string())); };
		std::string title = text("title");
		if (!title.empty()) proposals.push_back({ std::move(title), text("author"), js::slice_units(text("reason"), kMaxReasonUnits) });
	}
	return proposals;
}

}

// Domain: books
#include "books/llm_bibliography.hpp"

#include <map>
#include <utility>

#include <portus/text.hpp>

#include "books/names.hpp"
#include "books/sources/openbd.hpp"
#include "js/coerce.hpp"
#include "llm/fenced_reply.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 120'000;

std::vector<std::string> authors_in(const Json& written) {
	constexpr std::size_t kMaxNameUnits = 120;
	constexpr std::size_t kMaxAuthors = 20;
	std::vector<std::string> names;
	for (const Json& name : written.items()) {
		if (names.size() < kMaxAuthors && name.is_string() && portus::utf16_length(name.as_string()) <= kMaxNameUnits) names.push_back(name.as_string());
	}
	return clean_authors(names);
}

}

std::string bibliography_prompt(const std::string& title, const std::string& author) {
	return "あなたは書誌データベースの司書です。 次の本の書誌情報を答えてください。\n"
		"\n"
		"タイトル: " + title + "\n"
		+ (author.empty() ? "著者: 不明" : "著者 (利用者の入力): " + author) + "\n"
		"\n"
		"## 制約\n"
		"- 知っている本だけ答えてください。 心当たりが無ければ `null` を返してください。\n"
		"- ISBN は日本語版の単行本 / 文庫の ISBN-13 を、 確信がある場合だけ書いてください。\n"
		"  自信が無ければ isbn13 は null にしてください (誤った ISBN は書かないでください)。\n"
		"- authors は著者名だけ。 「著」 「作画」 などの役割語は付けないでください。\n"
		"- publishedOn は第 1 巻 / 初版の発売年月 (YYYY-MM または YYYY-MM-DD)。\n"
		"\n"
		"## 出力\n"
		"JSON オブジェクト 1 つだけ。 前置き不要。\n"
		"{\"title\": \"...\", \"authors\": [\"...\"], \"isbn13\": \"...\", \"publisher\": \"...\", \"publishedOn\": \"...\"}\n"
		"心当たりが無い場合: null";
}

std::optional<Guess> read_guess(const std::string& reply, const std::string& asked_title) {
	constexpr std::size_t kMaxTitleUnits = 300;
	const std::string_view text = llm::inside_fence(reply);
	const std::size_t first = text.find('{');
	const std::size_t last = text.rfind('}');
	if (first == std::string_view::npos || last == std::string_view::npos || last <= first) return std::nullopt;
	Json written;
	try {
		written = Json::parse(text.substr(first, last - first + 1));
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
	Guess guess;
	guess.title = portus::ecma_trim(written.at("title").as_string());
	if (guess.title.empty() || portus::utf16_length(guess.title) > kMaxTitleUnits) guess.title = asked_title;
	guess.authors = authors_in(written.at("authors"));
	guess.isbn13 = normalize_isbn13(written.at("isbn13").as_string());
	return guess.authors.empty() && !guess.isbn13 ? std::nullopt : std::optional(std::move(guess));
}

std::optional<Candidate> guess_bibliography(const LookupDeps& deps, const std::string& title, const std::string& author) {
	constexpr const char* kSource = "llm_inferred";
	const std::string reply = deps.llm.run({ .task = llm::Task::book_bib_lookup, .prompt = bibliography_prompt(title, author), .tools = {}, .timeout_ms = kTimeoutMs, .stop = deps.access.stop });
	const std::optional<Guess> guess = read_guess(reply, title);
	if (!guess) return std::nullopt;
	//出版社と発売日は LLM がよく間違えるので、裏の取れないものは使わない
	Candidate guessed;
	guessed.title = guess->title;
	guessed.authors = guess->authors;
	guessed.source = kSource;
	if (!guess->isbn13) return guessed;
	try {
		std::map<std::string, Candidate> known = look_up_openbd(deps.access, { *guess->isbn13 });
		const auto found = known.find(*guess->isbn13);
		if (found == known.end()) return guessed;
		Candidate verified = std::move(found->second);
		if (verified.authors.empty()) verified.authors = guess->authors;
		verified.source = kSource;
		return verified;
	} catch (const std::exception&) {
		return guessed;
	}
}

}

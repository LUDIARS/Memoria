// Domain: hub-ai-article-sharing
//規則ごとの例と、部品を並べ替えて作った約 7,200 個の文は native/parity/check-samples.mjs で Node 版と比べる。ここは代表と、わざと変えた所
#include <string>
#include <vector>

#include "js/nfkc.hpp"
#include "js/pattern_case.hpp"
#include "memory_db.hpp"
#include "outbound_check/forbidden_terms.hpp"
#include "outbound_check/note_transfer.hpp"
#include "outbound_check/sensitive_content.hpp"
#include "test.hpp"

using namespace memoria::server;
using outbound_check::Finding;

namespace {

//"規則@場所" を空白で繋いだもの
std::string found_in(std::string_view text) {
	std::string out;
	for (const Finding& one : outbound_check::find_sensitive_content({ { "body", text } })) out += (out.empty() ? "" : " ") + std::string(one.rule) + "@" + std::to_string(one.index);
	return out;
}

bool is_forbidden(std::string_view text, const std::string& term) {
	return !outbound_check::find_forbidden_terms({ { "body", text } }, { term }).empty();
}

std::string disposition_of(const outbound_check::Note& note) {
	return std::string(name_of(outbound_check::check_note(note, { "社外秘" }, {}).disposition));
}

}

TEST(outbound_secrets, "外へ出す前の検査: 鍵・メール・この PC の中の場所を見つける") {
	CHECK_STR(found_in("鍵 -----BEGIN OPENSSH PRIVATE KEY-----"), "private-key@2");
	CHECK_STR(found_in("ghp_" + std::string(20, 'a')), "access-token@0");
	CHECK_STR(found_in("ghp_" + std::string(19, 'a')), "");
	CHECK_STR(found_in("😀 person@example.com"), "email-address@3");
	CHECK_STR(found_in(R"(C:\Users\alice)"), "local-user-path@0");
	CHECK_STR(found_in(R"(E:\Document\Ars\Memoria)"), "local-workspace-path@0");
	CHECK_STR(found_in("process.env.X と 127.0.0.1:80"), "environment-configuration@0 local-runtime-endpoint@16");
	CHECK_STR(found_in("手元のPCの /etc/hosts"), "absolute-local-path@7 personal-environment-context@0");
	CHECK_STR(found_in("Return to the home page at https://example.com/etc/reference."), "");
}

TEST(outbound_long, "外へ出す前の検査: 同じ文字が続く長い文でも、長さに見合った時間で終わる") {
	constexpr std::size_t kLong = 300'000;
	CHECK_STR(found_in(std::string(kLong, 'a') + "@"), "");
	std::string token;
	while (token.size() < kLong) token += "eyJ";
	CHECK_STR(found_in(token), "");
}

TEST(outbound_terms, "禁止語: 全角・結合文字の順・大小・間の記号が違っても当たる") {
	CHECK(is_forbidden("ｓｅｃｒｅｔ－ａｐｐ", "Secret App"));
	CHECK(is_forbidden("o\u0302\u0323", "\u1ED9"));
	CHECK(is_forbidden("㈱レム", "(株)ﾚﾑ"));
	CHECK(!is_forbidden("secret.app", "Secret App"));
	CHECK(!is_forbidden("何か", " - "));
	//Node 版は語の終わりの Σ を ς にするので、続けて書くと当たらない。C++ 版はどちらの形でも当てる
	CHECK(is_forbidden("ΟΔΟΣ", "οδοσ"));
	CHECK(is_forbidden("ΟΔΟΣΑ", "ΟΔΟΣ"));
	CHECK(is_forbidden("οδος", "ΟΔΟΣ"));
}

TEST(outbound_disposition, "外へ出す前の検査: 書き直せば出せるものと、出せないものを分ける") {
	const auto note = [](const char* title, const char* body, std::optional<std::string> sources = std::nullopt) { return outbound_check::Note{ 1, title, body, std::move(sources) }; };
	CHECK_STR(disposition_of(note("題名", "ふつうの記事")), "transferable");
	CHECK_STR(disposition_of(note("題名", "localhost で動かす")), "generalization-required");
	CHECK_STR(disposition_of(note("題名", "本文", R"([{"kind":"k","ref":"r","repo":"app"}])")), "generalization-required");
	CHECK_STR(disposition_of(note("題名", "本文", "{oops")), "blocked");
	CHECK_STR(disposition_of(note("社-外-秘", "本文")), "blocked");
	CHECK_STR(disposition_of(note("題名", "a@b.cd と localhost")), "blocked");
}

TEST(outbound_report, "外へ出す前の検査: まとめに、禁止語と当たった題名を書かない") {
	db::Database db = testing_support::memory_db();
	CHECK_THROWS(outbound_check::check_all_notes(db));
	db::ensure_all_schemas(db);
	db.exec("INSERT INTO ai_articles (title, body_md) VALUES ('社外秘の話', 'x'), ('題名', '社外秘')");
	db.exec("INSERT INTO achievement_redaction_terms (term, origin) VALUES ('社外秘', 'x')");
	const std::string report = outbound_check::check_all_notes(db).report.at("blockedArticles").dump();
	CHECK_STR(report, R"([{"id":1,"title":"[redacted: title matched a safety rule]","reasons":["redaction:configured-forbidden-term"]},{"id":2,"title":"題名","reasons":["redaction:configured-forbidden-term"]}])");
}

TEST(js_nfkc_marks, "NFKC: 結合文字が続くときは、決まった順に並べ直してから 1 文字にする") {
	CHECK_STR(js::nfkc("o\u0302\u0323"), "\u1ED9");
	CHECK_STR(js::nfkc("a\u0315\u0300\u05AE\u0300"), "\u00E0\u05AE\u0300\u0315");
	CHECK_STR(js::nfkc("\u1112\u1161\u11AB"), "한");
	CHECK_STR(js::nfkc("\u0301e"), "\u0301e");
}

TEST(js_fold_case, "正規表現の i と u: 小文字にしただけでは同じにならない文字もそろえる") {
	CHECK_EQ(js::fold_case(U'ς'), js::fold_case(U'Σ'));
	CHECK_EQ(js::fold_case(U'ſ'), js::fold_case(U'S'));
	CHECK_EQ(js::fold_case(U'ẞ'), js::fold_case(U'ß'));
	CHECK_EQ(js::fold_case(U'İ'), U'İ');
	CHECK(js::is_letter_or_digit(U'渋'));
	CHECK(!js::is_letter_or_digit(U'。'));
}

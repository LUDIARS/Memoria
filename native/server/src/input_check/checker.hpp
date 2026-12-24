// Domain: http-api
#pragma once
//要求の本文やクエリの形を確かめる部品。間違いの知らせ方は、Node 版の部品 (zod 4) と同じ形にする
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "net/web_url.hpp"

namespace memoria::server::input_check {

using Path = std::vector<portus::Json>;		//間違いの場所。["sources", 0, "id"] のような並び

[[nodiscard]] Path child(Path path, portus::Json key);

//文字の数 (サロゲートの組は 1 つと数える)
[[nodiscard]] std::size_t character_count(std::string_view utf8);

//長さの範囲。文字の数で数える (UTF-16 の単位ではない)
struct TextRule {
	std::size_t min = 0;
	std::size_t max = 0;
	bool is_trimmed = true;
};

//調べる値は、項目が無ければ null のポインタで渡す。形の違う値には null を返し、間違いを溜める
class Checker {
public:
	[[nodiscard]] bool object(const portus::Json* value, const Path& path);
	[[nodiscard]] bool array(const portus::Json* value, const Path& path);
	portus::Json boolean(const portus::Json* value, const Path& path);
	portus::Json integer(const portus::Json* value, const Path& path, double min, double max);
	//クエリの文字列を数として読む (z.coerce.number)
	portus::Json integer_text(const std::string& value, const Path& path, double min, double max);
	portus::Json text(const portus::Json* value, const Path& path, const TextRule& rule);
	portus::Json choice(const portus::Json* value, const Path& path, std::initializer_list<const char*> options);
	//new URL(text) で読めるか。読めなければ間違いを溜める
	std::optional<net::WebUrl> url(std::string_view text, const Path& path);
	//前後の空白を除いた、1 文字から max_characters 文字まで。is_id なら英数字と _ - だけ
	portus::Json name(const portus::Json* value, const Path& path, std::size_t max_characters, bool is_id);
	//http(s) の URL。前後の空白は除く
	portus::Json web_url(const portus::Json* value, const Path& path);
	//文字列でも null でもなければ間違いとして true
	[[nodiscard]] bool is_neither_string_nor_null(const portus::Json* value, const Path& path);

	void add(portus::Json::Object issue, const Path& path, std::string message);
	void add_wrong_type(const char* expected, const portus::Json* value, const Path& path);
	//origin は "string"・"number"・"array"。expected は "have <=3 items" のような文
	void add_size(const char* origin, bool is_too_big, double limit, const Path& path, const std::string& expected);
	void add_too_big(const char* origin, std::size_t limit, const char* unit, const Path& path);
	void add_custom(const Path& path, const char* message);
	//ほかの決まりを確かめられなくなる間違い (種類が違う・選択肢に無い) を数える
	void mark_fatal() { ++fatal_count_; }

	[[nodiscard]] int fatal_count() const { return fatal_count_; }
	[[nodiscard]] portus::Json take_issues() { return std::move(issues_); }		//[{ code, path, message, … }]

private:
	portus::Json integer_number(double number, const Path& path, double min, double max);

	portus::Json issues_ = portus::Json::array();
	int fatal_count_ = 0;
};

//undefined・null・boolean・number・string・array・object
[[nodiscard]] const char* type_name(const portus::Json* value);

}

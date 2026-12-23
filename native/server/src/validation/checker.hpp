#pragma once
//利用者が書いた設定の形を確かめる道具。間違いの知らせ方は、Node 版の部品 (zod 4) と同じ形にする
//  確かめた値を返す。間違いは issues にためて、続きも確かめる
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::validation {

//間違いのある場所 (項目の名前か、並びの番号)
using Path = std::vector<portus::Json>;
[[nodiscard]] Path child(Path path, portus::Json key);

//文字の数 (サロゲートの組は 1 つと数える)
[[nodiscard]] std::size_t character_count(std::string_view utf8);

class Checker {
public:
	[[nodiscard]] portus::Json take_issues() { return std::move(issues_); }
	//種類の違う値が今までにいくつあったか。増えていれば、その値を使うほかの決まりは確かめない
	[[nodiscard]] int fatal_count() const { return fatal_count_; }

	void add_wrong_type(const char* expected, const portus::Json* value, const Path& path);
	void add_custom(const Path& path, const char* message);
	void add_too_big(const char* origin, std::size_t limit, const char* unit, const Path& path);

	//value は、項目が無ければ nullptr
	portus::Json boolean(const portus::Json* value, const Path& path);
	portus::Json integer(const portus::Json* value, const Path& path, double min, double max);
	//前後の空白を除いた、1 文字から max_characters 文字まで。is_id なら英数字と _ - だけ
	portus::Json name(const portus::Json* value, const Path& path, std::size_t max_characters, bool is_id);
	portus::Json choice(const portus::Json* value, const Path& path, std::initializer_list<const char*> options);
	//http(s) の URL。前後の空白は除く
	portus::Json web_url(const portus::Json* value, const Path& path);
	//文字列でも null でもなければ間違いとして true
	[[nodiscard]] bool is_neither_string_nor_null(const portus::Json* value, const Path& path);

private:
	void add(portus::Json::Object issue, const Path& path, std::string message);
	void add_size(const char* origin, bool is_too_big, double limit, const Path& path, const std::string& expected);

	portus::Json issues_ = portus::Json::array();
	int fatal_count_ = 0;
};

}

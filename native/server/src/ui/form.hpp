// Domain: web-frontend
#pragma once
//画面のフォームが送ってきた値。ふつうのフォーム (application/x-www-form-urlencoded) と、ファイル付き (multipart/form-data) を受ける
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <lapilli/url.hpp>
#include <portus/http.hpp>
#include <portus/http_multipart.hpp>
#include <portus/json.hpp>

namespace memoria::server::ui {

class Form {
public:
	//読めない形なら std::invalid_argument
	explicit Form(const portus::RequestContext& ctx);

	//欄の値。無ければ空。ブラウザは改行を CRLF で送るので、JS の value と同じ LF に直してある
	[[nodiscard]] std::string text(std::string_view name) const;
	//前後の空白を除いたもの
	[[nodiscard]] std::string trimmed(std::string_view name) const;
	//Number(欄の値)。空と、数でないものは nullopt
	[[nodiscard]] std::optional<double> number(std::string_view name) const;
	//チェックが付いているか (付いていない欄は送られてこない)
	[[nodiscard]] bool has(std::string_view name) const;
	//同じ名前の欄の全部 (一覧から選んだものなど)
	[[nodiscard]] std::vector<std::string> all(std::string_view name) const;
	//選んだファイルの中身。選んでいなければ nullopt
	[[nodiscard]] std::optional<std::string> file(std::string_view name) const;

	//全部の欄。ファイルは含まない
	[[nodiscard]] const lapilli::url::QueryList& fields() const { return fields_; }

	//API へ渡す値。空の欄は null
	[[nodiscard]] portus::Json text_or_null(std::string_view name) const;		//前後の空白は除く
	[[nodiscard]] portus::Json number_or_null(std::string_view name) const;

private:
	lapilli::url::QueryList fields_;
	std::vector<std::pair<std::string, std::string>> files_;
};

//"a, b ,c" → ["a","b","c"]。空のものは落とす
[[nodiscard]] portus::Json comma_list(std::string_view text);

}

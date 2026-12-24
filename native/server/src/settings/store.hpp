// Domain: http-api
#pragma once
//app_settings (名前と文字列の対)。ほかの領域もここを通して設定を読む
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::settings {

class Values {
public:
	//行はあるが値が NULL のものは、行が無いのと同じに扱う
	explicit Values(std::map<std::string, std::string, std::less<>> values) : values_(std::move(values)) {}

	[[nodiscard]] std::optional<std::string> find(std::string_view key) const;
	//settings[key] || ''
	[[nodiscard]] std::string text(std::string_view key) const;
	//'0' 'false' 'off' 'no' だけが偽。無い・空なら fallback
	[[nodiscard]] bool flag(std::string_view key, bool fallback) const;
	//Number(settings[key] ?? fallback)
	[[nodiscard]] double number(std::string_view key, double fallback) const;

private:
	std::map<std::string, std::string, std::less<>> values_;
};

[[nodiscard]] Values load(db::Database& db);

using Patch = std::map<std::string, std::optional<std::string>, std::less<>>;

//nullopt は消す。鍵やトークンなど一部の名前は、空文字列でも消す
void save(db::Database& db, const Patch& patch);

}

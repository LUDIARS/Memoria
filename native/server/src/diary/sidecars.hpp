// Domain: memo-and-diary
#pragma once
//日記の大きな列 (集計とコミット) の置き場所: <data>/diary/<日付>.json。DB の行は要約だけを持つ
#include <filesystem>
#include <optional>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::diary {

//書く中身。入れたキーだけを書き換え、ほかのキーは残す
struct SidecarPatch {
	std::optional<portus::Json> metrics;
	std::optional<portus::Json> github_commits;

	[[nodiscard]] bool is_empty() const { return !metrics && !github_commits; }
};

class Sidecars {
public:
	explicit Sidecars(std::filesystem::path directory) : directory_(std::move(directory)) {}

	//{ metrics?, github_commits? }。無い・読めないなら null
	[[nodiscard]] portus::Json read(const std::string& date) const;
	//書き終わるまで前の中身が残る。書けなければ例外
	void write(const std::string& date, const SidecarPatch& patch) const;
	void remove(const std::string& date) const;

private:
	//日付の形でなければ nullopt (置き場所の外を指させない)
	[[nodiscard]] std::optional<std::filesystem::path> path_of(const std::string& date) const;

	std::filesystem::path directory_;
};

//列やファイルに入れた JSON を読む。途中で切れた絵文字も、書いてあるまま持つ。読めなければ null
[[nodiscard]] portus::Json parse_large_column(const std::string& text);

}

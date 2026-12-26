// Domain: environment-sensing
#pragma once
//POST /api/meals: 写真を受け取って、食べた日時と場所を決めて記録する
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/http.hpp>

#include "meals/location.hpp"
#include "meals/meal_jobs.hpp"
#include "meals/writing.hpp"

namespace memoria::server::meals {

//写真の上限 (12 MiB) を少し超えたものにも理由を返せるよう、本文は余分に受け取る
inline constexpr std::size_t kMaxUploadBytes = 16 * 1024 * 1024;

//フォームから読んだ、書くもの
struct PhotoEntry {
	std::string photo;
	std::string extension;
	std::int64_t eaten_at_ms = 0;
	const char* eaten_at_source = "manual";
	std::optional<Point> written_place;
	std::optional<Point> photo_place;
	std::optional<std::string> user_note;
};
//形が違えば chains::Refusal
[[nodiscard]] PhotoEntry read_photo_entry(const portus::RequestContext& ctx);
//行と写真を残す。写真を書けなければ chains::Refusal (500) で、行も残らない
[[nodiscard]] Written add_with_photo(const MealDeps& deps, const PhotoEntry& entry);

[[nodiscard]] portus::Reply receive_photo(const MealDeps& deps, const portus::RequestContext& ctx);

//フォームの項目 ctx があれば、チェーンを始める要求の JSON にする (chains::ReadStart)。写真は SHA-256 で比べる
[[nodiscard]] std::optional<std::string> chain_start_of_form(const portus::RequestContext& ctx);

}

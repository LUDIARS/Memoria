// Domain: native-foundation
#pragma once
//HTML の実体参照の表 (entity_table.cpp は自動生成)。どちらも名前の順
#include <cstddef>
#include <iterator>
#include <string_view>

namespace memoria::server::html {

struct Entity {
	std::string_view name;
	std::string_view text;
};

extern const Entity kEntities[];		//"&name;"
extern const std::size_t kEntityCount;
extern const Entity kLegacyEntities[];	//";" が無くても読むもの
extern const std::size_t kLegacyEntityCount;

}

// Domain: native-foundation
#include "memoria/shared/env.hpp"

#include <cstdlib>
#include <memory>

namespace memoria::shared {

std::optional<std::string> read_env(const char* name) {
#ifdef _WIN32
	//MSVC は getenv を非推奨にしている (返る領域がほかの書き換えで無効になる)。複製を受け取る版を使う
	char* raw = nullptr;
	std::size_t length = 0;
	if (_dupenv_s(&raw, &length, name) != 0 || !raw) return std::nullopt;
	const std::unique_ptr<char, decltype(&std::free)> value(raw, &std::free);
	return std::string(value.get());
#else
	const char* value = std::getenv(name);
	if (!value) return std::nullopt;
	return std::string(value);
#endif
}

}

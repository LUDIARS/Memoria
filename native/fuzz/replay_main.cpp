// Domain: native-foundation
//fuzz の入口へ、corpus の入力を 1 つずつ渡す。libFuzzer の無いコンパイラでも、CTest で毎回流すため
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

int main(int argc, char** argv) {
	if (argc != 2) {
		std::fprintf(stderr, "usage: %s <corpus のフォルダ>\n", argv[0]);
		return 2;
	}
	std::string current = "(空の入力)";
	try {
		LLVMFuzzerTestOneInput(nullptr, 0);
		std::size_t count = 0;
		for (const auto& entry : std::filesystem::directory_iterator(argv[1])) {
			current = entry.path().filename().string();
			std::printf("%s\n", current.c_str());		//落ちたときに、どの入力かが分かる
			std::fflush(stdout);
			std::ifstream file(entry.path(), std::ios::binary);
			const std::vector<char> bytes{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
			LLVMFuzzerTestOneInput(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());		// NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): 同じバイト列を、別のバイト型で見るだけ (§C2.5)
			++count;
		}
		if (count == 0) std::fprintf(stderr, "入力がない: %s\n", argv[1]);
		return count > 0 ? 0 : 1;
	} catch (const std::exception& error) {
		std::fprintf(stderr, "%s: %s\n", current.c_str(), error.what());
		return 1;
	}
}

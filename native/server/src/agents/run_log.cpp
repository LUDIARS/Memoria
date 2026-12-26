// Domain: ai-hub
#include "agents/run_log.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/id.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/text.hpp"

namespace memoria::server::agents {

namespace {

constexpr const char* kDirectory = "agent_logs";
constexpr std::size_t kRandomChars = 6;
constexpr double kDefaultTail = 64 * 1024;
constexpr double kMaxTail = 1024 * 1024;
constexpr std::size_t kSummaryUnits = 2000;			//要約に使う、終わりの文字数
constexpr std::size_t kSummaryLines = 6;
constexpr std::size_t kMaxSummaryUnits = 600;
constexpr std::size_t kMaxBytesPerUnit = 3;

std::string bytes_from(const std::filesystem::path& path, std::uintmax_t begin) {
	std::ifstream in(path, std::ios::binary);
	in.seekg(static_cast<std::streamoff>(begin));
	return { std::istreambuf_iterator<char>(in), {} };
}

}

RunLog::RunLog(const std::filesystem::path& data_dir)
	: name_("run_" + std::to_string(portus::now_ms()) + "_" + portus::uuidv4().substr(0, kRandomChars) + ".log"), path_(data_dir / kDirectory / name_) {
	std::filesystem::create_directories(data_dir / kDirectory);
	file_.open(path_, std::ios::binary | std::ios::app);
	if (!file_) throw std::runtime_error("cannot write agent log " + name_);
}

RunLog::RunLog(const std::filesystem::path& data_dir, const std::string& name)
	: name_(name), path_(data_dir / kDirectory / shared::path_from_utf8(name).filename()), file_(path_, std::ios::binary | std::ios::app) {}

void RunLog::write(std::string_view text) {
	file_.write(text.data(), static_cast<std::streamsize>(text.size()));
	file_.flush();
}

std::string RunLog::last_lines() const {
	std::error_code error;
	const std::uintmax_t size = std::filesystem::file_size(path_, error);
	if (error) return "";
	const std::uintmax_t wanted = std::min<std::uintmax_t>(size, (kSummaryUnits + 1) * kMaxBytesPerUnit);
	std::string text = bytes_from(path_, size - wanted);
	//文字の途中から読み始めたら、その文字は捨てる
	while (wanted < size && !text.empty() && (static_cast<unsigned char>(text.front()) & 0xC0) == 0x80) text.erase(0, 1);
	text = js::last_units(portus::utf8_decode_lossy(text, false), kSummaryUnits);

	std::vector<std::string> lines;
	for (const std::string& line : portus::split(text, '\n')) {
		if (!portus::ecma_trim(line).empty()) lines.push_back(line);
	}
	std::string out;
	for (std::size_t i = lines.size() - std::min(lines.size(), kSummaryLines); i < lines.size(); ++i) out += (out.empty() ? "" : "\n") + lines[i];
	return js::last_units(out, kMaxSummaryUnits);
}

std::string read_log(const std::filesystem::path& data_dir, const std::string& name, double tail) {
	const std::filesystem::path file = shared::path_from_utf8(name);
	//DB の行が、置き場の外を指していても読まない
	if (name.empty() || file.filename() != file) return "";
	const std::filesystem::path path = data_dir / kDirectory / file;
	std::error_code error;
	const std::uintmax_t size = std::filesystem::file_size(path, error);
	if (error) return "";
	if (std::isnan(tail) || tail == 0) tail = kDefaultTail;
	const double begin = std::trunc(static_cast<double>(size) - std::min({ static_cast<double>(size), tail, kMaxTail }));
	if (begin >= static_cast<double>(size)) return "";
	std::string bytes = bytes_from(path, static_cast<std::uintmax_t>(begin));
	bytes.resize(std::min(bytes.size(), static_cast<std::size_t>(size - static_cast<std::uintmax_t>(begin))));
	return portus::utf8_decode_lossy(bytes, false);
}

}

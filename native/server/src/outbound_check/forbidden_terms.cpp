// Domain: hub-ai-article-sharing
#include "outbound_check/forbidden_terms.hpp"

#include "js/lower_case.hpp"
#include "js/nfkc.hpp"
#include "js/utf8.hpp"

namespace memoria::server::outbound_check {

namespace {

constexpr char32_t kFinalSigma = 0x3C2;
constexpr char32_t kSigma = 0x3C3;

}

std::string normalize_for_scan(std::string_view text) {
	const std::string lowered = js::to_lower_case(js::nfkc(text));
	std::string out;
	for (std::size_t at = 0; at < lowered.size();) {
		if (const std::size_t space = js::whitespace_at(lowered, at)) {
			at += space;
			continue;
		}
		const js::DecodedChar found = js::char_at(lowered, at);
		at += found.bytes;
		if (found.code_point == U'-' || found.code_point == U'_') continue;
		//Σ の小文字は語の終わりだけ形が違う。どちらで書かれていても当たるように、1 つにそろえる
		js::append_utf8(out, found.code_point == kFinalSigma ? kSigma : found.code_point);
	}
	return out;
}

std::vector<TermFinding> find_forbidden_terms(const Fields& fields, const std::vector<std::string>& terms) {
	std::vector<std::string> normalized_terms;
	for (const std::string& term : terms) normalized_terms.push_back(normalize_for_scan(term));
	std::vector<TermFinding> findings;
	for (const auto& [field, value] : fields) {
		const std::string text = normalize_for_scan(value);
		for (std::size_t i = 0; i < terms.size(); ++i) {
			if (normalized_terms[i].empty()) continue;
			const std::size_t found = text.find(normalized_terms[i]);
			if (found == std::string::npos) continue;
			const ScanText before(std::string_view(text).substr(0, found));
			findings.push_back({ std::string(field), terms[i], before.units_before(before.size()) });
		}
	}
	return findings;
}

}

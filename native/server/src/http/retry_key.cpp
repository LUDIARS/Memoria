// Domain: http-api
#include "http/retry_key.hpp"

#include <algorithm>
#include <string_view>

namespace memoria::server::http {

bool is_retry_key(const portus::Json& value) {
	const std::string& text = value.as_string();
	return !text.empty() && text.size() <= kMaxRetryKey && std::ranges::all_of(text, [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || std::string_view("._:-").contains(c);
	});
}

bool SeenRequests::add(const std::string& id) {
	const std::lock_guard lock(mutex_);
	if (std::ranges::contains(ids_, id)) return false;
	ids_.push_back(id);
	if (ids_.size() > limit_) ids_.pop_front();
	return true;
}

void SeenRequests::forget(const std::string& id) {
	const std::lock_guard lock(mutex_);
	std::erase(ids_, id);
}

}

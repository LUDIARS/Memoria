// Domain: web-frontend
#include "ui/refusal_words.hpp"

namespace memoria::server::ui {

portus::Json send_in_words(const Visit& visit, const std::string& method, const std::string& address, const std::optional<portus::Json>& body, std::initializer_list<RefusalWord> words) {
	try {
		return visit.send(method, address, body);
	} catch (const Refused& refused) {
		for (const RefusalWord& word : words) {
			if (word.reason == refused.what()) throw Refused(refused.status(), std::string(word.text));
		}
		throw;
	}
}

}

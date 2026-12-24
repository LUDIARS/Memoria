// Domain: location-and-presence
#include "locations/inbox.hpp"

#include <exception>
#include <string>

#include "locations/store.hpp"

namespace memoria::server::locations {

Stored Inbox::accept(const Fix& fix) {
	const Stored stored = database_.with([&](db::Database& db) { return insert(db, fix); });
	if (stored.outcome == Outcome::duplicate) return stored;
	feed_.publish_fix(stored.id, fix);
	for (const Follower& follower : followers_) {
		try {
			follower(stored.id, fix);
		} catch (const std::exception& error) {
			log_.warn("[locations] id=" + std::to_string(stored.id) + " の続きの処理に失敗: " + error.what());
		}
	}
	return stored;
}

}

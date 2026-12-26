// Domain: service-link
#pragma once
//ほかのサービスが、日記の節、ノート、記事を Memoria に置く操作。中身の決まりと書き方は、HTTP の口と同じ関数を使う
#include <vector>

#include <celeritas/operation.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "service_link/contract.hpp"
#include "tabula/text_notes.hpp"

namespace memoria::server::service_link {

struct WritingDeps {
	db::SharedDatabase& database;
	tabula::TextNotes& notes;
	portus::Logger log;
};

//database と notes は、接続より長く生かす
[[nodiscard]] std::vector<celeritas::Operation> writing_operations(const WritingDeps& deps, const HasScope& has_scope);

}

// Domain: books
#pragma once
///api/books: 本棚・書誌探し・新刊・薦める本・読んだ本の取り込み・設定。どれも同じ端末からだけ
#include "books/jobs.hpp"
#include "http/route_table.hpp"

namespace memoria::server::books {

[[nodiscard]] http::Routes routes(Jobs& jobs, chains::Ledger& ledger);

}

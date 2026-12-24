// Domain: llm-observatory
#pragma once
//返事ごとの使用量と、読んだ記録の目印の読み書き (server/llm-usage/response-store.ts・source-store.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "db/schema/schema.hpp"
#include "llm_usage/usage.hpp"

namespace memoria::server::llm_usage {

//読んだ分を入れて、その記録を「読んだ」にする。返事の番号で 1 行なので、写しや読み直しで 2 度数えない。行は消さない。入れた数を返す
std::size_t import_log(db::Database& db, const LogFile& file, const ParsedLog& parsed, const std::string& imported_at);

//違う版の値段で出した行を計算し直す。直した数を返す
std::size_t reprice(db::Database& db);

//前に読んでから変わっておらず、今の読み方で読めているか
[[nodiscard]] bool is_current(db::Database& db, const LogFile& file);
void record_failure(db::Database& db, const LogFile& file, const std::string& error, const std::string& at);

//前の版の読み方で読んだ記録 (path と provider だけ)
[[nodiscard]] std::vector<LogFile> logs_read_by_older_parser(db::Database& db);

//その記録から入れた、いちばん古い返事の時刻
[[nodiscard]] std::optional<double> earliest_response(db::Database& db, const std::string& source_path);

}

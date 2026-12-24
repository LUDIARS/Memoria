// Domain: feed-ingestion
#pragma once
//ディグの返事を読む
#include <string>

#include <portus/json.hpp>

namespace memoria::server::dig {

//{ ai_overview, results: [{ title, url, snippet, domain }] }。読めなければ std::runtime_error
[[nodiscard]] portus::Json read_preview(const std::string& reply);
//{ query, summary, sources: [{ url, title, snippet, topics }] }。読めないか sources が無ければ std::runtime_error
[[nodiscard]] portus::Json read_research(const std::string& reply);

}

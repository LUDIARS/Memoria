// Domain: service-runtime
#pragma once
#include <span>

#include "http/waiting_limit.hpp"

namespace memoria::server {

//答えるまでに、外の相手、子プロセス、LLM のどれかを要求の糸の上で待つ経路。
//列に積んですぐ答える経路 (日記の生成、要約の作り直しなど) は入れない
[[nodiscard]] std::span<const http::RouteName> waiting_routes();

}

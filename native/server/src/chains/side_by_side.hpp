// Domain: service-runtime
#pragma once
//同じ形の仕事を、いくつか並べて進める
#include <cstddef>
#include <functional>

namespace memoria::server::chains {

//fn(0) から fn(count - 1) までを、at_once 本までの糸で進め、全部終わるまで待つ。at_once が 1 なら、この糸で順に進める。
//1 つが投げれば、まだ始めていないものは始めず、動いているものを待ってから、その例外を投げ直す
void side_by_side(std::size_t count, std::size_t at_once, const std::function<void(std::size_t index)>& fn);

}

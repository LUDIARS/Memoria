// Domain: web-frontend
#pragma once
//portus/markup.hpp を画面で使う入り口。画面のファイルは、必ずこちらを読み込む。
//値の無いひな形 (html("<hr>")) を書くと Portus の中の変数が余り、-Werror と /WX で止まるので、そこだけ警告を切る
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4189)
#endif
#include <portus/markup.hpp>
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace memoria::server::ui {

using portus::markup::Flag;
using portus::markup::Html;
using portus::markup::html;
using portus::markup::Link;

using portus::markup::checked;
using portus::markup::disabled;
using portus::markup::hidden;
using portus::markup::open;
using portus::markup::selected;

}

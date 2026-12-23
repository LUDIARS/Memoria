#pragma once
//フィードなどの、少し崩れた XML を読む。Node 版の fast-xml-parser 4.5 と同じ木になる
//  (removeNSPrefix・trimValues・processEntities: false・cdataPropName の設定。RSS・更新の監視・書誌が同じ設定で使っている)
//  閉じ忘れや名前の合わない閉じタグは失敗にしない。実体参照 (&amp; など) は、DOCTYPE で決めたものも含めて展開せず、そのまま残す
#include <string_view>

#include "xml/node.hpp"

namespace memoria::server::xml {

//text は妥当な UTF-8。戻り値は、いちばん外側の要素を子に持つ名前の無い要素。
//読めない形と、入れ子が 100 段を超えるものは std::runtime_error (文は Node 版と同じ)。大きさは呼ぶ側が抑える
[[nodiscard]] Node parse_loose(std::string_view text);

}

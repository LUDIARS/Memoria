// Domain: native-foundation
#pragma once
//崩れた HTML も読む、小さな木。node-html-parser (既定の設定) と同じ形の木を作る
//  <script> <noscript> <style> <pre> の中は、タグを読まずに 1 つの文字列として持つ。コメントは捨てる
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::html {

class Document {
public:
	using NodeId = std::uint32_t;
	static constexpr NodeId kNone = UINT32_MAX;
	static constexpr NodeId kRoot = 0;

	//<script> <noscript> <style> の中の文字を持つか。閉じ忘れたとき、持っていると外の文字に混ざる
	enum class ScriptText { keep, drop };

	[[nodiscard]] static Document parse(std::string_view html, ScriptText script_text = ScriptText::keep);

	//文書の順で、条件に合う最初の要素。無ければ kNone
	[[nodiscard]] NodeId find_element(const std::function<bool(NodeId)>& matches) const;

	//同じく、scope の子孫の中で
	[[nodiscard]] NodeId find_in(NodeId scope, const std::function<bool(NodeId)>& matches) const;
	[[nodiscard]] std::vector<NodeId> find_all(const std::function<bool(NodeId)>& matches) const { return find_all_in(kRoot, matches); }
	[[nodiscard]] std::vector<NodeId> find_all_in(NodeId scope, const std::function<bool(NodeId)>& matches) const;
	//すぐ上の要素。根なら kNone
	[[nodiscard]] NodeId parent_of(NodeId element) const { return nodes_[element].parent; }
	//条件に合う要素の中にあるか (どれだけ上でもよい)
	[[nodiscard]] bool is_inside(NodeId element, const std::function<bool(NodeId)>& matches) const;

	//要素の名前 (小文字にそろえて比べる)
	[[nodiscard]] bool is_named(NodeId element, std::string_view lower_name) const;
	//属性の値 (実体参照を戻したもの)。無ければ nullopt、値が無ければ空文字列
	[[nodiscard]] std::optional<std::string> attribute(NodeId element, std::string_view lower_name) const;
	//class の並びに name があるか (大文字と小文字は区別する)
	[[nodiscard]] bool has_class(NodeId element, std::string_view name) const;
	//中の文字を全部つないだもの (実体参照を戻したもの)。<br> は改行にする
	[[nodiscard]] std::string text(NodeId element) const;
	//同じく。ただし、is_skipped が真の要素は中身ごと飛ばす
	[[nodiscard]] std::string text_without(NodeId element, const std::function<bool(NodeId)>& is_skipped) const;

	//画面での改行と段落に合わせて行を分けた文字。前後の空白は除く。is_skipped が真の要素は中身ごと飛ばす
	[[nodiscard]] std::string structured_text(NodeId element, const std::function<bool(NodeId)>& is_skipped) const;

private:
	friend class TreeBuilder;

	struct Range {
		std::size_t start = 0;
		std::size_t length = 0;
	};
	struct Node {
		bool is_element = false;
		Range name{};				//要素だけ
		Range content{};			//要素は属性の並び、文字列はその中身
		NodeId first_child = kNone;
		NodeId last_child = kNone;
		NodeId next_sibling = kNone;
		NodeId parent = kNone;
	};

	[[nodiscard]] std::string_view view(Range range) const { return std::string_view(source_).substr(range.start, range.length); }
	enum class Walk { enter, skip_children, stop };
	//element の下のノードを文書の順に渡す
	void walk(NodeId element, const std::function<Walk(NodeId)>& visit) const;

	std::string source_;
	std::vector<Node> nodes_;
};

}

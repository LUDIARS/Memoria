// Domain: plugin-framework
#pragma once
//同じ利用者のデスクトップ版は 1 つだけ。2 つ目は、先にいる窓を前へ出して終わる
#include "handles.hpp"

namespace memoria::desktop {

class SingleInstance {
public:
	SingleInstance();

	[[nodiscard]] bool is_first() const { return is_first_; }
	//先にいるものに、窓を出すよう頼む。起きたばかりで窓がまだ無ければ、少し待つ
	static void show_first();

private:
	UniqueHandle mutex_;
	bool is_first_;
};

}

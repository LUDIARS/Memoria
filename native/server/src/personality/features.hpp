// Domain: personality-export
#pragma once
//作業の記録から、性格の傾向の軸を計算する (server/personality-export/features.ts)。
//題名・日記・記録の中身のような文は受け取らない。ここに渡す項目だけが、外へ出る計算の材料になる
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::personality {

struct TaskInput {
	bool is_done = false;
	bool has_due_date = false;
	std::string category;		//"," で区切ったもの
};

struct Inputs {
	std::vector<TaskInput> tasks;
	std::vector<double> work_minutes;			//日記に書かれた作業時間。書いていない日は 0
	std::vector<std::string> activity_kinds;
	std::vector<int> activity_hours;			//記録の時刻の、UTC の時
};

//軸の並び [{ id, label, poles, score, sampleSize }]。材料の足りない軸は出さない
[[nodiscard]] portus::Json personality_axes(const Inputs& inputs);

}

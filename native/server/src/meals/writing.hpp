// Domain: environment-sensing
#pragma once
//食事を書く (名前だけの記録、直し、品の追加、解析のやり直し)。今の口とチェーンの両方が使う
//  断るときは chains::Refusal。文は今の口の error と同じ
#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "meals/meal_jobs.hpp"

namespace memoria::server::meals {

struct Written {
	portus::Json meal;		//書いた後の行
	Question next;			//このあと LLM に聞くこと
};

//設定で切っていれば 403
void require_enabled(db::Database& db);
//無ければ 404
[[nodiscard]] portus::Json require_meal(db::Database& db, double id);

//本文の形だけを確かめる。書く前に断りたいとき
void check_manual(const portus::Json& body);
void check_addition(const portus::Json& body);

[[nodiscard]] Written add_by_hand(db::Database& db, const portus::Json& body);
[[nodiscard]] Written edit(db::Database& db, double id, const portus::Json& body);
[[nodiscard]] Written add_addition(db::Database& db, double id, const portus::Json& body);
[[nodiscard]] Written analyze_again(db::Database& db, double id);

}

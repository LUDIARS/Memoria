// Domain: service-runtime
#pragma once
//裏で動かす仕事の待ち行列の一式 (server/lib/queues.ts)。
//LLM や外のページを待つ仕事を種類ごとに 1 本へ並べ、同じ種類が同時に走って利用枠や CPU を食い合わないようにする
#include <array>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "jobs/fifo_queue.hpp"

namespace memoria::server::jobs {

struct Queues {
	explicit Queues(const portus::Logger& log);

	FifoQueue summary;			//ブックマークの要約
	FifoQueue word_cloud;
	FifoQueue dig;
	FifoQueue diary;			//1 日分を 4 段に分けて積む
	FifoQueue weekly;
	FifoQueue domain;			//ドメインの辞書
	FifoQueue page;				//ページの題名や説明
	FifoQueue meal;				//食事の写真とカロリー
	FifoQueue application;		//使ったアプリの分類。画面には出さない
	FifoQueue ai_analysis;		//画面から頼まれて、その場で動かす分析

	//GET /api/queue/items の形
	[[nodiscard]] portus::Json snapshot() const;

	//全部を止めて、動いている仕事が終わるのを待つ。先に App の停止の印を立てておく
	void stop();

private:
	[[nodiscard]] std::array<FifoQueue*, 10> all();
};

}

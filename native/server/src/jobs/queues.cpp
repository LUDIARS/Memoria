// Domain: service-runtime
#include "jobs/queues.hpp"

namespace memoria::server::jobs {

using portus::Json;

Queues::Queues(const portus::Logger& log)
	: summary(log), word_cloud(log), dig(log), diary(log), weekly(log), domain(log), page(log), meal(log), application(log), ai_analysis(log) {}

Json Queues::snapshot() const {
	const Json summary_state = summary.snapshot();
	Json out = Json::object({
		{ "summary", summary_state },
		{ "wordcloud", word_cloud.snapshot() },
		{ "dig", dig.snapshot() },
		{ "diary", diary.snapshot() },
		{ "weekly", weekly.snapshot() },
		{ "domain", domain.snapshot() },
		{ "page", page.snapshot() },
		{ "meal", meal.snapshot() },
		{ "ai_analysis", ai_analysis.snapshot() },
	});
	//要約の分は、古い読み手のために外側にも並べる
	for (const auto& [key, value] : summary_state.members()) out.set(key, value);
	return out;
}

void Queues::stop() {
	//仕事が別の行列へ積むことがあるので、全部の受付を閉じてから待つ
	for (FifoQueue* queue : all()) queue->request_stop();
	for (FifoQueue* queue : all()) queue->join();
}

std::array<FifoQueue*, 10> Queues::all() {
	return { &summary, &word_cloud, &dig, &diary, &weekly, &domain, &page, &meal, &application, &ai_analysis };
}

}

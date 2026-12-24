// Domain: web-frontend
#include "ui/settings/auto_flags.hpp"

#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

struct AutoFlag {
	const char* name;		//API での名前
	const char* label;
};
constexpr AutoFlag kFlags[] = {
	{ "bookmarks_auto_summarize", "📚 ブックマークを保存したら、要約と分類を作る" },
	{ "page_metadata_auto_fetch", "🔖 開いたページの種類と短い要約を取る" },
	{ "domain_catalog_auto_classify", "🌐 サイトの名前と分類を調べる (ドメイン辞書)" },
	{ "meals_auto_vision", "🍽 食事の写真や名前から、カロリーと栄養を推定する" },
	{ "diary_auto_generate", "📓 毎日 0:00 に日記、日曜 23:00 に週報を作る" },
};

}

Html auto_flag_fields(const Json& settings) {
	Html out;
	for (const AutoFlag& flag : kFlags) out += check_field(flag.name, flag.label, settings.at(flag.name).as_bool(true));
	return out;
}

Json auto_flag_patch(const Form& form) {
	Json body = Json::object();
	for (const AutoFlag& flag : kFlags) body.set(flag.name, form.has(flag.name));
	return body;
}

}

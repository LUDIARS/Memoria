// Domain: web-frontend
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;

Html check_field(std::string_view name, std::string_view label, bool is_on) {
	return html(R"(<label class="check"><input type="checkbox" name="{}" {}><span>{}</span></label>)", name, checked(is_on), label);
}

Html text_field(const TextField& field) {
	return html(R"(<label class="field">{}<input type="text" name="{}" value="{}" placeholder="{}" autocomplete="off"></label>)", field.label, field.name, field.value, field.placeholder);
}

Html number_field(const NumberField& field) {
	return html(R"(<label class="field">{}<input type="number" name="{}" value="{}" min="{}" max="{}" step="{}" placeholder="{}"></label>)",
		field.label, field.name, field.value, field.min, field.max, field.step, field.placeholder);
}

Html secret_field(const SecretField& field) {
	const Html state = field.is_set ? html(R"(<span class="badge good">設定済み</span>)") : html(R"(<span class="badge plain">{}</span>)", field.missing);
	return html(R"(<label class="field"><span>{} {}</span><input type="password" name="{}" placeholder="{}" autocomplete="off"></label>)",
		field.label, state, field.name, field.is_set ? "変えるときだけ入力" : field.placeholder);
}

Html setting_form(const SettingForm& form) {
	constexpr Flag kPlain{ "data-plain" };
	return html(R"(<section id="{}" class="panel"><h2>{}</h2><form class="foundation-form" method="post" action="{}" data-part="{}" {}>{}
<div class="actions"><button data-while="保存中…">保存</button></div></form>{}</section>)",
		form.id, form.title, Link(form.action), form.part.empty() ? form.id : form.part, kPlain(form.reloads), form.fields, form.after);
}

Json checks_of(const Form& form, std::initializer_list<const char*> names) {
	Json body = Json::object();
	for (const char* name : names) body.set(name, form.has(name));
	return body;
}

void add_number(Json& body, const Form& form, const char* name) {
	if (const auto value = form.number(name)) body.set(name, *value);
}

Html shown_once(std::string_view value, std::string_view explanation) {
	return html(R"(<div class="shown-once"><p>{}</p><pre>{}</pre></div>)", explanation, value);
}

}

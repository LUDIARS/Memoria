// Domain: web-frontend
#pragma once
//設定 > AI / モデル: 仕事ごとの LLM とモデルの表
#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui {

//llm は GET /api/llm/config の応答
[[nodiscard]] Html model_rows(const portus::Json& llm);
//PATCH /api/llm/config の "tasks"。LLM を変えて、前のモデルがその LLM に無くなったら、既定のモデルへ戻す
[[nodiscard]] portus::Json chosen_models(const Form& form, const portus::Json& llm);

}

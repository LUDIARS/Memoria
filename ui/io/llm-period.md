# 期間ごとの AI の使用量 (`llm-period`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

期間を決めて、モデル、プロジェクト、会話ごとに見ます。

開く所: `#llm-period`

受け取る値 (`#llm-period?名前=値`): `from`、`to`

必須パーツ:

- `llm-period`: どのモデルに、どれだけ掛かったかを見ます。
- `llm-projects`: どの作業に掛かったかを見ます。

## 読む

### `llm.usage`

LLM の使用量と、定価に直した費用の目安。段は `read`。使うパーツ: `llm-period`、`llm-projects`、`llm-sessions`

今の口: `GET /api/llm-usage`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `from` | 文字、10 文字まで | 任意 | `{$props.from}` |
| `to` | 文字、10 文字まで | 任意 | `{$props.to}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `period.by_model[].cache_read_tokens` | 整数 | 必ず |
| `period.by_model[].cache_write_1h_tokens` | 整数 | 必ず |
| `period.by_model[].cache_write_5m_tokens` | 整数 | 必ず |
| `period.by_model[].cache_write_unknown_tokens` | 整数 | 必ず |
| `period.by_model[].cost_cache_read_usd` | 数 | 必ず |
| `period.by_model[].cost_cache_write_usd` | 数 | 必ず |
| `period.by_model[].cost_input_usd` | 数 | 必ず |
| `period.by_model[].cost_output_usd` | 数 | 必ず |
| `period.by_model[].cost_usd` | 数 | 必ず |
| `period.by_model[].input_tokens` | 整数 | 必ず |
| `period.by_model[].model` | 文字 | 必ず |
| `period.by_model[].output_tokens` | 整数 | 必ず |
| `period.by_model[].provider` | 文字 | 必ず |
| `period.by_model[].responses` | 整数 | 必ず |
| `period.by_model[].unpriced_responses` | 整数 | 必ず |
| `period.by_project[].attribution_sources` | 文字 (空あり) | 必ず |
| `period.by_project[].cost_usd` | 数 | 必ず |
| `period.by_project[].project_key` | 文字 (空あり) | 必ず |
| `period.by_project[].project_name` | 文字 (空あり) | 必ず |
| `period.by_project[].responses` | 整数 | 必ず |
| `period.by_project[].sessions` | 整数 | 必ず |
| `period.by_project[].total_tokens` | 整数 | 必ず |
| `period.by_project[].unpriced_responses` | 整数 | 必ず |
| `period.from` | 文字 | 必ず |
| `period.sessions_total` | 整数 | 必ず |
| `period.sessions_truncated` | 真偽 | 必ず |
| `period.summary.codex_credits` | 数 (空あり) | 必ず |
| `period.summary.codex_uncredited_responses` | 整数 | 必ず |
| `period.summary.cost_usd` | 数 | 必ず |
| `period.summary.responses` | 整数 | 必ず |
| `period.to` | 文字 | 必ず |
| `sessions[].cache_hit_rate` | 数 (空あり) | 必ず |
| `sessions[].contexts` | 整数 | 必ず |
| `sessions[].cost_usd` | 数 | 必ず |
| `sessions[].efforts` | 文字 (空あり) | 必ず |
| `sessions[].ended_at` | ISO 8601 の時刻 | 必ず |
| `sessions[].models` | 文字 (空あり) | 必ず |
| `sessions[].provider` | 文字 | 必ず |
| `sessions[].repo_name` | 文字 (空あり) | 必ず |
| `sessions[].session_id` | 文字 | 必ず |
| `sessions[].started_at` | ISO 8601 の時刻 | 必ず |
| `sessions[].subagents` | 整数 | 必ず |
| `sessions[].total_tokens` | 整数 | 必ず |
| `sessions[].unpriced_responses` | 整数 | 必ず |

1 件も無い時: 「この期間の記録はありません。」

断り:

- `from must be a YYYY-MM-DD date`: 始めの日を、2026-01-31 の形で入れてください。
- `to must be a YYYY-MM-DD date`: 終わりの日を、2026-01-31 の形で入れてください。
- `from must not be after to`: 始めの日が、終わりの日より後になっています。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

from と to は日本時間の日で、省くと今日までの決まった日数。cache_hit_rate は 0 から 1。会話は新しい 500 件まで。by_model には、1 件を見分ける欄が無い (provider、model、cost_basis の組)。

## 移る先

`#llm`、`#llm-period`

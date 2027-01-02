# GitHub (`log-commits`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日のコミットです。

開く所: `#log-commits`

受け取る値 (`#log-commits?名前=値`): `date`

必須パーツ:

- `log-commits`: その日に何を作ったかを、リポジトリごとに振り返るためです。

## 読む

### `log-days.show`

ログで見る日の前後と、選べる日。段は `read`。使うパーツ: `log-day-pick`

**Memoria (C++) に、まだ口が無い。** 今は C++ の画面 (ui/parts.cpp の day_bar) が、前の日、次の日、今日を計算している。宣言では日付を計算できない。 想定する口: `GET /api/worklog/days`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days` | 並び | 必ず |
| `days[].date` | 文字 | 必ず |
| `days[].label` | 文字 | 必ず |
| `label` | 文字 | 必ず |
| `next` | 文字 (空あり) | 無い時がある |
| `previous` | 文字 | 必ず |

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

label は「2026/1/5 (月)」。days は、見ている日から前へ 30 日と、今日までの 7 日。next は、今日を見ている時は空。

### `log-events.list`

その日のコミット、AI への指示、タスクと Discord の動き。段は `read`。使うパーツ: `log-commits`

今の口: `GET /api/activity/events`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `kind` | `git_commit` `claude_code_prompt` `gemini_prompt` `codex_prompt` | 任意 | `git_commit` |
| `limit` | 整数 | 任意 | `500` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].content` | 文字 (空あり) | 無い時がある |
| `items[].group` | 形の決まらない値 | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].metadata.author` | 文字 (空あり) | 無い時がある |
| `items[].metadata.branch` | 文字 (空あり) | 無い時がある |
| `items[].occurred_at` | ISO 8601 の時刻 | 必ず |
| `items[].ref_id` | 文字 (空あり) | 無い時がある |
| `items[].size` | 形の決まらない値 | 無い時がある |
| `items[].source` | 文字 (空あり) | 無い時がある |
| `total` | 整数 | 必ず |

1 件も無い時: 「この日のコミットはありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順。kind を省くと、全部の種類が返る。date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。date を付けないと、口は日を絞らずに返し、total も付けない。1 度に 1000 件まで。

## 移る先

`#hub-worklog`、`#log-commits`

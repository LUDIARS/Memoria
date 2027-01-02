# Gemini で調べた事 (`log-research`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

Gemini の Web 版の答えを貼って残し、後から読みます。

開く所: `#log-research`

受け取る値 (`#log-research?名前=値`): `date`

必須パーツ:

- `log-research`: 前に調べた答えを、もう一度読むためです。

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

### `log-research.list`

Gemini の Web 版で調べた答えの控え。段は `read`。使うパーツ: `log-research`

**Memoria (C++) に、まだ口が無い。** 今の口 (/api/external-chat/messages) は日で絞れず、題と URL を、文字にした JSON の中に入れて返す。C++ の画面 (ui/worklog/prompt_views.cpp) が 200 件を読んで選んでいる。 想定する口: `GET /api/external-chat/research`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].content` | 文字 | 必ず |
| `items[].id` | 整数 | 必ず |
| `items[].received_at` | ISO 8601 の時刻 | 必ず |
| `items[].title` | 文字 (空あり) | 無い時がある |
| `items[].url` | 文字 (空あり) | 無い時がある |

1 件も無い時: 「この日に調べた事の控えはありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。

## 行う

### `log-research.keep`

調べた答えを残す。段は `write`。使うパーツ: `log-research-add`

今の口: `POST /api/external-chat/messages`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `title` | 文字 | 任意 | 入力欄「題」 |
| `url` | 文字 | 任意 | 入力欄「会話の URL」 |
| `content` | 文字 | 必須 | 入力欄「答え」 |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `content required`: 調べた答えを貼り付けてください。

画面の口が source を gemini-web、role を assistant にし、題と URL を metadata に入れる。その後に /api/activity/event へ、その日の活動としても残す (そちらが断られても、失敗にしない)。

## 移る先

`#hub-worklog`、`#log-research`

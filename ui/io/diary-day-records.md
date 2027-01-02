# 1 日の記録 (`diary-day-records`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

日記の元になった、この日の画面と開発の記録です。

開く所: `#diary-day-records`

受け取る値 (`#diary-day-records?名前=値`): `date`

必須パーツ:

- `diary-domains`: この日に何を見ていたかを思い出します。
- `diary-activity`: この日に何を作っていたかを確かめます。

## 読む

### `diary.day`

1 日の日記と、その日の記録の集計。段は `read`。使うパーツ: `diary-commits`、`diary-domains`、`diary-hours`

今の口: `GET /api/diary/{date}`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `github_commits.commits[].group` | 形の決まらない値 | 無い時がある |
| `github_commits.commits[].message` | 文字 | 無い時がある |
| `github_commits.commits[].repo` | 文字 | 無い時がある |
| `github_commits.commits[].sha` | 文字 | 無い時がある |
| `github_commits.commits[].size` | 形の決まらない値 | 無い時がある |
| `github_commits.commits[].url` | 文字 | 無い時がある |
| `github_commits.error` | 文字 | 無い時がある |
| `live_metrics.activity.hourly` | 組 | 必ず |
| `live_metrics.activity.total` | 整数 | 必ず |
| `live_metrics.hourly_visits` | 整数の並び | 必ず |
| `live_metrics.top_domains[].active_hours` | 整数の並び | 必ず |
| `live_metrics.top_domains[].count` | 整数 | 必ず |
| `live_metrics.top_domains[].description` | 文字 (空あり) | 無い時がある |
| `live_metrics.top_domains[].domain` | 文字 | 必ず |
| `live_metrics.top_domains[].kind` | 文字 (空あり) | 無い時がある |
| `live_metrics.top_domains[].site_name` | 文字 (空あり) | 無い時がある |
| `live_metrics.total_events` | 整数 | 必ず |

1 件も無い時: 「この日に見たページの記録はありません。」、「コミットの記録はありません。日記を書いた時に集めます。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

日記の無い日も 200 で、status が absent になる。live_metrics には、ブックマーク、ディグ、止まっていた時間、アプリ、ゲーム、GPS の集計も入る (画面は別の口で読むか、使わない)。時刻の欄は時差の印の無い UTC (「2026-01-31 03:04:05」)。画面の口で、終わりに Z を付けて返す。付けないと 9 時間ずれて見える。

### `log-digs.list`

その日に始めたディグ。段は `read`。使うパーツ: `diary-digs`

今の口: `GET /api/diary/{date}/digs`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `limit` | 整数 | 任意 | `200` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].id` | 整数 | 必ず |
| `items[].query` | 文字 | 必ず |
| `items[].source_count` | 整数 | 必ず |
| `items[].status` | `pending` `done` `error` | 必ず |
| `items[].summary` | 文字 | 必ず |

1 件も無い時: 「この日に調べた事はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

1 度に 200 件まで。date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

### `diary.bookmarks`

この日に足した、または開き直したブックマーク。段は `read`。使うパーツ: `diary-bookmarks`

今の口: `GET /api/diary/{date}/bookmarks`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 必須 | `{$props.date}` |
| `kind` | `created` `accessed` | 必須 | `{$props.kind}` |
| `limit` | 整数 | 必須 | `200` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |
| `items[].access_count` | 整数 | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].summary` | 文字 (空あり) | 無い時がある |
| `items[].title` | 文字 | 必ず |
| `items[].url` | 文字 | 必ず |
| `total` | 整数 | 必ず |

1 件も無い時: 「{$props.nothing}」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

limit は 200 まで。created では access_count が、accessed では summary が付かない。

### `track-stays.list`

登録した作業場所に、1 時間以上いた記録。段は `read`。使うパーツ: `diary-work`

今の口: `GET /api/work-sessions`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].activity_counts.*` | 整数 | 無い時がある |
| `items[].duration_min` | 数 | 必ず |
| `items[].ended_at` | 文字 | 必ず |
| `items[].is_home` | 真偽 | 必ず |
| `items[].is_working` | 真偽 | 必ず |
| `items[].started_at` | 文字 | 必ず |
| `items[].workplace_name` | 文字 | 必ず |

1 件も無い時: 「登録した作業場所に 1 時間以上いた記録はありません。」

断り:

- `date=YYYY-MM-DD required`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。1 時間より短い滞在は items に入らず、tallies にだけ入る。GPS の無い日は tallies が付かない。

### `log-events.list`

その日のコミット、AI への指示、タスクと Discord の動き。段は `read`。使うパーツ: `diary-activity`

今の口: `GET /api/activity/events`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `limit` | 整数 | 任意 | `100` |
| `offset` | 整数 | 任意 | `{$state.offset\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].content` | 文字 (空あり) | 無い時がある |
| `items[].id` | 整数 | 必ず |
| `items[].kind` | `git_commit` `claude_code_prompt` `gemini_prompt` `codex_prompt` `task_created` `task_done` `task_updated` `discord_message` `discord_presence` `discord_voice` `discord_reaction` | 必ず |
| `items[].occurred_at` | ISO 8601 の時刻 | 必ず |
| `items[].ref_id` | 文字 (空あり) | 無い時がある |
| `items[].source` | 文字 (空あり) | 無い時がある |
| `total` | 整数 | 必ず |

1 件も無い時: 「この日の記録はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。
- `same-machine access required`: Memoria を動かしている PC から開いた時だけ使えます。

新しい順。kind を省くと、全部の種類が返る。date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。date を付けないと、口は日を絞らずに返し、total も付けない。1 度に 1000 件まで。

## 移る先

`#bookmark`、`#diary`、`#diary-day`、`#diary-day-health`、`#dig`、`#domain`、`#tracks`

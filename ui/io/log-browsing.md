# 見たページ (`log-browsing`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

その日にブラウザで見たページです。

開く所: `#log-browsing`

受け取る値 (`#log-browsing?名前=値`): `date`

必須パーツ:

- `log-pages`: あの時見たページを、見つけ直すためです。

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

### `log-browsing.show`

その日に見たページ、また開いたブックマーク、よく見たドメイン。段は `read`。使うパーツ: `log-pages`、`log-revisits`、`log-top-domains`

今の口: `GET /api/worklog/browsing`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |
| `visit_limit` | 整数 | 任意 | `2000` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `revisits[].id` | 整数 | 必ず |
| `revisits[].last_seen_at` | 文字 | 必ず |
| `revisits[].title` | 文字 | 必ず |
| `revisits[].url` | 文字 | 必ず |
| `revisits[].visit_count` | 整数 | 必ず |
| `top_domains[].catalog_status` | 文字 (空あり) | 無い時がある |
| `top_domains[].domain` | 文字 | 必ず |
| `top_domains[].pages` | 整数 | 必ず |
| `top_domains[].visits` | 整数 | 必ず |
| `total_pages` | 整数 | 必ず |
| `total_visits` | 整数 | 必ず |
| `visits[].catalog` | 組 (空あり) | 無い時がある |
| `visits[].domain` | 文字 (空あり) | 無い時がある |
| `visits[].is_bookmarked` | 整数 | 必ず |
| `visits[].last_seen_at` | 文字 | 必ず |
| `visits[].title` | 文字 (空あり) | 無い時がある |
| `visits[].url` | 文字 | 必ず |
| `visits[].visit_count` | 整数 | 必ず |

1 件も無い時: 「この日に見たページの記録はありません。」、「この日に、また開いたブックマークはありません。」、「記録はありません。」

断り:

- `invalid date`: 日付を、2026-01-31 の形で入れてください。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。ページは 2000 件まで。時刻は UTC の「YYYY-MM-DD HH:MM:SS」で、時間帯の印が無い。画面の口が ISO 8601 (末尾 Z) に直して渡す。

## 行う

### `domains.classify`

AI に分類し直させる。辞書に無ければ足す。段は `write`。使うパーツ: `log-pages`、`log-top-domains`

今の口: `POST /api/domains/{domain}/regenerate`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `domain` | 文字 | 必須 | `{domain}` |

答えの中身は使わない。行えたかどうかだけを見る。

断り:

- `skipped domain`: Memoria を動かしている PC の番地は、分類できません。

## 移る先

`#bookmark`、`#domain`、`#hub-worklog`、`#log-browsing`

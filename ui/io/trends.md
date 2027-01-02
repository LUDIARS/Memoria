# 傾向 (`trends`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

保存した物、見た物、歩いた事の移り変わりです。

開く所: `#trends`

受け取る値 (`#trends?名前=値`): `days` (初めは 7)

必須パーツ:

- `trend-timeline`: 集める量と読む量の移り変わりを見るためです。
- `trend-changes`: 新しく気になり始めた話に気付くためです。
- `trend-keywords`: 最近よく見ている言葉を、次に調べる事につなげるためです。

## 読む

### `trend-timeline.list`

日ごとの、保存した数と開いた数。段は `read`。使うパーツ: `trend-timeline`

今の口: `GET /api/trends/timeline`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |

### `trend-changes.list`

直近の期間と、その前の期間の、カテゴリごとの保存数。段は `read`。使うパーツ: `trend-changes`

今の口: `GET /api/trends/category-diff`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `7` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].category` | 文字 | 必ず |
| `items[].current` | 整数 | 必ず |
| `items[].delta` | 整数 | 必ず |
| `items[].previous` | 整数 | 必ず |

1 件も無い時: 「まだ記録がありません。」

### `trend-keywords.list`

よく見ている言葉。段は `read`。使うパーツ: `trend-keywords`

今の口: `GET /api/trends/keywords`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].count` | 整数 | 必ず |
| `items[].word` | 文字 | 必ず |

1 件も無い時: 「まだ記録がありません。」

画面の口が「今後出さない語」(user_stopwords) を除いて渡す。今は C++ の画面 (ui/trends/saved_view.cpp) が除いている。

### `trend-categories.list`

カテゴリごとの保存数。段は `read`。使うパーツ: `trend-categories`

今の口: `GET /api/trends/categories`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].category` | 文字 | 必ず |
| `items[].count` | 整数 | 必ず |

1 件も無い時: 「まだ記録がありません。」

### `trend-work.list`

日記から推定した、日ごとの作業時間 (分)段は `read`。使うパーツ: `trend-work`

今の口: `GET /api/trends/work-hours`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |

日記の無い日は minutes が空。

### `trend-walks.list`

GPS から見た、日ごとの歩きと外出。段は `read`。使うパーツ: `trend-walks`

今の口: `GET /api/trends/gps-walking`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items` | 並び | 必ず |

### `trend-weight.show`

カロリーの計算に使う体重。段は `read`。使うパーツ: `trend-walks`

今の口: `GET /api/llm/config`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `config.user_profile.weight_kg` | 数 (空あり) | 無い時がある |

答えには LLM の設定も入る。画面の口は体重だけを渡す。

### `trend-domains.list`

よく開く、保存済みのドメイン。段は `read`。使うパーツ: `trend-domains`

今の口: `GET /api/trends/domains`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].domain` | 文字 | 必ず |
| `items[].hits` | 整数 | 必ず |

1 件も無い時: 「まだ記録がありません。」

### `trend-visits.list`

よく訪れるサイト。保存していない物も含む。段は `read`。使うパーツ: `trend-visits`

今の口: `GET /api/trends/visit-domains`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `items[].domain` | 文字 | 必ず |
| `items[].urls` | 整数 | 必ず |
| `items[].visits` | 整数 | 必ず |

1 件も無い時: 「まだ記録がありません。」

### `trend-commits.show`

期間の中の GitHub のコミット。段は `read`。使うパーツ: `trend-commits`

今の口: `GET /api/trends/github`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `days` | 整数 | 任意 | `{$props.days\|num}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `enabled` | 真偽 | 必ず |
| `error` | 文字 | 無い時がある |
| `repos[].count` | 整数 | 無い時がある |
| `repos[].repo` | 文字 | 無い時がある |
| `series` | 並び | 無い時がある |
| `total` | 整数 | 無い時がある |

1 件も無い時: 「コミットはありません。」

断り:

- `時間の掛かる処理が重なっています。少し待ってから、もう一度試してください`: 時間の掛かる処理が重なっています。少し待ってから、もう一度試してください。

GitHub の設定が無い時は enabled が false で、ほかの欄は無い。読むたびに GitHub へ聞くので、画面の口が答えをしばらく取っておく。

## 移る先

`#bookmarks`、`#domain`、`#hub-database`、`#trends`、`#word`

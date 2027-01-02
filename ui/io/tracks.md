# 軌跡 (`tracks`)

<!-- node ui/tools/build.mjs が作る。手で直さない -->

1 日の動きを、地図 1 枚で見ます。

開く所: `#tracks`

受け取る値 (`#tracks?名前=値`): `date`

必須パーツ:

- `track-map`: どこへ行き、どれだけ歩いたかを見るためです。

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

### `setting-flags.get`

機能の入切と、表示の設定。段は `read`。使うパーツ: `track-map`

今の口: `GET /api/privacy/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `settings.tracks_visible` | 真偽 | 必ず |

### `setting-tracks.get`

軌跡の描き方。段は `read`。使うパーツ: `track-map`

今の口: `GET /api/tracks/settings`

渡す物は無い。

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `decimate_meters` | 数 | 必ず |
| `show_polyline` | 真偽 | 必ず |

### `tracks.show-day`

1 日に届いた位置の全部。段は `read`。使うパーツ: `track-map`

今の口: `GET /api/locations`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `points` | 並び | 必ず |

断り:

- `date must be YYYY-MM-DD`: 日付を、2026-01-31 の形で入れてください。

date を省いた時は、画面の口が Memoria を動かしている PC の今日を入れる。date を付けないと、口は全部の日を返す。軌跡を見せない設定の時は、points が空になる。

### `track-stays.list`

登録した作業場所に、1 時間以上いた記録。段は `read`。使うパーツ: `track-stays`

今の口: `GET /api/work-sessions`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `date` | 文字、10 文字まで | 任意 | `{$props.date}` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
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

### `tracks.recent`

新しく届いた位置。段は `read`。使うパーツ: `track-recent`

今の口: `GET /api/locations/recent`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `50` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `points[].accuracy_m` | 数 (空あり) | 無い時がある |
| `points[].device_id` | 文字 (空あり) | 無い時がある |
| `points[].id` | 整数 | 必ず |
| `points[].lat` | 数 | 必ず |
| `points[].lon` | 数 | 必ず |
| `points[].place_address` | 文字 (空あり) | 無い時がある |
| `points[].place_name` | 文字 (空あり) | 無い時がある |
| `points[].recorded_at` | 文字 | 必ず |
| `points[].velocity_kmh` | 数 (空あり) | 無い時がある |

1 件も無い時: 「まだ記録がありません。」

断り:

- `limit must be a number`: 件数の選び方が正しくありません。

設定で間引きを入れていると、近い点はまとまる。

### `track-days.list`

位置の記録がある日と、点の数。段は `read`。使うパーツ: `track-days`

今の口: `GET /api/locations/days`

| 渡す物 | 型 | 必須 | 中身 |
|---|---|---|---|
| `limit` | 整数 | 任意 | `180` |

| 受け取って使う欄 | 型 | 必ずあるか |
|---|---|---|
| `days[].day` | 文字 | 必ず |
| `days[].points` | 整数 | 必ず |

1 件も無い時: 「まだ記録がありません。」

## 移る先

`#hub-worklog`、`#settings-privacy`、`#track-settings`、`#tracks`
